// SPDX-License-Identifier: LGPL-2.1-only
#include "xplane-discovery.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unordered_set>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace installer {

namespace {

std::string_view trim_ascii(std::string_view text) noexcept {
    while(!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) {
        text.remove_prefix(1);
    }
    while(!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
        text.remove_suffix(1);
    }
    return text;
}

std::string normalize_key(const std::filesystem::path & path) {
    auto key = path_to_utf8(path);
#ifdef _WIN32
    std::transform(key.begin(), key.end(), key.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
#endif
    return key;
}

std::filesystem::path normalize_entry_path(std::string_view line) {
    auto path = path_from_utf8(line).lexically_normal();
    // Strip trailing directory separators except for root paths (e.g. "/" or "C:\").
    while(path != path.root_path() && path.filename().empty()) {
        path = path.parent_path();
    }
    return path;
}

std::filesystem::path get_env_path(const char * name) {
#ifdef _WIN32
    std::wstring wname;
    for(const char * p = name; *p != '\0'; ++p) wname.push_back(static_cast<wchar_t>(*p));
    const DWORD needed = GetEnvironmentVariableW(wname.c_str(), nullptr, 0);
    if(needed == 0) return {};
    std::wstring buffer(needed, L'\0');
    const DWORD written = GetEnvironmentVariableW(wname.c_str(), buffer.data(), needed);
    if(written == 0 || written >= needed) return {};
    buffer.resize(written);
    return std::filesystem::path(buffer);
#else
    const char * value = std::getenv(name);
    if(value == nullptr || value[0] == '\0') return {};
    return path_from_utf8(value);
#endif
}

} // namespace

std::string path_to_utf8(const std::filesystem::path & path) {
    const auto text = path.u8string();
    return std::string(reinterpret_cast<const char *>(text.data()), text.size());
}

std::filesystem::path path_from_utf8(std::string_view text) {
    return std::filesystem::path(std::u8string_view(
        reinterpret_cast<const char8_t *>(text.data()), text.size()));
}

std::string_view platform_plugin_subdir() noexcept {
#ifdef _WIN32
    return "win_x64";
#elif defined(__APPLE__)
    return "mac_x64";
#else
    return "lin_x64";
#endif
}

std::string_view platform_xplane_executable() noexcept {
#ifdef _WIN32
    return "X-Plane.exe";
#elif defined(__APPLE__)
    return "X-Plane.app";
#else
    return "X-Plane-x86_64";
#endif
}

std::filesystem::path default_install_registry_path() {
#ifdef _WIN32
    const auto local_app_data = get_env_path("LOCALAPPDATA");
    if(local_app_data.empty()) return {};
    return local_app_data / "x-plane_install_12.txt";
#elif defined(__APPLE__)
    const auto home = get_env_path("HOME");
    if(home.empty()) return {};
    return home / "Library" / "Preferences" / "x-plane_install_12.txt";
#else
    const auto home = get_env_path("HOME");
    if(home.empty()) return {};
    return home / ".x-plane" / "x-plane_install_12.txt";
#endif
}

std::vector<std::filesystem::path> parse_install_registry_lines(std::string_view content) {
    if(content.size() >= 3 &&
       static_cast<unsigned char>(content[0]) == 0xEF &&
       static_cast<unsigned char>(content[1]) == 0xBB &&
       static_cast<unsigned char>(content[2]) == 0xBF) {
        content.remove_prefix(3);
    }

    std::vector<std::filesystem::path> result;
    std::unordered_set<std::string> seen;

    size_t pos = 0;
    while(pos < content.size()) {
        size_t end = content.find_first_of("\r\n", pos);
        if(end == std::string_view::npos) end = content.size();
        const auto trimmed = trim_ascii(content.substr(pos, end - pos));
        pos = end;
        if(pos < content.size() && content[pos] == '\r') ++pos;
        if(pos < content.size() && content[pos] == '\n') ++pos;

        if(trimmed.empty()) continue;
        auto normalized = normalize_entry_path(trimmed);
        if(normalized.empty()) continue;
        const auto key = normalize_key(normalized);
        if(seen.insert(key).second) {
            result.push_back(std::move(normalized));
        }
    }
    return result;
}

std::vector<std::filesystem::path> discover_xplane_installations(
    const std::filesystem::path & registry_path) {
    if(registry_path.empty()) return {};
    std::ifstream file(registry_path, std::ios::binary);
    if(!file) return {};

    std::ostringstream buffer;
    buffer << file.rdbuf();
    const auto entries = parse_install_registry_lines(buffer.str());

    std::vector<std::filesystem::path> existing;
    std::unordered_set<std::string> seen;
    for(const auto & entry : entries) {
        std::error_code error;
        if(!std::filesystem::is_directory(entry, error)) continue;
        auto resolved = std::filesystem::weakly_canonical(entry, error);
        if(error) resolved = entry;
        while(resolved != resolved.root_path() && resolved.filename().empty()) {
            resolved = resolved.parent_path();
        }
        const auto key = normalize_key(resolved);
        if(seen.insert(key).second) {
            existing.push_back(std::move(resolved));
        }
    }
    return existing;
}

xplane_validation_result validate_xplane_directory(const std::filesystem::path & directory) {
    if(directory.empty()) {
        return {false, "X-Plane directory path is empty."};
    }

    std::error_code error;
    if(!std::filesystem::exists(directory, error)) {
        return {false, "Directory does not exist: " + path_to_utf8(directory)};
    }
    if(!std::filesystem::is_directory(directory, error)) {
        return {false, "Path is not a directory: " + path_to_utf8(directory)};
    }

    const auto plugins_dir = directory / "Resources" / "plugins";
    if(!std::filesystem::is_directory(plugins_dir, error)) {
        return {false, "Missing 'Resources/plugins' directory inside " + path_to_utf8(directory) +
                           ". Select the top-level X-Plane 12 folder."};
    }

    const auto executable = directory / platform_xplane_executable();
#ifdef __APPLE__
    const bool has_executable = std::filesystem::is_directory(executable, error);
#else
    const bool has_executable = std::filesystem::is_regular_file(executable, error);
#endif
    if(!has_executable) {
        return {false, std::string("Missing '") + std::string(platform_xplane_executable()) +
                           "' in " + path_to_utf8(directory) +
                           ". Select the top-level X-Plane 12 folder."};
    }

    return {true, {}};
}

plugin_status detect_plugin_status(const std::filesystem::path & xplane_dir) {
    plugin_status status;
    const auto plugin_root = xplane_dir / "Resources" / "plugins" / "hcbravo";
    status.plugin_binary = plugin_root / platform_plugin_subdir() / "hcbravo.xpl";
    status.conf_dir = plugin_root / "conf";

    std::error_code error;
    status.installed = std::filesystem::is_regular_file(status.plugin_binary, error);
    error.clear();
    status.has_configs = std::filesystem::is_directory(status.conf_dir, error);
    return status;
}

std::vector<detected_installation> inspect_xplane_installations(
    const std::filesystem::path & registry_path) {
    std::vector<detected_installation> installations;
    for(auto & path : discover_xplane_installations(registry_path)) {
        auto validation = validate_xplane_directory(path);
        auto status = detect_plugin_status(path);
        installations.push_back({std::move(path), std::move(validation), std::move(status)});
    }
    return installations;
}

} // namespace installer
