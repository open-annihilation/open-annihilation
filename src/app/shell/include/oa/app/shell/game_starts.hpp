// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The games this build can start, and what a start is told. Each game's app
// module registers its start with oa_add_game_start (cmake/OaGameStarts.cmake);
// the build writes the table from the games it holds, and the program asks
// it for the game that --game names.
#pragma once

#include "oa/app/shell/battle_renderer.hpp"
#include "oa/app/shell/command_replay_seek.hpp"
#include "oa/app/shell/records_place.hpp"
#include "oa/data/limits.hpp"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::game_switch {
class GameServices;
} // namespace oa::ui::game_switch

namespace oa::app {

struct GameFilesHooks;
struct StartOptions;

namespace game_files {
struct ImportPaths;
struct LocatedInstall;
} // namespace game_files

/// What the command line tells a game's start.
struct GameStartFacts {
    /// The game folder `--game-dir` named, or empty when it was not given.
    std::filesystem::path folder{};
    /// Preferences selected for this run, or the player's own file when absent.
    std::optional<std::filesystem::path> preferences_file{};
    /// Every option and switch the command line gave, in order, without the
    /// values the options took. A start refuses the ones it cannot honour.
    std::span<const std::string> command_words{};
    /// The destination consumed by --join, empty for other starts.
    std::string join_address{};
    /// True when `--headless-check` was given: the run opens no window.
    bool headless{false};
    /// The picture `--snapshot` named, or empty when it was not given.
    std::filesystem::path snapshot{};
    /// The file of device events `--input-events` named, or empty when it
    /// was not given.
    std::filesystem::path input_events{};
    /// The frames `--frames` allows the run, or none when it was not given.
    std::optional<std::size_t> frame_limit{};
    /// The map named by `--terrain`, empty for a normal start.
    std::string terrain_map{};
    /// The renderer the battle is drawn with. Borrowed for the start: a game
    /// whose Settings offer a renderer writes the player's choice here. Null
    /// draws with the game's default.
    BattleRendererChoice* battle_renderer{};
    /// Where the game's window keeps its renderer records.
    RecordsPlace renderer_records{};
    /// Ticks requested for a headless match, including zero for the start alone.
    std::optional<std::size_t> match_ticks{};
    /// Seed for both match generators, including zero. Empty uses the clocks.
    std::optional<uint32_t> seed{};
    /// File requested for the per-tick trace, empty for no trace.
    std::filesystem::path trace_digest{};
    /// Give the local commander a movement order at match start.
    bool give_orders{};
    /// Requested skirmish display size in pixels, zero for the default view.
    int match_width{};
    int match_height{};
    /// Recording named by `--play-demo`, empty when that option was not given.
    std::filesystem::path play_demo{};
    /// File named by `--net-record`, empty when that option was not given.
    std::filesystem::path net_record{};
    /// The Kingdoms mod folder, empty for `--base-game` or no selection.
    /// The game mounts it before units, maps and menus are read.
    std::filesystem::path mod_folder{};
    /// `--mod-dir` or `--base-game` chose this run's mod, so the Library
    /// cannot change it.
    bool mod_from_command_line{false};
    /// Mutators named by `--mutator`, in the order given, as the player wrote
    /// them. Empty plays none.
    std::vector<std::string> mutators{};
    /// The version required of each entry of `mutators`. Empty when the
    /// command named none, and for an entry `--mutator` named.
    std::vector<std::string> mutator_versions{};
    /// True when `--no-mutators` was given: the start plays none.
    bool no_mutators{false};
    /// The key layout `--keys` named for this run: an installed layout's id or
    /// a path, as written. Empty when the option was not given.
    std::string keys{};
    /// True when `--keys-reset` was given: the run plays the built-in layout.
    bool keys_reset{false};
    /// The folder `--user-folder` named. Empty uses the player's own folder.
    std::optional<std::filesystem::path> user_folder{};
    /// The folder `--data-dir` named. Empty uses the player's own data folder.
    std::optional<std::filesystem::path> data_folder{};
    /// The name `--player-name` gave. Empty when the option was not given.
    std::string player_name{};
    /// The battle name `--game-name` gave. Empty when the option was not given.
    std::string game_name{};
    /// The password `--game-password` gave. Empty when the option was not given.
    std::string game_password{};
    /// The profile file `--mod` named for Kingdoms. Empty resolves the mod
    /// folder's own oamod.yaml, or none.
    std::filesystem::path mod_file{};
    /// Two Kingdoms brain seats, separated by a comma. Each is an installed
    /// brain id, a folder, or `builtin`. Empty leaves the original computer
    /// player on every seat.
    std::string brain_match{};
    /// One level for each Kingdoms brain seat (`--brain-levels`). Empty
    /// selects each brain's first level, and hard for a built-in seat. The
    /// built-in word is stored and printed. The original computer player has
    /// one profile, so the word does not change its orders.
    std::string brain_levels{};
    /// The side each Kingdoms brain seat plays (`--brain-sides`), as two
    /// numbers in the game's side list. Empty leaves seat 1 on side 0 and
    /// seat 2 on side 1.
    std::string brain_sides{};
    /// Map a Kingdoms brain match plays when `--terrain` was not given.
    std::string brain_map{};
    /// The brain `--brain-shadow` seats beside every Kingdoms computer player:
    /// an installed brain's id, or a folder. Empty seats none.
    std::string brain_shadow{};
    /// The sections `--brain-shadow-sections` compares. Empty compares all.
    std::string brain_shadow_sections{};
    /// The folder `--brain-shadow-log` named, or empty.
    std::filesystem::path brain_shadow_logs{};
    /// The MP4 `--capture-video` named, or empty when the run is not captured.
    std::filesystem::path capture_video{};
    /// The recording `--replay-index` names. Empty when that pass was not asked.
    std::filesystem::path replay_index{};
    /// The timeline `--output` names for that pass. Empty when it was not given.
    std::filesystem::path replay_output{};
    /// Jumps `--replay-seek` named, in the order given. Empty when none were.
    std::vector<CommandReplaySeek> replay_seeks{};
};

/// What a game settles before it starts. A null hook leaves its step out.
struct GameStartHooks {
    /// Finds the folder to play when the command line named none, asking the
    /// player through `choose` when no usable folder is known. Nothing means
    /// the player quit.
    std::optional<game_files::LocatedInstall> (*find_folder)(
        const StartOptions& options,
        const GameFilesHooks& platform,
        const std::function<bool(const game_files::ImportPaths&, game_files::LocatedInstall&)>&
            choose
    ){};
    /// Sets the mod folder and profile file in `facts` from the ones `--mod-dir`
    /// and `--mod` named, each empty when not given. The facts already name
    /// the preferences.
    void (*set_mod)(
        GameStartFacts& facts,
        const std::filesystem::path& mod_dir,
        const std::filesystem::path& mod_file
    ){};
};

/// One game the build can start.
struct GameStart {
    /// The game's id, the first word `--game` takes for it, such as "totala".
    std::string_view id{};
    /// Every word `--game` takes for this game, the id first.
    std::span<const std::string_view> words{};
    /// Starts the game and returns the program's exit status. The services
    /// serve it until it returns. Null for the game the program starts itself
    /// when no other game is named.
    int (*start)(const GameStartFacts& facts, oa::ui::game_switch::GameServices& services){};
    /// What the shared unit limit setting falls back to and keeps to in this game.
    oa::data::limits::UnitsPerPlayer units_per_player{};
    /// What this game settles before `start` is called.
    GameStartHooks hooks{};
};

/// The games this build holds, in the order they were registered.
///
/// The build writes the definition from the games it registers.
///
/// @return the table, valid for the process
[[nodiscard]] std::span<const GameStart> registered_game_starts() noexcept;

/// Finds the game one of whose words is `word`.
///
/// @param starts the games to search
/// @param word the word `--game` was given
/// @return the game, or null when no game takes that word
[[nodiscard]] const GameStart*
find_game_start(std::span<const GameStart> starts, std::string_view word) noexcept;

/// Lists the games' ids for a message: "a", "a or b", "a, b or c".
///
/// @param starts the games
/// @return the ids, in table order
[[nodiscard]] std::string game_start_ids(std::span<const GameStart> starts);

/// Finds the first command word that is not in `honoured`.
///
/// @param command_words the options and switches the command line gave
/// @param honoured the options a start can honour
/// @param accepts optional game rule given each word and whether it is listed
/// @return that word, or empty when every word is honoured
[[nodiscard]] std::string_view first_refused_word(
    std::span<const std::string> command_words,
    std::span<const std::string_view> honoured,
    const std::function<bool(const std::string&, bool)>& accepts = {}
);

} // namespace oa::app
