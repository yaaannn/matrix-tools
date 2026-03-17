#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"
#include "embedded_font.h"
#include "field_element_matrix.h"

#include "GLFW/glfw3.h"

#ifdef __cplusplus
extern "C" {
#endif
#include "matrix_gf2_packed.h"
#ifdef __cplusplus
}
#endif

#include <stdint.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

struct MatrixState {
  int n = 4;
  std::vector<uint8_t> data = std::vector<uint8_t>(16, 0);

  void resize(int new_n) {
    new_n = std::clamp(new_n, 1, 64);
    if (new_n == n) {
      return;
    }
    std::vector<uint8_t> next(static_cast<size_t>(new_n) * new_n, 0);
    const int copy_n = std::min(n, new_n);
    for (int i = 0; i < copy_n; ++i) {
      for (int j = 0; j < copy_n; ++j) {
        next[static_cast<size_t>(i) * new_n + j] = data[static_cast<size_t>(i) * n + j];
      }
    }
    n = new_n;
    data = std::move(next);
  }

  uint8_t &at(int i, int j) { return data[static_cast<size_t>(i) * n + j]; }
  const uint8_t &at(int i, int j) const { return data[static_cast<size_t>(i) * n + j]; }

  void clear() { std::fill(data.begin(), data.end(), 0); }

  void set_identity() {
    clear();
    for (int i = 0; i < n; ++i) {
      at(i, i) = 1;
    }
  }

  std::string to_text() const {
    std::ostringstream oss;
    for (int i = 0; i < n; ++i) {
      for (int j = 0; j < n; ++j) {
        if (j) {
          oss << ' ';
        }
        oss << static_cast<int>(at(i, j));
      }
      if (i + 1 != n) {
        oss << '\n';
      }
    }
    return oss.str();
  }
};

static bool parse_matrix_text(const std::string &text, MatrixState &out, std::string &error) {
  std::istringstream iss(text);
  std::string line;
  std::vector<std::vector<int>> rows;

  while (std::getline(iss, line)) {
    std::vector<int> bits;
    for (char ch : line) {
      if (ch == '0' || ch == '1') {
        bits.push_back(ch - '0');
      }
    }
    if (bits.empty()) {
      continue;
    }
    rows.push_back(std::move(bits));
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

  out.resize(n);
  for (int i = 0; i < n; ++i) {
    for (int j = 0; j < n; ++j) {
      out.at(i, j) = static_cast<uint8_t>(rows[i][j]);
    }
  }
  return true;
}

static float matrix_panel_width(const MatrixState &m) {
  const float cell_size = ImGui::GetFontSize() * 1.15f;
  const float column_width = cell_size + ImGui::GetStyle().CellPadding.x * 2.0f;
  return std::max(ImGui::GetFontSize() * 10.0f,
                  column_width * m.n + ImGui::GetStyle().WindowPadding.x * 2.0f +
                      8.0f);
}

static void draw_matrix_editor(const char *label, MatrixState &m, bool editable,
                               float panel_width, float panel_height) {
  const std::string panel_id = std::string("matrix_panel_") + label;
  const std::string table_id = std::string("matrix_table_") + label;
  ImGui::BeginChild(panel_id.c_str(), ImVec2(panel_width, panel_height), true);
  ImGui::TextUnformatted(label);
  ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(2.0f, 2.0f));
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
  const float cell_size = ImGui::GetFontSize() * 1.15f;
  const float column_width = cell_size + ImGui::GetStyle().CellPadding.x * 2.0f;
  if (ImGui::BeginTable(table_id.c_str(), m.n,
                        ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit |
                            ImGuiTableFlags_NoHostExtendX)) {
    for (int j = 0; j < m.n; ++j) {
      std::string column_id = "##col_" + std::to_string(j);
      ImGui::TableSetupColumn(column_id.c_str(), ImGuiTableColumnFlags_WidthFixed,
                              column_width);
    }
    for (int i = 0; i < m.n; ++i) {
      ImGui::TableNextRow();
      for (int j = 0; j < m.n; ++j) {
        ImGui::TableSetColumnIndex(j);
        const bool bit = m.at(i, j) != 0;
        const char *digit = bit ? "1" : "0";
        std::string id = std::string(digit) + "##cell_" + std::to_string(i) + "_" +
                         std::to_string(j);
        if (editable) {
          ImGui::PushStyleColor(ImGuiCol_Button,
                                bit ? ImVec4(0.25f, 0.46f, 0.26f, 1.0f)
                                    : ImVec4(0.19f, 0.21f, 0.24f, 1.0f));
          ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                                bit ? ImVec4(0.31f, 0.56f, 0.31f, 1.0f)
                                    : ImVec4(0.26f, 0.29f, 0.33f, 1.0f));
          ImGui::PushStyleColor(ImGuiCol_ButtonActive,
                                bit ? ImVec4(0.22f, 0.40f, 0.23f, 1.0f)
                                    : ImVec4(0.16f, 0.18f, 0.21f, 1.0f));
          if (ImGui::Button(id.c_str(), ImVec2(cell_size, cell_size))) {
            m.at(i, j) = static_cast<uint8_t>(bit ? 0 : 1);
          }
          ImGui::PopStyleColor(3);
        } else {
          ImGui::PushStyleColor(ImGuiCol_Button,
                                bit ? ImVec4(0.20f, 0.31f, 0.48f, 1.0f)
                                    : ImVec4(0.17f, 0.18f, 0.20f, 1.0f));
          ImGui::PushStyleColor(ImGuiCol_ButtonHovered,
                                bit ? ImVec4(0.20f, 0.31f, 0.48f, 1.0f)
                                    : ImVec4(0.17f, 0.18f, 0.20f, 1.0f));
          ImGui::PushStyleColor(ImGuiCol_ButtonActive,
                                bit ? ImVec4(0.20f, 0.31f, 0.48f, 1.0f)
                                    : ImVec4(0.17f, 0.18f, 0.20f, 1.0f));
          ImGui::Button(id.c_str(), ImVec2(cell_size, cell_size));
          ImGui::PopStyleColor(3);
        }
      }
    }
    ImGui::EndTable();
  }
  ImGui::PopStyleVar(2);
  ImGui::EndChild();
}

static void sync_dimension(MatrixState &a, MatrixState &b, MatrixState &r, int n) {
  a.resize(n);
  b.resize(n);
  r.resize(n);
}

static void matrix_from_row_major_bits(const std::vector<uint8_t> &bits, int n,
                                       MatrixState &out) {
  out.resize(n);
  for (int i = 0; i < n; ++i) {
    for (int j = 0; j < n; ++j) {
      out.at(i, j) = bits[static_cast<size_t>(i) * n + j];
    }
  }
}

static std::string binary_matrix_to_text(const std::vector<uint8_t> &bits, int rows,
                                         int cols) {
  std::ostringstream oss;
  for (int i = 0; i < rows; ++i) {
    for (int j = 0; j < cols; ++j) {
      if (j) {
        oss << ' ';
      }
      oss << static_cast<int>(bits[static_cast<size_t>(i) * cols + j]);
    }
    if (i + 1 != rows) {
      oss << '\n';
    }
  }
  return oss.str();
}

static std::string load_preferred_ui_font(ImGuiIO &io, float size_pixels) {
  ImFontConfig config;
  config.FontDataOwnedByAtlas = false;
  if (io.Fonts->AddFontFromMemoryTTF(
          const_cast<unsigned char *>(embedded_font::fira_code_regular_ttf),
          static_cast<int>(embedded_font::fira_code_regular_ttf_size), size_pixels,
          &config) != nullptr) {
    return "Fira Code (embedded)";
  }

  io.Fonts->AddFontDefault();
  return "ImGui default";
}

struct Row {
  int nbits;
  std::vector<uint64_t> words;
};

struct xpair {
  int src;
  int dst;
  bool flag;
};

struct LowXorResult {
  int xor_count;
  std::vector<Row> original_matrix;
  std::vector<Row> reduced_matrix;
  std::vector<xpair> seq;
  std::string report_text;
};

LowXorResult solve_low_xor_once(const std::vector<Row> &m);

static std::vector<Row> convert_to_lowxor_rows(const MatrixState &m) {
  std::vector<Row> rows;
  rows.reserve(m.n);
  for (int i = 0; i < m.n; ++i) {
    Row row;
    row.nbits = m.n;
    row.words.assign((m.n + 63) / 64, 0);
    for (int j = 0; j < m.n; ++j) {
      if (m.at(i, j)) {
        row.words[(m.n - 1 - j) / 64] |= 1ULL << ((m.n - 1 - j) % 64);
      }
    }
    rows.push_back(std::move(row));
  }
  return rows;
}

int main() {
  constexpr float kDefaultUiScale = 1.20f;

  if (!glfwInit()) {
    return 1;
  }

#if defined(__APPLE__)
  const char *glsl_version = "#version 150";
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#else
  const char *glsl_version = "#version 130";
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#endif

  GLFWwindow *window = glfwCreateWindow(1680, 1080, "GF(2) Matrix Workbench", nullptr, nullptr);
  if (!window) {
    glfwTerminate();
    return 1;
  }

  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO();
  (void)io;
  ImGui::StyleColorsDark();
  const std::string loaded_font = load_preferred_ui_font(io, 16.0f);
  const ImGuiStyle base_style = ImGui::GetStyle();
  float ui_scale = kDefaultUiScale;
  auto apply_ui_scale = [&]() {
    ui_scale = std::clamp(ui_scale, 1.0f, 1.60f);
    ImGuiStyle scaled_style = base_style;
    scaled_style.ScaleAllSizes(ui_scale);
    ImGui::GetStyle() = scaled_style;
    io.FontGlobalScale = ui_scale;
  };
  apply_ui_scale();

  ImGui_ImplGlfw_InitForOpenGL(window, true);
  ImGui_ImplOpenGL3_Init(glsl_version);

  MatrixState matrix_a;
  MatrixState matrix_b;
  MatrixState matrix_r;
  matrix_a.set_identity();
  matrix_b.set_identity();
  matrix_r.set_identity();

  std::string message = "Ready. UI font: " + loaded_font;
  int dimension = 4;
  long long exponent = 2;
  std::string import_text = matrix_a.to_text();
  std::string result_text = matrix_r.to_text();
  std::string gf2m_modulus_text = "0x13";
  std::string gf2m_element_text = "0x2";
  long long gf2m_generator_power = 1;
  int gf2m_input_mode = 0;
  std::string gf2m_element_status =
      "Enter p(x), then generate either the matrix of a or L^k into R.";
  std::string gf2m_matrix_text = "0x2 0x3\n0x1 0x0";
  std::string gf2m_binary_text;
  std::string gf2m_matrix_status =
      "Enter p(x) and a GF(2^m) matrix in hexadecimal, then expand it into a binary matrix.";
  std::string lowxor_text = "Low-Xor result will appear here.";
  std::string lowxor_status = "idle";
  int import_target = 0;
  std::atomic<bool> lowxor_running = false;
  std::atomic<bool> lowxor_stop_requested = false;
  std::atomic<unsigned long long> lowxor_iterations = 0;
  std::mutex lowxor_mutex;
  std::atomic<int> lowxor_best = -1;
  std::thread lowxor_worker;

  while (!glfwWindowShouldClose(window)) {
    glfwPollEvents();

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    ImGui::Begin("GF(2) Matrix Controls");

    const float short_input_width = ImGui::GetFontSize() * 7.0f;

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Dimension");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(short_input_width);
    if (ImGui::InputInt("##dimension", &dimension)) {
      dimension = std::clamp(dimension, 1, 64);
      sync_dimension(matrix_a, matrix_b, matrix_r, dimension);
    }

    if (ImGui::Button("A = I")) {
      matrix_a.set_identity();
    }
    ImGui::SameLine();
    if (ImGui::Button("A = 0")) {
      matrix_a.clear();
    }
    ImGui::SameLine();
    if (ImGui::Button("B = I")) {
      matrix_b.set_identity();
    }
    ImGui::SameLine();
    if (ImGui::Button("B = 0")) {
      matrix_b.clear();
    }

    if (ImGui::Button("R = A * B")) {
      const int ret = gf2_matmul_matrix(matrix_a.data.data(), matrix_b.data.data(), matrix_r.data.data(), matrix_a.n);
      message = (ret == 0) ? "Computed R = A * B." : "gf2_matmul_matrix failed: " + std::to_string(ret);
      if (ret == 0) {
        result_text = matrix_r.to_text();
      }
    }
    ImGui::SameLine();
    if (ImGui::Button("R = inv(A)")) {
      const int ret = gf2_inv(matrix_a.data.data(), matrix_r.data.data(), matrix_a.n);
      message = (ret == 0) ? "Computed R = inv(A)." : "gf2_inv failed: " + std::to_string(ret);
      if (ret == 0) {
        result_text = matrix_r.to_text();
      }
    }
    ImGui::SameLine();
    if (ImGui::Button("R = A^k")) {
      const int ret = gf2_pow(matrix_a.data.data(), exponent, matrix_r.data.data(), matrix_a.n);
      message = (ret == 0) ? "Computed R = A^k." : "gf2_pow failed: " + std::to_string(ret);
      if (ret == 0) {
        result_text = matrix_r.to_text();
      }
    }

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Exponent k");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(short_input_width);
    ImGui::InputScalar("##exponent", ImGuiDataType_S64, &exponent);

    if (ImGui::Button("det(A)")) {
      const int ret = gf2_det(matrix_a.data.data(), matrix_a.n);
      message = "det(A) = " + std::to_string(ret);
    }
    ImGui::SameLine();
    if (ImGui::Button("branch(A)")) {
      const int ret = gf2_branch_number(matrix_a.data.data(), matrix_a.n);
      message = "branch(A) = " + std::to_string(ret);
    }
    ImGui::SameLine();
    if (ImGui::Button("R <- A")) {
      matrix_r = matrix_a;
      message = "Copied A into R.";
      result_text = matrix_r.to_text();
    }
    ImGui::SameLine();
    if (ImGui::Button("R <- B")) {
      matrix_r = matrix_b;
      message = "Copied B into R.";
      result_text = matrix_r.to_text();
    }
    ImGui::SameLine();
    if (ImGui::Button("A <- R")) {
      matrix_a = matrix_r;
      message = "Copied R into A.";
    }
    ImGui::SameLine();
    if (ImGui::Button("B <- R")) {
      matrix_b = matrix_r;
      message = "Copied R into B.";
    }

    if (!lowxor_running.load()) {
      if (ImGui::Button("Start Low-Xor On A")) {
        if (lowxor_worker.joinable()) {
          lowxor_worker.join();
        }
        lowxor_stop_requested = false;
        lowxor_iterations = 0;
        lowxor_best = -1;
        {
          std::lock_guard<std::mutex> lock(lowxor_mutex);
          lowxor_status = "running on Matrix A snapshot";
          lowxor_text = "Low-Xor is running...\nWaiting for first candidate.";
        }
        const MatrixState matrix_copy = matrix_a;
        lowxor_running = true;
        lowxor_worker =
            std::thread([matrix_copy, &lowxor_text, &lowxor_status, &lowxor_mutex,
                         &lowxor_running, &lowxor_stop_requested,
                         &lowxor_iterations, &lowxor_best]() mutable {
              const std::vector<Row> rows = convert_to_lowxor_rows(matrix_copy);
              while (!lowxor_stop_requested.load()) {
                LowXorResult result = solve_low_xor_once(rows);
                const unsigned long long iteration = ++lowxor_iterations;
                if (lowxor_stop_requested.load()) {
                  break;
                }

                const int best_before = lowxor_best.load();
                if (best_before < 0 || result.xor_count < best_before) {
                  lowxor_best = result.xor_count;
                  std::lock_guard<std::mutex> lock(lowxor_mutex);
                  lowxor_status =
                      "running on Matrix A snapshot, best updated at iteration " +
                      std::to_string(iteration);
                  lowxor_text = result.report_text;
                }
              }

              {
                std::lock_guard<std::mutex> lock(lowxor_mutex);
                if (lowxor_best.load() >= 0) {
                  lowxor_status = "stopped, keeping current best";
                } else {
                  lowxor_status = "stopped before first result";
                  lowxor_text = "Low-Xor stopped before producing a result.";
                }
              }
              lowxor_running = false;
            });
      }
    } else {
      if (ImGui::Button("Stop Low-Xor")) {
        lowxor_stop_requested = true;
      }
    }
    ImGui::SameLine();
    ImGui::TextUnformatted(lowxor_running.load() ? "running..." : "idle");

    ImGui::Separator();
    ImGui::TextWrapped("%s", message.c_str());

    static std::vector<char> import_buffer(8192, 0);
    static std::vector<char> result_buffer(8192, 0);

    if (import_text.size() + 1 > import_buffer.size()) {
      import_buffer.resize(import_text.size() + 1024, 0);
    }
    std::memset(import_buffer.data(), 0, import_buffer.size());
    std::memcpy(import_buffer.data(), import_text.c_str(), import_text.size());

    if (result_text.size() + 1 > result_buffer.size()) {
      result_buffer.resize(result_text.size() + 1024, 0);
    }
    std::memset(result_buffer.data(), 0, result_buffer.size());
    std::memcpy(result_buffer.data(), result_text.c_str(), result_text.size());

    if (ImGui::BeginTable("bottom_panels", 2, ImGuiTableFlags_SizingStretchSame)) {
      ImGui::TableNextColumn();
      ImGui::TextUnformatted("Paste / Import");
      const float import_box_height =
          ImGui::GetTextLineHeightWithSpacing() * 9.5f;
      if (ImGui::InputTextMultiline("##import", import_buffer.data(), import_buffer.size(),
                                    ImVec2(-FLT_MIN, import_box_height))) {
        import_text = import_buffer.data();
      } else {
        import_text = import_buffer.data();
      }

      ImGui::Dummy(ImVec2(0.0f, 6.0f));

      ImGui::RadioButton("Import to A", &import_target, 0);
      ImGui::SameLine();
      ImGui::RadioButton("Import to B", &import_target, 1);

      const float button_width = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x * 2.0f) / 3.0f;
      if (ImGui::Button("Apply Import", ImVec2(button_width, 0.0f))) {
        MatrixState tmp;
        std::string error;
        if (parse_matrix_text(import_text, tmp, error)) {
          dimension = tmp.n;
          sync_dimension(matrix_a, matrix_b, matrix_r, dimension);
          if (import_target == 0) {
            matrix_a = tmp;
          } else {
            matrix_b = tmp;
          }
          message = import_target == 0 ? "Imported matrix into A." : "Imported matrix into B.";
        } else {
          message = error;
        }
      }
      ImGui::SameLine();
      if (ImGui::Button("Export A", ImVec2(button_width, 0.0f))) {
        import_text = matrix_a.to_text();
      }
      ImGui::SameLine();
      if (ImGui::Button("Export B", ImVec2(button_width, 0.0f))) {
        import_text = matrix_b.to_text();
      }
      if (ImGui::Button("Export R", ImVec2(button_width, 0.0f))) {
        import_text = matrix_r.to_text();
      }

      ImGui::TableNextColumn();
      ImGui::TextUnformatted("R Result");
      const float result_box_height =
          ImGui::GetTextLineHeightWithSpacing() * 11.8f;
      ImGui::InputTextMultiline("##result", result_buffer.data(), result_buffer.size(),
                                ImVec2(-FLT_MIN, result_box_height),
                                ImGuiInputTextFlags_ReadOnly);

      ImGui::EndTable();
    }

    ImGui::End();

    ImGui::Begin("Matrices");
    const float matrices_child_height = ImGui::GetContentRegionAvail().y;
    ImGui::BeginChild("matrices_scroll", ImVec2(0.0f, matrices_child_height), false,
                      ImGuiWindowFlags_HorizontalScrollbar);
    const float matrix_panel_height = ImGui::GetContentRegionAvail().y;
    draw_matrix_editor("Matrix A", matrix_a, true, matrix_panel_width(matrix_a),
                       matrix_panel_height);
    ImGui::SameLine();
    draw_matrix_editor("Matrix B", matrix_b, true, matrix_panel_width(matrix_b),
                       matrix_panel_height);
    ImGui::SameLine();
    draw_matrix_editor("Result R", matrix_r, false, matrix_panel_width(matrix_r),
                       matrix_panel_height);
    ImGui::EndChild();
    ImGui::End();

    ImGui::Begin("GF(2^m) Element");
    static std::vector<char> gf2m_element_modulus_buffer(256, 0);
    static std::vector<char> gf2m_element_buffer(256, 0);
    const float gf2m_element_modulus_width = ImGui::GetFontSize() * 12.0f;
    const float gf2m_element_value_width = ImGui::GetFontSize() * 8.0f;
    if (gf2m_modulus_text.size() + 1 > gf2m_element_modulus_buffer.size()) {
      gf2m_element_modulus_buffer.resize(gf2m_modulus_text.size() + 64, 0);
    }
    if (gf2m_element_text.size() + 1 > gf2m_element_buffer.size()) {
      gf2m_element_buffer.resize(gf2m_element_text.size() + 64, 0);
    }
    std::memset(gf2m_element_modulus_buffer.data(), 0,
                gf2m_element_modulus_buffer.size());
    std::memcpy(gf2m_element_modulus_buffer.data(), gf2m_modulus_text.c_str(),
                gf2m_modulus_text.size());
    std::memset(gf2m_element_buffer.data(), 0, gf2m_element_buffer.size());
    std::memcpy(gf2m_element_buffer.data(), gf2m_element_text.c_str(),
                gf2m_element_text.size());

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Modulus p(x)");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(gf2m_element_modulus_width);
    if (ImGui::InputText("##gf2m_element_modulus",
                         gf2m_element_modulus_buffer.data(),
                         gf2m_element_modulus_buffer.size())) {
      gf2m_modulus_text = gf2m_element_modulus_buffer.data();
    } else {
      gf2m_modulus_text = gf2m_element_modulus_buffer.data();
    }

    ImGui::RadioButton("Use a", &gf2m_input_mode, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Use L^k", &gf2m_input_mode, 1);

    if (gf2m_input_mode == 0) {
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted("Element a");
      ImGui::SameLine();
      ImGui::SetNextItemWidth(gf2m_element_value_width);
      if (ImGui::InputText("##gf2m_element_value", gf2m_element_buffer.data(),
                           gf2m_element_buffer.size())) {
        gf2m_element_text = gf2m_element_buffer.data();
      } else {
        gf2m_element_text = gf2m_element_buffer.data();
      }

      if (ImGui::Button("a -> R")) {
        gf2m_matrix::BinaryMatrixResult converted;
        std::string error;
        if (gf2m_matrix::finite_field_element_to_binary_matrix(
                gf2m_modulus_text, gf2m_element_text, converted, error)) {
          dimension = converted.degree;
          sync_dimension(matrix_a, matrix_b, matrix_r, dimension);
          matrix_from_row_major_bits(converted.matrix, converted.degree, matrix_r);
          result_text = matrix_r.to_text();
          gf2m_element_status = "Generated multiplication matrix: p(x) = " +
                                converted.modulus_expression + ", a = " +
                                converted.element_expression +
                                " under basis [1, x, ..., x^(m-1)].";
          message = "Loaded GF(2^m) element multiplication matrix into R.";
        } else {
          gf2m_element_status = error;
          message = "GF(2^m) element conversion failed.";
        }
      }
    } else {
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted("L power k");
      ImGui::SameLine();
      ImGui::SetNextItemWidth(gf2m_element_value_width);
      ImGui::InputScalar("##gf2m_l_power", ImGuiDataType_S64,
                         &gf2m_generator_power);

      if (ImGui::Button("L^k -> R")) {
        gf2m_matrix::BinaryMatrixResult generator_matrix;
        std::string error;
        if (gf2m_matrix::finite_field_element_to_binary_matrix(
                gf2m_modulus_text, "0x2", generator_matrix, error)) {
          dimension = generator_matrix.degree;
          sync_dimension(matrix_a, matrix_b, matrix_r, dimension);
          std::vector<uint8_t> tmp_result(static_cast<size_t>(dimension) *
                                              dimension,
                                          0);
          const int ret = gf2_pow(generator_matrix.matrix.data(),
                                  gf2m_generator_power, tmp_result.data(),
                                  dimension);
          if (ret == 0) {
            matrix_from_row_major_bits(tmp_result, dimension, matrix_r);
            result_text = matrix_r.to_text();
            gf2m_element_status = "Generated L^k: p(x) = " +
                                  generator_matrix.modulus_expression +
                                  ", L is the matrix of x, k = " +
                                  std::to_string(gf2m_generator_power) + ".";
            message = "Loaded generator power matrix into R.";
          } else {
            gf2m_element_status =
                "Failed to compute L^k. The generator matrix may be non-invertible for negative k.";
            message = "GF(2^m) generator power failed.";
          }
        } else {
          gf2m_element_status = error;
          message = "GF(2^m) generator construction failed.";
        }
      }
    }
    ImGui::SameLine();
    if (ImGui::Button("Element Example")) {
      gf2m_modulus_text = "0x13";
      gf2m_element_text = "0x2";
      gf2m_generator_power = 1;
      gf2m_input_mode = 0;
      gf2m_element_status =
          "Loaded example with p(x)=0x13 = x^4 + x + 1, a=0x2 = x, and L as the matrix of x.";
    }

    ImGui::TextWrapped("%s", gf2m_element_status.c_str());
    ImGui::TextWrapped(
        "Input format: hexadecimal values like 0x13 and 0x2. Spaces are ignored.");
    ImGui::End();

    ImGui::Begin("GF(2^m) Matrix");
    static std::vector<char> gf2m_matrix_modulus_buffer(256, 0);
    static std::vector<char> gf2m_matrix_buffer(8192, 0);
    static std::vector<char> gf2m_output_buffer(32768, 0);
    const float gf2m_modulus_width = ImGui::GetFontSize() * 12.0f;
    if (gf2m_modulus_text.size() + 1 > gf2m_matrix_modulus_buffer.size()) {
      gf2m_matrix_modulus_buffer.resize(gf2m_modulus_text.size() + 64, 0);
    }
    if (gf2m_matrix_text.size() + 1 > gf2m_matrix_buffer.size()) {
      gf2m_matrix_buffer.resize(gf2m_matrix_text.size() + 256, 0);
    }
    if (gf2m_binary_text.size() + 1 > gf2m_output_buffer.size()) {
      gf2m_output_buffer.resize(gf2m_binary_text.size() + 1024, 0);
    }
    std::memset(gf2m_matrix_modulus_buffer.data(), 0,
                gf2m_matrix_modulus_buffer.size());
    std::memcpy(gf2m_matrix_modulus_buffer.data(), gf2m_modulus_text.c_str(),
                gf2m_modulus_text.size());
    std::memset(gf2m_matrix_buffer.data(), 0, gf2m_matrix_buffer.size());
    std::memcpy(gf2m_matrix_buffer.data(), gf2m_matrix_text.c_str(),
                gf2m_matrix_text.size());
    std::memset(gf2m_output_buffer.data(), 0, gf2m_output_buffer.size());
    std::memcpy(gf2m_output_buffer.data(), gf2m_binary_text.c_str(),
                gf2m_binary_text.size());

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Modulus p(x)");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(gf2m_modulus_width);
    if (ImGui::InputText("##gf2m_matrix_modulus", gf2m_matrix_modulus_buffer.data(),
                         gf2m_matrix_modulus_buffer.size())) {
      gf2m_modulus_text = gf2m_matrix_modulus_buffer.data();
    } else {
      gf2m_modulus_text = gf2m_matrix_modulus_buffer.data();
    }

    ImGui::TextUnformatted("GF(2^m) Matrix");
    const float gf2m_input_height = ImGui::GetTextLineHeightWithSpacing() * 7.0f;
    if (ImGui::InputTextMultiline("##gf2m_matrix", gf2m_matrix_buffer.data(),
                                  gf2m_matrix_buffer.size(),
                                  ImVec2(-FLT_MIN, gf2m_input_height))) {
      gf2m_matrix_text = gf2m_matrix_buffer.data();
    } else {
      gf2m_matrix_text = gf2m_matrix_buffer.data();
    }

    if (ImGui::Button("GF(2^m) Matrix -> Binary")) {
      gf2m_matrix::BinaryMatrixExpansionResult expanded;
      std::string error;
      if (gf2m_matrix::finite_field_matrix_to_binary_matrix(
              gf2m_modulus_text, gf2m_matrix_text, expanded, error)) {
        gf2m_binary_text = binary_matrix_to_text(expanded.matrix, expanded.binary_rows,
                                                 expanded.binary_cols);
        gf2m_matrix_status = "Expanded GF(2^m) matrix with p(x) = " +
                             expanded.modulus_expression + " into a " +
                             std::to_string(expanded.binary_rows) + " x " +
                             std::to_string(expanded.binary_cols) +
                             " binary matrix.";

        if (expanded.binary_rows == expanded.binary_cols &&
            expanded.binary_rows <= 64) {
          dimension = expanded.binary_rows;
          sync_dimension(matrix_a, matrix_b, matrix_r, dimension);
          matrix_from_row_major_bits(expanded.matrix, expanded.binary_rows, matrix_r);
          result_text = matrix_r.to_text();
          message = "Expanded GF(2^m) matrix and loaded it into R.";
        } else {
          message =
              "Expanded GF(2^m) matrix to text output. R is unchanged because the binary result is not a square matrix within 64 x 64.";
        }
      } else {
        gf2m_matrix_status = error;
        message = "GF(2^m) matrix expansion failed.";
      }
    }
    ImGui::SameLine();
    if (ImGui::Button("Matrix Example")) {
      gf2m_modulus_text = "0x13";
      gf2m_matrix_text = "0x2 0x3\n0x1 0x0";
      gf2m_matrix_status = "Loaded a GF(2^4) matrix example with p(x)=0x13.";
    }

    ImGui::TextWrapped("%s", gf2m_matrix_status.c_str());
    ImGui::TextWrapped(
        "Input format: matrix entries are hexadecimal values like 0x2, separated by spaces, commas, or semicolons.");
    ImGui::TextUnformatted("Expanded Binary Matrix");
    const float gf2m_output_height = ImGui::GetTextLineHeightWithSpacing() * 8.0f;
    ImGui::InputTextMultiline("##gf2m_binary_output", gf2m_output_buffer.data(),
                              gf2m_output_buffer.size(),
                              ImVec2(-FLT_MIN, gf2m_output_height),
                              ImGuiInputTextFlags_ReadOnly);
    ImGui::End();

    ImGui::SetNextWindowCollapsed(true, ImGuiCond_FirstUseEver);
    ImGui::Begin("Settings");
    if (ImGui::SliderFloat("UI Scale", &ui_scale, 1.00f, 1.60f, "%.2f")) {
      apply_ui_scale();
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset Scale")) {
      ui_scale = kDefaultUiScale;
      apply_ui_scale();
    }
    ImGui::TextWrapped("Font: %s", loaded_font.c_str());
    ImGui::End();

    ImGui::Begin("Low-Xor");
    {
      std::lock_guard<std::mutex> lock(lowxor_mutex);
      ImGui::TextWrapped("Status: %s", lowxor_status.c_str());
    }
    ImGui::Text("Iterations: %llu",
                static_cast<unsigned long long>(lowxor_iterations.load()));
    if (lowxor_best.load() >= 0) {
      ImGui::Text("Best xor count: %d", lowxor_best.load());
    } else {
      ImGui::TextUnformatted("Best xor count: N/A");
    }
    static std::vector<char> lowxor_buffer(32768, 0);
    {
      std::lock_guard<std::mutex> lock(lowxor_mutex);
      if (lowxor_text.size() + 1 > lowxor_buffer.size()) {
        lowxor_buffer.resize(lowxor_text.size() + 1024, 0);
      }
      std::memset(lowxor_buffer.data(), 0, lowxor_buffer.size());
      std::memcpy(lowxor_buffer.data(), lowxor_text.c_str(), lowxor_text.size());
    }
    ImGui::InputTextMultiline("##lowxor", lowxor_buffer.data(), lowxor_buffer.size(),
                              ImVec2(-FLT_MIN, -FLT_MIN),
                              ImGuiInputTextFlags_ReadOnly);
    ImGui::End();

    ImGui::Render();
    int display_w = 0, display_h = 0;
    glfwGetFramebufferSize(window, &display_w, &display_h);
    glViewport(0, 0, display_w, display_h);
    glClearColor(0.10f, 0.12f, 0.15f, 1.00f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window);
  }

  lowxor_stop_requested = true;
  if (lowxor_worker.joinable()) {
    lowxor_worker.join();
  }

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}
