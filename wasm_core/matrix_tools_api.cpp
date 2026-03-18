#include "matrix_tools_api.h"

#include "field_element_matrix.h"
#include "matrix_gf2_packed.h"
#include "xor_8.h"

#include <cerrno>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#define MT_KEEPALIVE EMSCRIPTEN_KEEPALIVE
#else
#define MT_KEEPALIVE
#endif

namespace {

struct MatrixData {
  int n = 0;
  std::vector<uint8_t> bits;
};

std::string json_escape(const std::string &text) {
  std::string out;
  out.reserve(text.size() + 16);
  for (char ch : text) {
    switch (ch) {
    case '\\':
      out += "\\\\";
      break;
    case '"':
      out += "\\\"";
      break;
    case '\b':
      out += "\\b";
      break;
    case '\f':
      out += "\\f";
      break;
    case '\n':
      out += "\\n";
      break;
    case '\r':
      out += "\\r";
      break;
    case '\t':
      out += "\\t";
      break;
    default:
      if (static_cast<unsigned char>(ch) < 0x20) {
        static const char *hex = "0123456789abcdef";
        out += "\\u00";
        out.push_back(hex[(ch >> 4) & 0x0f]);
        out.push_back(hex[ch & 0x0f]);
      } else {
        out.push_back(ch);
      }
      break;
    }
  }
  return out;
}

char *copy_to_c_string(const std::string &text) {
  char *buffer = static_cast<char *>(std::malloc(text.size() + 1));
  if (buffer == nullptr) {
    return nullptr;
  }
  std::memcpy(buffer, text.c_str(), text.size() + 1);
  return buffer;
}

const char *json_error(const std::string &error) {
  return copy_to_c_string("{\"ok\":false,\"error\":\"" + json_escape(error) + "\"}");
}

const char *json_ok(const std::string &payload) {
  return copy_to_c_string("{\"ok\":true," + payload + "}");
}

bool parse_signed_long_long(const char *text, long long &value, std::string &error) {
  if (text == nullptr) {
    error = "Numeric input is missing.";
    return false;
  }

  const char *start = text;
  while (*start == ' ' || *start == '\t' || *start == '\n' || *start == '\r') {
    ++start;
  }
  if (*start == '\0') {
    error = "Numeric input is empty.";
    return false;
  }

  char *end = nullptr;
  errno = 0;
  const long long parsed = std::strtoll(start, &end, 10);
  if (start == end) {
    error = "Numeric input is invalid.";
    return false;
  }
  while (*end == ' ' || *end == '\t' || *end == '\n' || *end == '\r') {
    ++end;
  }
  if (*end != '\0') {
    error = "Numeric input contains trailing characters.";
    return false;
  }
  if (errno == ERANGE) {
    error = "Numeric input is out of range for int64.";
    return false;
  }
  value = parsed;
  return true;
}

bool parse_matrix_text(const std::string &text, MatrixData &out, std::string &error) {
  std::istringstream input(text);
  std::string line;
  std::vector<std::vector<uint8_t>> rows;

  while (std::getline(input, line)) {
    std::vector<uint8_t> bits;
    bits.reserve(line.size());
    for (char ch : line) {
      if (ch == '0' || ch == '1') {
        bits.push_back(static_cast<uint8_t>(ch - '0'));
      }
    }
    if (!bits.empty()) {
      rows.push_back(std::move(bits));
    }
  }

  if (rows.empty()) {
    error = "Matrix text is empty.";
    return false;
  }

  const int n = static_cast<int>(rows.front().size());
  if (n <= 0 || n > 64) {
    error = "Matrix dimension must be between 1 and 64.";
    return false;
  }
  if (static_cast<int>(rows.size()) != n) {
    error = "Matrix must be square.";
    return false;
  }
  for (const auto &row : rows) {
    if (static_cast<int>(row.size()) != n) {
      error = "All rows must have the same width.";
      return false;
    }
  }

  out.n = n;
  out.bits.assign(static_cast<size_t>(n) * n, 0);
  for (int i = 0; i < n; ++i) {
    for (int j = 0; j < n; ++j) {
      out.bits[static_cast<size_t>(i) * n + j] = rows[i][j];
    }
  }
  return true;
}

std::string matrix_to_text(const std::vector<uint8_t> &bits, int rows, int cols) {
  std::ostringstream output;
  for (int i = 0; i < rows; ++i) {
    for (int j = 0; j < cols; ++j) {
      if (j != 0) {
        output << ' ';
      }
      output << static_cast<int>(bits[static_cast<size_t>(i) * cols + j]);
    }
    if (i + 1 != rows) {
      output << '\n';
    }
  }
  return output.str();
}

std::vector<Row> matrix_to_lowxor_rows(const MatrixData &matrix) {
  std::vector<Row> rows;
  rows.reserve(matrix.n);
  for (int i = 0; i < matrix.n; ++i) {
    Row row(matrix.n);
    for (int j = 0; j < matrix.n; ++j) {
      if (matrix.bits[static_cast<size_t>(i) * matrix.n + j] != 0) {
        row.set(matrix.n - 1 - j);
      }
    }
    rows.push_back(std::move(row));
  }
  return rows;
}

const char *build_matrix_json(const std::string &message, int rows, int cols,
                              const std::vector<uint8_t> &bits) {
  const std::string matrix_text = matrix_to_text(bits, rows, cols);
  std::ostringstream json;
  json << "\"rows\":" << rows << ",\"cols\":" << cols
       << ",\"matrixText\":\"" << json_escape(matrix_text) << "\""
       << ",\"message\":\"" << json_escape(message) << "\"";
  return json_ok(json.str());
}

}  // namespace

extern "C" {

MT_KEEPALIVE const char *mt_gf2_matmul_json(const char *matrix_a_text,
                                            const char *matrix_b_text) {
  MatrixData a;
  MatrixData b;
  std::string error;
  if (!parse_matrix_text(matrix_a_text != nullptr ? matrix_a_text : "", a, error)) {
    return json_error(error);
  }
  if (!parse_matrix_text(matrix_b_text != nullptr ? matrix_b_text : "", b, error)) {
    return json_error(error);
  }
  if (a.n != b.n) {
    return json_error("Matrices A and B must have the same dimension.");
  }

  std::vector<uint8_t> result(static_cast<size_t>(a.n) * a.n, 0);
  const int ret = gf2_matmul_matrix(a.bits.data(), b.bits.data(), result.data(), a.n);
  if (ret != 0) {
    return json_error("gf2_matmul_matrix failed with code " + std::to_string(ret) +
                      ".");
  }
  return build_matrix_json("Computed R = A * B.", a.n, a.n, result);
}

MT_KEEPALIVE const char *mt_gf2_inv_json(const char *matrix_text) {
  MatrixData matrix;
  std::string error;
  if (!parse_matrix_text(matrix_text != nullptr ? matrix_text : "", matrix, error)) {
    return json_error(error);
  }

  std::vector<uint8_t> result(static_cast<size_t>(matrix.n) * matrix.n, 0);
  const int ret = gf2_inv(matrix.bits.data(), result.data(), matrix.n);
  if (ret != 0) {
    return json_error("gf2_inv failed with code " + std::to_string(ret) + ".");
  }
  return build_matrix_json("Computed inv(A).", matrix.n, matrix.n, result);
}

MT_KEEPALIVE const char *mt_gf2_pow_json(const char *matrix_text,
                                         const char *exponent_text) {
  MatrixData matrix;
  std::string error;
  if (!parse_matrix_text(matrix_text != nullptr ? matrix_text : "", matrix, error)) {
    return json_error(error);
  }

  long long exponent = 0;
  if (!parse_signed_long_long(exponent_text, exponent, error)) {
    return json_error(error);
  }

  std::vector<uint8_t> result(static_cast<size_t>(matrix.n) * matrix.n, 0);
  const int ret = gf2_pow(matrix.bits.data(), exponent, result.data(), matrix.n);
  if (ret != 0) {
    return json_error("gf2_pow failed with code " + std::to_string(ret) + ".");
  }
  return build_matrix_json("Computed A^k.", matrix.n, matrix.n, result);
}

MT_KEEPALIVE const char *mt_gf2_det_json(const char *matrix_text) {
  MatrixData matrix;
  std::string error;
  if (!parse_matrix_text(matrix_text != nullptr ? matrix_text : "", matrix, error)) {
    return json_error(error);
  }

  const int det = gf2_det(matrix.bits.data(), matrix.n);
  if (det < 0) {
    return json_error("gf2_det failed with code " + std::to_string(det) + ".");
  }

  std::ostringstream json;
  json << "\"value\":" << det << ",\"message\":\""
       << json_escape("Computed det(A).") << "\"";
  return json_ok(json.str());
}

MT_KEEPALIVE const char *mt_gf2_branch_json(const char *matrix_text) {
  MatrixData matrix;
  std::string error;
  if (!parse_matrix_text(matrix_text != nullptr ? matrix_text : "", matrix, error)) {
    return json_error(error);
  }

  const int value = gf2_branch_number(matrix.bits.data(), matrix.n);
  if (value < 0) {
    return json_error("gf2_branch_number failed with code " +
                      std::to_string(value) + ".");
  }

  std::ostringstream json;
  json << "\"value\":" << value << ",\"message\":\""
       << json_escape("Computed branch(A).") << "\"";
  return json_ok(json.str());
}

MT_KEEPALIVE const char *mt_gf2m_element_to_json(const char *modulus_text,
                                                 const char *element_text) {
  gf2m_matrix::BinaryMatrixResult converted;
  std::string error;
  if (!gf2m_matrix::finite_field_element_to_binary_matrix(
          modulus_text != nullptr ? modulus_text : "",
          element_text != nullptr ? element_text : "", converted, error)) {
    return json_error(error);
  }

  const std::string matrix_text =
      matrix_to_text(converted.matrix, converted.degree, converted.degree);
  std::ostringstream json;
  json << "\"degree\":" << converted.degree
       << ",\"matrixText\":\"" << json_escape(matrix_text) << "\""
       << ",\"modulusExpression\":\"" << json_escape(converted.modulus_expression)
       << "\""
       << ",\"elementExpression\":\"" << json_escape(converted.element_expression)
       << "\""
       << ",\"message\":\""
       << json_escape("Generated multiplication matrix from the field element.")
       << "\"";
  return json_ok(json.str());
}

MT_KEEPALIVE const char *mt_gf2m_generator_power_to_json(const char *modulus_text,
                                                         const char *exponent_text) {
  long long exponent = 0;
  std::string error;
  if (!parse_signed_long_long(exponent_text, exponent, error)) {
    return json_error(error);
  }

  gf2m_matrix::BinaryMatrixResult generator_matrix;
  if (!gf2m_matrix::finite_field_element_to_binary_matrix(
          modulus_text != nullptr ? modulus_text : "", "0x2", generator_matrix,
          error)) {
    return json_error(error);
  }

  std::vector<uint8_t> result(static_cast<size_t>(generator_matrix.degree) *
                                  generator_matrix.degree,
                              0);
  const int ret = gf2_pow(generator_matrix.matrix.data(), exponent, result.data(),
                          generator_matrix.degree);
  if (ret != 0) {
    return json_error("Failed to compute L^k. gf2_pow returned code " +
                      std::to_string(ret) + ".");
  }

  const std::string matrix_text =
      matrix_to_text(result, generator_matrix.degree, generator_matrix.degree);
  std::ostringstream json;
  json << "\"degree\":" << generator_matrix.degree
       << ",\"matrixText\":\"" << json_escape(matrix_text) << "\""
       << ",\"modulusExpression\":\""
       << json_escape(generator_matrix.modulus_expression) << "\""
       << ",\"message\":\""
       << json_escape("Generated the companion-matrix power L^k.") << "\"";
  return json_ok(json.str());
}

MT_KEEPALIVE const char *mt_gf2m_matrix_to_json(const char *modulus_text,
                                                const char *matrix_text) {
  gf2m_matrix::BinaryMatrixExpansionResult expanded;
  std::string error;
  if (!gf2m_matrix::finite_field_matrix_to_binary_matrix(
          modulus_text != nullptr ? modulus_text : "",
          matrix_text != nullptr ? matrix_text : "", expanded, error)) {
    return json_error(error);
  }

  const std::string binary_text =
      matrix_to_text(expanded.matrix, expanded.binary_rows, expanded.binary_cols);
  std::ostringstream json;
  json << "\"fieldDegree\":" << expanded.field_degree
       << ",\"fieldRows\":" << expanded.field_rows
       << ",\"fieldCols\":" << expanded.field_cols
       << ",\"binaryRows\":" << expanded.binary_rows
       << ",\"binaryCols\":" << expanded.binary_cols
       << ",\"matrixText\":\"" << json_escape(binary_text) << "\""
       << ",\"modulusExpression\":\"" << json_escape(expanded.modulus_expression)
       << "\""
       << ",\"message\":\""
       << json_escape("Expanded the GF(2^m) matrix into a binary block matrix.")
       << "\"";
  return json_ok(json.str());
}

MT_KEEPALIVE const char *mt_low_xor_once_json(const char *matrix_text) {
  MatrixData matrix;
  std::string error;
  if (!parse_matrix_text(matrix_text != nullptr ? matrix_text : "", matrix, error)) {
    return json_error(error);
  }

  const std::vector<Row> rows = matrix_to_lowxor_rows(matrix);
  const LowXorResult result = solve_low_xor_once(rows);
  std::ostringstream json;
  json << "\"xorCount\":" << result.xor_count
       << ",\"reportText\":\"" << json_escape(result.report_text) << "\""
       << ",\"message\":\""
       << json_escape("Computed one low-xor reduction attempt.") << "\"";
  return json_ok(json.str());
}

MT_KEEPALIVE void mt_free_string(const char *ptr) {
  std::free(const_cast<char *>(ptr));
}

}  // extern "C"
