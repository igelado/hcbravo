// SPDX-License-Identifier: LGPL-2.1-only
#include <algorithm>
#include <chrono>
#include <future>
#include <iostream>
#include <string_view>

#include <GLFW/glfw3.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif
#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>

#include "dataref-catalog.h"
#include "profile-editor.h"
#include "directory-selector.h"
#include "directory-paths.h"
#include "hcbravo-version.h"
#include "plugin-installer-dialog.h"

int main(int argc, char ** argv) {
    if(argc == 2 && std::string_view(argv[1]) == "--help") {
        std::cout << "Usage: hcbravo-profile-editor [--profiles-dir DIRECTORY] [--version]\n";
        return 0;
    }
    if(argc == 2 && std::string_view(argv[1]) == "--version") {
        std::cout << "hcbravo-profile-editor " << HCBRAVO_VERSION << '\n';
        return 0;
    }
    if(argc != 1 && (argc != 3 || std::string_view(argv[1]) != "--profiles-dir")) {
        std::cerr << "Usage: hcbravo-profile-editor [--profiles-dir DIRECTORY] [--version]\n";
        return 2;
    }
    profile_editor editor(initial_configuration_directory(
        argc == 3 ? editor_path_from_utf8(argv[2]) : std::filesystem::path{}));
    directory_selector directories(editor);
    plugin_installer_dialog installer_dialog;

    glfwSetErrorCallback([](int, const char * error) { std::cerr << "GLFW: " << error << '\n'; });
    if(!glfwInit()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    int width = profile_editor::initial_width;
    int height = profile_editor::initial_height;
    if(auto * monitor = glfwGetPrimaryMonitor()) {
        int available_width, available_height;
        glfwGetMonitorWorkarea(monitor, nullptr, nullptr, &available_width, &available_height);
        width = std::min(width, std::max(1, available_width - 40));
        height = std::min(height, std::max(1, available_height - 40));
    }
    auto * window = glfwCreateWindow(width, height, "HCBravo Aircraft Profile Editor", nullptr, nullptr);
    if(window == nullptr) {
        glfwTerminate();
        return 1;
    }
#ifdef _WIN32
    if(HWND hwnd = glfwGetWin32Window(window)) {
        HINSTANCE instance = GetModuleHandleW(nullptr);
        if(HANDLE big = LoadImageW(instance, MAKEINTRESOURCEW(101), IMAGE_ICON,
                                   GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR)) {
            SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(big));
        }
        if(HANDLE small = LoadImageW(instance, MAKEINTRESOURCEW(101), IMAGE_ICON,
                                     GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR)) {
            SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(small));
        }
    }
#endif
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    editor.load_fonts();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 150");

    dataref_catalog_runtime catalog_runtime;
    std::stop_source cancel_catalog;
    std::future<std::unordered_set<std::string>> catalog;
    std::string lookup_status = "Online DataRef lookup unavailable.";
    if(catalog_runtime.initialized()) {
        catalog = std::async(std::launch::async, download_dataref_catalog, cancel_catalog.get_token());
        lookup_status = "Loading the public X-Plane DataRef catalog...";
    }
    for(;;) {
        glfwPollEvents();
        if(glfwWindowShouldClose(window)) {
            if(!editor.has_unsaved_changes()) break;
            glfwSetWindowShouldClose(window, GLFW_FALSE);
            editor.request_close();
        }
        if(catalog.valid() && catalog.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            try {
                editor.set_dataref_lookup([paths = catalog.get()](const char * path) {
                    return paths.contains(path);
                }, "the public X-Plane catalog", false);
                lookup_status = "Checking the public X-Plane catalog. Custom DataRefs may be absent.";
            }
            catch(const std::exception & error) {
                lookup_status = std::string("Online DataRef lookup unavailable. ") + error.what();
            }
        }
        int fb_width, fb_height;
        glfwGetFramebufferSize(window, &fb_width, &fb_height);
        if(fb_width == 0 || fb_height == 0) {
            glfwWaitEventsTimeout(0.1);
            continue;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        const bool close_editor = editor.draw({}, lookup_status.c_str(), [&] {
            directories.draw(editor);
            if(installer_dialog.draw(editor, [&] { directories.sync(editor); })) {
                directories.sync(editor);
            }
        });
        ImGui::Render();
        if(close_editor) break;

        glViewport(0, 0, fb_width, fb_height);
        glClearColor(0.08f, 0.08f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    cancel_catalog.request_stop();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
}
