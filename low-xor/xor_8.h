#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct Row {
  int nbits = 0;
  std::vector<uint64_t> words;

  Row() = default;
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

struct xpair {
  int src = 0;
  int dst = 0;
  bool flag = false;
};

struct LowXorResult {
  int xor_count = 0;
  std::vector<Row> original_matrix;
  std::vector<Row> reduced_matrix;
  std::vector<xpair> seq;
  std::string report_text;
};

LowXorResult solve_low_xor_once(const std::vector<Row> &m);
