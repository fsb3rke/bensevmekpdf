// Author: fsb3rke
// 04/12/2026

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
#include <cstdio>
#include <cstring>

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996) // fs::u8path C++20 deprecation uyarisini sustur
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

} // namespace

namespace ui {

App::~App() {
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
        glfwPollEvents();
        render_frame();
    }
}

void App::render_frame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    constexpr ImGuiWindowFlags host_flags =
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::Begin("Workspace", nullptr, host_flags);

    const bool is_tr = (Strings::current_language() == Lang::Tr);
    ImGui::SetCursorPosX(ImGui::GetWindowWidth() - 95.0f);
    if (ImGui::SmallButton(is_tr ? "TR | EN" : "EN | TR")) {
        Strings::set_language(is_tr ? Lang::En : Lang::Tr);
        set_status(Strings::get(Key::StatusReady));
    }
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetStyle().WindowPadding.x);

    if (ImGui::BeginTabBar("MainTools")) {
        if (ImGui::BeginTabItem(Strings::get(Key::TabMerge))) {
            active_tool_ = ActiveTool::Merge;
            render_merge_tab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(Strings::get(Key::TabPageOps))) {
            active_tool_ = ActiveTool::PageOps;
            render_page_ops_tab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(Strings::get(Key::TabPermissions))) {
            active_tool_ = ActiveTool::Permissions;
            render_permissions_tab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(Strings::get(Key::TabMetadata))) {
            active_tool_ = ActiveTool::Metadata;
            render_metadata_tab();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 34.0f);
    ImGui::Separator();
    if (status_is_error_) {
        ImGui::TextColored(ImVec4(0.95f, 0.35f, 0.35f, 1.0f), "%s", status_message_.c_str());
    } else {
        ImGui::TextDisabled("%s", status_message_.c_str());
    }

    ImGui::End();
    ImGui::Render();

    int fb_w = 0, fb_h = 0;
    glfwGetFramebufferSize(window_, &fb_w, &fb_h);
    glViewport(0, 0, fb_w, fb_h);
    glClearColor(0.09f, 0.09f, 0.11f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window_);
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
        auto picked = prompt_open_pdfs(true);
        if (!picked.empty()) {
            const size_t count = picked.size();
            for (auto& p : picked) {
                merge_files_.push_back(std::move(p));
            }
            set_status(Strings::format(Key::MergeAddedFmt, count));
        }
    }

    ImGui::SameLine();
    if (ImGui::Button(Strings::get(Key::BtnClear), ImVec2(110.0f, 0.0f))) {
        merge_files_.clear();
        set_status(Strings::get(Key::StatusReady));
    }

    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 210.0f);
    ImGui::BeginDisabled(merge_files_.size() < 2);
    if (ImGui::Button(Strings::get(Key::MergeAction), ImVec2(210.0f, 0.0f))) {
        const fs::path default_out = merge_files_.front().parent_path() / utf8_to_path("merged.pdf");
        if (auto out_path = prompt_save_pdf(default_out)) {
            const auto res = pdf::Engine::merge(merge_files_, *out_path);
            if (res.ok) {
                set_status(Strings::format(Key::MergeSavedFmt, path_to_utf8(*out_path).c_str()));
            } else {
                set_status(res.error, true);
            }
        } else {
            set_status(Strings::get(Key::StatusCanceled));
        }
    }
    ImGui::EndDisabled();
}

void App::render_page_ops_tab() {
    ImGui::Spacing();
    if (ImGui::Button(Strings::get(Key::BtnSelectFile), ImVec2(140.0f, 0.0f))) {
        auto picked = prompt_open_pdfs(false);
        if (!picked.empty()) {
            page_ops_password_[0] = '\0';
            page_ops_range_[0] = '\0';
            load_page_ops_target(picked.front());
        }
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
            const auto res = pdf::Engine::extract_pages(page_ops_target_, *out_path, page_ops_range_, page_ops_password_);
            if (res.ok) {
                set_status(Strings::format(Key::PageOpsSplitSavedFmt, path_to_utf8(*out_path).c_str()));
            } else {
                set_status(res.error, true);
            }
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
            const auto res = pdf::Engine::rotate_pages(
                page_ops_target_, *out_path, page_ops_range_, kRotationAngles[rotation_index_], page_ops_password_);
            if (res.ok) {
                set_status(Strings::format(Key::PageOpsRotateSavedFmt, path_to_utf8(*out_path).c_str()));
            } else {
                set_status(res.error, true);
            }
        } else {
            set_status(Strings::get(Key::StatusCanceled));
        }
    }
}

void App::render_permissions_tab() {
    ImGui::Spacing();
    if (ImGui::Button(Strings::get(Key::BtnSelectFile), ImVec2(140.0f, 0.0f))) {
        auto picked = prompt_open_pdfs(false);
        if (!picked.empty()) {
            perm_password_[0] = '\0';
            load_permission_target(picked.front());
        }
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
            const fs::path default_out = perm_target_.parent_path() /
                                         utf8_to_path(path_to_utf8(perm_target_.stem()) + "_unlocked.pdf");
            if (auto out_path = prompt_save_pdf(default_out)) {
                const auto res = pdf::Engine::strip_restrictions(perm_target_, *out_path, perm_password_);
                if (res.ok) {
                    set_status(Strings::format(Key::PermUnlockedFmt, path_to_utf8(*out_path).c_str()));
                    load_permission_target(*out_path);
                } else {
                    set_status(res.error, true);
                }
            } else {
                set_status(Strings::get(Key::StatusCanceled));
            }
        }
    }
}

void App::render_metadata_tab() {
    ImGui::Spacing();
    if (ImGui::Button(Strings::get(Key::BtnSelectFile), ImVec2(140.0f, 0.0f))) {
        auto picked = prompt_open_pdfs(false);
        if (!picked.empty()) {
            meta_password_[0] = '\0';
            load_metadata_target(picked.front());
        }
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
        const fs::path default_out = meta_target_.parent_path() /
                                     utf8_to_path(path_to_utf8(meta_target_.stem()) + "_meta.pdf");
        if (auto out_path = prompt_save_pdf(default_out)) {
            pdf::DocumentMetadata doc_meta;
            for (const auto& row : meta_rows_) {
                if (row.key[0] != '\0') {
                    doc_meta.entries.emplace_back(row.key.data(), row.value.data());
                }
            }

            const auto res = pdf::Engine::write_metadata(meta_target_, *out_path, doc_meta, meta_password_);
            if (res.ok) {
                set_status(Strings::format(Key::MetaSavedFmt, path_to_utf8(*out_path).c_str()));
            } else {
                set_status(res.error, true);
            }
        } else {
            set_status(Strings::get(Key::StatusCanceled));
        }
    }
}

void App::load_page_ops_target(const fs::path& path) {
    page_ops_target_ = path;
    int count = 0;
    const auto res = pdf::Engine::get_page_count(page_ops_target_, count, page_ops_password_);
    if (res.ok) {
        page_ops_total_pages_ = count;
        set_status(Strings::format(Key::PageOpsSelectedFmt, path_to_utf8(page_ops_target_.filename()).c_str(), count));
    } else {
        page_ops_total_pages_ = 0;
        set_status(res.error, true);
    }
}

void App::load_permission_target(const fs::path& path) {
    perm_target_ = path;
    const auto res = pdf::Engine::inspect_permissions(perm_target_, perm_info_, perm_password_);
    perm_loaded_ = res.ok;
    if (res.ok) {
        set_status(Strings::format(Key::PermLoadedFmt, path_to_utf8(perm_target_.filename()).c_str()));
    } else {
        set_status(res.error, true);
    }
}

void App::load_metadata_target(const fs::path& path) {
    meta_target_ = path;
    pdf::DocumentMetadata meta;
    const auto res = pdf::Engine::read_metadata(meta_target_, meta, meta_password_);
    if (!res.ok) {
        set_status(res.error, true);
        return;
    }

    meta_rows_.clear();
    for (const auto& [k, v] : meta.entries) {
        EditableMetaRow row{};
        copy_to_buffer(row.key.data(), row.key.size(), k);
        copy_to_buffer(row.value.data(), row.value.size(), v);
        meta_rows_.push_back(row);
    }
    set_status(Strings::format(Key::MetaLoadedFmt, path_to_utf8(meta_target_.filename()).c_str()));
}

std::vector<fs::path> App::prompt_open_pdfs(bool allow_multiple) {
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
}

std::optional<fs::path> App::prompt_save_pdf(const fs::path& default_path) {
    auto chosen = pfd::save_file(
        Strings::get(Key::DialogSavePdfTitle),
        path_to_utf8(default_path),
        {"PDF Dosyalari (.pdf)", "*.pdf"}
    ).result();

    if (chosen.empty()) {
        return std::nullopt;
    }
    return ensure_pdf_extension(utf8_to_path(chosen));
}

void App::set_status(std::string msg, bool is_error) {
    status_message_ = std::move(msg);
    status_is_error_ = is_error;
}

void App::on_files_dropped(int count, const char** paths) {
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

} // namespace ui

#if defined(_MSC_VER)
#pragma warning(pop)
#endif
