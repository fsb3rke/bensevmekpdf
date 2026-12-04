// Author: fsb3rke
// 04/12/2026

#pragma once

#include "core/pdf_engine.hpp"

#include <array>
#include <filesystem>
#include <functional>
#include <future>
#include <optional>
#include <string>
#include <vector>

struct GLFWwindow;

namespace ui {

enum class ActiveTool {
    Merge = 0,
    PageOps = 1,
    Permissions = 2,
    Metadata = 3
};

struct EditableMetaRow {
    std::array<char, 64> key{};
    std::array<char, 512> value{};
};

struct TaskOutcome {
    pdf::OperationResult result;
    std::filesystem::path output_path;
    int page_count = 0;
    pdf::PermissionInfo perm_info{};
    pdf::DocumentMetadata metadata{};
};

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
    void render_merge_tab();
    void render_page_ops_tab();
    void render_permissions_tab();
    void render_metadata_tab();
    void render_drop_overlay();

    void handle_shortcuts();
    void trigger_open_for_active_tab();
    void trigger_primary_save_for_active_tab();

    void execute_merge_save();
    void execute_unlock_save();
    void execute_metadata_save();

    void load_page_ops_target(const std::filesystem::path& path);
    void load_permission_target(const std::filesystem::path& path);
    void load_metadata_target(const std::filesystem::path& path);

    bool is_busy() const;
    void poll_active_task();
    void launch_task(std::function<TaskOutcome()> worker,
                     std::function<void(TaskOutcome&&)> on_complete);

    std::vector<std::filesystem::path> prompt_open_pdfs(bool allow_multiple);
    std::optional<std::filesystem::path> prompt_save_pdf(const std::filesystem::path& default_path);

    void set_status(std::string msg, bool is_error = false);
    void on_files_dropped(int count, const char** paths);
    static void drop_callback(GLFWwindow* window, int count, const char** paths);
    static void cursor_enter_callback(GLFWwindow* window, int entered);
    static void window_focus_callback(GLFWwindow* window, int focused);

    GLFWwindow* window_ = nullptr;
    ActiveTool active_tool_ = ActiveTool::Merge;
    std::optional<ActiveTool> requested_tab_;
    bool is_drag_hovering_ = false;

    // Async background worker state (accessed strictly on main thread)
    std::optional<std::future<TaskOutcome>> active_future_;
    std::function<void(TaskOutcome&&)> active_completion_;

    // Merge state
    std::vector<std::filesystem::path> merge_files_;

    // Page operations state
    std::filesystem::path page_ops_target_;
    int page_ops_total_pages_ = 0;
    char page_ops_range_[128] = "";
    char page_ops_password_[128] = "";
    int rotation_index_ = 0;

    // Permissions state
    std::filesystem::path perm_target_;
    pdf::PermissionInfo perm_info_{};
    bool perm_loaded_ = false;
    char perm_password_[128] = "";

    // Metadata state
    std::filesystem::path meta_target_;
    std::vector<EditableMetaRow> meta_rows_;
    char meta_password_[128] = "";
    char new_meta_key_[64] = "";

    // Shared status bar
    std::string status_message_;
    bool status_is_error_ = false;
};

} // namespace ui
