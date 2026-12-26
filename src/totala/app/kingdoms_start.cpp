// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/kingdoms_start.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/platform/preferences.hpp"
#include <system_error>

namespace oa::app::game_files {

std::optional<LocatedInstall> kingdoms_files(
    const KingdomsFolders& options, const GameFilesHooks& hooks, const ChooseFolder& choose
) {
    std::string device_folder;
    const bool device = hooks.game_folder && hooks.game_folder(hooks.context, &device_folder) &&
                        !device_folder.empty();
    if (options.check_game_files && (options.game_files_source.empty() || !options.folder_route ||
                                     (!device && !options.preferences_file)))
        throw std::runtime_error("The Kingdoms check needs a source and a scratch profile.");

    const auto file = device ? fs::path{} : preference_file(options.preferences_file);
    namespace prefs = oa::platform::preferences;
    auto values =
        device ? oa::platform::preferences::Values{} : oa::platform::preferences::load(file);
    std::string note;
    const auto parent =
        device ? path_from_utf8(device_folder).parent_path()
               : own_user_folder(options.user_folder, options.preferences_file, file, values, note);
    if (parent.empty())
        throw std::runtime_error("The game files folder is unavailable.");
    constexpr auto game = prefs::GameScope::kingdoms;
    const auto destination = kingdoms_copy_folder(parent);
    if (auto old = values.extract("kingdoms-folder"); !old.empty()) {
        values.try_emplace(std::string(prefs::kingdoms_install_key), std::move(old.mapped()));
        prefs::save(file, values);
    }
    if (!options.check_game_files) {
        if (kingdoms_presence(destination).runtime_accepts)
            return LocatedInstall{destination, "kingdoms", {}};
        if (!device) {
            if (const auto saved = stored_game_directory(values, game)) {
                const auto folder = path_from_utf8(*saved);
                if (kingdoms_presence(folder).runtime_accepts)
                    return LocatedInstall{folder, "kingdoms", {}};
            }
        }
        if (options.unattended || options.no_game_files_screen)
            return LocatedInstall{{}, "kingdoms", {}};
    }
    LocatedInstall selection;
    if (!choose(import_paths(destination, parent), selection))
        return std::nullopt;
    if (!device && !options.check_game_files && selection.game_id == "kingdoms") {
        auto updated = oa::platform::preferences::load(file);
        remember_game_directory(updated, selection.folder, game);
        oa::platform::preferences::save(file, updated);
    }
    return selection;
}

void set_kingdoms_mod(GameStartFacts& facts, const fs::path& mod_dir, const fs::path& mod_file) {
    facts.mod_file = mod_file;
    facts.mod_folder = mod_dir;
    facts.mod_from_command_line = !mod_dir.empty();
    if (!mod_dir.empty())
        return;
    try {
        const auto file = facts.preferences_file ? *facts.preferences_file
                                                 : oa::platform::preferences::default_file();
        std::error_code missing;
        if (fs::exists(file, missing) && !missing)
            facts.mod_folder = chosen_mod_directory(
                {}, false, oa::platform::preferences::load(file), kingdoms_mod_directory_preference
            );
    } catch (const std::exception&) {
        facts.mod_folder.clear();
    }
}

} // namespace oa::app::game_files
