// SPDX-License-Identifier: LGPL-2.1-only
#include <gtest/gtest.h>
#include "directory-paths.h"

#include <chrono>
#include <fstream>

namespace {

class temp_dir {
    std::filesystem::path path_;

public:
    temp_dir() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path_ = std::filesystem::temp_directory_path() /
                ("hcbravo-dirpaths-test-" + std::to_string(stamp) + "-" +
                 std::to_string(reinterpret_cast<uintptr_t>(this)));
        std::filesystem::create_directories(path_);
    }

    ~temp_dir() {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    const std::filesystem::path & path() const noexcept { return path_; }
};

std::filesystem::path make_fake_xplane(const std::filesystem::path & root, bool with_conf) {
    std::filesystem::create_directories(root / "Resources" / "plugins");
#ifdef __APPLE__
    std::filesystem::create_directories(root / installer::platform_xplane_executable());
#else
    std::ofstream exe(root / installer::platform_xplane_executable(), std::ios::binary);
    exe << "fake";
#endif
    if(with_conf) {
        std::filesystem::create_directories(root / "Resources" / "plugins" / "hcbravo" / "conf");
    }
    return root;
}

void write_registry(const std::filesystem::path & path, const std::string & content) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << content;
}

} // namespace

TEST(DirectoryPaths, DefaultsToWorkingDirectoryWhenNoRegistry) {
    temp_dir tmp;
    const auto missing_registry = tmp.path() / "x-plane_install_12.txt";
    EXPECT_EQ(initial_configuration_directory({}, missing_registry), std::filesystem::current_path());
}

TEST(DirectoryPaths, MissingInitialDirectoryFallsBackToWorkingDirectory) {
    temp_dir tmp;
    const auto missing = std::filesystem::current_path() / "hcbravo-nonexistent-directory";
    const auto missing_registry = tmp.path() / "x-plane_install_12.txt";
    ASSERT_FALSE(std::filesystem::exists(missing));
    EXPECT_EQ(initial_configuration_directory(missing, missing_registry), std::filesystem::current_path());
}

TEST(DirectoryPaths, ExistingInitialDirectoryIsResolved) {
    temp_dir tmp;
    const auto missing_registry = tmp.path() / "x-plane_install_12.txt";
    EXPECT_EQ(initial_configuration_directory(".", missing_registry), std::filesystem::canonical("."));
}

TEST(DirectoryPaths, SingleAutoDetectedXPlaneConfIsSelected) {
    temp_dir tmp;
    const auto xp = make_fake_xplane(tmp.path() / "xp", true);
    const auto registry = tmp.path() / "x-plane_install_12.txt";
    write_registry(registry, installer::path_to_utf8(xp) + "\n");

    const auto expected = std::filesystem::canonical(xp / "Resources" / "plugins" / "hcbravo" / "conf");
    EXPECT_EQ(initial_configuration_directory({}, registry), expected);
    // Explicit override still wins.
    EXPECT_EQ(initial_configuration_directory(".", registry), std::filesystem::canonical("."));
}

TEST(DirectoryPaths, MultipleOrUnconfiguredXPlaneInstallsFallBackToWorkingDirectory) {
    temp_dir tmp;
    const auto xp_no_conf = make_fake_xplane(tmp.path() / "xp-noconf", false);
    const auto registry = tmp.path() / "x-plane_install_12.txt";
    write_registry(registry, installer::path_to_utf8(xp_no_conf) + "\n");
    EXPECT_EQ(initial_configuration_directory({}, registry), std::filesystem::current_path());

    const auto xp1 = make_fake_xplane(tmp.path() / "xp1", true);
    const auto xp2 = make_fake_xplane(tmp.path() / "xp2", true);
    write_registry(registry, installer::path_to_utf8(xp1) + "\n" + installer::path_to_utf8(xp2) + "\n");
    EXPECT_EQ(initial_configuration_directory({}, registry), std::filesystem::current_path());
}

TEST(DirectoryPaths, RelativeNavigationUsesDisplayedDirectory) {
    const auto current = std::filesystem::canonical(std::filesystem::temp_directory_path());
    EXPECT_EQ(std::filesystem::canonical(resolve_directory_path("..", current)),
              std::filesystem::canonical(current.parent_path()));
    EXPECT_EQ(resolve_directory_path("child/../..", current), current / "child/../..");
    EXPECT_EQ(resolve_directory_path(current, std::filesystem::current_path()), current);
    EXPECT_TRUE(resolve_directory_path({}, current).empty());
}
