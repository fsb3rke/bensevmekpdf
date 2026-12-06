// Author: fsb3rke
// 04/12/2026

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#endif

#include "ui/app.hpp"
#include "i18n/locale.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <portable-file-dialogs.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)
#endif

namespace fs = std::filesystem;
using i18n::Key;
using i18n::Lang;
using i18n::Strings;

namespace {

fs::path utf8_to_path(const std::string& utf8_str) {
    return fs::u8path(utf8_str);
}

std::string path_to_utf8(const fs::path& p) {
    return p.u8string();
}

bool has_pdf_extension(const fs::path& p) {
    auto ext = p.extension().u8string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext == ".pdf";
}

fs::path ensure_pdf_extension(fs::path p) {
    if (!has_pdf_extension(p)) {
        p += utf8_to_path(".pdf");
    }
    return p;
}

void copy_to_buffer(char* dst, size_t dst_size, const std::string& src) {
    if (dst_size == 0) return;
    std::snprintf(dst, dst_size, "%s", src.c_str());
}

void load_turkish_compatible_font() {
    ImGuiIO& io = ImGui::GetIO();

    static constexpr ImWchar kGlyphRanges[] = {
        0x0020, 0x00FF,
        0x0100, 0x017F,
        0,
    };

    constexpr std::array<const char*, 4> kCandidateFonts = {
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/SFNS.ttf",
        "C:\\Windows\\Fonts\\segoeui.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
    };

    for (const char* path : kCandidateFonts) {
        if (fs::exists(path)) {
            io.Fonts->AddFontFromFileTTF(path, 16.0f, nullptr, kGlyphRanges);
            return;
        }
    }
    io.Fonts->AddFontDefault();
}

void draw_permission_row(const char* label, bool allowed) {
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::TextUnformatted(label);
    ImGui::TableSetColumnIndex(1);
    if (allowed) {
        ImGui::TextColored(ImVec4(0.35f, 0.85f, 0.45f, 1.0f), "%s", Strings::get(Key::PermAllowed));
    } else {
        ImGui::TextColored(ImVec4(0.95f, 0.38f, 0.38f, 1.0f), "%s", Strings::get(Key::PermRestricted));
    }
}

void draw_dashed_rect(ImDrawList* draw_list, ImVec2 min_pt, ImVec2 max_pt, ImU32 color, float thickness, float dash_len, float gap_len) {
    auto draw_dashed_line = [&](ImVec2 p1, ImVec2 p2) {
        const float dx = p2.x - p1.x;
        const float dy = p2.y - p1.y;
        const float total_len = std::sqrt(dx * dx + dy * dy);
        if (total_len <= 0.001f) return;

        const float ux = dx / total_len;
        const float uy = dy / total_len;
        float dist = 0.0f;
        while (dist < total_len) {
            const float seg_end = std::min(dist + dash_len, total_len);
            draw_list->AddLine(
                ImVec2(p1.x + ux * dist, p1.y + uy * dist),
                ImVec2(p1.x + ux * seg_end, p1.y + uy * seg_end),
                color,
                thickness
            );
            dist += dash_len + gap_len;
        }
    };

    const ImVec2 top_right(max_pt.x, min_pt.y);
    const ImVec2 bottom_left(min_pt.x, max_pt.y);
    draw_dashed_line(min_pt, top_right);
    draw_dashed_line(top_right, max_pt);
    draw_dashed_line(max_pt, bottom_left);
    draw_dashed_line(bottom_left, min_pt);
}

} // namespace

#ifdef __APPLE__
namespace ui::mac_dialog {
std::vector<fs::path> open_pdfs(const std::string& title, bool allow_multiple);
std::optional<fs::path> save_pdf(const std::string& title, const fs::path& default_path);
}
#endif

namespace ui {

App::~App() {
    if (active_future_ && active_future_->valid()) {
        active_future_->wait();
    }
    if (window_) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwDestroyWindow(window_);
        glfwTerminate();
    }
}

bool App::init() {
    glfwSetErrorCallback([](int code, const char* desc) {
        std::fprintf(stderr, "[GLFW %d] %s\n", code, desc);
    });

    if (!glfwInit()) {
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    window_ = glfwCreateWindow(960, 650, "BenSevmekPDF", nullptr, nullptr);
    if (!window_) {
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(window_);
    glfwSwapInterval(1);

    glfwSetWindowUserPointer(window_, this);
    glfwSetDropCallback(window_, &App::drop_callback);
    glfwSetCursorEnterCallback(window_, &App::cursor_enter_callback);
    glfwSetWindowFocusCallback(window_, &App::window_focus_callback);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();

    load_turkish_compatible_font();

    ImGui_ImplGlfw_InitForOpenGL(window_, true);
    ImGui_ImplOpenGL3_Init("#version 150");

    status_message_ = Strings::get(Key::StatusReady);
    return true;
}

void App::run() {
    while (!glfwWindowShouldClose(window_)) {
        if (is_busy() || is_drag_hovering_) {
            glfwWaitEventsTimeout(0.016);
        } else {
            glfwPollEvents();
        }
        poll_active_task();
        render_frame();
    }
}

bool App::is_busy() const {
    return active_future_.has_value();
}

void App::poll_active_task() {
    if (!active_future_ || !active_future_->valid()) {
        return;
    }

    if (active_future_->wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
        TaskOutcome outcome = active_future_->get();
        auto completion = std::move(active_completion_);
        active_future_.reset();
        active_completion_ = nullptr;

        if (completion) {
            completion(std::move(outcome));
        }
    }
}

void App::launch_task(std::function<TaskOutcome()> worker,
                      std::function<void(TaskOutcome&&)> on_complete) {
    if (is_busy()) {
        return;
    }
    set_status(Strings::get(Key::StatusProcessing), false);
    active_completion_ = std::move(on_complete);
    active_future_ = std::async(std::launch::async, std::move(worker));
}

void App::handle_shortcuts() {
    if (is_busy()) {
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
#ifdef __APPLE__
    const bool primary_mod = io.KeySuper;
#else
    const bool primary_mod = io.KeyCtrl;
#endif

    if (!primary_mod) {
        return;
    }

    // Cmd/Ctrl + O
    if (ImGui::IsKeyPressed(ImGuiKey_O, false)) {
        trigger_open_for_active_tab();
    }

    // Cmd/Ctrl + S
    if (ImGui::IsKeyPressed(ImGuiKey_S, false)) {
        trigger_primary_save_for_active_tab();
    }

    // Cmd/Ctrl + 1..4
    if (ImGui::IsKeyPressed(ImGuiKey_1, false)) requested_tab_ = ActiveTool::Merge;
    if (ImGui::IsKeyPressed(ImGuiKey_2, false)) requested_tab_ = ActiveTool::PageOps;
    if (ImGui::IsKeyPressed(ImGuiKey_3, false)) requested_tab_ = ActiveTool::Permissions;
    if (ImGui::IsKeyPressed(ImGuiKey_4, false)) requested_tab_ = ActiveTool::Metadata;
}

void App::trigger_open_for_active_tab() {
    if (active_tool_ == ActiveTool::Merge) {
        auto picked = prompt_open_pdfs(true);
        if (!picked.empty()) {
            const size_t count = picked.size();
            for (auto& p : picked) {
                merge_files_.push_back(std::move(p));
            }
            set_status(Strings::format(Key::MergeAddedFmt, count));
        }
        return;
    }

    auto picked = prompt_open_pdfs(false);
    if (picked.empty()) {
        return;
    }

    switch (active_tool_) {
        case ActiveTool::PageOps:
            page_ops_password_[0] = '\0';
            page_ops_range_[0] = '\0';
            load_page_ops_target(picked.front());
            break;
        case ActiveTool::Permissions:
            perm_password_[0] = '\0';
            load_permission_target(picked.front());
            break;
        case ActiveTool::Metadata:
            meta_password_[0] = '\0';
            load_metadata_target(picked.front());
            break;
        case ActiveTool::Merge:
            break;
    }
}

void App::trigger_primary_save_for_active_tab() {
    switch (active_tool_) {
        case ActiveTool::Merge:
            if (merge_files_.size() >= 2) {
                execute_merge_save();
            }
            break;
        case ActiveTool::Permissions:
            if (!perm_target_.empty() && perm_loaded_) {
                execute_unlock_save();
            }
            break;
        case ActiveTool::Metadata:
            if (!meta_target_.empty()) {
                execute_metadata_save();
            }
            break;
        case ActiveTool::PageOps:
            break;
    }
}

void App::render_drop_overlay() {
    if (!is_drag_hovering_ || is_busy()) {
        return;
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImDrawList* draw_list = ImGui::GetForegroundDrawList();

    const ImVec2 win_min = viewport->WorkPos;
    const ImVec2 win_max(viewport->WorkPos.x + viewport->WorkSize.x,
                         viewport->WorkPos.y + viewport->WorkSize.y);

    draw_list->AddRectFilled(win_min, win_max, IM_COL32(12, 16, 24, 205));

    constexpr float kMargin = 24.0f;
    const ImVec2 box_min(win_min.x + kMargin, win_min.y + kMargin);
    const ImVec2 box_max(win_max.x - kMargin, win_max.y - kMargin);
    draw_list->AddRectFilled(box_min, box_max, IM_COL32(45, 115, 210, 32), 10.0f);
    draw_dashed_rect(draw_list, box_min, box_max, IM_COL32(85, 165, 255, 235), 2.5f, 12.0f, 8.0f);

    const char* title = Strings::get(Key::DropOverlayHint);
    const ImVec2 text_size = ImGui::CalcTextSize(title);
    const ImVec2 text_pos(
        win_min.x + (viewport->WorkSize.x - text_size.x) * 0.5f,
        win_min.y + (viewport->WorkSize.y - text_size.y) * 0.5f
    );
    draw_list->AddText(text_pos, IM_COL32(235, 245, 255, 255), title);
}

void App::render_frame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    handle_shortcuts();

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    constexpr ImGuiWindowFlags host_flags =
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::Begin("Workspace", nullptr, host_flags);

    const bool busy = is_busy();
    ImGui::BeginDisabled(busy);

    const bool is_tr = (Strings::current_language() == Lang::Tr);
    ImGui::SetCursorPosX(ImGui::GetWindowWidth() - 95.0f);
    if (ImGui::SmallButton(is_tr ? "TR | EN" : "EN | TR")) {
        Strings::set_language(is_tr ? Lang::En : Lang::Tr);
        set_status(Strings::get(Key::StatusReady));
    }
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetStyle().WindowPadding.x);

    auto tab_flags_for = [&](ActiveTool tool) -> ImGuiTabItemFlags {
        if (requested_tab_.has_value() && *requested_tab_ == tool) {
            return ImGuiTabItemFlags_SetSelected;
        }
        return ImGuiTabItemFlags_None;
    };

    if (ImGui::BeginTabBar("MainTools")) {
        if (ImGui::BeginTabItem(Strings::get(Key::TabMerge), nullptr, tab_flags_for(ActiveTool::Merge))) {
            active_tool_ = ActiveTool::Merge;
            render_merge_tab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(Strings::get(Key::TabPageOps), nullptr, tab_flags_for(ActiveTool::PageOps))) {
            active_tool_ = ActiveTool::PageOps;
            render_page_ops_tab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(Strings::get(Key::TabPermissions), nullptr, tab_flags_for(ActiveTool::Permissions))) {
            active_tool_ = ActiveTool::Permissions;
            render_permissions_tab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(Strings::get(Key::TabMetadata), nullptr, tab_flags_for(ActiveTool::Metadata))) {
            active_tool_ = ActiveTool::Metadata;
            render_metadata_tab();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    requested_tab_.reset();

    ImGui::EndDisabled();

    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 36.0f);
    ImGui::Separator();
    if (busy) {
        ImGui::TextColored(ImVec4(0.40f, 0.75f, 0.98f, 1.0f), "%s", status_message_.c_str());
        ImGui::SameLine(ImGui::GetWindowWidth() - 215.0f);
        const float pulse = static_cast<float>(0.5 * (1.0 + std::sin(ImGui::GetTime() * 4.5)));
        ImGui::ProgressBar(pulse, ImVec2(200.0f, 18.0f), "");
    } else if (status_is_error_) {
        ImGui::TextColored(ImVec4(0.95f, 0.35f, 0.35f, 1.0f), "%s", status_message_.c_str());
    } else {
        ImGui::TextDisabled("%s", status_message_.c_str());
    }

    ImGui::End();

    render_drop_overlay();

    ImGui::Render();

    int fb_w = 0, fb_h = 0;
    glfwGetFramebufferSize(window_, &fb_w, &fb_h);
    glViewport(0, 0, fb_w, fb_h);
    glClearColor(0.09f, 0.09f, 0.11f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window_);
}

// TODO: theres a problem with execute commands
// always returns set_status(Strings::get(Key::StatusCanceled)); callback.

void App::execute_merge_save() {
    if (merge_files_.size() < 2) return;
    const fs::path default_out = merge_files_.front().parent_path() / utf8_to_path("merged.pdf");
    if (auto out_path = prompt_save_pdf(default_out)) {
        auto inputs_copy = merge_files_;
        fs::path target_out = *out_path;
        launch_task(
            [inputs = std::move(inputs_copy), out = std::move(target_out)]() mutable {
                TaskOutcome outcome;
                outcome.result = pdf::Engine::merge(inputs, out);
                outcome.output_path = std::move(out);
                return outcome;
            },
            [this](TaskOutcome&& outcome) {
                if (outcome.result.ok) {
                    set_status(Strings::format(Key::MergeSavedFmt, path_to_utf8(outcome.output_path).c_str()));
                } else {
                    set_status(outcome.result.error, true);
                }
            }
        );
    } else {
        set_status(Strings::get(Key::StatusCanceled));
    }
}

void App::execute_unlock_save() {
    if (perm_target_.empty()) return;
    const fs::path default_out = perm_target_.parent_path() /
                                 utf8_to_path(path_to_utf8(perm_target_.stem()) + "_unlocked.pdf");
    if (auto out_path = prompt_save_pdf(default_out)) {
        fs::path in_copy = perm_target_;
        fs::path out_copy = *out_path;
        std::string pass_copy = perm_password_;

        launch_task(
            [in = std::move(in_copy), out = std::move(out_copy), pass = std::move(pass_copy)]() mutable {
                TaskOutcome outcome;
                outcome.result = pdf::Engine::strip_restrictions(in, out, pass);
                outcome.output_path = std::move(out);
                return outcome;
            },
            [this](TaskOutcome&& outcome) {
                if (outcome.result.ok) {
                    set_status(Strings::format(Key::PermUnlockedFmt, path_to_utf8(outcome.output_path).c_str()));
                    load_permission_target(outcome.output_path);
                } else {
                    set_status(outcome.result.error, true);
                }
            }
        );
    } else {
        set_status(Strings::get(Key::StatusCanceled));
    }
}

void App::execute_metadata_save() {
    if (meta_target_.empty()) return;
    const fs::path default_out = meta_target_.parent_path() /
                                 utf8_to_path(path_to_utf8(meta_target_.stem()) + "_meta.pdf");
    if (auto out_path = prompt_save_pdf(default_out)) {
        pdf::DocumentMetadata doc_meta;
        for (const auto& row : meta_rows_) {
            if (row.key[0] != '\0') {
                doc_meta.entries.emplace_back(row.key.data(), row.value.data());
            }
        }

        fs::path in_copy = meta_target_;
        fs::path out_copy = *out_path;
        std::string pass_copy = meta_password_;

        launch_task(
            [in = std::move(in_copy), out = std::move(out_copy),
             meta = std::move(doc_meta), pass = std::move(pass_copy)]() mutable {
                TaskOutcome outcome;
                outcome.result = pdf::Engine::write_metadata(in, out, meta, pass);
                outcome.output_path = std::move(out);
                return outcome;
            },
            [this](TaskOutcome&& outcome) {
                if (outcome.result.ok) {
                    set_status(Strings::format(Key::MetaSavedFmt, path_to_utf8(outcome.output_path).c_str()));
                } else {
                    set_status(outcome.result.error, true);
                }
            }
        );
    } else {
        set_status(Strings::get(Key::StatusCanceled));
    }
}

void App::render_merge_tab() {
    ImGui::Spacing();
    ImGui::BeginChild("MergeQueue", ImVec2(0.0f, -85.0f), ImGuiChildFlags_Borders);
    if (merge_files_.empty()) {
        ImGui::TextDisabled("%s", Strings::get(Key::MergeEmptyHint));
    } else {
        for (size_t i = 0; i < merge_files_.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            const std::string line = std::to_string(i + 1) + ". " + path_to_utf8(merge_files_[i].filename());
            ImGui::TextUnformatted(line.c_str());

            ImGui::SameLine(ImGui::GetContentRegionAvail().x - 130.0f);
            if (ImGui::SmallButton("^") && i > 0) {
                std::swap(merge_files_[i], merge_files_[i - 1]);
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("v") && i + 1 < merge_files_.size()) {
                std::swap(merge_files_[i], merge_files_[i + 1]);
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("X")) {
                merge_files_.erase(merge_files_.begin() + static_cast<std::ptrdiff_t>(i));
                ImGui::PopID();
                break;
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();

    ImGui::Spacing();
    if (ImGui::Button(Strings::get(Key::BtnAddFiles), ImVec2(140.0f, 0.0f))) {
        trigger_open_for_active_tab();
    }

    ImGui::SameLine();
    if (ImGui::Button(Strings::get(Key::BtnClear), ImVec2(110.0f, 0.0f))) {
        merge_files_.clear();
        set_status(Strings::get(Key::StatusReady));
    }

    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 210.0f);
    ImGui::BeginDisabled(merge_files_.size() < 2);
    if (ImGui::Button(Strings::get(Key::MergeAction), ImVec2(210.0f, 0.0f))) {
        execute_merge_save();
    }
    ImGui::EndDisabled();
}

void App::render_page_ops_tab() {
    ImGui::Spacing();
    if (ImGui::Button(Strings::get(Key::BtnSelectFile), ImVec2(140.0f, 0.0f))) {
        trigger_open_for_active_tab();
    }

    if (page_ops_target_.empty()) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", Strings::get(Key::PageOpsEmptyHint));
        return;
    }

    ImGui::SameLine();
    ImGui::Text(Strings::get(Key::PageOpsSelectedFmt),
                path_to_utf8(page_ops_target_.filename()).c_str(),
                page_ops_total_pages_);
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::SetNextItemWidth(280.0f);
    ImGui::InputTextWithHint(Strings::get(Key::PageOpsRangeLabel),
                             Strings::get(Key::PageOpsRangeHint),
                             page_ops_range_, sizeof(page_ops_range_));

    ImGui::SetNextItemWidth(280.0f);
    ImGui::InputText(Strings::get(Key::PasswordOptional),
                     page_ops_password_, sizeof(page_ops_password_),
                     ImGuiInputTextFlags_Password);
    ImGui::SameLine();
    if (ImGui::Button(Strings::get(Key::PageOpsRefreshCount))) {
        load_page_ops_target(page_ops_target_);
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextUnformatted(Strings::get(Key::PageOpsSplitHeader));
    ImGui::TextDisabled("%s", Strings::get(Key::PageOpsSplitDesc));
    ImGui::Spacing();
    if (ImGui::Button(Strings::get(Key::PageOpsSplitBtn), ImVec2(280.0f, 30.0f))) {
        const fs::path default_out = page_ops_target_.parent_path() /
                                     utf8_to_path(path_to_utf8(page_ops_target_.stem()) + "_split.pdf");
        if (auto out_path = prompt_save_pdf(default_out)) {
            fs::path in_copy = page_ops_target_;
            fs::path out_copy = *out_path;
            std::string range_copy = page_ops_range_;
            std::string pass_copy = page_ops_password_;

            launch_task(
                [in = std::move(in_copy), out = std::move(out_copy),
                 range = std::move(range_copy), pass = std::move(pass_copy)]() mutable {
                    TaskOutcome outcome;
                    outcome.result = pdf::Engine::extract_pages(in, out, range, pass);
                    outcome.output_path = std::move(out);
                    return outcome;
                },
                [this](TaskOutcome&& outcome) {
                    if (outcome.result.ok) {
                        set_status(Strings::format(Key::PageOpsSplitSavedFmt, path_to_utf8(outcome.output_path).c_str()));
                    } else {
                        set_status(outcome.result.error, true);
                    }
                }
            );
        } else {
            set_status(Strings::get(Key::StatusCanceled));
        }
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextUnformatted(Strings::get(Key::PageOpsRotateHeader));
    ImGui::TextDisabled("%s", Strings::get(Key::PageOpsRotateDesc));
    ImGui::Spacing();

    const std::array<const char*, 3> rotation_labels = {
        Strings::get(Key::Rot90Cw),
        Strings::get(Key::Rot90Ccw),
        Strings::get(Key::Rot180)
    };
    constexpr std::array<int, 3> kRotationAngles = {90, -90, 180};

    ImGui::SetNextItemWidth(260.0f);
    ImGui::Combo(Strings::get(Key::PageOpsRotateAngle), &rotation_index_,
                 rotation_labels.data(), static_cast<int>(rotation_labels.size()));
    ImGui::SameLine();
    if (ImGui::Button(Strings::get(Key::PageOpsRotateBtn), ImVec2(200.0f, 0.0f))) {
        const fs::path default_out = page_ops_target_.parent_path() /
                                     utf8_to_path(path_to_utf8(page_ops_target_.stem()) + "_rotated.pdf");
        if (auto out_path = prompt_save_pdf(default_out)) {
            fs::path in_copy = page_ops_target_;
            fs::path out_copy = *out_path;
            std::string range_copy = page_ops_range_;
            std::string pass_copy = page_ops_password_;
            int angle = kRotationAngles[rotation_index_];

            launch_task(
                [in = std::move(in_copy), out = std::move(out_copy),
                 range = std::move(range_copy), angle, pass = std::move(pass_copy)]() mutable {
                    TaskOutcome outcome;
                    outcome.result = pdf::Engine::rotate_pages(in, out, range, angle, pass);
                    outcome.output_path = std::move(out);
                    return outcome;
                },
                [this](TaskOutcome&& outcome) {
                    if (outcome.result.ok) {
                        set_status(Strings::format(Key::PageOpsRotateSavedFmt, path_to_utf8(outcome.output_path).c_str()));
                    } else {
                        set_status(outcome.result.error, true);
                    }
                }
            );
        } else {
            set_status(Strings::get(Key::StatusCanceled));
        }
    }
}

void App::render_permissions_tab() {
    ImGui::Spacing();
    if (ImGui::Button(Strings::get(Key::BtnSelectFile), ImVec2(140.0f, 0.0f))) {
        trigger_open_for_active_tab();
    }

    if (perm_target_.empty()) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", Strings::get(Key::PermEmptyHint));
        return;
    }

    ImGui::SameLine();
    ImGui::Text(Strings::get(Key::PermSelectedFmt), path_to_utf8(perm_target_.filename()).c_str());
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::SetNextItemWidth(220.0f);
    ImGui::InputText(Strings::get(Key::PasswordOptional), perm_password_, sizeof(perm_password_), ImGuiInputTextFlags_Password);
    ImGui::SameLine();
    if (ImGui::Button(Strings::get(Key::PermRescan))) {
        load_permission_target(perm_target_);
    }

    ImGui::Spacing();
    if (perm_loaded_) {
        if (ImGui::BeginTable("PermTable", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg, ImVec2(540.0f, 0.0f))) {
            ImGui::TableSetupColumn(Strings::get(Key::PermColRule), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(Strings::get(Key::PermColAccess), ImGuiTableColumnFlags_WidthFixed, 160.0f);
            ImGui::TableHeadersRow();

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(Strings::get(Key::PermRowEncryption));
            ImGui::TableSetColumnIndex(1);
            if (perm_info_.is_encrypted) {
                ImGui::TextColored(ImVec4(0.95f, 0.70f, 0.25f, 1.0f), "%s", Strings::get(Key::PermActive));
            } else {
                ImGui::TextColored(ImVec4(0.35f, 0.85f, 0.45f, 1.0f), "%s", Strings::get(Key::PermNone));
            }

            draw_permission_row(Strings::get(Key::PermRowPrint), perm_info_.allow_print);
            draw_permission_row(Strings::get(Key::PermRowModify), perm_info_.allow_modify);
            draw_permission_row(Strings::get(Key::PermRowAnnotate), perm_info_.allow_annotate);
            draw_permission_row(Strings::get(Key::PermRowExtract), perm_info_.allow_extract);
            draw_permission_row(Strings::get(Key::PermRowAssemble), perm_info_.allow_assemble);

            ImGui::EndTable();
        }

        ImGui::Spacing();
        if (ImGui::Button(Strings::get(Key::PermUnlockBtn), ImVec2(320.0f, 32.0f))) {
            execute_unlock_save();
        }
    }
}

void App::render_metadata_tab() {
    ImGui::Spacing();
    if (ImGui::Button(Strings::get(Key::BtnSelectFile), ImVec2(140.0f, 0.0f))) {
        trigger_open_for_active_tab();
    }

    if (meta_target_.empty()) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", Strings::get(Key::MetaEmptyHint));
        return;
    }

    ImGui::SameLine();
    ImGui::Text(Strings::get(Key::MetaSelectedFmt), path_to_utf8(meta_target_.filename()).c_str());
    ImGui::Spacing();

    ImGui::BeginChild("MetaTableRegion", ImVec2(0.0f, -120.0f), ImGuiChildFlags_Borders);
    if (ImGui::BeginTable("MetadataTable", 3, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn(Strings::get(Key::MetaColKey), ImGuiTableColumnFlags_WidthFixed, 170.0f);
        ImGui::TableSetupColumn(Strings::get(Key::MetaColValue), ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 36.0f);
        ImGui::TableHeadersRow();

        for (size_t i = 0; i < meta_rows_.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            ImGui::TableNextRow();

            ImGui::TableSetColumnIndex(0);
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputText("##key", meta_rows_[i].key.data(), meta_rows_[i].key.size());

            ImGui::TableSetColumnIndex(1);
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputText("##val", meta_rows_[i].value.data(), meta_rows_[i].value.size());

            ImGui::TableSetColumnIndex(2);
            if (ImGui::SmallButton("X")) {
                meta_rows_.erase(meta_rows_.begin() + static_cast<std::ptrdiff_t>(i));
                ImGui::PopID();
                break;
            }

            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();

    ImGui::Spacing();
    ImGui::SetNextItemWidth(180.0f);
    ImGui::InputTextWithHint("##newkey", Strings::get(Key::MetaNewKeyHint), new_meta_key_, sizeof(new_meta_key_));
    ImGui::SameLine();
    if (ImGui::Button(Strings::get(Key::MetaAddFieldBtn)) && new_meta_key_[0] != '\0') {
        EditableMetaRow row{};
        copy_to_buffer(row.key.data(), row.key.size(), new_meta_key_);
        meta_rows_.push_back(row);
        new_meta_key_[0] = '\0';
    }

    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 220.0f);
    if (ImGui::Button(Strings::get(Key::BtnSaveChanges), ImVec2(220.0f, 0.0f))) {
        execute_metadata_save();
    }
}

void App::load_page_ops_target(const fs::path& path) {
    page_ops_target_ = path;
    std::string pass_copy = page_ops_password_;
    launch_task(
        [path, pass = std::move(pass_copy)]() {
            TaskOutcome outcome;
            outcome.result = pdf::Engine::get_page_count(path, outcome.page_count, pass);
            outcome.output_path = path;
            return outcome;
        },
        [this](TaskOutcome&& outcome) {
            if (outcome.result.ok) {
                page_ops_total_pages_ = outcome.page_count;
                set_status(Strings::format(Key::PageOpsSelectedFmt,
                                           path_to_utf8(outcome.output_path.filename()).c_str(),
                                           outcome.page_count));
            } else {
                page_ops_total_pages_ = 0;
                set_status(outcome.result.error, true);
            }
        }
    );
}

void App::load_permission_target(const fs::path& path) {
    perm_target_ = path;
    std::string pass_copy = perm_password_;
    launch_task(
        [path, pass = std::move(pass_copy)]() {
            TaskOutcome outcome;
            outcome.result = pdf::Engine::inspect_permissions(path, outcome.perm_info, pass);
            outcome.output_path = path;
            return outcome;
        },
        [this](TaskOutcome&& outcome) {
            perm_loaded_ = outcome.result.ok;
            if (outcome.result.ok) {
                perm_info_ = outcome.perm_info;
                set_status(Strings::format(Key::PermLoadedFmt, path_to_utf8(outcome.output_path.filename()).c_str()));
            } else {
                set_status(outcome.result.error, true);
            }
        }
    );
}

void App::load_metadata_target(const fs::path& path) {
    meta_target_ = path;
    std::string pass_copy = meta_password_;
    launch_task(
        [path, pass = std::move(pass_copy)]() {
            TaskOutcome outcome;
            outcome.result = pdf::Engine::read_metadata(path, outcome.metadata, pass);
            outcome.output_path = path;
            return outcome;
        },
        [this](TaskOutcome&& outcome) {
            if (!outcome.result.ok) {
                set_status(outcome.result.error, true);
                return;
            }

            meta_rows_.clear();
            for (const auto& [k, v] : outcome.metadata.entries) {
                EditableMetaRow row{};
                copy_to_buffer(row.key.data(), row.key.size(), k);
                copy_to_buffer(row.value.data(), row.value.size(), v);
                meta_rows_.push_back(row);
            }
            set_status(Strings::format(Key::MetaLoadedFmt, path_to_utf8(outcome.output_path.filename()).c_str()));
        }
    );
}

std::vector<fs::path> App::prompt_open_pdfs(bool allow_multiple) {
#ifdef __APPLE__
    auto selection = mac_dialog::open_pdfs(Strings::get(Key::DialogOpenPdfTitle), allow_multiple);
    std::vector<fs::path> valid;
    for (auto& p : selection) {
        if (fs::is_regular_file(p) && has_pdf_extension(p)) {
            valid.push_back(std::move(p));
        }
    }
    return valid;
#else
    const auto opt = allow_multiple ? pfd::opt::multiselect : pfd::opt::none;
    auto selection = pfd::open_file(
        Strings::get(Key::DialogOpenPdfTitle),
        "",
        {"PDF Dosyalari (.pdf)", "*.pdf"},
        opt
    ).result();

    std::vector<fs::path> valid;
    for (const auto& item : selection) {
        fs::path p = utf8_to_path(item);
        if (fs::is_regular_file(p) && has_pdf_extension(p)) {
            valid.push_back(std::move(p));
        }
    }
    return valid;
#endif
}

std::optional<fs::path> App::prompt_save_pdf(const fs::path& default_path) {
#ifdef __APPLE__
    auto chosen = mac_dialog::save_pdf(Strings::get(Key::DialogSavePdfTitle), default_path);
    if (!chosen.has_value()) {
        return std::nullopt;
    }
    return ensure_pdf_extension(*chosen);
#else
    auto chosen = pfd::save_file(
        Strings::get(Key::DialogSavePdfTitle),
        path_to_utf8(default_path),
        {"PDF Dosyalari (.pdf)", "*.pdf"}
    ).result();

    if (chosen.empty()) {
        return std::nullopt;
    }
    return ensure_pdf_extension(utf8_to_path(chosen));
#endif
}

void App::set_status(std::string msg, bool is_error) {
    status_message_ = std::move(msg);
    status_is_error_ = is_error;
}

void App::on_files_dropped(int count, const char** paths) {
    is_drag_hovering_ = false;
    if (is_busy()) {
        return;
    }

    std::vector<fs::path> valid_pdfs;
    for (int i = 0; i < count; ++i) {
        fs::path p = utf8_to_path(paths[i]);
        if (fs::is_regular_file(p) && has_pdf_extension(p)) {
            valid_pdfs.push_back(std::move(p));
        }
    }

    if (valid_pdfs.empty()) {
        set_status(Strings::get(Key::StatusNoValidPdf), true);
        return;
    }

    switch (active_tool_) {
        case ActiveTool::Merge:
            for (auto& p : valid_pdfs) {
                merge_files_.push_back(std::move(p));
            }
            set_status(Strings::format(Key::MergeAddedFmt, valid_pdfs.size()));
            break;

        case ActiveTool::PageOps:
            page_ops_password_[0] = '\0';
            page_ops_range_[0] = '\0';
            load_page_ops_target(valid_pdfs.front());
            break;

        case ActiveTool::Permissions:
            perm_password_[0] = '\0';
            load_permission_target(valid_pdfs.front());
            break;

        case ActiveTool::Metadata:
            meta_password_[0] = '\0';
            load_metadata_target(valid_pdfs.front());
            break;
    }
}

void App::drop_callback(GLFWwindow* window, int count, const char** paths) {
    if (auto* app = static_cast<App*>(glfwGetWindowUserPointer(window))) {
        app->on_files_dropped(count, paths);
    }
}

void App::cursor_enter_callback(GLFWwindow* window, int entered) {
    if (auto* app = static_cast<App*>(glfwGetWindowUserPointer(window))) {
        if (entered == GLFW_TRUE) {
            const bool is_unfocused = (glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_FALSE);
            app->is_drag_hovering_ = is_unfocused;
        } else {
            app->is_drag_hovering_ = false;
        }
    }
}

void App::window_focus_callback(GLFWwindow* window, int focused) {
    if (auto* app = static_cast<App*>(glfwGetWindowUserPointer(window))) {
        if (focused == GLFW_TRUE) {
            app->is_drag_hovering_ = false;
        }
    }
}

} // namespace ui

#if defined(_MSC_VER)
#pragma warning(pop)
#endif
