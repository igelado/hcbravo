// SPDX-License-Identifier: LGPL-2.1-only
#include <gtest/gtest.h>
#include "profile-editor.h"
#include "conf.h"

#include <chrono>
#include <fstream>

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
