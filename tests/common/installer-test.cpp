// SPDX-License-Identifier: LGPL-2.1-only
#include <gtest/gtest.h>

#include "payload-locator.h"
#include "plugin-installer.h"
#include "xplane-discovery.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

class temp_dir {
    std::filesystem::path path_;

public:
    temp_dir() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path_ = std::filesystem::temp_directory_path() /
                ("hcbravo-installer-test-" + std::to_string(stamp) + "-" +
                 std::to_string(reinterpret_cast<uintptr_t>(this)));
        std::filesystem::create_directories(path_);
    }

    ~temp_dir() {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    const std::filesystem::path & path() const noexcept { return path_; }
};

void write_file(const std::filesystem::path & path, std::string_view content) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(out.is_open()) << "Failed to open " << path;
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
}

std::string read_file(const std::filesystem::path & path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)),
                       std::istreambuf_iterator<char>());
}

std::filesystem::path create_fake_xplane(const std::filesystem::path & root) {
    std::filesystem::create_directories(root / "Resources" / "plugins");
#ifdef __APPLE__
    std::filesystem::create_directories(root / installer::platform_xplane_executable());
#else
    write_file(root / installer::platform_xplane_executable(), "fake xplane");
#endif
    return root;
}

std::filesystem::path create_fake_payload(const std::filesystem::path & root,
                                          std::string_view xpl_data = "xpl-v1",
                                          std::string_view yaml_data = "name: Test\n") {
    const auto plugin = root / "Resources" / "plugins" / "hcbravo";
    write_file(plugin / installer::platform_plugin_subdir() / "hcbravo.xpl", xpl_data);
    write_file(plugin / "Dear-ImGui-LICENSE.txt", "imgui-license");
    write_file(plugin / "Roboto-LICENSE.txt", "roboto-license");
    write_file(plugin / "conf" / "c172.yaml", yaml_data);
    write_file(root / "Resources" / "joystick configs" / "HoneycombBravoThrottle_Win.joy", "joy-v1");
    write_file(root / "Output" / "preferences" / "C172 - Joysticks.prf", "prf-v1");
    return root;
}

} // namespace

TEST(XPlaneDiscovery, ParsesEmptyAndWhitespaceLines) {
    EXPECT_TRUE(installer::parse_install_registry_lines("").empty());
    EXPECT_TRUE(installer::parse_install_registry_lines("   \r\n\t\n  ").empty());
}

TEST(XPlaneDiscovery, HandlesCrlfLfDuplicatesAndTrailingSlashes) {
    const std::string content =
        "\xEF\xBB\xBF"
        "  /opt/X-Plane 12/  \r\n"
        "\n"
        "/opt/X-Plane 12\n"
        "/home/user/X-Plane 12 Beta/\r\n";
    const auto entries = installer::parse_install_registry_lines(content);
    ASSERT_EQ(entries.size(), 2u);
    EXPECT_EQ(entries[0], std::filesystem::path("/opt/X-Plane 12").lexically_normal());
    EXPECT_EQ(entries[1], std::filesystem::path("/home/user/X-Plane 12 Beta").lexically_normal());
}

TEST(XPlaneDiscovery, DiscoversOnlyExistingDirectories) {
    temp_dir tmp;
    const auto xp1 = create_fake_xplane(tmp.path() / "xp1");
    const auto xp2 = create_fake_xplane(tmp.path() / "xp2");
    const auto missing = tmp.path() / "does-not-exist";
    const auto registry = tmp.path() / "x-plane_install_12.txt";

    write_file(registry,
               installer::path_to_utf8(xp1) + "\r\n" +
               installer::path_to_utf8(missing) + "\n" +
               installer::path_to_utf8(xp2) + "\n" +
               installer::path_to_utf8(xp1) + "/\r\n");

    const auto discovered = installer::discover_xplane_installations(registry);
    ASSERT_EQ(discovered.size(), 2u);
    EXPECT_EQ(discovered[0], std::filesystem::canonical(xp1));
    EXPECT_EQ(discovered[1], std::filesystem::canonical(xp2));
}

TEST(XPlaneDiscovery, ValidatesXPlaneMarkers) {
    temp_dir tmp;
    EXPECT_FALSE(installer::validate_xplane_directory("").valid);
    EXPECT_FALSE(installer::validate_xplane_directory(tmp.path() / "missing").valid);

    const auto empty_dir = tmp.path() / "empty";
    std::filesystem::create_directories(empty_dir);
    EXPECT_FALSE(installer::validate_xplane_directory(empty_dir).valid);

    const auto no_exe = tmp.path() / "no-exe";
    std::filesystem::create_directories(no_exe / "Resources" / "plugins");
    EXPECT_FALSE(installer::validate_xplane_directory(no_exe).valid);

    const auto valid_xp = create_fake_xplane(tmp.path() / "valid");
    EXPECT_TRUE(installer::validate_xplane_directory(valid_xp).valid);
}

TEST(PayloadLocator, FindsStandardRelativeLocations) {
    temp_dir tmp;
    const auto exe_dir = tmp.path() / "bin";
    std::filesystem::create_directories(exe_dir);

    EXPECT_FALSE(installer::locate_payload({}, exe_dir).valid());

    const auto linux_payload = create_fake_payload(tmp.path() / "share" / "hcbravo" / "payload");
    auto found = installer::locate_payload({}, exe_dir);
    ASSERT_TRUE(found.valid()) << found.error;
    EXPECT_EQ(found.path, std::filesystem::canonical(linux_payload));

    const auto mac_payload = create_fake_payload(tmp.path() / "Resources" / "payload");
    found = installer::locate_payload({}, exe_dir);
    ASSERT_TRUE(found.valid()) << found.error;
    EXPECT_EQ(found.path, std::filesystem::canonical(mac_payload));

    const auto win_payload = create_fake_payload(exe_dir / "payload");
    found = installer::locate_payload({}, exe_dir);
    ASSERT_TRUE(found.valid()) << found.error;
    EXPECT_EQ(found.path, std::filesystem::canonical(win_payload));
}

TEST(PayloadLocator, ExplicitInvalidDirectoryFailsWithoutFallback) {
    temp_dir tmp;
    const auto exe_dir = tmp.path() / "bin";
    create_fake_payload(exe_dir / "payload");
    const auto bad = tmp.path() / "bad-payload";
    std::filesystem::create_directories(bad);

    const auto result = installer::locate_payload(bad, exe_dir);
    EXPECT_FALSE(result.valid());
}

TEST(PluginInstaller, FreshInstallAndIdempotentReinstall) {
    temp_dir tmp;
    const auto xp = create_fake_xplane(tmp.path() / "xp");
    const auto payload = create_fake_payload(tmp.path() / "payload");

    const auto first = installer::install_plugin(xp, payload);
    ASSERT_TRUE(first.ok);
    EXPECT_EQ(first.count(installer::file_action::create), 6u);
    EXPECT_EQ(first.count(installer::file_action::update), 0u);
    EXPECT_TRUE(installer::detect_plugin_status(xp).installed);
    EXPECT_TRUE(installer::detect_plugin_status(xp).has_configs);

    const auto second = installer::install_plugin(xp, payload);
    ASSERT_TRUE(second.ok);
    EXPECT_EQ(second.count(installer::file_action::create), 0u);
    EXPECT_EQ(second.count(installer::file_action::update), 0u);
    EXPECT_EQ(second.count(installer::file_action::unchanged), 6u);
}

TEST(PluginInstaller, UpgradePreservesModifiedConfigsByDefault) {
    temp_dir tmp;
    const auto xp = create_fake_xplane(tmp.path() / "xp");
    const auto payload_v1 = create_fake_payload(tmp.path() / "payload-v1", "xpl-v1", "name: v1\n");
    const auto payload_v2 = create_fake_payload(tmp.path() / "payload-v2", "xpl-v2", "name: v2\n");

    ASSERT_TRUE(installer::install_plugin(xp, payload_v1).ok);

    const auto user_yaml = xp / "Resources" / "plugins" / "hcbravo" / "conf" / "c172.yaml";
    const auto custom_yaml = xp / "Resources" / "plugins" / "hcbravo" / "conf" / "custom.yaml";
    const auto user_prf = xp / "Output" / "preferences" / "C172 - Joysticks.prf";
    write_file(user_yaml, "name: user-edited\n");
    write_file(custom_yaml, "name: custom\n");
    write_file(user_prf, "prf-user-edited");

    const auto upgrade = installer::install_plugin(xp, payload_v2);
    ASSERT_TRUE(upgrade.ok);
    EXPECT_EQ(upgrade.count(installer::file_action::update), 1u);   // hcbravo.xpl
    EXPECT_EQ(upgrade.count(installer::file_action::preserve), 2u); // c172.yaml, C172 - Joysticks.prf
    EXPECT_EQ(read_file(xp / "Resources" / "plugins" / "hcbravo" /
                        installer::platform_plugin_subdir() / "hcbravo.xpl"), "xpl-v2");
    EXPECT_EQ(read_file(user_yaml), "name: user-edited\n");
    EXPECT_EQ(read_file(custom_yaml), "name: custom\n");
    EXPECT_EQ(read_file(user_prf), "prf-user-edited");
}

TEST(PluginInstaller, UpgradeWithOverwriteConfigsBacksUpAndLeavesCustomFiles) {
    temp_dir tmp;
    const auto xp = create_fake_xplane(tmp.path() / "xp");
    const auto payload_v1 = create_fake_payload(tmp.path() / "payload-v1", "xpl-v1", "name: v1\n");
    const auto payload_v2 = create_fake_payload(tmp.path() / "payload-v2", "xpl-v2", "name: v2\n");

    ASSERT_TRUE(installer::install_plugin(xp, payload_v1).ok);

    const auto user_yaml = xp / "Resources" / "plugins" / "hcbravo" / "conf" / "c172.yaml";
    const auto custom_yaml = xp / "Resources" / "plugins" / "hcbravo" / "conf" / "custom.yaml";
    write_file(user_yaml, "name: user-edited\n");
    write_file(custom_yaml, "name: custom\n");

    installer::install_options opts;
    opts.overwrite_configs = true;
    opts.backup_overwritten = true;
    const auto upgrade = installer::install_plugin(xp, payload_v2, opts);
    ASSERT_TRUE(upgrade.ok);
    EXPECT_EQ(read_file(user_yaml), "name: v2\n");
    EXPECT_EQ(read_file(std::filesystem::path(user_yaml).concat(".bak")), "name: user-edited\n");
    EXPECT_EQ(read_file(custom_yaml), "name: custom\n");
}

TEST(PluginInstaller, DryRunLeavesFilesystemUntouched) {
    temp_dir tmp;
    const auto xp = create_fake_xplane(tmp.path() / "xp");
    const auto payload = create_fake_payload(tmp.path() / "payload");

    installer::install_options opts;
    opts.dry_run = true;
    const auto report = installer::install_plugin(xp, payload, opts);
    ASSERT_TRUE(report.ok);
    EXPECT_EQ(report.count(installer::file_action::create), 6u);
    EXPECT_FALSE(installer::detect_plugin_status(xp).installed);
    EXPECT_FALSE(std::filesystem::exists(xp / "Resources" / "plugins" / "hcbravo"));
}

TEST(PluginInstaller, UninstallPreservesUserFilesByDefaultAndRemovesConfigsWhenRequested) {
    temp_dir tmp;
    const auto xp = create_fake_xplane(tmp.path() / "xp");
    const auto payload = create_fake_payload(tmp.path() / "payload");
    ASSERT_TRUE(installer::install_plugin(xp, payload).ok);

    const auto user_yaml = xp / "Resources" / "plugins" / "hcbravo" / "conf" / "c172.yaml";
    const auto user_prf = xp / "Output" / "preferences" / "C172 - Joysticks.prf";

    const auto removed_default = installer::uninstall_plugin(xp, payload);
    ASSERT_TRUE(removed_default.ok);
    EXPECT_FALSE(installer::detect_plugin_status(xp).installed);
    EXPECT_TRUE(std::filesystem::exists(user_yaml));
    EXPECT_TRUE(std::filesystem::exists(user_prf));

    installer::install_options opts;
    opts.remove_configs = true;
    const auto removed_all = installer::uninstall_plugin(xp, payload, opts);
    ASSERT_TRUE(removed_all.ok);
    EXPECT_FALSE(std::filesystem::exists(user_yaml));
    EXPECT_TRUE(std::filesystem::exists(user_prf));
}

TEST(PluginInstaller, UninstallRemoveConfigsDeletesYamlBackupsAndEmptyPluginDirs) {
    temp_dir tmp;
    const auto xp = create_fake_xplane(tmp.path() / "xp");
    const auto payload_v1 = create_fake_payload(tmp.path() / "payload-v1", "xpl-v1", "name: v1\n");
    const auto payload_v2 = create_fake_payload(tmp.path() / "payload-v2", "xpl-v2", "name: v2\n");

    ASSERT_TRUE(installer::install_plugin(xp, payload_v1).ok);

    const auto plugin_dir = xp / "Resources" / "plugins" / "hcbravo";
    const auto conf_dir = plugin_dir / "conf";
    const auto user_yaml = conf_dir / "c172.yaml";
    const auto backup_yaml = conf_dir / "c172.yaml.bak";
    write_file(user_yaml, "name: user-edited\n");

    installer::install_options upgrade_opts;
    upgrade_opts.overwrite_configs = true;
    upgrade_opts.backup_overwritten = true;
    ASSERT_TRUE(installer::install_plugin(xp, payload_v2, upgrade_opts).ok);
    ASSERT_TRUE(std::filesystem::exists(backup_yaml));

    installer::install_options uninstall_opts;
    uninstall_opts.remove_configs = true;
    const auto report = installer::uninstall_plugin(xp, payload_v2, uninstall_opts);
    ASSERT_TRUE(report.ok);
    EXPECT_FALSE(std::filesystem::exists(user_yaml));
    EXPECT_FALSE(std::filesystem::exists(backup_yaml));
    EXPECT_FALSE(std::filesystem::exists(conf_dir));
    EXPECT_FALSE(std::filesystem::exists(plugin_dir));
}

TEST(PluginInstaller, InstallRejectsDanglingSymlinkInDryRunAndRealMode) {
    temp_dir tmp;
    const auto xp = create_fake_xplane(tmp.path() / "xp");
    const auto payload = create_fake_payload(tmp.path() / "payload");

    const auto dest = xp / "Resources" / "plugins" / "hcbravo" /
                      installer::platform_plugin_subdir() / "hcbravo.xpl";
    std::filesystem::create_directories(dest.parent_path());

    std::error_code ec;
    std::filesystem::create_symlink(tmp.path() / "does-not-exist", dest, ec);
    if(ec) {
        GTEST_SKIP() << "create_symlink unavailable: " << ec.message();
    }

    installer::install_options dry_opts;
    dry_opts.dry_run = true;
    const auto dry_report = installer::install_plugin(xp, payload, dry_opts);
    EXPECT_FALSE(dry_report.ok);
    ASSERT_FALSE(dry_report.errors.empty());
    EXPECT_NE(dry_report.errors.front().find("not a regular file"), std::string::npos);

    const auto real_report = installer::install_plugin(xp, payload);
    EXPECT_FALSE(real_report.ok);
    ASSERT_FALSE(real_report.errors.empty());
    EXPECT_NE(real_report.errors.front().find("not a regular file"), std::string::npos);
}
