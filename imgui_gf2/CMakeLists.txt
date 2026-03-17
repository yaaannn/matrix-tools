cmake_minimum_required(VERSION 3.20)
project(imgui_gf2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(glfw3 CONFIG REQUIRED)
find_package(OpenGL REQUIRED)

set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/../third_party/imgui)
set(GF2_DIR ${CMAKE_SOURCE_DIR}/../gf2_matrix)
set(GF2M_DIR ${CMAKE_SOURCE_DIR}/../gf2m_matrix)
set(FONT_INPUT ${CMAKE_SOURCE_DIR}/assets/fonts/FiraCode-Regular.ttf)
set(GENERATED_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
set(EMBEDDED_FONT_CPP ${GENERATED_DIR}/embedded_font.cpp)
set(EMBEDDED_FONT_H ${GENERATED_DIR}/embedded_font.h)

add_custom_command(
  OUTPUT ${EMBEDDED_FONT_CPP} ${EMBEDDED_FONT_H}
  COMMAND ${CMAKE_COMMAND}
          -DINPUT_FILE=${FONT_INPUT}
          -DOUTPUT_CPP=${EMBEDDED_FONT_CPP}
          -DOUTPUT_H=${EMBEDDED_FONT_H}
          -DSYMBOL_NAME=fira_code_regular_ttf
          -DNAMESPACE_NAME=embedded_font
          -P ${CMAKE_SOURCE_DIR}/cmake/embed_binary.cmake
  DEPENDS ${FONT_INPUT} ${CMAKE_SOURCE_DIR}/cmake/embed_binary.cmake
  VERBATIM
)

add_executable(imgui_gf2
  main.cpp
  ${EMBEDDED_FONT_CPP}
  ${IMGUI_DIR}/imgui.cpp
  ${IMGUI_DIR}/imgui_draw.cpp
  ${IMGUI_DIR}/imgui_tables.cpp
  ${IMGUI_DIR}/imgui_widgets.cpp
  ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
  ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
  ${GF2_DIR}/matrix_gf2_packed.c
  ${GF2M_DIR}/field_element_matrix.cpp
  ${CMAKE_SOURCE_DIR}/../low-xor/xor_8.cpp
)

if(APPLE)
  target_compile_definitions(imgui_gf2 PRIVATE GL_SILENCE_DEPRECATION)
endif()

target_include_directories(imgui_gf2 PRIVATE
  ${IMGUI_DIR}
  ${IMGUI_DIR}/backends
  ${GF2_DIR}
  ${GF2M_DIR}
  ${GENERATED_DIR}
)

target_compile_definitions(imgui_gf2 PRIVATE LOW_XOR_NO_MAIN)

target_link_libraries(imgui_gf2 PRIVATE
  glfw
  OpenGL::GL
)
