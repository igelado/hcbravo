// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "payload-locator.h"
#include "plugin-installer.h"
#include "xplane-discovery.h"

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

class profile_editor;

class plugin_installer_dialog {
    std::vector<installer::detected_installation> detected_;
    installer::payload_location payload_;
    std::string xplane_path_;
    bool overwrite_configs_ = false;
    bool open_conf_after_install_ = false;
    bool has_report_ = false;
    bool last_was_uninstall_ = false;
    installer::install_report report_;
    std::string action_error_;

    // Embedded folder browser state.
    std::filesystem::path browsing_;
    std::string browse_path_;
    std::string browse_error_;
    std::vector<std::filesystem::path> folders_;

    void refresh();
    bool browse(const std::filesystem::path & directory);
    bool open_conf(profile_editor & editor, const std::filesystem::path & conf_dir,
                   const std::function<void()> & on_directory_changed);

public:
    // Draws the trigger button and popup modal. Returns true if the editor's directory changed.
    bool draw(profile_editor & editor, const std::function<void()> & on_directory_changed = {});
};
