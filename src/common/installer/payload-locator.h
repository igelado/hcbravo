// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include <filesystem>
#include <string>

namespace installer {

struct payload_location {
    std::filesystem::path path;
    std::string error;

    bool valid() const noexcept { return !path.empty() && error.empty(); }
};

std::filesystem::path current_executable_directory();

// Returns an empty string if valid, or a descriptive error explaining what is missing.
std::string validate_payload_directory(const std::filesystem::path & directory);

payload_location locate_payload(
    const std::filesystem::path & explicit_dir = {},
    const std::filesystem::path & exe_dir = current_executable_directory());

} // namespace installer
