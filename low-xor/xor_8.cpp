#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <pthread.h>
#include <random>
#include <sstream>
#include <string>
#include <sys/time.h>
#include <unistd.h>
#include <vector>

using namespace std;

#define MULTI_THREAD_FLAG 1
#define THREAD_NUM 4

#define FILENAME "static/result.txt"

struct Row {
  int nbits;
  vector<uint64_t> words;

  Row() : nbits(0) {}
  explicit Row(int n) : nbits(n), words((n + 63) / 64, 0) {}

  int size() const { return nbits; }

  bool test(int idx) const {
    return ((words[idx / 64] >> (idx % 64)) & 1ULL) != 0;
  }

  void set(int idx, bool value = true) {
    const uint64_t mask = 1ULL << (idx % 64);
    if (value) {
      words[idx / 64] |= mask;
    } else {
      words[idx / 64] &= ~mask;
    }
  }

  int count() const {
    int total = 0;
    for (uint64_t word : words) {
      total += __builtin_popcountll(word);
    }
    return total;
  }

  Row &operator^=(const Row &other) {
    for (size_t i = 0; i < words.size(); ++i) {
      words[i] ^= other.words[i];
    }
    return *this;
  }

  bool operator==(const Row &other) const {
    return nbits == other.nbits && words == other.words;
  }
};

static ostream &operator<<(ostream &os, const Row &row) {
  for (int i = row.nbits - 1; i >= 0; --i) {
    os << (row.test(i) ? '1' : '0');
  }
  return os;
}

static void print_row_spaced(ostream &os, const Row &row) {
  for (int i = row.nbits - 1; i >= 0; --i) {
    os << (row.test(i) ? '1' : '0');
    if (i != 0) {
      os << ' ';
    }
  }
}

struct xpair {
  int src;
  int dst;
  bool flag;
};

struct thread_data {
  vector<xpair> seq;
  int gap;
  int start;
  int len;
  int dim;
};

struct LowXorResult {
  int xor_count;
  vector<Row> original_matrix;
  vector<Row> reduced_matrix;
  vector<xpair> seq;
  string report_text;
};

vector<Row> get_matrix(const char *filename);
vector<xpair> strgy1(vector<Row> &m);
vector<xpair> strgy2(vector<Row> &m);
vector<xpair> strgy3(vector<Row> &m);
int get_ones(const vector<Row> &m);
void get_trans_matrix(vector<Row> &trans_m, const vector<Row> &m);
void print_seq(const vector<Row> &m, vector<Row> tmp_m,
               const vector<xpair> &seq);
int select_oper(vector<Row> m, vector<xpair> &max_seq, int no_reduced,
                int opr_type);
void build_table(const vector<Row> &m, vector<int> &tab);
vector<xpair> update_seq_str(const vector<xpair> &seq, const vector<int> &tab);
vector<xpair> reduce(vector<Row> m);
bool reduce0(vector<xpair> &seq, int **table);
bool reduce1(vector<xpair> &seq, int **table);
bool reduce2(vector<xpair> &seq, int **table);
bool reduce3(vector<xpair> &seq, int **table);
int reduce_step(vector<xpair> &seq);
int **get_table(const vector<xpair> &seq, int **table, int osize, int nsize);
void delete_table(int **table, int size);
vector<Row> get_reduced_matrix(const vector<xpair> &seq, const vector<Row> &m);
vector<Row> get_identity(int dim);
void update_seq(vector<xpair> &seq, const vector<int> &tab, int start);
void get_equivalent_seq(vector<xpair> &seq, int gap, int start, int dim);
string build_seq_report(const vector<Row> &m, vector<Row> tmp_m,
                        const vector<xpair> &seq);
LowXorResult solve_low_xor_once(const vector<Row> &m);

mt19937 rand_generator(time(NULL));

vector<xpair> strgy1(vector<Row> &m) {
  vector<xpair> seq;
  const int row_size = static_cast<int>(m.size());
  const int col_size = row_size;

  vector<int> mark(row_size, 0);
  xpair p{};
  for (int col = 1; col <= col_size; ++col) {
    int r = 0;
    while (((r < row_size) && (!m[r].test(col_size - col))) || (mark[r] == 1)) {
      ++r;
    }
    if (r >= row_size) {
      continue;
    }
    mark[r] = 1;

    for (int i = 0; i < row_size; ++i) {
      if (m[i].test(col_size - col) && (i != r)) {
        m[i] ^= m[r];
        p.dst = i;
        p.src = r;
        p.flag = false;
        seq.push_back(p);
      }
    }
  }
  return seq;
}

vector<xpair> strgy2(vector<Row> &m) {
  vector<Row> trans_m;
  get_trans_matrix(trans_m, m);
  vector<xpair> seq = strgy1(trans_m);
  for (auto &step : seq) {
    step.flag = true;
  }
  get_trans_matrix(m, trans_m);

  vector<int> tab(m.size(), 0);
  build_table(m, tab);
  return update_seq_str(seq, tab);
}

vector<xpair> strgy3(vector<Row> &m) {
  vector<xpair> tmp_seq;
  while (get_ones(m) != static_cast<int>(m.size())) {
    vector<xpair> base_oper;
    const int reduced_row = select_oper(m, base_oper, 0, 0);

    vector<Row> trans_m;
    get_trans_matrix(trans_m, m);
    select_oper(trans_m, base_oper, reduced_row, 1);
    if (base_oper.empty()) {
      break;
    }

    const int rand_num = static_cast<int>(rand_generator() % base_oper.size());
    if (!base_oper[rand_num].flag) {
      m[base_oper[rand_num].dst] ^= m[base_oper[rand_num].src];
      tmp_seq.push_back(base_oper[rand_num]);
    } else {
      vector<Row> trans_tmp_m;
      get_trans_matrix(trans_tmp_m, m);
      trans_tmp_m[base_oper[rand_num].dst] ^=
          trans_tmp_m[base_oper[rand_num].src];
      get_trans_matrix(m, trans_tmp_m);
      tmp_seq.push_back(base_oper[rand_num]);
    }
  }

  if (get_ones(m) != static_cast<int>(m.size())) {
    const int rnd = static_cast<int>(rand_generator() % 2);
    vector<xpair> seq_2 = (rnd == 0) ? strgy1(m) : strgy2(m);
    tmp_seq.insert(tmp_seq.end(), seq_2.begin(), seq_2.end());
  }

  vector<int> tab(m.size(), 0);
  build_table(m, tab);
  return update_seq_str(tmp_seq, tab);
}

int select_oper(vector<Row> m, vector<xpair> &max_seq, int no_reduced,
                int opr_type) {
  xpair new_ele{};

  for (int i = 0; i < static_cast<int>(m.size()); ++i) {
    vector<Row> tmp_m(m);
    for (int j = 0; j < static_cast<int>(m.size()); ++j) {
      if (i == j) {
        continue;
      }
      const int no_before = tmp_m[j].count();
      tmp_m[j] ^= tmp_m[i];
      const int no_after = tmp_m[j].count();
      if ((no_before - no_after) <= 0) {
        continue;
      }

      if (no_reduced < (no_before - no_after)) {
        no_reduced = no_before - no_after;
        max_seq.clear();
      }
      if (no_reduced == (no_before - no_after)) {
        new_ele.src = i;
        new_ele.dst = j;
        new_ele.flag = (opr_type == 1);
        max_seq.push_back(new_ele);
      }
    }
  }
  return no_reduced;
}

int get_ones(const vector<Row> &m) {
  int s = 0;
  for (const auto &row : m) {
    s += row.count();
  }
  return s;
}

void get_trans_matrix(vector<Row> &trans_m, const vector<Row> &m) {
  const int dim = static_cast<int>(m.size());
  trans_m.clear();
  trans_m.reserve(dim);
  for (int i = 0; i < dim; ++i) {
    Row tmp(dim);
    for (int j = 0; j < dim; ++j) {
      tmp.set(dim - 1 - j, m[j].test(dim - 1 - i));
    }
    trans_m.push_back(tmp);
  }
}

void build_table(const vector<Row> &m, vector<int> &tab) {
  const int dim = static_cast<int>(m.size());
  tab.assign(dim, 0);
  for (int i = 0; i < dim; ++i) {
    int ind = 0;
    for (int j = 0; j < dim; ++j) {
      if (m[i].test(j)) {
        ind = dim - 1 - j;
        break;
      }
    }
    tab[ind] = i;
  }
}

vector<xpair> update_seq_str(const vector<xpair> &seq, const vector<int> &tab) {
  vector<xpair> tmp_seq;
  for (const auto &step : seq) {
    if (!step.flag) {
      tmp_seq.push_back(step);
    }
  }

  for (int i = static_cast<int>(seq.size()) - 1; i >= 0; --i) {
    if (seq[i].flag) {
      xpair new_ele{};
      new_ele.src = tab[seq[i].dst];
      new_ele.dst = tab[seq[i].src];
      new_ele.flag = false;
      tmp_seq.push_back(new_ele);
    }
  }
  return tmp_seq;
}

vector<Row> get_reduced_matrix(const vector<xpair> &seq, const vector<Row> &m) {
  vector<Row> tmp_m(m);
  for (const auto &step : seq) {
    tmp_m[step.dst] ^= tmp_m[step.src];
  }
  return tmp_m;
}

vector<Row> get_identity(int dim) {
  vector<Row> m;
  m.reserve(dim);
  for (int i = 0; i < dim; ++i) {
    Row row(dim);
    row.set(dim - 1 - i);
    m.push_back(row);
  }
  return m;
}

bool exchange(xpair a, xpair b) {
  if (a.dst == b.dst)
    return true;
  if (a.src == b.src)
    return true;
  if ((a.src != b.dst) && (a.dst != b.src))
    return true;
  return false;
}

int **get_table(const vector<xpair> &seq, int **table, int osize, int nsize) {
  if (table != nullptr) {
    for (int i = 0; i < osize; ++i) {
      delete[] table[i];
    }
    delete[] table;
  }
  table = new int *[nsize];
  for (int i = 0; i < nsize; ++i) {
    table[i] = new int[nsize];
  }

  const int s = static_cast<int>(seq.size());
  for (int i = 0; i < s; ++i) {
    table[i][i] = 1;
    for (int j = i + 1; j < s; ++j) {
      if (exchange(seq[i], seq[j])) {
        table[i][j] = 1;
      } else {
        for (int k = j; k < s; ++k) {
          table[i][k] = 0;
        }
        break;
      }
    }
    for (int j = i - 1; j >= 0; --j) {
      if (exchange(seq[i], seq[j])) {
        table[i][j] = 1;
      } else {
        for (int k = j; k >= 0; --k) {
          table[i][k] = 0;
        }
        break;
      }
    }
  }
  return table;
}

void delete_table(int **table, int size) {
  if (table != nullptr) {
    for (int i = 0; i < size; ++i) {
      delete[] table[i];
    }
    delete[] table;
  }
}

bool exchange_set(const vector<xpair> &seq, int start, int end, xpair p) {
  if (start <= end) {
    for (int i = start; i <= end; ++i) {
      if (!exchange(p, seq[i]))
        return false;
    }
  } else {
    for (int i = start; i >= end; --i) {
      if (!exchange(p, seq[i]))
        return false;
    }
  }
  return true;
}

bool reduce0(vector<xpair> &seq, int **table) {
  const int s = static_cast<int>(seq.size());
  int index;

  for (int i = 0; i < s; ++i) {
    for (int j = i + 1; j < s; ++j) {
      if ((table[i][j - 1] == 0) && (table[j][i + 1] == 0))
        break;
      if (seq[i].src != seq[j].src)
        continue;
      for (int k = j + 1; k < s; ++k) {
        if ((table[k][j + 1] == 0) && (table[j][k - 1] == 0))
          break;
        if (seq[k].dst != seq[i].dst) {
          if (seq[k].dst != seq[j].dst)
            continue;
          if (seq[k].src != seq[i].dst)
            continue;
        } else if (seq[k].src != seq[j].dst) {
          continue;
        }
        if (table[i][j - 1] && table[k][j + 1])
          index = j - 1;
        else if (table[j][i + 1] && table[k][j + 1] &&
                 exchange_set(seq, j - 1, i + 1, seq[k]))
          index = i;
        else if (table[i][j - 1] && table[j][k - 1] &&
                 exchange_set(seq, j + 1, k - 1, seq[i]))
          index = k - 2;
        else
          continue;
        xpair tmp1 = seq[k];
        xpair tmp2{};
        tmp2.src = seq[i].src;
        tmp2.dst = seq[k].src;
        seq.erase(seq.begin() + k);
        seq.erase(seq.begin() + j);
        seq.erase(seq.begin() + i);
        seq.insert(seq.begin() + index, tmp1);
        seq.insert(seq.begin() + index + 1, tmp2);
        return true;
      }
    }
  }
  return false;
}

bool reduce1(vector<xpair> &seq, int **table) {
  const int s = static_cast<int>(seq.size());
  int index;

  for (int i = 0; i < s; ++i) {
    for (int j = i + 1; j < s; ++j) {
      if ((table[i][j - 1] == 0) && (table[j][i + 1] == 0))
        break;
      if ((seq[i].src != seq[j].dst) && (seq[i].dst != seq[j].dst))
        continue;
      for (int k = j + 1; k < s; ++k) {
        if ((table[k][j + 1] == 0) && (table[j][k - 1] == 0))
          break;
        if (seq[k].src != seq[j].src)
          continue;
        if (seq[j].dst == seq[i].dst && seq[k].dst != seq[i].src)
          continue;
        if (seq[j].dst == seq[i].src && seq[k].dst != seq[i].dst)
          continue;
        if (table[i][j - 1] && table[k][j + 1])
          index = j - 1;
        else if (table[j][i + 1] && table[k][j + 1] &&
                 exchange_set(seq, j - 1, i + 1, seq[k]))
          index = i;
        else if (table[i][j - 1] && table[j][k - 1] &&
                 exchange_set(seq, j + 1, k - 1, seq[i]))
          index = k - 2;
        else
          continue;
        xpair tmp1{};
        tmp1.src = seq[j].src;
        tmp1.dst = seq[i].src;
        xpair tmp2 = seq[i];
        seq.erase(seq.begin() + k);
        seq.erase(seq.begin() + j);
        seq.erase(seq.begin() + i);
        seq.insert(seq.begin() + index, tmp1);
        seq.insert(seq.begin() + index + 1, tmp2);
        return true;
      }
    }
  }
  return false;
}

bool reduce2(vector<xpair> &seq, int **table) {
  const int s = static_cast<int>(seq.size());
  int index;

  for (int i = 0; i < s; ++i) {
    for (int j = i + 1; j < s; ++j) {
      if ((table[i][j - 1] == 0) && (table[j][i + 1] == 0))
        break;
      if ((seq[j].src != seq[i].dst) && (seq[j].dst != seq[i].dst))
        continue;
      for (int k = j + 1; k < s; ++k) {
        if ((table[k][j + 1] == 0) && (table[j][k - 1] == 0))
          break;
        if (seq[k].src != seq[i].src)
          continue;
        if (seq[j].src == seq[i].dst && seq[k].dst != seq[j].dst)
          continue;
        if (seq[j].dst == seq[i].dst && seq[k].dst != seq[j].src)
          continue;
        if (table[i][j - 1] && table[k][j + 1])
          index = j - 1;
        else if (table[j][i + 1] && table[k][j + 1] &&
                 exchange_set(seq, j - 1, i + 1, seq[k]))
          index = i;
        else if (table[i][j - 1] && table[j][k - 1] &&
                 exchange_set(seq, j + 1, k - 1, seq[i]))
          index = k - 2;
        else
          continue;
        xpair tmp1{};
        xpair tmp2{};
        tmp1.dst = seq[k].dst;
        tmp2.dst = seq[i].dst;
        if (seq[j].src == seq[i].dst) {
          tmp1.src = seq[j].src;
          tmp2.src = seq[i].src;
        } else {
          tmp1.src = seq[i].src;
          tmp2.src = seq[j].src;
        }
        seq.erase(seq.begin() + k);
        seq.erase(seq.begin() + j);
        seq.erase(seq.begin() + i);
        seq.insert(seq.begin() + index, tmp1);
        seq.insert(seq.begin() + index + 1, tmp2);
        return true;
      }
    }
  }
  return false;
}

bool reduce3(vector<xpair> &seq, int **table) {
  const int s = static_cast<int>(seq.size());
  int index;

  for (int i = 0; i < s; ++i) {
    for (int j = i + 1; j < s; ++j) {
      if ((table[i][j - 1] == 0) && (table[j][i + 1] == 0))
        break;
      if (seq[j].dst != seq[i].src)
        continue;
      if (seq[j].src != seq[i].dst)
        continue;
      if (table[i][j - 1])
        index = j - 1;
      else
        index = i;
      xpair tmp = seq[j];
      seq.erase(seq.begin() + j);
      seq.erase(seq.begin() + i);
      seq.insert(seq.begin() + index, tmp);
      const int mask = seq[index].dst ^ seq[index].src;
      for (int k = index + 1; k < s; ++k) {
        if ((seq[k].dst == seq[index].dst) || (seq[k].dst == seq[index].src))
          seq[k].dst ^= mask;
        if ((seq[k].src == seq[index].dst) || (seq[k].src == seq[index].src))
          seq[k].src ^= mask;
      }
      return true;
    }
  }
  return false;
}

int reduce_step(vector<xpair> &seq) {
  int **tab = nullptr;
  tab = get_table(seq, tab, 0, static_cast<int>(seq.size()));
  int i = 0;
  const int num_rules = 4;
  int counter = 0;
  while (counter != num_rules) {
    switch (i) {
    case 0:
      if (reduce0(seq, tab)) {
        tab = get_table(seq, tab, static_cast<int>(seq.size()) + 1,
                        static_cast<int>(seq.size()));
        counter = 0;
      } else {
        i = (i + 1) % num_rules;
        counter++;
      }
      break;
    case 1:
      if (reduce1(seq, tab)) {
        tab = get_table(seq, tab, static_cast<int>(seq.size()) + 1,
                        static_cast<int>(seq.size()));
        counter = 0;
      } else {
        i = (i + 1) % num_rules;
        counter++;
      }
      break;
    case 2:
      if (reduce2(seq, tab)) {
        tab = get_table(seq, tab, static_cast<int>(seq.size()) + 1,
                        static_cast<int>(seq.size()));
        counter = 0;
      } else {
        i = (i + 1) % num_rules;
        counter++;
      }
      break;
    case 3:
      if (reduce3(seq, tab)) {
        tab = get_table(seq, tab, static_cast<int>(seq.size()) + 1,
                        static_cast<int>(seq.size()));
        counter = 0;
      } else {
        i = (i + 1) % num_rules;
        counter++;
      }
      break;
    }
  }
  delete_table(tab, static_cast<int>(seq.size()));
  return static_cast<int>(seq.size());
}

void update_seq(vector<xpair> &seq, const vector<int> &tab, int start) {
  for (int i = start; i < static_cast<int>(seq.size()); ++i) {
    seq[i].src = tab[seq[i].src];
    seq[i].dst = tab[seq[i].dst];
  }
}

void get_equivalent_seq(vector<xpair> &seq, int gap, int start, int dim) {
  vector<Row> m = get_identity(dim);
  for (int i = start + gap - 1; i >= start; --i) {
    m[seq[i].dst] ^= m[seq[i].src];
  }

  vector<xpair> seq_here = strgy3(m);
  seq.erase(seq.begin() + start, seq.begin() + start + gap);
  seq.insert(seq.begin() + start, seq_here.begin(), seq_here.end());
  vector<int> tab(dim, 0);
  build_table(m, tab);
  update_seq(seq, tab, start + static_cast<int>(seq_here.size()));
}

void *reduce_thread(void *d) {
  thread_data *data = static_cast<thread_data *>(d);
  get_equivalent_seq(data->seq, data->gap, data->start, data->dim);
  data->len = reduce_step(data->seq);
  pthread_exit(nullptr);
}

#if MULTI_THREAD_FLAG
vector<xpair> reduce(vector<Row> m) {
  vector<xpair> seq = strgy3(m);
  int l = reduce_step(seq);
  const int dim = static_cast<int>(m.size());
  if (l < 3) {
    return seq;
  }

  int gap = l;
  int start = 0;

  thread_data data[THREAD_NUM];
  bool flag = true;
  while (flag) {
    for (int j = 0; j < THREAD_NUM; ++j) {
      data[j].seq = seq;
      data[j].gap = gap;
      data[j].start = start;
      data[j].dim = dim;
      if ((gap != 3) || (start != l - gap)) {
        if (start == l - gap) {
          gap--;
          start = 0;
        } else {
          start++;
        }
      } else {
        flag = false;
      }
    }
    pthread_t threads[THREAD_NUM];
    pthread_attr_t attr;
    void *status;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_JOINABLE);
    for (int j = 0; j < THREAD_NUM; ++j) {
      const int rc = pthread_create(&threads[j], nullptr, reduce_thread,
                                    (void *)(data + j));
      if (rc) {
        cout << "Error: unable to create thread!" << endl;
        exit(-1);
      }
    }
    for (int j = 0; j < THREAD_NUM; ++j) {
      const int rc = pthread_join(threads[j], &status);
      if (rc) {
        cout << "Error: unable to join, " << rc << endl;
        exit(-1);
      }
    }
    for (int j = 0; j < THREAD_NUM; ++j) {
      if (data[j].len < l) {
        seq = data[j].seq;
        l = data[j].len;
        gap = l;
        start = 0;
      }
    }
  }
  return seq;
}
#else
vector<xpair> reduce(vector<Row> m) {
  vector<xpair> seq = strgy3(m);
  int l = reduce_step(seq);
  const int dim = static_cast<int>(m.size());
  if (l < 3) {
    return seq;
  }

  int t;
  int gap = l + 1;

  while (gap >= 4) {
    gap--;
    for (int start = 0; start <= l - gap; start++) {
      vector<xpair> t_seq(seq);
      get_equivalent_seq(t_seq, gap, start, dim);
      t = reduce_step(t_seq);
      if (t < l) {
        l = t;
        seq = t_seq;
        gap = l + 1;
        break;
      }
    }
  }
  return seq;
}
#endif

vector<Row> get_matrix(const char *filename) {
  vector<Row> m;
  ifstream infile(filename);
  string line;
  int dim = -1;

  while (getline(infile, line)) {
    vector<int> bits;
    bits.reserve(line.size());
    for (char ch : line) {
      if (ch == '0' || ch == '1') {
        bits.push_back(ch - '0');
      }
    }
    if (bits.empty()) {
      continue;
    }
    if (dim == -1) {
      dim = static_cast<int>(bits.size());
    }
    if (static_cast<int>(bits.size()) != dim) {
      return {};
    }
    Row row(dim);
    for (int index = 0; index < dim; ++index) {
      if (bits[index]) {
        row.set(dim - index - 1);
      }
    }
    m.push_back(row);
  }

  if (dim <= 0 || static_cast<int>(m.size()) != dim) {
    return {};
  }
  return m;
}

#ifndef LOW_XOR_NO_MAIN
int main(int argc, char *argv[]) {
  if (argc < 2) {
    cout << "Usage: " << argv[0] << " <matrix-file>" << endl;
    return -1;
  }

  int counter = 100000;
  struct timeval start;
  gettimeofday(&start, nullptr);

  vector<Row> m = get_matrix(argv[1]);
  if (m.empty()) {
    cout << "Error: Matrix is empty, non-square, or file not found." << endl;
    return -1;
  }

  cout << "Matrix loaded successfully. Dimension = " << m.size() << endl;
  vector<xpair> seq = reduce(m);
  counter = static_cast<int>(seq.size()) + 2;

  while (true) {
    vector<Row> current = get_matrix(argv[1]);
    vector<xpair> current_seq = reduce(current);
    vector<Row> tmp_m = get_reduced_matrix(current_seq, current);

    cout << "[" << counter << "," << current_seq.size() << "]" << endl;
    flush(cout);
    if (static_cast<int>(current_seq.size()) < counter) {
      counter = static_cast<int>(current_seq.size());
      print_seq(current, tmp_m, current_seq);
    }

    sleep(1);
  }

  return 0;
}
#endif

string build_seq_report(const vector<Row> &m, vector<Row> tmp_m,
                        const vector<xpair> &seq) {
  ostringstream f;
  f << "Original Matrix:" << endl;
  for (const auto &row : m) {
    print_row_spaced(f, row);
    f << endl;
  }
  f << endl << endl;
  f << "Reduced Matrix:" << endl;
  for (const auto &row : tmp_m) {
    print_row_spaced(f, row);
    f << endl;
  }
  f << endl << endl;

  f << "Xor Count = " << seq.size() << endl;

  const int dim = static_cast<int>(tmp_m.size());
  vector<int> tab(dim, 0);
  vector<bool> output_printed(m.size(), false);
  vector<pair<int, int>> direct_outputs;
  for (int i = 0; i < dim; ++i) {
    for (int j = 0; j < dim; ++j) {
      if (tmp_m[i].test(dim - 1 - j)) {
        tab[i] = j;
        break;
      }
    }
  }

  for (int i = 0; i < dim; ++i) {
    for (int j = 0; j < static_cast<int>(m.size()); ++j) {
      if (tmp_m[i] == m[j]) {
        direct_outputs.emplace_back(j, tab[i]);
        output_printed[j] = true;
      }
    }
  }

  if (!direct_outputs.empty()) {
    f << endl << "Direct Outputs:" << endl;
    for (const auto &[y_idx, x_idx] : direct_outputs) {
      f << "x[" << x_idx << "] \t y[" << y_idx << "]" << endl;
    }
  }

  f << endl << "Xor Steps:" << endl;

  for (int i = static_cast<int>(seq.size()) - 1; i >= 0; --i) {
    f << "x[" << tab[seq[i].dst] << "] = x[" << tab[seq[i].dst] << "] ^ x["
      << tab[seq[i].src] << "]";
    tmp_m[seq[i].dst] ^= tmp_m[seq[i].src];
    bool flag = false;
    for (int j = 0; j < static_cast<int>(m.size()); ++j) {
      if (!output_printed[j] && tmp_m[seq[i].dst] == m[j]) {
        flag = true;
        output_printed[j] = true;
        f << "    y[" << j << "]" << endl;
        break;
      }
    }

    if (!flag) {
      f << endl;
    }
  }

  return f.str();
}

LowXorResult solve_low_xor_once(const vector<Row> &m) {
  LowXorResult result{};
  result.original_matrix = m;
  result.seq = reduce(m);
  result.reduced_matrix = get_reduced_matrix(result.seq, m);
  result.xor_count = static_cast<int>(result.seq.size());
  result.report_text =
      build_seq_report(result.original_matrix, result.reduced_matrix, result.seq);
  return result;
}

void print_seq(const vector<Row> &m, vector<Row> tmp_m,
               const vector<xpair> &seq) {
  ofstream f(FILENAME);
  f << build_seq_report(m, tmp_m, seq);
}
