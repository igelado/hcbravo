// SPDX-License-Identifier: LGPL-2.1-only
#include "plugin-installer-dialog.h"
#include "directory-paths.h"
#include "profile-editor.h"

#include <algorithm>
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

namespace {

const char * action_text(installer::file_action action) noexcept {
    switch(action) {
    case installer::file_action::create: return "Created";
    case installer::file_action::update: return "Updated";
    case installer::file_action::unchanged: return "Unchanged";
    case installer::file_action::preserve: return "Preserved";
    case installer::file_action::remove: return "Removed";
    case installer::file_action::backup: return "Backed up";
    }
    return "Unknown";
}

std::string installation_label(const installer::detected_installation & item) {
    std::string label = installer::path_to_utf8(item.path);
    if(!item.validation.valid) {
        label += "  [Invalid]";
    }
    else if(item.status.installed) {
        label += "  [Installed]";
    }
    else {
        label += "  [Not installed]";
    }
    return label;
}

} // namespace

void plugin_installer_dialog::refresh() {
    detected_ = installer::inspect_xplane_installations();
    payload_ = installer::locate_payload();
    if(xplane_path_.empty()) {
        for(const auto & item : detected_) {
            if(item.validation.valid) {
                xplane_path_ = installer::path_to_utf8(item.path);
                break;
            }
        }
    }
}

bool plugin_installer_dialog::browse(const std::filesystem::path & directory) {
    try {
        const auto base = browsing_.empty() ? std::filesystem::current_path() : browsing_;
        const auto resolved = std::filesystem::canonical(resolve_directory_path(directory, base));
        std::vector<std::filesystem::path> folders;
        for(const auto & entry : std::filesystem::directory_iterator(resolved)) {
            std::error_code error;
            if(entry.is_directory(error)) folders.push_back(entry.path());
        }
        std::sort(folders.begin(), folders.end());
        browsing_ = resolved;
        browse_path_ = installer::path_to_utf8(resolved);
        folders_ = std::move(folders);
        browse_error_.clear();
        return true;
    }
    catch(const std::exception & error) {
        browse_error_ = error.what();
        return false;
    }
}

bool plugin_installer_dialog::open_conf(profile_editor & editor,
                                        const std::filesystem::path & conf_dir,
                                        const std::function<void()> & on_directory_changed) {
    try {
        const bool changed = editor.request_set_directory(conf_dir, on_directory_changed);
        action_error_.clear();
        return changed;
    }
    catch(const std::exception & error) {
        action_error_ = error.what();
        return false;
    }
}

bool plugin_installer_dialog::draw(profile_editor & editor,
                                   const std::function<void()> & on_directory_changed) {
    bool directory_changed = false;

    if(ImGui::Button("Install / Update X-Plane Plugin...")) {
        has_report_ = false;
        action_error_.clear();
        refresh();
        ImGui::OpenPopup("Install / Update X-Plane Plugin");
    }

    ImGui::SetNextWindowSize(ImVec2(680, 520), ImGuiCond_FirstUseEver);
    if(!ImGui::BeginPopupModal("Install / Update X-Plane Plugin", nullptr,
                               ImGuiWindowFlags_NoSavedSettings)) {
        return false;
    }

    ImGui::TextUnformatted("Detected X-Plane 12 installations:");
    if(detected_.empty()) {
        ImGui::TextDisabled("None detected automatically. Enter or browse to your X-Plane 12 folder.");
    }
    else {
        std::string preview = xplane_path_.empty() ? "Select an installation..." : xplane_path_;
        ImGui::SetNextItemWidth(-90.0f);
        if(ImGui::BeginCombo("##detected-xplane", preview.c_str())) {
            for(const auto & item : detected_) {
                const auto label = installation_label(item);
                const auto item_path = installer::path_to_utf8(item.path);
                const bool selected = (item_path == xplane_path_);
                if(ImGui::Selectable(label.c_str(), selected)) {
                    xplane_path_ = item_path;
                    has_report_ = false;
                }
                if(selected) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if(ImGui::Button("Refresh")) refresh();
    }

    ImGui::Spacing();
    ImGui::TextUnformatted("X-Plane 12 directory:");
    ImGui::SetNextItemWidth(-100.0f);
    ImGui::InputText("##xplane-directory", &xplane_path_);
    ImGui::SameLine();
    if(ImGui::Button("Browse...##xplane")) {
        std::error_code error;
        const auto current = installer::path_from_utf8(xplane_path_);
        const auto start = (!current.empty() && std::filesystem::is_directory(current, error))
            ? current : std::filesystem::current_path(error);
        browse(start);
        ImGui::OpenPopup("Choose X-Plane 12 directory");
    }

    const auto target_path = installer::path_from_utf8(xplane_path_);
    const auto validation = installer::validate_xplane_directory(target_path);
    const auto status = validation.valid
        ? installer::detect_plugin_status(target_path)
        : installer::plugin_status{};

    if(validation.valid) {
        if(status.installed) {
            ImGui::TextColored(ImVec4(0.35f, 0.85f, 0.45f, 1.0f),
                               "Valid X-Plane 12 directory — HCBravo plugin is installed.");
        }
        else {
            ImGui::TextColored(ImVec4(0.55f, 0.80f, 1.0f, 1.0f),
                               "Valid X-Plane 12 directory — HCBravo plugin is not installed.");
        }
    }
    else if(!xplane_path_.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.35f, 1.0f), "%s", validation.reason.c_str());
    }

    if(!payload_.valid()) {
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.30f, 1.0f), "Bundled payload unavailable: %s",
                           payload_.error.c_str());
    }

    ImGui::Spacing();
    ImGui::Checkbox("Overwrite modified bundled profiles", &overwrite_configs_);
    ImGui::SetItemTooltip("Replaces bundled conf/*.yaml and *.prf files that you edited (creates .bak backups).");
    ImGui::Checkbox("Open conf/ in editor after installing", &open_conf_after_install_);

    ImGui::Spacing();
    ImGui::BeginDisabled(!validation.valid || !payload_.valid());
    if(ImGui::Button("Install / Update")) {
        installer::install_options opts;
        opts.overwrite_configs = overwrite_configs_;
        opts.backup_overwritten = true;
        report_ = installer::install_plugin(target_path, payload_.path, opts);
        has_report_ = true;
        last_was_uninstall_ = false;
        action_error_.clear();
        refresh();
        if(report_.ok && open_conf_after_install_) {
            const auto conf_dir = target_path / "Resources" / "plugins" / "hcbravo" / "conf";
            if(open_conf(editor, conf_dir, on_directory_changed)) {
                directory_changed = true;
            } else if(action_error_.empty()) {
                ImGui::CloseCurrentPopup();
            }
        }
    }
    ImGui::EndDisabled();

    ImGui::SameLine();
    ImGui::BeginDisabled(!validation.valid || !status.installed);
    if(ImGui::Button("Uninstall")) {
        installer::install_options opts;
        opts.remove_configs = false;
        report_ = installer::uninstall_plugin(
            target_path, payload_.valid() ? payload_.path : std::filesystem::path{}, opts);
        has_report_ = true;
        last_was_uninstall_ = true;
        action_error_.clear();
        refresh();
    }
    ImGui::EndDisabled();

    if(validation.valid && status.has_configs) {
        ImGui::SameLine();
        if(ImGui::Button("Open conf/ in editor")) {
            if(open_conf(editor, status.conf_dir, on_directory_changed)) {
                directory_changed = true;
                ImGui::CloseCurrentPopup();
            } else if(action_error_.empty()) {
                ImGui::CloseCurrentPopup();
            }
        }
    }

    ImGui::SameLine();
    if(ImGui::Button("Close")) {
        ImGui::CloseCurrentPopup();
    }

    if(!action_error_.empty()) {
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(1.0f, 0.40f, 0.40f, 1.0f), "%s", action_error_.c_str());
    }

    if(has_report_) {
        ImGui::Spacing();
        ImGui::Separator();
        if(report_.ok) {
            ImGui::TextColored(ImVec4(0.35f, 0.85f, 0.45f, 1.0f), "%s",
                               last_was_uninstall_ ? "Uninstall completed."
                                                   : "Plugin installed/updated successfully.");
        }
        else {
            ImGui::TextColored(ImVec4(1.0f, 0.40f, 0.40f, 1.0f), "%s",
                               last_was_uninstall_ ? "Uninstall completed with errors."
                                                   : "Installation failed.");
        }
        ImGui::Text("Created: %zu   Updated: %zu   Unchanged: %zu   Preserved: %zu   Removed: %zu",
                    report_.count(installer::file_action::create),
                    report_.count(installer::file_action::update),
                    report_.count(installer::file_action::unchanged),
                    report_.count(installer::file_action::preserve),
                    report_.count(installer::file_action::remove));

        if(ImGui::BeginChild("InstallerReport", ImVec2(0, 170), ImGuiChildFlags_Borders)) {
            for(const auto & err : report_.errors) {
                ImGui::TextColored(ImVec4(1.0f, 0.40f, 0.40f, 1.0f), "Error: %s", err.c_str());
            }
            for(const auto & warn : report_.warnings) {
                ImGui::TextColored(ImVec4(1.0f, 0.80f, 0.35f, 1.0f), "Warning: %s", warn.c_str());
            }
            for(const auto & change : report_.changes) {
                if(change.action == installer::file_action::unchanged) continue;
                if(change.note.empty()) {
                    ImGui::Text("%s: %s", action_text(change.action),
                                installer::path_to_utf8(change.relative_path).c_str());
                }
                else {
                    ImGui::Text("%s: %s (%s)", action_text(change.action),
                                installer::path_to_utf8(change.relative_path).c_str(),
                                change.note.c_str());
                }
            }
            if(report_.errors.empty() && report_.warnings.empty() &&
               report_.count(installer::file_action::create) == 0 &&
               report_.count(installer::file_action::update) == 0 &&
               report_.count(installer::file_action::preserve) == 0 &&
               report_.count(installer::file_action::remove) == 0) {
                ImGui::TextDisabled("All files are already up to date.");
            }
        }
        ImGui::EndChild();
    }

    ImGui::SetNextWindowSize(ImVec2(580, 380), ImGuiCond_FirstUseEver);
    if(ImGui::BeginPopupModal("Choose X-Plane 12 directory", nullptr,
                              ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::SetNextItemWidth(-60.0f);
        const bool go = ImGui::InputText("##xp-browse-path", &browse_path_,
                                         ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if(ImGui::Button("Go##xp") || go) browse(installer::path_from_utf8(browse_path_));
        const bool can_go_up = !browsing_.empty() && browsing_ != browsing_.root_path();
        ImGui::BeginDisabled(!can_go_up);
        if(ImGui::Button("..##xp-up")) browse("..");
        ImGui::EndDisabled();
        std::filesystem::path navigate;
        if(ImGui::BeginChild("XPlaneFolders", ImVec2(0, -80), ImGuiChildFlags_Borders)) {
            for(const auto & folder : folders_) {
                const auto label = installer::path_to_utf8(folder.filename());
                if(ImGui::Selectable(label.c_str())) navigate = folder;
            }
            if(folders_.empty()) ImGui::TextUnformatted("No subdirectories.");
        }
        ImGui::EndChild();
        if(!navigate.empty()) browse(navigate);
        if(!browse_error_.empty()) ImGui::TextWrapped("%s", browse_error_.c_str());
        if(ImGui::Button("Select this directory##xp")) {
            xplane_path_ = installer::path_to_utf8(browsing_);
            has_report_ = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if(ImGui::Button("Cancel##xp")) {
            browse_error_.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::EndPopup();
    return directory_changed;
}
