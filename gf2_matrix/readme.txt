gf2_matrix

Overview
This module provides the core GF(2) matrix implementation used by the WASM API.
It is a pure C module and no longer provides a separate standalone CLI.

Files
matrix_gf2_packed.h
  Public header for the GF(2) matrix operations.

matrix_gf2_packed.c
  Implementation of the GF(2) matrix operations.

Available Functions
gf2_matmul_packed
gf2_matmul_matrix
gf2_branch_number
gf2_det
gf2_inv
gf2_pow

Notes
The implementation is designed for binary matrices only.
Negative powers are supported through matrix inversion.
This module is linked directly by the extracted core library.
