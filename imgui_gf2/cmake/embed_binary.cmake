if(NOT DEFINED INPUT_FILE)
  message(FATAL_ERROR "INPUT_FILE is required")
endif()

if(NOT DEFINED OUTPUT_CPP)
  message(FATAL_ERROR "OUTPUT_CPP is required")
endif()

if(NOT DEFINED OUTPUT_H)
  message(FATAL_ERROR "OUTPUT_H is required")
endif()

if(NOT DEFINED SYMBOL_NAME)
  message(FATAL_ERROR "SYMBOL_NAME is required")
endif()

if(NOT DEFINED NAMESPACE_NAME)
  set(NAMESPACE_NAME embedded_font)
endif()

get_filename_component(OUTPUT_DIR "${OUTPUT_CPP}" DIRECTORY)
file(MAKE_DIRECTORY "${OUTPUT_DIR}")

file(READ "${INPUT_FILE}" HEX_DATA HEX)
string(LENGTH "${HEX_DATA}" HEX_LENGTH)

set(HEADER_CONTENT
"#pragma once
#include <cstddef>

namespace ${NAMESPACE_NAME} {
extern const unsigned char ${SYMBOL_NAME}[];
extern const std::size_t ${SYMBOL_NAME}_size;
}  // namespace ${NAMESPACE_NAME}
")

set(CPP_CONTENT
"#include <cstddef>
#include \"embedded_font.h\"

namespace ${NAMESPACE_NAME} {
const unsigned char ${SYMBOL_NAME}[] = {
")

set(BYTES_PER_LINE 12)
set(HEX_INDEX 0)
while(HEX_INDEX LESS HEX_LENGTH)
  set(LINE_CONTENT "  ")
  set(LINE_BYTES 0)
  while(LINE_BYTES LESS BYTES_PER_LINE AND HEX_INDEX LESS HEX_LENGTH)
    string(SUBSTRING "${HEX_DATA}" ${HEX_INDEX} 2 HEX_BYTE)
    string(APPEND LINE_CONTENT "0x${HEX_BYTE}, ")
    math(EXPR HEX_INDEX "${HEX_INDEX} + 2")
    math(EXPR LINE_BYTES "${LINE_BYTES} + 1")
  endwhile()
  string(APPEND CPP_CONTENT "${LINE_CONTENT}\n")
endwhile()

string(APPEND CPP_CONTENT
"};

const std::size_t ${SYMBOL_NAME}_size = sizeof(${SYMBOL_NAME});
}  // namespace ${NAMESPACE_NAME}
")

file(WRITE "${OUTPUT_H}" "${HEADER_CONTENT}")
file(WRITE "${OUTPUT_CPP}" "${CPP_CONTENT}")
