// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "xplane-discovery.h"

#include <filesystem>

inline std::filesystem::path initial_configuration_directory(
    const std::filesystem::path & requested = {},
    const std::filesystem::path & registry_path = installer::default_install_registry_path()) {
    std::error_code error;
    if(!requested.empty() && std::filesystem::is_directory(requested, error)) {
        const auto resolved = std::filesystem::canonical(requested, error);
        if(!error) return resolved;
    }

    const auto installs = installer::inspect_xplane_installations(registry_path);
    std::filesystem::path single_conf;
    size_t valid_count = 0;
    for(const auto & item : installs) {
        if(!item.validation.valid) continue;
        ++valid_count;
        if(item.status.has_configs) single_conf = item.status.conf_dir;
    }
    if(valid_count == 1 && !single_conf.empty()) {
        error.clear();
        const auto resolved = std::filesystem::canonical(single_conf, error);
        if(!error) return resolved;
    }

    return std::filesystem::current_path();
}

inline std::filesystem::path resolve_directory_path(const std::filesystem::path & requested,
                                                   const std::filesystem::path & current) {
    if(requested.empty()) return {};
    return requested.is_absolute() ? requested : current / requested;
}
