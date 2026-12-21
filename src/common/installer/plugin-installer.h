// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace installer {

enum class file_action {
    create,
    update,
    unchanged,
    preserve,
    remove,
    backup
};

struct file_change {
    file_action action;
    std::filesystem::path relative_path;
    std::string note;
};

struct install_options {
    bool overwrite_configs = false;
    bool backup_overwritten = true;
    bool dry_run = false;
    bool remove_configs = false;
};

struct install_report {
    bool ok = false;
    std::vector<file_change> changes;
    std::vector<std::string> warnings;
    std::vector<std::string> errors;

    size_t count(file_action action) const noexcept;
};

install_report install_plugin(const std::filesystem::path & xplane_dir,
                              const std::filesystem::path & payload_dir,
                              const install_options & options = {});

install_report uninstall_plugin(const std::filesystem::path & xplane_dir,
                                const std::filesystem::path & payload_dir = {},
                                const install_options & options = {});

} // namespace installer
