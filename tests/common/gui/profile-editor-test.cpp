// SPDX-License-Identifier: LGPL-2.1-only
#include <gtest/gtest.h>
#include "profile-editor.h"
#include "conf.h"

#include <chrono>
#include <cstring>
#include <fstream>
#include <imgui.h>
#include <imgui_internal.h>

namespace {
struct directory_fixture {
    std::filesystem::path root = std::filesystem::temp_directory_path() /
        ("hcbravo-editor-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::path first = root / "first", second = root / "second";
    directory_fixture() {
        std::filesystem::create_directories(first);
        std::filesystem::create_directory(second);
        std::ofstream(second / "profile.yaml") <<
            "name: Test\naircrafts: [Test]\nmodels: [TEST]\nsystem: {volts: sim/test/volts}\n";
    }
    ~directory_fixture() {
        std::error_code ignored;
        std::filesystem::remove(second / "profile.yaml", ignored);
        std::filesystem::remove(first, ignored);
        std::filesystem::remove(second, ignored);
        std::filesystem::remove(root, ignored);
    }
};
}

TEST(ProfileEditorDirectory, SwitchesToSelectedDirectoryAndAcceptsEmptyDirectories) {
    directory_fixture paths;
    profile_editor editor(paths.first);
    EXPECT_NO_THROW(editor.set_directory(paths.second));
    EXPECT_EQ(editor.directory(), std::filesystem::canonical(paths.second));
    EXPECT_NO_THROW(editor.set_directory(paths.first));
    EXPECT_EQ(editor.directory(), std::filesystem::canonical(paths.first));
}

TEST(ProfileEditorDirectory, InvalidSelectionKeepsCurrentDirectory) {
    directory_fixture paths;
    profile_editor editor(paths.first);
    EXPECT_THROW(editor.set_directory(paths.root / "missing"), std::exception);
    EXPECT_EQ(editor.directory(), paths.first);
    EXPECT_THROW(editor.set_directory(paths.second / "profile.yaml"), std::exception);
    EXPECT_EQ(editor.directory(), paths.first);
    EXPECT_THROW(editor.set_directory({}), std::exception);
    EXPECT_EQ(editor.directory(), paths.first);
}

TEST(ProfileEditorDirectory, SkipsNonRegularEntriesAndHandlesUnicodePaths) {
    directory_fixture paths;
    const auto unicode_dir = paths.root / editor_path_from_utf8("caf\xc3\xa9");
    const auto unicode_file = unicode_dir / editor_path_from_utf8("pr\xc3\xb6" "file.yaml");
    const auto subdir_yaml = unicode_dir / "folder.yaml";
    const auto broken_link = unicode_dir / "broken.yaml";
    std::filesystem::create_directory(unicode_dir);
    std::filesystem::create_directory(subdir_yaml);
    {
        std::ofstream(unicode_file) <<
            "name: Test\naircrafts: [Test]\nmodels: [TEST]\nsystem: {volts: sim/test/volts}\n";
    }
    std::error_code link_error;
    std::filesystem::create_symlink(paths.root / "missing-target.yaml", broken_link, link_error);

    profile_editor editor(paths.first);
    EXPECT_NO_THROW(editor.set_directory(unicode_dir));
    EXPECT_EQ(editor.directory(), std::filesystem::canonical(unicode_dir));
    EXPECT_EQ(editor_path_from_utf8(editor_path_utf8(unicode_file)).filename(), unicode_file.filename());
    EXPECT_TRUE(conf::configuration::read_file(unicode_file).has_value());

    std::error_code ignored;
    std::filesystem::remove(broken_link, ignored);
    std::filesystem::remove(subdir_yaml, ignored);
    std::filesystem::remove(unicode_file, ignored);
    std::filesystem::remove(unicode_dir, ignored);
}

namespace {

struct imgui_context_guard {
    ImGuiContext * context = ImGui::CreateContext();
    imgui_context_guard() {
        auto & io = ImGui::GetIO();
        io.DisplaySize = ImVec2(1000.0f, 800.0f);
        io.DeltaTime = 1.0f / 60.0f;
        io.IniFilename = nullptr;
        unsigned char * pixels = nullptr;
        int width = 0, height = 0;
        io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    }
    ~imgui_context_guard() { ImGui::DestroyContext(context); }
};

bool run_frame(profile_editor & editor) {
    ImGui::NewFrame();
    const bool closed = editor.draw();
    ImGui::Render();
    return closed;
}

bool click_at(profile_editor & editor, ImVec2 pos) {
    auto & io = ImGui::GetIO();
    io.AddMousePosEvent(pos.x, pos.y);
    run_frame(editor);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    run_frame(editor);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    return run_frame(editor);
}

ImGuiWindow * find_window_containing(const char * needle) {
    for(auto * window : ImGui::GetCurrentContext()->Windows) {
        if(std::strstr(window->Name, needle) != nullptr) return window;
    }
    return nullptr;
}

ImVec2 discard_modal_button_center(const ImGuiWindow & modal, bool cancel) {
    const auto & style = ImGui::GetStyle();
    const float discard_width =
        ImGui::CalcTextSize("Discard changes").x + 2.0f * style.FramePadding.x;
    const float cancel_width =
        ImGui::CalcTextSize("Cancel").x + 2.0f * style.FramePadding.x;
    const float x = cancel
        ? modal.Pos.x + style.WindowPadding.x + discard_width + style.ItemSpacing.x + cancel_width * 0.5f
        : modal.Pos.x + style.WindowPadding.x + discard_width * 0.5f;
    const float y = modal.Pos.y + modal.Size.y - style.WindowPadding.y - ImGui::GetFrameHeight() * 0.5f;
    return ImVec2(x, y);
}

void open_and_dirty_profile(profile_editor & editor, const std::filesystem::path & directory) {
    ASSERT_TRUE(editor.request_set_directory(directory));
    // Populate profile list and layout child windows.
    ASSERT_FALSE(run_frame(editor));
    ASSERT_FALSE(run_frame(editor));

    auto * list = find_window_containing("Profile list");
    ASSERT_NE(list, nullptr);
    const auto & style = ImGui::GetStyle();
    const ImVec2 first_card(
        list->Pos.x + list->Size.x * 0.5f,
        list->Pos.y + style.WindowPadding.y + ImGui::GetFrameHeight() + style.ItemSpacing.y + 12.0f);
    ASSERT_FALSE(click_at(editor, first_card));
    ASSERT_FALSE(editor.has_unsaved_changes());

    auto * details = find_window_containing("Profile details");
    ASSERT_NE(details, nullptr);
    const ImVec2 name_input(
        details->Pos.x + style.WindowPadding.x + 24.0f,
        details->Pos.y + style.WindowPadding.y + ImGui::GetTextLineHeightWithSpacing() +
            ImGui::GetFrameHeight() * 0.5f);
    ASSERT_FALSE(click_at(editor, name_input));
    ImGui::GetIO().AddInputCharactersUTF8("X");
    ASSERT_FALSE(run_frame(editor));
    ASSERT_TRUE(editor.has_unsaved_changes());
}

} // namespace

TEST(ProfileEditorUnsavedGuard, RequestSetDirectorySwitchesImmediatelyWhenCleanAndValidates) {
    directory_fixture paths;
    profile_editor editor(paths.first);
    int callback_calls = 0;

    EXPECT_TRUE(editor.request_set_directory(paths.second, [&] { ++callback_calls; }));
    EXPECT_EQ(editor.directory(), std::filesystem::canonical(paths.second));
    EXPECT_EQ(callback_calls, 1);

    EXPECT_TRUE(editor.request_set_directory(paths.second, [&] { ++callback_calls; }));
    EXPECT_EQ(callback_calls, 1);

    EXPECT_THROW(editor.request_set_directory(paths.root / "missing", [&] { ++callback_calls; }),
                 std::exception);
    EXPECT_THROW(editor.request_set_directory(paths.second / "profile.yaml", [&] { ++callback_calls; }),
                 std::exception);
    EXPECT_THROW(editor.request_set_directory({}, [&] { ++callback_calls; }),
                 std::exception);
    EXPECT_EQ(editor.directory(), std::filesystem::canonical(paths.second));
    EXPECT_EQ(callback_calls, 1);
}

TEST(ProfileEditorUnsavedGuard, RequestCloseWhenCleanReturnsTrue) {
    imgui_context_guard imgui;
    directory_fixture paths;
    profile_editor editor(paths.first);

    editor.request_close();
    EXPECT_TRUE(run_frame(editor));
}

TEST(ProfileEditorUnsavedGuard, RequestCloseWaitsForDiscardConfirmation) {
    imgui_context_guard imgui;
    directory_fixture paths;
    profile_editor editor(paths.second);
    open_and_dirty_profile(editor, paths.second);

    editor.request_close();
    EXPECT_FALSE(run_frame(editor));
    EXPECT_FALSE(run_frame(editor));
    auto * modal = find_window_containing("Discard unsaved changes?");
    ASSERT_NE(modal, nullptr);
    EXPECT_TRUE(modal->WasActive);

    // Cancel keeps the editor open and preserves unsaved changes.
    EXPECT_FALSE(click_at(editor, discard_modal_button_center(*modal, true)));
    EXPECT_TRUE(editor.has_unsaved_changes());
    EXPECT_FALSE(run_frame(editor));

    // Confirming discard returns true on that frame.
    editor.request_close();
    EXPECT_FALSE(run_frame(editor));
    EXPECT_FALSE(run_frame(editor));
    modal = find_window_containing("Discard unsaved changes?");
    ASSERT_NE(modal, nullptr);
    EXPECT_TRUE(modal->WasActive);
    EXPECT_TRUE(click_at(editor, discard_modal_button_center(*modal, false)));
}

TEST(ProfileEditorUnsavedGuard, RequestSetDirectoryWaitsForDiscardConfirmation) {
    imgui_context_guard imgui;
    directory_fixture paths;
    profile_editor editor(paths.second);
    open_and_dirty_profile(editor, paths.second);

    const auto second_dir = std::filesystem::canonical(paths.second);
    int callback_calls = 0;
    EXPECT_THROW(editor.request_set_directory(paths.root / "missing", [&] { ++callback_calls; }),
                 std::exception);
    EXPECT_EQ(editor.directory(), second_dir);
    EXPECT_EQ(callback_calls, 0);

    // Selecting the current directory succeeds without a modal.
    EXPECT_TRUE(editor.request_set_directory(paths.second, [&] { ++callback_calls; }));
    EXPECT_EQ(callback_calls, 0);

    // Switching directories while dirty queues the discard modal.
    EXPECT_FALSE(editor.request_set_directory(paths.first, [&] { ++callback_calls; }));
    EXPECT_EQ(editor.directory(), second_dir);
    EXPECT_EQ(callback_calls, 0);
    EXPECT_FALSE(run_frame(editor));
    EXPECT_FALSE(run_frame(editor));
    auto * modal = find_window_containing("Discard unsaved changes?");
    ASSERT_NE(modal, nullptr);
    EXPECT_TRUE(modal->WasActive);

    // Cancel leaves directory and unsaved edits intact.
    EXPECT_FALSE(click_at(editor, discard_modal_button_center(*modal, true)));
    EXPECT_EQ(editor.directory(), second_dir);
    EXPECT_EQ(callback_calls, 0);
    EXPECT_TRUE(editor.has_unsaved_changes());

    // Confirming discard switches directory and invokes the callback.
    EXPECT_FALSE(editor.request_set_directory(paths.first, [&] { ++callback_calls; }));
    EXPECT_FALSE(run_frame(editor));
    EXPECT_FALSE(run_frame(editor));
    modal = find_window_containing("Discard unsaved changes?");
    ASSERT_NE(modal, nullptr);
    EXPECT_TRUE(modal->WasActive);
    EXPECT_FALSE(click_at(editor, discard_modal_button_center(*modal, false)));
    EXPECT_EQ(editor.directory(), std::filesystem::canonical(paths.first));
    EXPECT_EQ(callback_calls, 1);
    EXPECT_FALSE(editor.has_unsaved_changes());
}

TEST(ProfileEditorUnsavedGuard, RequestCloseReplacesPendingDirectorySwitch) {
    imgui_context_guard imgui;
    directory_fixture paths;
    profile_editor editor(paths.second);
    open_and_dirty_profile(editor, paths.second);

    int callback_calls = 0;
    EXPECT_FALSE(editor.request_set_directory(paths.first, [&] { ++callback_calls; }));
    editor.request_close();
    EXPECT_FALSE(run_frame(editor));
    EXPECT_FALSE(run_frame(editor));
    auto * modal = find_window_containing("Discard unsaved changes?");
    ASSERT_NE(modal, nullptr);
    EXPECT_TRUE(modal->WasActive);

    EXPECT_TRUE(click_at(editor, discard_modal_button_center(*modal, false)));
    EXPECT_EQ(editor.directory(), std::filesystem::canonical(paths.second));
    EXPECT_EQ(callback_calls, 0);
}
