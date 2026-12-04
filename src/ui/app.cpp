// Author: fsb3rke
// 04/12/2026

#include "ui/app.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace fs = std::filesystem;

namespace {

bool has_pdf_extension(const fs::path& p) {
    auto ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext == ".pdf";
}

void copy_to_buffer(char* dst, size_t dst_size, const std::string& src) {
    if (dst_size == 0) return;
    std::snprintf(dst, dst_size, "%s", src.c_str());
}

void draw_permission_row(const char* label, bool allowed) {
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::TextUnformatted(label);
    ImGui::TableSetColumnIndex(1);
    if (allowed) {
        ImGui::TextColored(ImVec4(0.35f, 0.85f, 0.45f, 1.0f), "Izin Veriliyor");
    } else {
        ImGui::TextColored(ImVec4(0.95f, 0.38f, 0.38f, 1.0f), "Kisitli");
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

    ImGui_ImplGlfw_InitForOpenGL(window_, true);
    ImGui_ImplOpenGL3_Init("#version 150");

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

    if (ImGui::BeginTabBar("MainTools")) {
        if (ImGui::BeginTabItem("PDF Birlestir")) {
            active_tool_ = ActiveTool::Merge;
            render_merge_tab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Izinler & Kilit Ac")) {
            active_tool_ = ActiveTool::Permissions;
            render_permissions_tab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Metadata Duzenle")) {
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
        ImGui::TextDisabled("Birlestirilecek .pdf dosyalarini buraya surukleyin.");
    } else {
        for (size_t i = 0; i < merge_files_.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            const std::string line = std::to_string(i + 1) + ". " + merge_files_[i].filename().string();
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
    ImGui::SetNextItemWidth(280.0f);
    ImGui::InputText("Cikti Adi", merge_output_name_, sizeof(merge_output_name_));

    ImGui::SameLine();
    if (ImGui::Button("Temizle", ImVec2(100.0f, 0.0f))) {
        merge_files_.clear();
        set_status("Liste temizlendi.");
    }

    ImGui::SameLine();
    ImGui::BeginDisabled(merge_files_.size() < 2);
    if (ImGui::Button("Birlestir", ImVec2(140.0f, 0.0f))) {
        const fs::path out_path = merge_files_.front().parent_path() / merge_output_name_;
        const auto res = pdf::Engine::merge(merge_files_, out_path);
        if (res.ok) {
            set_status("Kaydedildi: " + out_path.string());
        } else {
            set_status("Hata: " + res.error, true);
        }
    }
    ImGui::EndDisabled();
}

void App::render_permissions_tab() {
    ImGui::Spacing();
    if (perm_target_.empty()) {
        ImGui::TextDisabled("Izinlerini incelemek veya kilidini acmak icin bir PDF surukleyin.");
        return;
    }

    ImGui::Text("Secili Dosya: %s", perm_target_.filename().string().c_str());
    ImGui::Spacing();

    ImGui::SetNextItemWidth(220.0f);
    ImGui::InputText("Sifre (Varsa)", perm_password_, sizeof(perm_password_), ImGuiInputTextFlags_Password);
    ImGui::SameLine();
    if (ImGui::Button("Yeniden Tara")) {
        load_permission_target(perm_target_);
    }

    ImGui::Spacing();
    if (perm_loaded_) {
        if (ImGui::BeginTable("PermTable", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg, ImVec2(520.0f, 0.0f))) {
            ImGui::TableSetupColumn("Yetki / Durum", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("Erisim", ImGuiTableColumnFlags_WidthFixed, 160.0f);
            ImGui::TableHeadersRow();

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted("Sifreleme / Kilit Koruma");
            ImGui::TableSetColumnIndex(1);
            if (perm_info_.is_encrypted) {
                ImGui::TextColored(ImVec4(0.95f, 0.70f, 0.25f, 1.0f), "Aktif");
            } else {
                ImGui::TextColored(ImVec4(0.35f, 0.85f, 0.45f, 1.0f), "Koruma Yok");
            }

            draw_permission_row("Yazdirma (Print)", perm_info_.allow_print);
            draw_permission_row("Icerik Duzenleme (Modify)", perm_info_.allow_modify);
            draw_permission_row("Ustune Cizim / Yorum / Form (Annotate)", perm_info_.allow_annotate);
            draw_permission_row("Metin ve Gorsel Kopyalama (Extract)", perm_info_.allow_extract);
            draw_permission_row("Sayfa Ekleme / Silme / Dondurme", perm_info_.allow_assemble);

            ImGui::EndTable();
        }

        ImGui::Spacing();
        if (ImGui::Button("Tum Kisitlamalari Kaldir ve Kaydet", ImVec2(280.0f, 32.0f))) {
            const fs::path out_path = perm_target_.parent_path() / (perm_target_.stem().string() + "_unlocked.pdf");
            const auto res = pdf::Engine::strip_restrictions(perm_target_, out_path, perm_password_);
            if (res.ok) {
                set_status("Kisitlamalar kaldirildi: " + out_path.string());
                load_permission_target(out_path);
            } else {
                set_status("Hata: " + res.error, true);
            }
        }
    }
}

void App::render_metadata_tab() {
    ImGui::Spacing();
    if (meta_target_.empty()) {
        ImGui::TextDisabled("Metadata bilgilerini gormek ve duzenlemek icin bir PDF surukleyin.");
        return;
    }

    ImGui::Text("Secili Dosya: %s", meta_target_.filename().string().c_str());
    ImGui::Spacing();

    ImGui::BeginChild("MetaTableRegion", ImVec2(0.0f, -120.0f), ImGuiChildFlags_Borders);
    if (ImGui::BeginTable("MetadataTable", 3, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Alan (Key)", ImGuiTableColumnFlags_WidthFixed, 170.0f);
        ImGui::TableSetupColumn("Deger (Value)", ImGuiTableColumnFlags_WidthStretch);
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
    ImGui::InputTextWithHint("##newkey", "Yeni alan adi...", new_meta_key_, sizeof(new_meta_key_));
    ImGui::SameLine();
    if (ImGui::Button("Alan Ekle") && new_meta_key_[0] != '\0') {
        EditableMetaRow row{};
        copy_to_buffer(row.key.data(), row.key.size(), new_meta_key_);
        meta_rows_.push_back(row);
        new_meta_key_[0] = '\0';
    }

    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 210.0f);
    if (ImGui::Button("Degisiklikleri Kaydet", ImVec2(210.0f, 0.0f))) {
        pdf::DocumentMetadata doc_meta;
        for (const auto& row : meta_rows_) {
            if (row.key[0] != '\0') {
                doc_meta.entries.emplace_back(row.key.data(), row.value.data());
            }
        }

        const fs::path out_path = meta_target_.parent_path() / (meta_target_.stem().string() + "_meta.pdf");
        const auto res = pdf::Engine::write_metadata(meta_target_, out_path, doc_meta, meta_password_);
        if (res.ok) {
            set_status("Metadata kaydedildi: " + out_path.string());
        } else {
            set_status("Hata: " + res.error, true);
        }
    }
}

void App::load_permission_target(const fs::path& path) {
    perm_target_ = path;
    const auto res = pdf::Engine::inspect_permissions(perm_target_, perm_info_, perm_password_);
    perm_loaded_ = res.ok;
    if (res.ok) {
        set_status("Izinler okundu: " + perm_target_.filename().string());
    } else {
        set_status(res.error, true);
    }
}

void App::load_metadata_target(const fs::path& path) {
    meta_target_ = path;
    pdf::DocumentMetadata meta;
    const auto res = pdf::Engine::read_metadata(meta_target_, meta, meta_password_);
    if (!res.ok) {
        set_status("Metadata okunamadi: " + res.error, true);
        return;
    }

    meta_rows_.clear();
    for (const auto& [k, v] : meta.entries) {
        EditableMetaRow row{};
        copy_to_buffer(row.key.data(), row.key.size(), k);
        copy_to_buffer(row.value.data(), row.value.size(), v);
        meta_rows_.push_back(row);
    }
    set_status("Metadata yuklendi: " + meta_target_.filename().string());
}

void App::set_status(std::string msg, bool is_error) {
    status_message_ = std::move(msg);
    status_is_error_ = is_error;
}

void App::on_files_dropped(int count, const char** paths) {
    std::vector<fs::path> valid_pdfs;
    for (int i = 0; i < count; ++i) {
        fs::path p(paths[i]);
        if (fs::is_regular_file(p) && has_pdf_extension(p)) {
            valid_pdfs.push_back(std::move(p));
        }
    }

    if (valid_pdfs.empty()) {
        set_status("Gecerli bir .pdf dosyasi bulunamadi.", true);
        return;
    }

    switch (active_tool_) {
        case ActiveTool::Merge:
            for (auto& p : valid_pdfs) {
                merge_files_.push_back(std::move(p));
            }
            set_status(std::to_string(valid_pdfs.size()) + " dosya birlestirme listesine eklendi.");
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
