// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Starts Kingdoms: its name, its archives and the main menu, whose
// background picture, controls and pointer are drawn into the 16-bit frame
// and presented in a window through the shell's renderer host. The pointer
// hovers and presses the controls, the help line names the one under it,
// PlayPlayer opens multiplayer, Play the Machine opens skirmish setup,
// Credits plays over the menu, and Exit ends the game. Unsupported options
// are refused before loading.
#pragma once

#include "oa/app/shell/game_starts.hpp"
#include "oa/data/limits.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/kingdoms/core/game.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {
struct FolderOpenerHooks;
}

namespace oa::kingdoms::ui::screens_dialogs {
struct Request;
}

namespace oa::kingdoms {
struct KingdomsGame;
struct KingdomsMatchSettings;
} // namespace oa::kingdoms

namespace oa::kingdoms::ui::ingame_menus {
struct Menus;
}

namespace oa::kingdoms::ui::screens_multiplayer {
struct Session;
}

namespace oa::kingdoms::ui::screens_loadsave {
struct SaveSession;
}

namespace oa::kingdoms::app {

/// What Kingdoms gives the shared unit limit setting: the limit it starts at, and the
/// lowest one it keeps.
///
/// The battle room counts from 20 units one at a time: its slider stands at the limit less
/// 20, and the game raises a lower limit to 20. Without a stored choice the room offers
/// every limit a match can have.
inline constexpr oa::data::limits::UnitsPerPlayer unit_limits{
    .default_limit = OA_KINGDOMS_UNIT_MODULUS_MAX,
    .minimum = OA_KINGDOMS_UNIT_MODULUS_MIN,
    .maximum = OA_KINGDOMS_UNIT_MODULUS_MAX
};

/// The active screen can issue one question between frames. The app copies
/// the request. Its answer destination must remain alive until dismissal.
struct MessageSource {
    void* context{};
    bool (*next)(void*, std::string_view screen, ui::screens_dialogs::Request& request){};
};

struct MatchFinish;

/// What one start of Kingdoms is asked to do.
struct Launch {
    /// Optional file manager binding for hosts without a desktop shell.
    const oa::app::FolderOpenerHooks* opener{};
    /// The installation folder. Empty reads OA_KINGDOMS_GAME_DIR.
    std::filesystem::path folder{};
    /// Preferences selected for this run, or the player's own file when absent.
    std::optional<std::filesystem::path> preferences_file{};
    /// True for a run with no window (`--headless-check`).
    bool headless{false};
    /// Load each selected chapter and end it at tick 0 through Proceed.
    /// The command line does not offer this. A test sets it on Launch.
    bool campaign_walk{false};
    /// When set, play this many chapters of the selected book and then stop.
    int campaign_chapters{0};
    /// The last limited chapter is a defeat. The full walk leaves this unset.
    bool campaign_defeat{false};
    /// After the limited wins, play the first chapter again.
    bool campaign_revisit{false};
    /// Open the book on the saved chapter and do not enter a mission.
    bool campaign_open_only{false};
    /// Walk the Iron Plague. Unset walks the Book of Darien first.
    bool campaign_iron{false};
    /// Open the selected book on its last chapter before the mission.
    bool campaign_final{false};
    /// Suppress the startup logo.
    bool skip_intro{};
    /// Leave effects, music and movie sound off.
    bool mute{};
    /// Where the picture the run ends on is written (`--snapshot`); empty
    /// writes none.
    std::filesystem::path snapshot{};
    /// The frames the run draws (`--frames`); none draws until the window
    /// closes, or one frame in a run with no window.
    std::optional<std::size_t> frame_limit{};
    /// The file of device events the run plays (`--input-events`); empty
    /// for none.
    std::filesystem::path input_events{};
    /// Built-in map for a headless terrain or skirmish check, empty for the menu.
    std::string terrain_map{};
    oa::app::GroundPresenter ground{};
    /// Ticks requested for a headless match, including zero for the start alone.
    std::optional<std::size_t> match_ticks{};
    /// Optional running skirmish at the instant the local outcome is decided.
    /// Its owner keeps the game, player store and desktop alive through run().
    const MatchFinish* finish{};
    /// Borrowed for the run. Without a match F2 previews the installed panels.
    ui::ingame_menus::Menus* battle_menus{};
    /// For a match started here, the desktop owner binds its services to the
    /// active game, rules and mission kind. They must outlive the open panel.
    std::function<ui::ingame_menus::Menus&(KingdomsGame&, KingdomsMatchSettings&, int32_t)>
        live_menus{};
    /// Seed for both match generators, including zero. Empty uses the clocks.
    std::optional<uint32_t> seed{};
    /// File requested for the per-tick trace, empty for no trace.
    std::filesystem::path trace_digest{};
    /// Give the local commander a movement order at match start.
    bool give_orders{};
    /// Requested skirmish display size in pixels, zero for the default view.
    int match_width{};
    int match_height{};
    /// Multiplayer services owned by the running game for this launch.
    ui::screens_multiplayer::Session* multiplayer{};
    /// Active profile id and optional Kingdoms user folder.
    std::string mod_id{};
    std::filesystem::path user_folder{};
    /// Mutators named by `--mutator`, as the player wrote them. Empty plays none.
    std::vector<std::string> mutators{};
    /// The version required of each entry of `mutators`. Empty when none was required.
    std::vector<std::string> mutator_versions{};
    /// True when `--no-mutators` was given: the start plays none.
    bool no_mutators{false};
    /// Directory holding an isolated player's SavedGames, empty for installed profiles.
    std::filesystem::path profiles{};
    /// Clock for movie playback and pointer timing. Empty selects the platform clock.
    uint32_t (*clock_ms)(){};
    /// Active profile and match request receiver, borrowed for run(). Empty for the menu preview.
    const ui::screens_loadsave::SaveSession* saves{};
    MessageSource messages{};
    /// Recording named by `--play-demo`. Empty when this start is not watching one.
    std::filesystem::path play_demo{};
    /// File named by `--net-record` for the next network game's recording.
    /// Empty when the option was not given.
    std::filesystem::path net_record{};
    /// Player name from `--player-name`. Empty when the option was not given.
    std::string host_player{};
    /// Battle name from `--game-name`. Empty when the option was not given.
    std::string host_game{};
    /// Password from `--game-password`. Empty when the option was not given.
    std::string host_password{};
    /// The mod folder layered over the game data before units, maps and menus
    /// are read. Empty plays the installation alone.
    std::filesystem::path mod_folder{};
    /// The profile file `--mod` named. Empty resolves the folder's own file.
    std::filesystem::path mod_file{};
    /// True when `--check-map-side` was given.
    bool check_map_side{false};
    /// Two library specs, an installed brain id, a folder or `builtin`,
    /// separated by a comma. Empty leaves the original computer player.
    std::string brain_match{};
    /// Levels for those seats (`--brain-levels`). Empty selects each brain's
    /// first level, and hard for a built-in seat. The built-in word is stored
    /// and printed. The original computer player has one profile, so the word
    /// does not change its orders.
    std::string brain_levels{};
    /// Sides for those seats (`--brain-sides`), two numbers in the game's
    /// side list. Empty leaves seat 1 on side 0 and seat 2 on side 1.
    std::string brain_sides{};
    /// Map named by `--brain-map`. Empty when that option was not given.
    /// `--terrain` wins when both name a map.
    std::string brain_map{};
    /// Bare language word on the command line (`german`, `french`, …).
    /// Empty when the command named none. It decides this run.
    std::string interface_language{};
};

/// Starts Kingdoms, reaches the main menu, draws its background picture and
/// its controls as they rest, and presents them, then returns.
///
/// With `terrain_map`, checks one headless view. A native match snapshot
/// accepts pointer moves in game coordinates on its single display frame.
/// A terrain snapshot draws the ground around the first marker. With
/// `match_ticks`, the report covers placement and the requested ticks.
/// At 640x480 a match snapshot draws the partial desktop and reports
/// missing layers. A blocked start lists pending services and writes no trace.
///
/// The background is the picture the menu's first control names for the
/// state it opens in: a frame of a sequence in a picture list under
/// `anims/`, whose JPEG layers are read, stored as 16-bit samples and drawn
/// into a frame of the menu's size. A picture of another kind, or one placed
/// by an anchor, is not drawn and ends the start with its reason. Then each
/// control is drawn over it: its picture for the state it opens in, and a
/// static control's text in its font, the Version control showing the
/// game's version. The main menu's four movie buttons draw nothing at rest.
/// A picture or font that cannot be drawn ends the start with its reason.
///
/// The pointer's cursor is drawn over the menu at the pointer, which rests
/// at 0,0 until it moves. The pointer and keys reach the menu from the
/// window, or from `input_events` (menu_input.hpp says what they do): Exit
/// ends the run, Credits plays a movie and Play the Machine opens setup. Play checks the same
/// start as the headless run. A blocked start stays on the setup screen.
/// Escape leaves a movie or returns from an opened screen.
/// PlayPlayer opens the multiplayer connection screen.
///
/// Without `headless` the start opens a window through the shell's renderer
/// host and presents the frame in it, frame after frame, until the window
/// is asked to close, Exit is clicked or `frame_limit` frames are drawn. With `headless` it
/// opens no window and draws one frame, or `frame_limit` frames.
///
/// At the first frame the report goes to standard output: the game's name,
/// how many archives were mounted, the line `main menu`, the menu's
/// controls, the picture drawn and the frame's size, a line for each
/// control saying what it is and what of it is drawn, whether the frame is
/// presented, and what this start cannot do. With `snapshot`, the picture
/// the run ends on is written there as a binary PPM: with a window, read
/// back from its renderer on the last of `frame_limit` frames (a run that
/// ends sooner says so and writes none); without one,
/// the frame in the window's colours. A start that cannot reach the menu,
/// draw its picture or write the snapshot writes the reason to standard
/// error.
///
/// @param launch the folder and what the run is asked to do
/// @return 0 for a successful run, 1 for a load, drawing or file error,
///     2 for invalid view options or a match that cannot start
[[nodiscard]] int run(const Launch& launch);

/// The options this start honours: `--game`, `--game-dir`, `--skip-intro`,
/// `--mute`, `--preferences-file`, `--headless-check`, `--frames`,
/// `--snapshot`, `--input-events`, `--terrain`, `--match-ticks`, `--seed`,
/// `--trace-digest`, `--give-orders`, `--resolution`, `--play-demo`, `--net-record`, `--mutator`,
/// `--no-mutators`, `--user-folder`, `--host`, `--join`, `--player-name`,
/// `--game-name`, `--game-password`, `--mod`, `--mod-dir`, `--check-map-side`,
/// `--brain-match`, `--brain-levels`, `--brain-sides`, `--brain-map` and
/// `--language`. `--host` and `--join` select the headless
/// network opening exchange. `--player-name`, `--game-name` and `--game-password`
/// fill the host form on a start that opens the menu. `--mutator` names a
/// package in the run's Mutators folder. `--no-mutators` plays none. `--mod`
/// names a profile file and `--mod-dir` layers a folder over the game data.
/// `--check-map-side` needs `--headless-check` and a mod folder, and reports
/// whether the map picker keeps a map past 1280 cells. `--language WORD`
/// chooses a language this game can show, including one a pack adds. The word
/// is kept as given until the packs have been read.
///
/// @return the options, valid for the process
[[nodiscard]] std::span<const std::string_view> honoured_options() noexcept;

/// Starts Kingdoms from what the command line gave.
///
/// The first command word that is not one of honoured_options() ends the
/// start: standard error names it, nothing is read and the status is 2. So
/// does `--frames 0`, and `--snapshot` with a window but without `--frames`.
/// A headless host or join exchanges player setup over loopback and exits.
/// `--player-name`, `--game-name` and `--game-password` longer than 15
/// characters are refused. Otherwise the folder, `--headless-check`,
/// `--frames`, `--snapshot`, `--input-events`, `--terrain`, `--match-ticks`,
/// `--seed`, `--trace-digest`, `--mutator`, `--no-mutators`, `--user-folder`,
/// the host-form names, the mod folder and `--mod` go to run().
/// `--check-map-side` goes there with `--headless-check`. `--brain-match`
/// names one library spec for each of two seats: an installed id, a folder,
/// or `builtin`. `--brain-levels` names one level for each of those seats.
/// A brain's level is a level id; empty uses its first. A built-in level is
/// `easy`, `medium` or `hard`, and empty is `hard`. When `--terrain` is empty,
/// `--brain-map` is the map. `--language` without a word is refused. Its word
/// goes to run() as given.
///
/// @param facts the folder, the command words and the run's options
/// @return 2 when an option was refused, else what run() returns
[[nodiscard]] int start_from_command_line(const oa::app::GameStartFacts& facts);

/// The start the program's table of games calls for `--game kingdoms`. It
/// writes one line to standard error naming the machine's row of budgets,
/// `open-annihilation: device budget: <row> (terrain cache <units> units)`,
/// then returns what start_from_command_line returns.
///
/// @param facts the folder, the command words and the run's options
/// @return what start_from_command_line returns
[[nodiscard]] int start_program(const oa::app::GameStartFacts& facts);

/// Mutators named on the command line, resolved once against a user folder.
struct CommandMutators {
    /// The packages to play, in the order given. Empty plays none.
    std::vector<oa::data::mutators::ResolvedMutator> chosen{};
    /// A mutator that cannot be played, in the words the Total Annihilation
    /// start reports. Empty when the list can be played.
    std::string error{};
    /// The `--no-mutators` refusal, when that flag named a list. Empty otherwise.
    std::string refused{};
};

/// Resolves `launch.mutators` in `user_folder`'s Mutators directory.
///
/// Uses the shared listing, `resolve_run_choice` and `list_refusal`, as the
/// Total Annihilation start does. `--no-mutators` plays none and, when names
/// were given, says so in `refused`. A missing package, a version that is not
/// installed, and a list the manifests refuse are `error`, and the run ends
/// with status 2.
///
/// @param launch the start, including the names and `--no-mutators`
/// @param user_folder the folder this run keeps the player's files in
/// @return the packages, or the refusal
[[nodiscard]] CommandMutators
resolve_command_mutators(const Launch& launch, const std::filesystem::path& user_folder);

} // namespace oa::kingdoms::app
