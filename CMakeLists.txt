cmake_minimum_required(VERSION 3.20)
project(matrix_tools LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(MATRIX_TOOLS_BUILD_WASM "Build the Emscripten/WASM module." ${EMSCRIPTEN})
option(MATRIX_TOOLS_BUILD_NATIVE_SMOKE
       "Build a native smoke-test executable for the WASM-oriented API."
       ON)

add_library(matrix_tools_algorithms STATIC
  gf2_matrix/matrix_gf2_packed.c
  gf2m_matrix/field_element_matrix.cpp
  low-xor/xor_8.cpp
)

target_include_directories(matrix_tools_algorithms PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/gf2_matrix
  ${CMAKE_CURRENT_SOURCE_DIR}/gf2m_matrix
  ${CMAKE_CURRENT_SOURCE_DIR}/low-xor
  ${CMAKE_CURRENT_SOURCE_DIR}/wasm_core
)

target_compile_definitions(matrix_tools_algorithms PRIVATE LOW_XOR_NO_MAIN)

if(EMSCRIPTEN)
  target_compile_definitions(matrix_tools_algorithms PRIVATE MULTI_THREAD_FLAG=0 THREAD_NUM=1)
endif()

if(MATRIX_TOOLS_BUILD_NATIVE_SMOKE AND NOT EMSCRIPTEN)
  add_executable(matrix_tools_smoke
    wasm_core/matrix_tools_api.cpp
    wasm_core/smoke_test.cpp
  )
  target_link_libraries(matrix_tools_smoke PRIVATE matrix_tools_algorithms)
  target_include_directories(matrix_tools_smoke PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/gf2_matrix
    ${CMAKE_CURRENT_SOURCE_DIR}/gf2m_matrix
    ${CMAKE_CURRENT_SOURCE_DIR}/low-xor
    ${CMAKE_CURRENT_SOURCE_DIR}/wasm_core
  )
endif()

if(MATRIX_TOOLS_BUILD_WASM)
  if(NOT EMSCRIPTEN)
    message(FATAL_ERROR
      "MATRIX_TOOLS_BUILD_WASM=ON requires the Emscripten toolchain. Use emcmake cmake -S . -B build/wasm.")
  endif()

  add_executable(matrix_tools_wasm
    wasm_core/matrix_tools_api.cpp
    wasm_core/wasm_entry.cpp
  )
  target_link_libraries(matrix_tools_wasm PRIVATE matrix_tools_algorithms)
  target_include_directories(matrix_tools_wasm PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/gf2_matrix
    ${CMAKE_CURRENT_SOURCE_DIR}/gf2m_matrix
    ${CMAKE_CURRENT_SOURCE_DIR}/low-xor
    ${CMAKE_CURRENT_SOURCE_DIR}/wasm_core
  )

  set_target_properties(matrix_tools_wasm PROPERTIES
    OUTPUT_NAME "matrix_tools_wasm"
    SUFFIX ".js"
  )

  target_link_options(matrix_tools_wasm PRIVATE
    "SHELL:--no-entry"
    "SHELL:-s ALLOW_MEMORY_GROWTH=1"
    "SHELL:-s ENVIRONMENT=web,worker"
    "SHELL:-s EXPORT_ES6=1"
    "SHELL:-s MODULARIZE=1"
    "SHELL:-s EXPORT_NAME=MatrixToolsModule"
    "SHELL:-s EXPORTED_RUNTIME_METHODS=['ccall','cwrap','UTF8ToString']"
    "SHELL:-s EXPORTED_FUNCTIONS=['_malloc','_free','_mt_free_string','_mt_gf2_matmul_json','_mt_gf2_inv_json','_mt_gf2_pow_json','_mt_gf2_det_json','_mt_gf2_branch_json','_mt_gf2m_element_to_json','_mt_gf2m_generator_power_to_json','_mt_gf2m_matrix_to_json','_mt_low_xor_once_json']"
  )

  add_custom_command(TARGET matrix_tools_wasm POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
      ${CMAKE_CURRENT_SOURCE_DIR}/web/public/wasm
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      $<TARGET_FILE:matrix_tools_wasm>
      ${CMAKE_CURRENT_SOURCE_DIR}/web/public/wasm/matrix_tools_wasm.js
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      $<TARGET_FILE_DIR:matrix_tools_wasm>/matrix_tools_wasm.wasm
      ${CMAKE_CURRENT_SOURCE_DIR}/web/public/wasm/matrix_tools_wasm.wasm
  )
endif()
