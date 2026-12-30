// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/game_files/kingdoms_start.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/platform/preferences.hpp"
#include <algorithm>
#include <stdexcept>
#include <system_error>

namespace oa::app::game_files {

std::optional<LocatedInstall> kingdoms_files(
    const StartOptions& options, const GameFilesHooks& hooks, const ChooseFolder& choose
) {
    std::string device_folder;
    const bool device = hooks.game_folder && hooks.game_folder(hooks.context, &device_folder) &&
                        !device_folder.empty();
    if (options.check_game_files &&
        (options.game_files_source.empty() || options.game_files_route != GameFilesRoute::folder ||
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
    constexpr auto game = oa::platform::GameId::kingdoms;
    const auto destination = kingdoms_copy_folder(parent);
    if (auto old = values.extract("kingdoms-folder"); !old.empty()) {
        values.try_emplace(
            std::string(oa::platform::kingdoms().install_folder_preference), std::move(old.mapped())
        );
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
    if (facts.mod_from_command_line)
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

std::optional<int> start_named_game(
    StartOptions& options,
    std::span<const GameStart> starts,
    oa::ui::game_switch::GameServices& services,
    const GameFilesHooks& hooks,
    std::string_view environment,
    const ChooseStartFolder& choose,
    const NamedStartRoom& room,
    std::ostream& output,
    BattleRendererChoice* battle_renderer,
    const RecordsPlace& renderer_records
) {
    const GameStart* chosen = find_game_start(starts, options.game);
    if (!chosen)
        throw std::runtime_error("--game must be " + game_start_ids(starts));
    if (chosen->hooks.find_folder && options.game_dir.empty() &&
        (options.check_game_files ||
         (environment.empty() && (!options.unattended || options.preferences_file)))) {
        options.game = chosen->id;
        const auto selection = chosen->hooks.find_folder(
            options, hooks, [&](const ImportPaths& paths, LocatedInstall& answer) {
                return choose(options, paths, answer);
            }
        );
        if (!selection)
            return 0;
        options.game_dir = selection->folder;
        options.game = selection->game_id;
        chosen = find_game_start(starts, options.game);
        if (!chosen)
            throw std::runtime_error("The selected game is unavailable.");
        if (options.check_game_files) {
            output << "Kingdoms copy: " << path_to_utf8(options.game_dir) << '\n';
            std::erase_if(options.command_words, [](const std::string& word) {
                return word == "--check-game-files" || word == "--game-files-source" ||
                       word == "--game-files-route";
            });
            options.headless_check = true;
        }
    }
    if (!chosen->start)
        return std::nullopt;
    // The shell sizes menu windows, including when switching games.
    const bool size_match = options.match_ticks && options.window_resolution;
    GameStartFacts facts{
        .folder = options.game_dir,
        .preferences_file = options.preferences_file,
        .command_words = options.command_words,
        .join_address = options.join_address,
        .headless = options.headless_check,
        .snapshot = options.snapshot,
        .input_events = options.input_events,
        .frame_limit = options.frame_limit,
        .terrain_map = options.terrain_map,
        .battle_renderer = battle_renderer,
        .renderer_records = renderer_records,
        .match_ticks = options.match_ticks,
        .seed = options.seed,
        .trace_digest = options.trace_digest,
        .give_orders = options.give_orders,
        .match_width = size_match ? options.match_width : 0,
        .match_height = size_match ? options.match_height : 0,
        .play_demo = room.play_demo,
        .net_record = room.net_record,
        .mod_from_command_line = !options.mod_dir.empty() || options.base_game,
        .mutators = options.mutators,
        .mutator_versions = options.mutator_versions,
        .no_mutators = options.no_mutators,
        .keys = options.keys,
        .keys_reset = options.keys_reset,
        .user_folder = options.user_folder,
        .data_folder = options.data_dir,
        .player_name = room.player_name,
        .game_name = room.game_name,
        .game_password = room.game_password,
        .brain_match = options.brain_match,
        .brain_levels = options.brain_levels,
        .brain_sides = options.brain_sides,
        .brain_map = options.brain_map,
        .brain_shadow = options.brain_shadow,
        .brain_shadow_sections = options.brain_shadow_sections,
        .brain_shadow_logs = oa::platform::path_from_utf8(options.brain_shadow_log),
        .capture_video = options.capture_video,
        .replay_index = options.shared_replay_index,
        .replay_output = options.shared_replay_output,
        .replay_seeks = options.replay_seeks,
    };
    if (chosen->hooks.set_mod)
        chosen->hooks.set_mod(facts, options.mod_dir, options.mod_file);
    return chosen->start(facts, services);
}

} // namespace oa::app::game_files
