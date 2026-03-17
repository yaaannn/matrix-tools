#include "matrix_gf2_packed.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#include <intrin.h>
static inline int popcount64(uint64_t x) { return (int)__popcnt64(x); }
static inline int ctz64(uint64_t x) {
  unsigned long idx;
  _BitScanForward64(&idx, x);
  return (int)idx;
}
static inline int parity64(uint64_t x) { return __popcnt64(x) & 1; }
#else
static inline int popcount64(uint64_t x) { return __builtin_popcountll(x); }
static inline int ctz64(uint64_t x) { return __builtin_ctzll(x); }
static inline int parity64(uint64_t x) { return __builtin_parityll(x); }
#endif

static void pack_rows_from_matrix(const uint8_t *M, int n, uint64_t *packed) {
  const int chunks = (n + 63) / 64;

  memset(packed, 0, (size_t)n * chunks * sizeof(uint64_t));
  for (int i = 0; i < n; ++i) {
    for (int j = 0; j < n; ++j) {
      if (M[(size_t)i * n + j] & 1U) {
        packed[i * chunks + (j / 64)] |= (uint64_t)1 << (j % 64);
      }
    }
  }
}

static void unpack_rows_to_matrix(const uint64_t *packed, int n, uint8_t *M) {
  const int chunks = (n + 63) / 64;

  memset(M, 0, (size_t)n * n * sizeof(uint8_t));
  for (int i = 0; i < n; ++i) {
    for (int j = 0; j < n; ++j) {
      M[(size_t)i * n + j] =
          (uint8_t)((packed[i * chunks + (j / 64)] >> (j % 64)) & 1U);
    }
  }
}

static void set_identity_matrix(uint8_t *M, int n) {
  memset(M, 0, (size_t)n * n * sizeof(uint8_t));
  for (int i = 0; i < n; ++i) {
    M[(size_t)i * n + i] = 1;
  }
}

/* ============================
 * GF(2) 矩阵乘：C = A * B
 * 说明：
 *   - A: 行打包
 *   - B_T: B^T 的行打包，因此计算 (A 的行) · (B 的列) 可以写成
 *          对应 (A 的行) & (B_T 的“行”) 的 chunk 按位与后做 parity。
 *   - C: 行打包；要求调用前已 memset(C,0, n*chunks*sizeof(uint64_t))
 * ============================ */
void gf2_matmul_packed(const uint64_t *A, const uint64_t *B_T, uint64_t *C,
                       int n) {
  const int chunks = (n + 63) / 64;

  for (int i = 0; i < n; ++i) {
    // 每 64 列生成一个 64-bit word，一次性写回
    for (int jb = 0; jb < chunks; ++jb) {
      uint64_t word = 0; // C[i, js..js+63]
      const int js = jb * 64;
      const int je = (js + 64 < n) ? (js + 64) : n;

      for (int j = js; j < je; ++j) {
        uint64_t acc = 0;
        // A[i,*] 与 B_T[j,*] 的逐 chunk 按位与求 parity
        for (int k = 0; k < chunks; ++k) {
          acc ^= (A[i * chunks + k] & B_T[j * chunks + k]);
        }
        // 若 parity 为 1，则置位 j-js
        word |= (uint64_t)parity64(acc) << (j - js);
      }
      C[i * chunks + jb] = word; // 一次性写回
    }
  }
}

int gf2_matmul_matrix(const uint8_t *A, const uint8_t *B, uint8_t *C, int n) {
  if (!A || !B || !C || n <= 0)
    return -1;

  const int chunks = (n + 63) / 64;
  const size_t packed_len = (size_t)n * chunks;
  uint64_t *A_p = (uint64_t *)malloc(packed_len * sizeof(uint64_t));
  uint64_t *B_t_p = (uint64_t *)malloc(packed_len * sizeof(uint64_t));
  uint64_t *C_p = (uint64_t *)malloc(packed_len * sizeof(uint64_t));

  if (!A_p || !B_t_p || !C_p) {
    free(A_p);
    free(B_t_p);
    free(C_p);
    return -2;
  }

  pack_rows_from_matrix(A, n, A_p);
  memset(B_t_p, 0, packed_len * sizeof(uint64_t));

  for (int i = 0; i < n; ++i) {
    for (int j = 0; j < n; ++j) {
      if (B[(size_t)j * n + i] & 1U) {
        B_t_p[(size_t)i * chunks + (j / 64)] |= (uint64_t)1 << (j % 64);
      }
    }
  }

  memset(C_p, 0, packed_len * sizeof(uint64_t));
  gf2_matmul_packed(A_p, B_t_p, C_p, n);
  unpack_rows_to_matrix(C_p, n, C);

  free(A_p);
  free(B_t_p);
  free(C_p);
  return 0;
}

/* --------- 工具：把列打包成 64-bit 掩码 --------- */
static void pack_cols_from_M(const uint8_t *M, int n, uint64_t *col_masks) {
  for (int j = 0; j < n; ++j) {
    uint64_t mask = 0;
    for (int i = 0; i < n; ++i) {
      if (M[(size_t)i * n + j] & 1)
        mask |= (1ULL << i);
    }
    col_masks[j] = mask;
  }
}

/* --------- 分支数核心（单向 Mx；含剪枝与快判） --------- */
static int branch_number_by_masks(const uint64_t *col_masks, int n,
                                  int assume_invertible) {
  (void)assume_invertible;
  if (n <= 0)
    return 0;
  if (n > 64)
    return -1;

  // 快判：存在 0 列 => branch number = 1；存在“单1列” => 2
  for (int j = 0; j < n; ++j) {
    if (col_masks[j] == 0ULL)
      return 1;
  }
  for (int j = 0; j < n; ++j) {
    if (popcount64(col_masks[j]) == 1)
      return 2;
  }

  int best = 2 * n;
  uint64_t y = 0, prev_gray = 0;

  if (n < 64) {
    const uint64_t total = (1ULL << n);
    int wx = 0; // 增量维护 wt(x)

    for (uint64_t m = 1; m < total; ++m) {
      const uint64_t gray = m ^ (m >> 1);
      const uint64_t toggled = prev_gray ^ gray; // 单比特
      const int bit = ctz64(toggled);

      // 更新 wt(x)
      if ((prev_gray >> bit) & 1ULL)
        --wx;
      else
        ++wx;

      // 强剪枝：若 wx >= best/2，不可能更优
      if (wx >= (best >> 1)) {
        prev_gray = gray;
        continue;
      }

      // 增量维护 y = Mx
      y ^= col_masks[bit];
      prev_gray = gray;

      const int wy = popcount64(y);
      const int s = wx + wy;
      if (s < best) {
        best = s;
        if (best == 2)
          break; // 下界
      }
    }
    return best;
  } else {
    // n == 64 的全域 Gray 遍历（极大；仅保正确性路径）
    uint64_t m = 1;
    int wx = 0;

    do {
      const uint64_t gray = m ^ (m >> 1);
      const uint64_t toggled = prev_gray ^ gray;
      const int bit = ctz64(toggled);

      if ((prev_gray >> bit) & 1ULL)
        --wx;
      else
        ++wx;
      if (wx >= (best >> 1)) {
        prev_gray = gray;
        ++m;
        continue;
      }

      y ^= col_masks[bit];
      prev_gray = gray;

      const int wy = popcount64(y);
      const int s = wx + wy;
      if (s < best) {
        best = s;
        if (best == 2)
          break;
      }
      ++m;
    } while (m != 0ULL);
    return best;
  }
}

/* --------- 对外 API：分支数 --------- */
int gf2_branch_number(const uint8_t *M, int n) {
  if (n <= 0 || n > 64)
    return -1;

  uint64_t *masks = (uint64_t *)malloc((size_t)n * sizeof(uint64_t));
  if (!masks)
    return -2;

  pack_cols_from_M(M, n, masks);
  const int ret = branch_number_by_masks(masks, n, /*assume_invertible=*/1);

  free(masks);
  return ret;
}

int gf2_det(const uint8_t *M, int n) {
  if (!M || n <= 0)
    return -1;

  uint8_t *tmp = (uint8_t *)malloc((size_t)n * n * sizeof(uint8_t));
  if (!tmp)
    return -2;

  memcpy(tmp, M, (size_t)n * n * sizeof(uint8_t));

  for (int col = 0; col < n; ++col) {
    int pivot = col;
    while (pivot < n && !(tmp[(size_t)pivot * n + col] & 1U)) {
      ++pivot;
    }
    if (pivot == n) {
      free(tmp);
      return 0;
    }

    if (pivot != col) {
      for (int j = 0; j < n; ++j) {
        uint8_t t = tmp[(size_t)col * n + j];
        tmp[(size_t)col * n + j] = tmp[(size_t)pivot * n + j];
        tmp[(size_t)pivot * n + j] = t;
      }
    }

    for (int row = col + 1; row < n; ++row) {
      if (!(tmp[(size_t)row * n + col] & 1U))
        continue;
      for (int j = col; j < n; ++j) {
        tmp[(size_t)row * n + j] ^= tmp[(size_t)col * n + j];
      }
    }
  }

  free(tmp);
  return 1;
}

int gf2_inv(const uint8_t *M, uint8_t *Inv, int n) {
  if (!M || !Inv || n <= 0)
    return -1;

  const size_t mat_size = (size_t)n * n * sizeof(uint8_t);
  uint8_t *left = (uint8_t *)malloc(mat_size);
  if (!left)
    return -2;

  memcpy(left, M, mat_size);
  set_identity_matrix(Inv, n);

  for (int col = 0; col < n; ++col) {
    int pivot = col;
    while (pivot < n && !(left[(size_t)pivot * n + col] & 1U)) {
      ++pivot;
    }
    if (pivot == n) {
      free(left);
      return -3;
    }

    if (pivot != col) {
      for (int j = 0; j < n; ++j) {
        uint8_t tmp = left[(size_t)col * n + j];
        left[(size_t)col * n + j] = left[(size_t)pivot * n + j];
        left[(size_t)pivot * n + j] = tmp;

        tmp = Inv[(size_t)col * n + j];
        Inv[(size_t)col * n + j] = Inv[(size_t)pivot * n + j];
        Inv[(size_t)pivot * n + j] = tmp;
      }
    }

    for (int row = 0; row < n; ++row) {
      if (row == col || !(left[(size_t)row * n + col] & 1U))
        continue;

      for (int j = 0; j < n; ++j) {
        left[(size_t)row * n + j] ^= left[(size_t)col * n + j];
        Inv[(size_t)row * n + j] ^= Inv[(size_t)col * n + j];
      }
    }
  }

  free(left);
  return 0;
}

int gf2_pow(const uint8_t *M, long long exp, uint8_t *Out, int n) {
  if (!M || !Out || n <= 0)
    return -1;

  const size_t mat_size = (size_t)n * n * sizeof(uint8_t);
  uint8_t *base = (uint8_t *)malloc(mat_size);
  uint8_t *result = (uint8_t *)malloc(mat_size);
  uint8_t *tmp = (uint8_t *)malloc(mat_size);
  if (!base || !result || !tmp) {
    free(base);
    free(result);
    free(tmp);
    return -2;
  }

  unsigned long long e;
  if (exp < 0) {
    int ret = gf2_inv(M, base, n);
    if (ret != 0) {
      free(base);
      free(result);
      free(tmp);
      return ret == -3 ? -3 : ret;
    }
    e = (unsigned long long)(-(exp + 1)) + 1ULL;
  } else {
    memcpy(base, M, mat_size);
    e = (unsigned long long)exp;
  }

  set_identity_matrix(result, n);

  while (e > 0) {
    if (e & 1ULL) {
      int ret = gf2_matmul_matrix(result, base, tmp, n);
      if (ret != 0) {
        free(base);
        free(result);
        free(tmp);
        return ret;
      }
      memcpy(result, tmp, mat_size);
    }
    e >>= 1;
    if (e == 0)
      break;

    int ret = gf2_matmul_matrix(base, base, tmp, n);
    if (ret != 0) {
      free(base);
      free(result);
      free(tmp);
      return ret;
    }
    memcpy(base, tmp, mat_size);
  }

  memcpy(Out, result, mat_size);
  free(base);
  free(result);
  free(tmp);
  return 0;
}
