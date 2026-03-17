#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace gf2m_matrix {

struct BinaryMatrixResult {
  int degree = 0;
  std::vector<uint8_t> matrix;
  std::string modulus_bits;
  std::string element_bits;
  std::string modulus_expression;
  std::string element_expression;
};

bool finite_field_element_to_binary_matrix(const std::string &modulus_text,
                                           const std::string &element_text,
                                           BinaryMatrixResult &out,
                                           std::string &error);

struct BinaryMatrixExpansionResult {
  int field_degree = 0;
  int field_rows = 0;
  int field_cols = 0;
  int binary_rows = 0;
  int binary_cols = 0;
  std::vector<uint8_t> matrix;
  std::string modulus_expression;
};

bool finite_field_matrix_to_binary_matrix(const std::string &modulus_text,
                                          const std::string &matrix_text,
                                          BinaryMatrixExpansionResult &out,
                                          std::string &error);

}  // namespace gf2m_matrix
