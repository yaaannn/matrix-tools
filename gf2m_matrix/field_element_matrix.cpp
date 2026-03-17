#include "field_element_matrix.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace gf2m_matrix {

namespace {

int hex_value(char ch) {
  if (ch >= '0' && ch <= '9') {
    return ch - '0';
  }
  ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
  if (ch >= 'A' && ch <= 'F') {
    return 10 + (ch - 'A');
  }
  return -1;
}

bool parse_hex_bits(const std::string &text, std::vector<uint8_t> &bits_msb,
                    std::string &error, const char *label, bool allow_zero) {
  std::string compact;
  compact.reserve(text.size());
  for (char ch : text) {
    if (!std::isspace(static_cast<unsigned char>(ch)) && ch != '_') {
      compact.push_back(ch);
    }
  }

  if (compact.size() >= 2 && compact[0] == '0' &&
      (compact[1] == 'x' || compact[1] == 'X')) {
    compact.erase(0, 2);
  }

  if (compact.empty()) {
    error = std::string(label) + " is empty. Use a hexadecimal value like 0x13.";
    return false;
  }

  bits_msb.clear();
  bits_msb.reserve(compact.size() * 4);
  for (char ch : compact) {
    const int value = hex_value(ch);
    if (value < 0) {
      error = std::string(label) + " contains a non-hex character.";
      return false;
    }
    bits_msb.push_back(static_cast<uint8_t>((value >> 3) & 1));
    bits_msb.push_back(static_cast<uint8_t>((value >> 2) & 1));
    bits_msb.push_back(static_cast<uint8_t>((value >> 1) & 1));
    bits_msb.push_back(static_cast<uint8_t>(value & 1));
  }

  auto first_one = std::find(bits_msb.begin(), bits_msb.end(), 1);
  if (first_one == bits_msb.end()) {
    if (!allow_zero) {
      error = std::string(label) + " must be non-zero.";
      return false;
    }
    bits_msb.assign(1, 0);
    return true;
  }

  bits_msb.erase(bits_msb.begin(), first_one);
  return true;
}

bool parse_field_matrix_text(const std::string &text,
                             std::vector<std::vector<std::string>> &rows,
                             std::string &error) {
  rows.clear();
  std::istringstream input(text);
  std::string line;
  int expected_cols = -1;

  while (std::getline(input, line)) {
    for (char &ch : line) {
      if (ch == ',' || ch == ';') {
        ch = ' ';
      }
    }

    std::istringstream line_stream(line);
    std::vector<std::string> row_tokens;
    std::string token;
    while (line_stream >> token) {
      row_tokens.push_back(token);
    }

    if (row_tokens.empty()) {
      continue;
    }

    if (expected_cols == -1) {
      expected_cols = static_cast<int>(row_tokens.size());
    } else if (static_cast<int>(row_tokens.size()) != expected_cols) {
      error = "All GF(2^m) matrix rows must have the same number of entries.";
      return false;
    }

    rows.push_back(std::move(row_tokens));
  }

  if (rows.empty()) {
    error = "GF(2^m) matrix input is empty.";
    return false;
  }
  return true;
}

std::vector<uint8_t> msb_to_lsb(const std::vector<uint8_t> &bits_msb) {
  return std::vector<uint8_t>(bits_msb.rbegin(), bits_msb.rend());
}

std::string bits_to_compact_string(const std::vector<uint8_t> &bits_msb) {
  std::string out;
  out.reserve(bits_msb.size());
  for (uint8_t bit : bits_msb) {
    out.push_back(bit ? '1' : '0');
  }
  return out;
}

std::string polynomial_to_expression(const std::vector<uint8_t> &bits_lsb) {
  std::ostringstream oss;
  bool first = true;
  for (int power = static_cast<int>(bits_lsb.size()) - 1; power >= 0; --power) {
    if (!bits_lsb[power]) {
      continue;
    }
    if (!first) {
      oss << " + ";
    }
    first = false;
    if (power == 0) {
      oss << '1';
    } else if (power == 1) {
      oss << 'x';
    } else {
      oss << "x^" << power;
    }
  }

  if (first) {
    return "0";
  }
  return oss.str();
}

std::vector<uint8_t> multiply_mod(const std::vector<uint8_t> &lhs_lsb,
                                  const std::vector<uint8_t> &rhs_lsb,
                                  const std::vector<uint8_t> &modulus_lsb) {
  const int degree = static_cast<int>(modulus_lsb.size()) - 1;
  std::vector<uint8_t> raw(static_cast<size_t>(degree) * 2, 0);

  for (int i = 0; i < degree; ++i) {
    if (!lhs_lsb[i]) {
      continue;
    }
    for (int j = 0; j < degree; ++j) {
      if (rhs_lsb[j]) {
        raw[i + j] ^= 1U;
      }
    }
  }

  for (int k = static_cast<int>(raw.size()) - 1; k >= degree; --k) {
    if (!raw[k]) {
      continue;
    }
    for (int t = 0; t <= degree; ++t) {
      raw[k - degree + t] ^= modulus_lsb[t];
    }
  }

  raw.resize(degree);
  return raw;
}

}  // namespace

bool finite_field_element_to_binary_matrix(const std::string &modulus_text,
                                           const std::string &element_text,
                                           BinaryMatrixResult &out,
                                           std::string &error) {
  std::vector<uint8_t> modulus_msb;
  std::vector<uint8_t> element_msb;
  if (!parse_hex_bits(modulus_text, modulus_msb, error, "Modulus polynomial",
                      false)) {
    return false;
  }
  if (!parse_hex_bits(element_text, element_msb, error, "Field element", true)) {
    return false;
  }

  if (modulus_msb.size() < 2) {
    error = "Modulus polynomial degree must be at least 1.";
    return false;
  }
  if (modulus_msb.front() != 1) {
    error = "Modulus polynomial must be monic.";
    return false;
  }
  if (modulus_msb.back() != 1) {
    error = "Modulus polynomial must have constant term 1.";
    return false;
  }

  const int degree = static_cast<int>(modulus_msb.size()) - 1;
  if (degree > 64) {
    error = "Field degree must be at most 64 to fit the current matrix view.";
    return false;
  }
  if (static_cast<int>(element_msb.size()) > degree) {
    error = "Field element degree must be smaller than the modulus degree.";
    return false;
  }

  while (static_cast<int>(element_msb.size()) < degree) {
    element_msb.insert(element_msb.begin(), 0);
  }

  const std::vector<uint8_t> modulus_lsb = msb_to_lsb(modulus_msb);
  const std::vector<uint8_t> element_lsb = msb_to_lsb(element_msb);

  out.degree = degree;
  out.matrix.assign(static_cast<size_t>(degree) * degree, 0);
  out.modulus_bits = bits_to_compact_string(modulus_msb);
  out.element_bits = bits_to_compact_string(element_msb);
  out.modulus_expression = polynomial_to_expression(modulus_lsb);
  out.element_expression = polynomial_to_expression(element_lsb);

  for (int input_power = 0; input_power < degree; ++input_power) {
    std::vector<uint8_t> basis_lsb(degree, 0);
    basis_lsb[input_power] = 1;
    const std::vector<uint8_t> product_lsb =
        multiply_mod(element_lsb, basis_lsb, modulus_lsb);

    for (int output_power = 0; output_power < degree; ++output_power) {
      const int row = output_power;
      const int col = input_power;
      out.matrix[static_cast<size_t>(row) * degree + col] =
          product_lsb[output_power];
    }
  }

  return true;
}

bool finite_field_matrix_to_binary_matrix(const std::string &modulus_text,
                                          const std::string &matrix_text,
                                          BinaryMatrixExpansionResult &out,
                                          std::string &error) {
  std::vector<std::vector<std::string>> field_rows;
  if (!parse_field_matrix_text(matrix_text, field_rows, error)) {
    return false;
  }

  const int rows = static_cast<int>(field_rows.size());
  const int cols = static_cast<int>(field_rows.front().size());
  BinaryMatrixResult first_block;
  if (!finite_field_element_to_binary_matrix(modulus_text, field_rows[0][0],
                                             first_block, error)) {
    return false;
  }

  const int degree = first_block.degree;
  out.field_degree = degree;
  out.field_rows = rows;
  out.field_cols = cols;
  out.binary_rows = rows * degree;
  out.binary_cols = cols * degree;
  out.modulus_expression = first_block.modulus_expression;
  out.matrix.assign(static_cast<size_t>(out.binary_rows) * out.binary_cols, 0);

  for (int field_row = 0; field_row < rows; ++field_row) {
    for (int field_col = 0; field_col < cols; ++field_col) {
      BinaryMatrixResult block;
      if (!finite_field_element_to_binary_matrix(modulus_text,
                                                 field_rows[field_row][field_col],
                                                 block, error)) {
        error = "At GF(2^m) matrix entry (" + std::to_string(field_row) + ", " +
                std::to_string(field_col) + "): " + error;
        return false;
      }

      for (int block_row = 0; block_row < degree; ++block_row) {
        for (int block_col = 0; block_col < degree; ++block_col) {
          const int dst_row = field_row * degree + block_row;
          const int dst_col = field_col * degree + block_col;
          out.matrix[static_cast<size_t>(dst_row) * out.binary_cols + dst_col] =
              block.matrix[static_cast<size_t>(block_row) * degree + block_col];
        }
      }
    }
  }

  return true;
}

}  // namespace gf2m_matrix
