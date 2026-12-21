// SPDX-License-Identifier: LGPL-2.1-only
#include "payload-locator.h"
#include "xplane-discovery.h"

#include <cstdlib>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#else
#include <unistd.h>
#endif

namespace installer {

namespace {

std::filesystem::path get_payload_env_override() {
#ifdef _WIN32
    const DWORD needed = GetEnvironmentVariableW(L"HCBRAVO_PAYLOAD_DIR", nullptr, 0);
    if(needed == 0) return {};
    std::wstring buffer(needed, L'\0');
    const DWORD written = GetEnvironmentVariableW(L"HCBRAVO_PAYLOAD_DIR", buffer.data(), needed);
    if(written == 0 || written >= needed) return {};
    buffer.resize(written);
    return std::filesystem::path(buffer);
#else
    const char * value = std::getenv("HCBRAVO_PAYLOAD_DIR");
    if(value == nullptr || value[0] == '\0') return {};
    return path_from_utf8(value);
#endif
}

bool contains_yaml_file(const std::filesystem::path & conf_dir) {
    std::error_code error;
    if(!std::filesystem::is_directory(conf_dir, error)) return false;
    for(const auto & entry : std::filesystem::directory_iterator(conf_dir, error)) {
        if(error) break;
        std::error_code file_error;
        if(entry.is_regular_file(file_error) && entry.path().extension() == ".yaml") {
            return true;
        }
    }
    return false;
}

std::filesystem::path canonical_or_raw(const std::filesystem::path & path) {
    std::error_code error;
    auto resolved = std::filesystem::canonical(path, error);
    return error ? path.lexically_normal() : resolved;
}

} // namespace

std::filesystem::path current_executable_directory() {
#ifdef _WIN32
    std::wstring buffer(MAX_PATH, L'\0');
    for(;;) {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(),
                                                static_cast<DWORD>(buffer.size()));
        if(length == 0) return {};
        if(length < buffer.size()) {
            buffer.resize(length);
            return canonical_or_raw(std::filesystem::path(buffer)).parent_path();
        }
        buffer.resize(buffer.size() * 2);
    }
#elif defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    if(size == 0) return {};
    std::string buffer(size, '\0');
    if(_NSGetExecutablePath(buffer.data(), &size) != 0) return {};
    return canonical_or_raw(path_from_utf8(buffer.c_str())).parent_path();
#else
    std::vector<char> buffer(1024);
    for(;;) {
        const ssize_t length = readlink("/proc/self/exe", buffer.data(), buffer.size());
        if(length < 0) return {};
        if(static_cast<size_t>(length) < buffer.size()) {
            std::string raw(buffer.data(), static_cast<size_t>(length));
            return canonical_or_raw(path_from_utf8(raw)).parent_path();
        }
        buffer.resize(buffer.size() * 2);
    }
#endif
}

std::string validate_payload_directory(const std::filesystem::path & directory) {
    if(directory.empty()) {
        return "Payload directory path is empty.";
    }
    std::error_code error;
    if(!std::filesystem::is_directory(directory, error)) {
        return "Payload directory does not exist: " + path_to_utf8(directory);
    }

    const auto plugin_dir = directory / "Resources" / "plugins" / "hcbravo";
    const auto binary = plugin_dir / platform_plugin_subdir() / "hcbravo.xpl";
    if(!std::filesystem::is_regular_file(binary, error)) {
        return "Missing plugin binary in payload: " + path_to_utf8(binary);
    }

    const auto conf_dir = plugin_dir / "conf";
    if(!contains_yaml_file(conf_dir)) {
        return "Missing aircraft configuration YAML files in payload: " + path_to_utf8(conf_dir);
    }

    for(const char * license : {"Dear-ImGui-LICENSE.txt", "Roboto-LICENSE.txt"}) {
        const auto license_path = plugin_dir / license;
        error.clear();
        if(!std::filesystem::is_regular_file(license_path, error)) {
            return "Missing license file in payload: " + path_to_utf8(license_path);
        }
    }

    return {};
}

payload_location locate_payload(
    const std::filesystem::path & explicit_dir,
    const std::filesystem::path & exe_dir) {
    if(!explicit_dir.empty()) {
        auto err = validate_payload_directory(explicit_dir);
        if(!err.empty()) return {{}, std::move(err)};
        return {canonical_or_raw(explicit_dir), {}};
    }

    if(const auto env_dir = get_payload_env_override(); !env_dir.empty()) {
        auto err = validate_payload_directory(env_dir);
        if(!err.empty()) {
            return {{}, "HCBRAVO_PAYLOAD_DIR is invalid: " + err};
        }
        return {canonical_or_raw(env_dir), {}};
    }

    std::vector<std::filesystem::path> candidates;
    if(!exe_dir.empty()) {
        candidates.push_back(exe_dir / "payload");
        candidates.push_back(exe_dir / ".." / "Resources" / "payload");
        candidates.push_back(exe_dir / ".." / "share" / "hcbravo" / "payload");
    }

    std::string searched;
    for(const auto & candidate : candidates) {
        const auto normalized = candidate.lexically_normal();
        if(validate_payload_directory(normalized).empty()) {
            return {canonical_or_raw(normalized), {}};
        }
        if(!searched.empty()) searched += ", ";
        searched += path_to_utf8(normalized);
    }

    if(searched.empty()) {
        return {{}, "Could not determine executable directory to locate bundled plugin payload. "
                    "Pass --payload-dir or set HCBRAVO_PAYLOAD_DIR."};
    }
    return {{}, "Could not locate a valid bundled plugin payload (searched: " + searched +
                "). Pass --payload-dir or set HCBRAVO_PAYLOAD_DIR."};
}

} // namespace installer
