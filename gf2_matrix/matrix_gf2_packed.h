#ifndef MATRIX_GF2_PACKED_H
#define MATRIX_GF2_PACKED_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * 计算 C = A * B（GF(2)），n×n，行打包（每行按 64bit chunk）。
 * 约定：B_T 传入的是 B 的转置（B^T）的“行打包”。
 * 要求：C 由调用者在调用前清零（memset(C,0,...)）。
 * chunks = ceil(n/64)；A/B_T/C 的数组长度均为 n * chunks。
 */
void gf2_matmul_packed(const uint64_t *A, const uint64_t *B_T, uint64_t *C,
                       int n);

/**
 * 计算 C = A * B（GF(2)），输入输出均为逐元素 0/1 的 n×n 矩阵。
 * A/B/C 使用行主序存储，数组长度均为 n*n。
 * 返回：
 *   0   : 成功
 *   -1  : 参数非法
 *   -2  : 内存分配失败
 */
int gf2_matmul_matrix(const uint8_t *A, const uint8_t *B, uint8_t *C, int n);

/**
 * 计算 GF(2) 矩阵 M 的分支数（branch number）。
 * M 为 n×n 的 0/1 矩阵（逐元素 0/1 存储），n<=64。
 * 返回：
 *   >=0 : 分支数
 *   -1  : n 非法
 *   -2  : 内存分配失败
 */
int gf2_branch_number(const uint8_t *M, int n);

/**
 * 计算 GF(2) 矩阵的行列式。
 * M 为逐元素 0/1 的 n×n 矩阵（行主序）。
 * 返回：
 *   0   : 奇异矩阵
 *   1   : 可逆矩阵
 *   -1  : 参数非法
 *   -2  : 内存分配失败
 */
int gf2_det(const uint8_t *M, int n);

/**
 * 计算 GF(2) 矩阵的逆矩阵。
 * M / Inv 为逐元素 0/1 的 n×n 矩阵（行主序）。
 * 返回：
 *   0   : 成功
 *   -1  : 参数非法
 *   -2  : 内存分配失败
 *   -3  : 矩阵不可逆
 */
int gf2_inv(const uint8_t *M, uint8_t *Inv, int n);

/**
 * 计算 GF(2) 矩阵的整数次幂。
 * exp 可正、可零、可负；当 exp < 0 时先求逆，再做正幂。
 * M / Out 为逐元素 0/1 的 n×n 矩阵（行主序）。
 * 返回：
 *   0   : 成功
 *   -1  : 参数非法
 *   -2  : 内存分配失败
 *   -3  : 负幂所需的逆矩阵不存在
 */
int gf2_pow(const uint8_t *M, long long exp, uint8_t *Out, int n);

#ifdef __cplusplus
}
#endif

#endif // MATRIX_GF2_PACKED_H
