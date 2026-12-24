// SPDX-License-Identifier: LGPL-2.1-only
#include "hcbravo-version.h"
#include "payload-locator.h"
#include "plugin-installer.h"
#include "xplane-discovery.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

void print_usage(std::ostream & out) {
    out << "Usage: hcbravo-install [OPTIONS]\n"
           "\n"
           "Options:\n"
           "  --xplane-dir PATH      Target X-Plane 12 directory (overrides auto-detection; repeatable)\n"
           "  --all                  Install into all auto-detected X-Plane 12 directories\n"
           "  --list                 List auto-detected X-Plane 12 directories and plugin status\n"
           "  --payload-dir PATH     Override the bundled plugin payload directory\n"
           "  --overwrite-configs    Overwrite modified bundled conf/*.yaml and *.prf files\n"
           "  --dry-run              Show planned changes without modifying files\n"
           "  --uninstall            Uninstall the HCBravo plugin from the target X-Plane directory\n"
           "  --remove-configs       With --uninstall, also remove conf/*.yaml profiles\n"
           "  --version              Print version and exit\n"
           "  --help                 Show usage\n";
}

struct cli_options {
    std::vector<std::filesystem::path> xplane_dirs;
    std::filesystem::path payload_dir;
    bool all = false;
    bool list = false;
    bool overwrite_configs = false;
    bool dry_run = false;
    bool uninstall = false;
    bool remove_configs = false;
    bool show_version = false;
    bool show_help = false;
};

bool parse_args(int argc, char ** argv, cli_options & opts, std::string & error) {
    for(int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if(arg == "--help" || arg == "-h") {
            opts.show_help = true;
            return true;
        }
        if(arg == "--version") {
            opts.show_version = true;
            return true;
        }
        if(arg == "--all") {
            opts.all = true;
        }
        else if(arg == "--list") {
            opts.list = true;
        }
        else if(arg == "--overwrite-configs") {
            opts.overwrite_configs = true;
        }
        else if(arg == "--dry-run") {
            opts.dry_run = true;
        }
        else if(arg == "--uninstall") {
            opts.uninstall = true;
        }
        else if(arg == "--remove-configs") {
            opts.remove_configs = true;
        }
        else if(arg == "--xplane-dir") {
            if(i + 1 >= argc || argv[i + 1][0] == '\0') {
                error = "Missing value for --xplane-dir.";
                return false;
            }
            opts.xplane_dirs.push_back(installer::path_from_utf8(argv[++i]));
        }
        else if(arg.starts_with("--xplane-dir=")) {
            const auto value = arg.substr(13);
            if(value.empty()) {
                error = "Missing value for --xplane-dir.";
                return false;
            }
            opts.xplane_dirs.push_back(installer::path_from_utf8(value));
        }
        else if(arg == "--payload-dir") {
            if(i + 1 >= argc || argv[i + 1][0] == '\0') {
                error = "Missing value for --payload-dir.";
                return false;
            }
            opts.payload_dir = installer::path_from_utf8(argv[++i]);
        }
        else if(arg.starts_with("--payload-dir=")) {
            const auto value = arg.substr(14);
            if(value.empty()) {
                error = "Missing value for --payload-dir.";
                return false;
            }
            opts.payload_dir = installer::path_from_utf8(value);
        }
        else {
            error = "Unknown option: " + std::string(arg);
            return false;
        }
    }

    if(opts.remove_configs && !opts.uninstall) {
        error = "--remove-configs can only be used with --uninstall.";
        return false;
    }
    if(opts.list && (opts.uninstall || opts.all || !opts.xplane_dirs.empty() ||
                     opts.overwrite_configs || opts.remove_configs || opts.dry_run)) {
        error = "--list cannot be combined with install or uninstall options.";
        return false;
    }
    if(opts.all && !opts.xplane_dirs.empty()) {
        error = "--all cannot be combined with --xplane-dir.";
        return false;
    }
    if(opts.uninstall && opts.overwrite_configs) {
        error = "--overwrite-configs cannot be used with --uninstall.";
        return false;
    }
    return true;
}

const char * action_label(installer::file_action action) noexcept {
    switch(action) {
    case installer::file_action::create: return "CREATE";
    case installer::file_action::update: return "UPDATE";
    case installer::file_action::unchanged: return "UNCHANGED";
    case installer::file_action::preserve: return "PRESERVE";
    case installer::file_action::remove: return "REMOVE";
    case installer::file_action::backup: return "BACKUP";
    }
    return "UNKNOWN";
}

void print_installation(const installer::detected_installation & item) {
    std::cout << "  " << installer::path_to_utf8(item.path) << " [";
    if(!item.validation.valid) {
        std::cout << "invalid: " << item.validation.reason;
    }
    else {
        std::cout << (item.status.installed ? "installed" : "not installed");
        if(item.status.has_configs) std::cout << ", configs present";
    }
    std::cout << "]\n";
}

void print_report(const std::filesystem::path & target,
                  const installer::install_report & report,
                  bool dry_run,
                  bool uninstall) {
    std::cout << (dry_run ? "[dry-run] " : "")
              << (uninstall ? "Uninstall " : "Install ")
              << "target: " << installer::path_to_utf8(target) << '\n';

    for(const auto & change : report.changes) {
        if(change.action == installer::file_action::unchanged) continue;
        std::cout << "  " << action_label(change.action) << ": "
                  << installer::path_to_utf8(change.relative_path);
        if(!change.note.empty()) std::cout << " (" << change.note << ')';
        std::cout << '\n';
    }

    std::cout << "Summary: "
              << report.count(installer::file_action::create) << " created, "
              << report.count(installer::file_action::update) << " updated, "
              << report.count(installer::file_action::unchanged) << " unchanged, "
              << report.count(installer::file_action::preserve) << " preserved, "
              << report.count(installer::file_action::backup) << " backed up, "
              << report.count(installer::file_action::remove) << " removed\n";

    for(const auto & warning : report.warnings) {
        std::cerr << "Warning: " << warning << '\n';
    }
    for(const auto & err : report.errors) {
        std::cerr << "Error: " << err << '\n';
    }
}

} // namespace

int main(int argc, char ** argv) {
#ifdef _WIN32
    std::vector<std::string> utf8_args;
    std::vector<char *> utf8_argv;
    int wargc = 0;
    if(LPWSTR * wargv = CommandLineToArgvW(GetCommandLineW(), &wargc)) {
        utf8_args.reserve(static_cast<size_t>(wargc));
        utf8_argv.reserve(static_cast<size_t>(wargc) + 1);
        for(int i = 0; i < wargc; ++i) {
            const int size = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, nullptr, 0, nullptr, nullptr);
            std::string arg;
            if(size > 1) {
                arg.resize(static_cast<size_t>(size - 1));
                WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, arg.data(), size, nullptr, nullptr);
            }
            utf8_args.push_back(std::move(arg));
        }
        LocalFree(wargv);
        for(auto & arg : utf8_args) utf8_argv.push_back(arg.data());
        utf8_argv.push_back(nullptr);
        argc = wargc;
        argv = utf8_argv.data();
    }
#endif
    cli_options opts;
    std::string parse_error;
    if(!parse_args(argc, argv, opts, parse_error)) {
        std::cerr << "Error: " << parse_error << '\n';
        print_usage(std::cerr);
        return 2;
    }

    if(opts.show_help) {
        print_usage(std::cout);
        return 0;
    }
    if(opts.show_version) {
        std::cout << "hcbravo-install " << HCBRAVO_VERSION << '\n';
        return 0;
    }

    if(opts.list) {
        const auto installs = installer::inspect_xplane_installations();
        if(installs.empty()) {
            std::cout << "No X-Plane 12 installations detected.\n";
            const auto registry = installer::default_install_registry_path();
            if(!registry.empty()) {
                std::cout << "Registry checked: " << installer::path_to_utf8(registry) << '\n';
            }
            return 0;
        }
        std::cout << "Detected X-Plane 12 installations:\n";
        for(const auto & item : installs) print_installation(item);
        return 0;
    }

    std::vector<std::filesystem::path> targets;
    if(!opts.xplane_dirs.empty()) {
        targets = opts.xplane_dirs;
    }
    else {
        const auto detected = installer::inspect_xplane_installations();
        std::vector<installer::detected_installation> valid;
        for(const auto & item : detected) {
            if(item.validation.valid) valid.push_back(item);
        }

        if(opts.all) {
            if(valid.empty()) {
                std::cerr << "Error: No valid X-Plane 12 installations detected. "
                             "Pass --xplane-dir PATH to specify one explicitly.\n";
                return 1;
            }
            for(const auto & item : valid) targets.push_back(item.path);
        }
        else if(valid.empty()) {
            std::cerr << "Error: No X-Plane 12 installation detected. "
                         "Pass --xplane-dir PATH to specify the X-Plane 12 folder.\n";
            return 1;
        }
        else if(valid.size() > 1) {
            std::cerr << "Multiple X-Plane 12 installations detected:\n";
            for(const auto & item : valid) {
                std::cerr << "  " << installer::path_to_utf8(item.path) << '\n';
            }
            std::cerr << "Specify one with --xplane-dir PATH or use --all.\n";
            return 2;
        }
        else {
            targets.push_back(valid.front().path);
        }
    }

    installer::payload_location payload;
    if(!opts.uninstall || !opts.payload_dir.empty()) {
        payload = installer::locate_payload(opts.payload_dir);
        if(!payload.valid()) {
            std::cerr << "Error: " << payload.error << '\n';
            return 1;
        }
    }
    else {
        // Optional during uninstall: if found, we use its exact joystick config list.
        payload = installer::locate_payload();
    }

    installer::install_options install_opts;
    install_opts.overwrite_configs = opts.overwrite_configs;
    install_opts.dry_run = opts.dry_run;
    install_opts.remove_configs = opts.remove_configs;

    bool failed = false;
    for(const auto & target : targets) {
        const auto report = opts.uninstall
            ? installer::uninstall_plugin(target, payload.valid() ? payload.path : std::filesystem::path{}, install_opts)
            : installer::install_plugin(target, payload.path, install_opts);
        print_report(target, report, opts.dry_run, opts.uninstall);
        if(!report.ok) failed = true;
    }

    return failed ? 1 : 0;
}
