// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/game_files/game_files_import.hpp"
#include "oa/app/shell/game_starts.hpp"
#include "oa/app/shell/start_options.hpp"
#include "oa/platform/files.hpp"

#include <functional>
#include <iostream>
#include <optional>
#include <span>
#include <string_view>

namespace oa::app::game_files {

/// Opens Game files and fills the selection on Play. False means the player quit.
using ChooseFolder = std::function<bool(const ImportPaths&, LocatedInstall&)>;

/// Returns the game's folder on a device, or the player's desktop folder.
///
/// @param options the start's options
/// @param hooks the platform's folder
/// @param choose opens the Game files screen
/// @return the chosen installation, or nothing when the player quit
[[nodiscard]] std::optional<LocatedInstall> kingdoms_files(
    const StartOptions& options, const GameFilesHooks& hooks, const ChooseFolder& choose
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

/// What network play's options say of a start, for the game it names.
struct NamedStartRoom {
    fs::path play_demo{};        ///< the recording to play; empty for none
    fs::path net_record{};       ///< where a network game is recorded; empty for nowhere
    std::string player_name{};   ///< the player's name in a direct game
    std::string game_name{};     ///< the name of the game a direct start opens
    std::string game_password{}; ///< that game's password; empty for none
};

/// Opens the folder chooser of a named game, which reads the start's options.
using ChooseStartFolder =
    std::function<bool(const StartOptions&, const ImportPaths&, LocatedInstall&)>;

/// Runs a named game, first finding its folder when it has a hook for that.
/// A desktop remembers the chosen installation. A device plays its own copy.
///
/// @param options the start's options, updated with the chosen game and folder
/// @param starts the games this build can start
/// @param services what the engine does for the game that starts
/// @param hooks the platform's folder, if any
/// @param environment the folder named by OA_KINGDOMS_GAME_DIR
/// @param choose opens the folder chooser if no usable folder was found
/// @param room what network play's options say of the start
/// @param output where the check reports its copy
/// @param battle_renderer the renderer the battle is drawn with, which must
///     outlive the call; null for the game's default
/// @param renderer_records where the game's window keeps its renderer records
/// @return the exit status, or nothing to continue with Total Annihilation
[[nodiscard]] std::optional<int> start_named_game(
    StartOptions& options,
    std::span<const GameStart> starts,
    oa::ui::game_switch::GameServices& services,
    const GameFilesHooks& hooks,
    std::string_view environment,
    const ChooseStartFolder& choose,
    const NamedStartRoom& room = {},
    std::ostream& output = std::cout,
    BattleRendererChoice* battle_renderer = nullptr,
    const RecordsPlace& renderer_records = {}
);

} // namespace oa::app::game_files
