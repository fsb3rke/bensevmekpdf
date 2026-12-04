// Author: fsb3rke
// 04/12/2026

#pragma once

#include <filesystem>
#include <string>
#include <vector>

struct GLFWwindow;

namespace ui {

class App {
public:
    App() = default;
    ~App();

    App(const App&) = delete;
    App& operator=(const App&) = delete;

    bool init();
    void run();

private:
    void render_frame();
    void render_merge_view();
    void on_files_dropped(int count, const char** paths);

    static void drop_callback(GLFWwindow* window, int count, const char** paths);

    GLFWwindow* window_ = nullptr;
    std::vector<std::filesystem::path> files_;
    char output_filename_[256] = "merged.pdf";
    std::string status_message_ = "PDF dosyalarini pencereye surukleyin.";
    bool status_is_error_ = false;
};

} // namespace ui
