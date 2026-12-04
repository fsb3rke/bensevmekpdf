// Author: fsb3rke
// 04/12/2026

#include "ui/app.hpp"
#include "core/pdf_engine.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <utility>

namespace fs = std::filesystem;

namespace {

bool has_pdf_extension(const fs::path& p) {
    auto ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext == ".pdf";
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

    window_ = glfwCreateWindow(920, 620, "BenSevmekPDF", nullptr, nullptr);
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
    render_merge_view();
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

void App::render_merge_view() {
    ImGui::TextUnformatted("PDF Birlestirici");
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::BeginChild("FileQueue", ImVec2(0.0f, -105.0f), ImGuiChildFlags_Borders);
    if (files_.empty()) {
        ImGui::TextDisabled("Liste bos. .pdf dosyalarini bu alana birakin.");
    } else {
        for (size_t i = 0; i < files_.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));

            const std::string label = std::to_string(i + 1) + ". " + files_[i].filename().string();
            ImGui::TextUnformatted(label.c_str());

            ImGui::SameLine(ImGui::GetContentRegionAvail().x - 135.0f);
            if (ImGui::SmallButton("^") && i > 0) {
                std::swap(files_[i], files_[i - 1]);
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("v") && i + 1 < files_.size()) {
                std::swap(files_[i], files_[i + 1]);
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("X")) {
                files_.erase(files_.begin() + static_cast<std::ptrdiff_t>(i));
                ImGui::PopID();
                break;
            }

            ImGui::PopID();
        }
    }
    ImGui::EndChild();

    ImGui::Spacing();
    ImGui::SetNextItemWidth(280.0f);
    ImGui::InputText("Cikti Adi", output_filename_, sizeof(output_filename_));

    ImGui::SameLine();
    if (ImGui::Button("Temizle", ImVec2(100.0f, 0.0f))) {
        files_.clear();
        status_message_ = "Liste temizlendi.";
        status_is_error_ = false;
    }

    ImGui::SameLine();
    ImGui::BeginDisabled(files_.size() < 2);
    if (ImGui::Button("Birlestir", ImVec2(140.0f, 0.0f))) {
        const fs::path out_path = files_.front().parent_path() / output_filename_;
        const auto res = pdf::Engine::merge(files_, out_path);

        status_is_error_ = !res.ok;
        status_message_ = res.ok
            ? "Kaydedildi: " + out_path.string()
            : "Hata: " + res.error;
    }
    ImGui::EndDisabled();

    ImGui::Spacing();
    if (status_is_error_) {
        ImGui::TextColored(ImVec4(0.95f, 0.35f, 0.35f, 1.0f), "%s", status_message_.c_str());
    } else {
        ImGui::TextDisabled("%s", status_message_.c_str());
    }
}

void App::on_files_dropped(int count, const char** paths) {
    size_t added = 0;
    for (int i = 0; i < count; ++i) {
        fs::path p(paths[i]);
        if (fs::is_regular_file(p) && has_pdf_extension(p)) {
            files_.push_back(std::move(p));
            ++added;
        }
    }

    if (added > 0) {
        status_is_error_ = false;
        status_message_ = std::to_string(added) + " dosya eklendi.";
    } else {
        status_is_error_ = true;
        status_message_ = "Gecerli bir .pdf dosyasi bulunamadi.";
    }
}

void App::drop_callback(GLFWwindow* window, int count, const char** paths) {
    if (auto* app = static_cast<App*>(glfwGetWindowUserPointer(window))) {
        app->on_files_dropped(count, paths);
    }
}

} // namespace ui
