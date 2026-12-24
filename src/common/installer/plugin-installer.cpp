// SPDX-License-Identifier: LGPL-2.1-only
#include "plugin-installer.h"
#include "payload-locator.h"
#include "xplane-discovery.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <fstream>
#include <iterator>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace installer {

namespace {

constexpr std::array<const char *, 7> k_default_joystick_configs = {
    "HoneycombBravoThrottleQuadrant_Co2Throttle.png",
    "HoneycombBravoThrottleQuadrant_CoThrottle.png",
    "HoneycombBravoThrottleQuadrant_GAThrottle.png",
    "HoneycombBravoThrottleQuadrant_Switches.png",
    "HoneycombBravoThrottle_Linux.joy",
    "HoneycombBravoThrottle_Mac.joy",
    "HoneycombBravoThrottle_Win.joy",
};

constexpr std::array<const char *, 2> k_license_files = {
    "Dear-ImGui-LICENSE.txt",
    "Roboto-LICENSE.txt",
};

bool files_identical(const std::filesystem::path & a, const std::filesystem::path & b) {
    std::error_code error;
    const auto size_a = std::filesystem::file_size(a, error);
    if(error) return false;
    const auto size_b = std::filesystem::file_size(b, error);
    if(error || size_a != size_b) return false;

    std::ifstream fa(a, std::ios::binary);
    std::ifstream fb(b, std::ios::binary);
    if(!fa || !fb) return false;

    std::array<char, 16384> buf_a{};
    std::array<char, 16384> buf_b{};
    while(fa && fb) {
        fa.read(buf_a.data(), static_cast<std::streamsize>(buf_a.size()));
        fb.read(buf_b.data(), static_cast<std::streamsize>(buf_b.size()));
        const auto read_a = fa.gcount();
        const auto read_b = fb.gcount();
        if(read_a != read_b) return false;
        if(read_a > 0 && !std::equal(buf_a.begin(), buf_a.begin() + read_a, buf_b.begin())) {
            return false;
        }
    }
    return fa.eof() && fb.eof();
}

bool is_locked_error(const std::error_code & error) noexcept {
#ifdef _WIN32
    if(error.category() == std::system_category()) {
        const int code = error.value();
        return code == ERROR_SHARING_VIOLATION || code == ERROR_LOCK_VIOLATION;
    }
    return error == std::errc::device_or_resource_busy;
#else
    return error == std::errc::device_or_resource_busy ||
           error == std::errc::text_file_busy;
#endif
}

bool is_permission_error(const std::error_code & error) noexcept {
#ifdef _WIN32
    if(error.category() == std::system_category() && error.value() == ERROR_ACCESS_DENIED) {
        return true;
    }
#endif
    return error == std::errc::permission_denied ||
           error == std::errc::operation_not_permitted;
}

std::string format_fs_error(const std::string & operation,
                            const std::filesystem::path & path,
                            const std::error_code & error) {
    const bool is_xpl = path.extension() == ".xpl";
    if(is_locked_error(error)) {
        if(is_xpl) {
            return "Cannot " + operation + " '" + path_to_utf8(path) +
                   "': file is locked or in use. Close X-Plane and try again.";
        }
        return "Cannot " + operation + " '" + path_to_utf8(path) +
               "': file is locked or in use by another process.";
    }
    if(is_permission_error(error)) {
        if(is_xpl) {
            return "Cannot " + operation + " '" + path_to_utf8(path) +
                   "': permission denied (if X-Plane is running, close it first, or check folder permissions).";
        }
        return "Cannot " + operation + " '" + path_to_utf8(path) +
               "': permission denied. Check folder permissions.";
    }
    return "Cannot " + operation + " '" + path_to_utf8(path) + "': " + error.message();
}

struct planned_copy {
    std::filesystem::path relative;
    bool user_mutable = false;
};

std::vector<planned_copy> collect_payload_files(const std::filesystem::path & payload_dir) {
    std::vector<planned_copy> files;
    const auto plugin_rel = std::filesystem::path("Resources") / "plugins" / "hcbravo";

    files.push_back({plugin_rel / platform_plugin_subdir() / "hcbravo.xpl", false});
    for(const char * license : k_license_files) {
        files.push_back({plugin_rel / license, false});
    }

    std::error_code error;
    const auto joy_rel = std::filesystem::path("Resources") / "joystick configs";
    const auto joy_dir = payload_dir / joy_rel;
    if(std::filesystem::is_directory(joy_dir, error)) {
        std::vector<std::filesystem::path> joy_files;
        for(const auto & entry : std::filesystem::recursive_directory_iterator(joy_dir, error)) {
            if(error) break;
            std::error_code file_error;
            if(entry.is_regular_file(file_error)) {
                joy_files.push_back(std::filesystem::relative(entry.path(), payload_dir, file_error));
            }
        }
        std::sort(joy_files.begin(), joy_files.end());
        for(auto & rel : joy_files) {
            files.push_back({std::move(rel), false});
        }
    }

    const auto conf_rel = plugin_rel / "conf";
    const auto conf_dir = payload_dir / conf_rel;
    error.clear();
    if(std::filesystem::is_directory(conf_dir, error)) {
        std::vector<std::filesystem::path> conf_files;
        for(const auto & entry : std::filesystem::directory_iterator(conf_dir, error)) {
            if(error) break;
            std::error_code file_error;
            if(entry.is_regular_file(file_error) && entry.path().extension() == ".yaml") {
                conf_files.push_back(conf_rel / entry.path().filename());
            }
        }
        std::sort(conf_files.begin(), conf_files.end());
        for(auto & rel : conf_files) {
            files.push_back({std::move(rel), true});
        }
    }

    const auto pref_rel = std::filesystem::path("Output") / "preferences";
    const auto pref_dir = payload_dir / pref_rel;
    error.clear();
    if(std::filesystem::is_directory(pref_dir, error)) {
        std::vector<std::filesystem::path> pref_files;
        for(const auto & entry : std::filesystem::directory_iterator(pref_dir, error)) {
            if(error) break;
            std::error_code file_error;
            if(entry.is_regular_file(file_error) && entry.path().extension() == ".prf") {
                pref_files.push_back(pref_rel / entry.path().filename());
            }
        }
        std::sort(pref_files.begin(), pref_files.end());
        for(auto & rel : pref_files) {
            files.push_back({std::move(rel), true});
        }
    }

    return files;
}

std::vector<std::filesystem::path> collect_managed_joystick_files(
    const std::filesystem::path & payload_dir) {
    const auto joy_rel = std::filesystem::path("Resources") / "joystick configs";
    std::vector<std::filesystem::path> result;

    std::error_code error;
    if(!payload_dir.empty() && std::filesystem::is_directory(payload_dir / joy_rel, error)) {
        for(const auto & entry : std::filesystem::recursive_directory_iterator(payload_dir / joy_rel, error)) {
            if(error) break;
            std::error_code file_error;
            if(entry.is_regular_file(file_error)) {
                result.push_back(std::filesystem::relative(entry.path(), payload_dir, file_error));
            }
        }
        std::sort(result.begin(), result.end());
        return result;
    }

    for(const char * filename : k_default_joystick_configs) {
        result.push_back(joy_rel / filename);
    }
    return result;
}

void remove_directory_if_empty(const std::filesystem::path & dir) {
    std::error_code error;
    if(!std::filesystem::is_directory(dir, error)) return;
    if(std::filesystem::is_empty(dir, error) && !error) {
        std::filesystem::remove(dir, error);
    }
}

bool copy_file_safely(const std::filesystem::path & source,
                      const std::filesystem::path & dest,
                      bool overwrite,
                      std::string & out_error) {
    std::error_code error;
    if(!dest.parent_path().empty()) {
        std::filesystem::create_directories(dest.parent_path(), error);
        if(error) {
            out_error = format_fs_error("create directory", dest.parent_path(), error);
            return false;
        }
    }
    const auto opts = overwrite ? std::filesystem::copy_options::overwrite_existing
                                : std::filesystem::copy_options::none;
    std::filesystem::copy_file(source, dest, opts, error);
    if(error) {
        out_error = format_fs_error("write", dest, error);
        return false;
    }
    return true;
}

} // namespace

size_t install_report::count(file_action action) const noexcept {
    return static_cast<size_t>(std::count_if(
        changes.begin(), changes.end(),
        [action](const file_change & change) { return change.action == action; }));
}

install_report install_plugin(const std::filesystem::path & xplane_dir,
                              const std::filesystem::path & payload_dir,
                              const install_options & options) {
    install_report report;

    const auto xp_check = validate_xplane_directory(xplane_dir);
    if(!xp_check.valid) {
        report.errors.push_back(xp_check.reason);
        return report;
    }

    const auto payload_error = validate_payload_directory(payload_dir);
    if(!payload_error.empty()) {
        report.errors.push_back(payload_error);
        return report;
    }

    const auto files = collect_payload_files(payload_dir);
    for(const auto & item : files) {
        const auto source = payload_dir / item.relative;
        const auto dest = xplane_dir / item.relative;

        std::error_code error;
        const auto status = std::filesystem::symlink_status(dest, error);
        const bool exists = std::filesystem::status_known(status) &&
                            status.type() != std::filesystem::file_type::not_found;
        if(exists && !std::filesystem::is_regular_file(dest, error)) {
            report.errors.push_back("Destination exists and is not a regular file: " +
                                    path_to_utf8(dest));
            continue;
        }

        if(!exists) {
            if(!options.dry_run) {
                std::string copy_error;
                if(!copy_file_safely(source, dest, false, copy_error)) {
                    report.errors.push_back(std::move(copy_error));
                    continue;
                }
            }
            report.changes.push_back({file_action::create, item.relative, {}});
            continue;
        }

        if(files_identical(source, dest)) {
            report.changes.push_back({file_action::unchanged, item.relative, {}});
            continue;
        }

        if(item.user_mutable && !options.overwrite_configs) {
            report.changes.push_back({file_action::preserve, item.relative,
                                      "existing file differs from bundled version"});
            continue;
        }

        if(item.user_mutable && options.overwrite_configs && options.backup_overwritten) {
            auto backup_rel = item.relative;
            backup_rel += ".bak";
            const auto backup_dest = xplane_dir / backup_rel;
            if(!options.dry_run) {
                std::string backup_error;
                if(!copy_file_safely(dest, backup_dest, true, backup_error)) {
                    report.errors.push_back(std::move(backup_error));
                    continue;
                }
            }
            report.changes.push_back({file_action::backup, backup_rel,
                                      "backup of " + path_to_utf8(item.relative)});
        }

        if(!options.dry_run) {
            std::string copy_error;
            if(!copy_file_safely(source, dest, true, copy_error)) {
                report.errors.push_back(std::move(copy_error));
                continue;
            }
        }
        report.changes.push_back({file_action::update, item.relative, {}});
    }

    report.ok = report.errors.empty();
    return report;
}

install_report uninstall_plugin(const std::filesystem::path & xplane_dir,
                                const std::filesystem::path & payload_dir,
                                const install_options & options) {
    install_report report;

    const auto xp_check = validate_xplane_directory(xplane_dir);
    if(!xp_check.valid) {
        report.errors.push_back(xp_check.reason);
        return report;
    }

    const auto plugin_rel = std::filesystem::path("Resources") / "plugins" / "hcbravo";
    std::vector<std::filesystem::path> targets;
    targets.push_back(plugin_rel / platform_plugin_subdir() / "hcbravo.xpl");
    for(const char * license : k_license_files) {
        targets.push_back(plugin_rel / license);
    }
    for(auto & joy : collect_managed_joystick_files(payload_dir)) {
        targets.push_back(std::move(joy));
    }

    if(options.remove_configs) {
        const auto conf_rel = plugin_rel / "conf";
        const auto conf_dir = xplane_dir / conf_rel;
        std::error_code error;
        if(std::filesystem::is_directory(conf_dir, error)) {
            std::vector<std::filesystem::path> conf_files;
            for(const auto & entry : std::filesystem::directory_iterator(conf_dir, error)) {
                if(error) break;
                std::error_code file_error;
                const auto path = entry.path();
                const bool is_yaml = path.extension() == ".yaml";
                const bool is_yaml_bak = path.extension() == ".bak" && path.stem().extension() == ".yaml";
                if(entry.is_regular_file(file_error) && (is_yaml || is_yaml_bak)) {
                    conf_files.push_back(conf_rel / path.filename());
                }
            }
            std::sort(conf_files.begin(), conf_files.end());
            for(auto & rel : conf_files) {
                targets.push_back(std::move(rel));
            }
        }
    }

    for(const auto & rel : targets) {
        const auto full = xplane_dir / rel;
        std::error_code error;
        const auto status = std::filesystem::symlink_status(full, error);
        if(!std::filesystem::status_known(status) ||
           status.type() == std::filesystem::file_type::not_found) {
            continue;
        }
        if(status.type() == std::filesystem::file_type::directory) {
            report.errors.push_back("Refusing to remove directory where file was expected: " +
                                    path_to_utf8(full));
            continue;
        }
        if(!options.dry_run) {
            std::filesystem::remove(full, error);
            if(error) {
                report.errors.push_back(format_fs_error("remove", full, error));
                continue;
            }
        }
        report.changes.push_back({file_action::remove, rel, {}});
    }

    if(!options.dry_run) {
        if(options.remove_configs) {
            remove_directory_if_empty(xplane_dir / plugin_rel / "conf");
        }
        remove_directory_if_empty(xplane_dir / plugin_rel / platform_plugin_subdir());
        remove_directory_if_empty(xplane_dir / plugin_rel);
        remove_directory_if_empty(xplane_dir / "Resources" / "joystick configs");
    }

    report.ok = report.errors.empty();
    return report;
}

} // namespace installer
