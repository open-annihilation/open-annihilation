// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "net_options.hpp"
#include "oa/app/game_directory.hpp"
#include "oa/app/game_files_import.hpp"
#include "oa/app/shell/game_starts.hpp"
#include <algorithm>
#include <functional>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>

namespace oa::app::game_files {

/// The options needed by the Kingdoms folder chooser.
struct KingdomsFolders {
    std::optional<fs::path> preferences_file{};
    std::optional<fs::path> user_folder{};
    bool unattended{};
    bool no_game_files_screen{};
    bool check_game_files{};
    bool folder_route{true};
    fs::path game_files_source{};
};

/// Opens Game files and fills the selection on Play. False means the player quit.
using ChooseFolder = std::function<bool(const ImportPaths&, LocatedInstall&)>;

/// Returns the game's folder on a device, or the player's desktop folder.
///
/// @param options the start's options
/// @param hooks the platform's folder
/// @param choose opens the Game files screen
/// @return the chosen installation, or nothing when the player quit
[[nodiscard]] std::optional<LocatedInstall> kingdoms_files(
    const KingdomsFolders& options, const GameFilesHooks& hooks, const ChooseFolder& choose
);

/// Uses the command line's folder (empty for `--base-game`) or, when the
/// command line left the choice open, the folder the preferences remember.
/// Preferences that cannot be read name no folder.
///
/// @param[in,out] facts the start, which names the preferences
/// @param mod_dir the `--mod-dir` folder, empty when not given
/// @param mod_file the `--mod` file, empty when not given
void set_kingdoms_mod(GameStartFacts& facts, const fs::path& mod_dir, const fs::path& mod_file);

/// What Kingdoms settles before it starts.
inline constexpr GameStartHooks kingdoms_start_hooks{
    .find_folder = &kingdoms_files, .set_mod = &set_kingdoms_mod
};

/// Runs a named game, first finding its folder when it has a hook for that.
/// A desktop remembers the chosen installation. A device plays its own copy.
///
/// @param options the start's options, updated with the chosen game and folder
/// @param starts the games this build can start
/// @param hooks the platform's folder, if any
/// @param environment the folder named by OA_KINGDOMS_GAME_DIR
/// @param choose opens the folder chooser if no usable folder was found
/// @param output where the check reports its copy
/// @param battle_renderer the renderer the battle is drawn with, which must
///     outlive the call; null for the game's default
/// @param renderer_records where the game's window keeps its renderer records
/// @return the exit status, or nothing to continue with Total Annihilation
template <class Command, class Choose>
[[nodiscard]] std::optional<int> start_named_game(
    Command& options,
    std::span<const GameStart> starts,
    const GameFilesHooks& hooks,
    std::string_view environment,
    Choose choose,
    std::ostream& output = std::cout,
    const BattleRendererChoice* battle_renderer = nullptr,
    const RecordsPlace& renderer_records = {}
) {
    const GameStart* chosen = find_game_start(starts, options.game);
    if (!chosen)
        throw std::runtime_error("--game must be " + game_start_ids(starts));
    if (chosen->hooks.find_folder && options.game_dir.empty() &&
        (options.check_game_files ||
         (environment.empty() && (!options.unattended || options.preferences_file)))) {
        options.game = chosen->id;
        const KingdomsFolders folders{
            .preferences_file = options.preferences_file,
            .user_folder = options.user_folder,
            .unattended = options.unattended,
            .no_game_files_screen = options.no_game_files_screen,
            .check_game_files = options.check_game_files,
            .folder_route = options.game_files_route == decltype(options.game_files_route)::folder,
            .game_files_source = options.game_files_source,
        };
        const auto selection = chosen->hooks.find_folder(
            folders, hooks, [&](const ImportPaths& paths, LocatedInstall& answer) {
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
        .play_demo = net_options().play_demo,
        .net_record = net_options().net_record,
        .mod_from_command_line = !options.mod_dir.empty() || options.base_game,
        .mutators = options.mutators,
        .mutator_versions = options.mutator_versions,
        .no_mutators = options.no_mutators,
        .keys = options.keys,
        .keys_reset = options.keys_reset,
        .user_folder = options.user_folder,
        .data_folder = options.data_dir,
        .player_name = net_options().direct_game.player_name,
        .game_name = net_options().direct_game.game_name,
        .game_password = net_options().direct_game.password,
        .brain_match = options.brain_match,
        .brain_levels = options.brain_levels,
        .brain_sides = options.brain_sides,
        .brain_map = options.brain_map,
        .capture_video = options.capture_video,
    };
    if (chosen->hooks.set_mod)
        chosen->hooks.set_mod(facts, options.mod_dir, options.mod_file);
    return chosen->start(facts);
}

} // namespace oa::app::game_files
