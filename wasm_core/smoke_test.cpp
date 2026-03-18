#include "matrix_tools_api.h"

#include <iostream>

namespace {

void print_and_free(const char *json_text) {
  if (json_text == nullptr) {
    std::cout << "null" << std::endl;
    return;
  }
  std::cout << json_text << std::endl;
  mt_free_string(json_text);
}

}  // namespace

int main() {
  print_and_free(mt_gf2_matmul_json("1 0\n0 1", "1 1\n0 1"));
  print_and_free(mt_gf2_pow_json("1 1\n0 1", "3"));
  print_and_free(mt_gf2m_element_to_json("0x13", "0x2"));
  print_and_free(mt_low_xor_once_json("1 0 1\n0 1 1\n1 1 0"));
  return 0;
}
