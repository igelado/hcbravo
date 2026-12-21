// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace installer {

std::string path_to_utf8(const std::filesystem::path & path);
std::filesystem::path path_from_utf8(std::string_view text);

std::string_view platform_plugin_subdir() noexcept;
std::string_view platform_xplane_executable() noexcept;

std::filesystem::path default_install_registry_path();

std::vector<std::filesystem::path> parse_install_registry_lines(std::string_view content);
std::vector<std::filesystem::path> discover_xplane_installations(
    const std::filesystem::path & registry_path = default_install_registry_path());

struct xplane_validation_result {
    bool valid = false;
    std::string reason;
};

xplane_validation_result validate_xplane_directory(const std::filesystem::path & directory);

struct plugin_status {
    bool installed = false;
    bool has_configs = false;
    std::filesystem::path plugin_binary;
    std::filesystem::path conf_dir;
};

plugin_status detect_plugin_status(const std::filesystem::path & xplane_dir);

struct detected_installation {
    std::filesystem::path path;
    xplane_validation_result validation;
    plugin_status status;
};

std::vector<detected_installation> inspect_xplane_installations(
    const std::filesystem::path & registry_path = default_install_registry_path());

} // namespace installer
