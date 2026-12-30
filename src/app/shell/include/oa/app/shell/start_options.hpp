// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a start was asked on the command line, as far as every game's start
// reads it: the folders, the game, the files to open, the window and the
// checks of the windows before a game. Each game's own options follow in its
// own record.
#pragma once

#include "oa/app/shell/command_replay_seek.hpp"
#include "oa/ui/engine_settings.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace oa::app {

namespace fs = std::filesystem;

/// Where the Game files screen's check goes (--game-files-route).
enum class GameFilesRoute : uint8_t {
    folder,        ///< Choose folder: a folder copied in (default)
    demo,          ///< Choose installer: the demo's installer
    copy_yourself, ///< I have copied it: files the player copied into the game folder's parent
    manage,        ///< the management state over an installed folder
};

/// What the Game files screen's check expects (--game-files-expect).
enum class GameFilesExpect : uint8_t {
    main_menu,    ///< the route ends at the main menu (default)
    stopped_kept, ///< Stop, Keep what was copied, then quit (with --game-files-stop-after)
    resumed,      ///< the continue banner, the same folder chosen, files skipped, main menu
    not_a_game,   ///< the problem "This folder does not hold a Total Annihilation installation"
    short_space,  ///< the problem "Not enough space"
    next_start,   ///< the manage route's change applied by the next start's recovery
};

/// Whether the game holds its self-checks: the --check-* options and
/// --reclaim-check, with which it drives itself and reports a verdict for the
/// native checks. A build configured with OA_SELF_CHECKS=OFF, as the release
/// packages are, leaves them out and refuses those options.
#if defined(OA_SELF_CHECKS) && OA_SELF_CHECKS == 0
inline constexpr bool self_checks_built = false;
#else
inline constexpr bool self_checks_built = true;
#endif

/// The part of the command line every game's start reads.
struct StartOptions {
    /// The engine's build, its version and the commit it was built from
    /// (OA_ENGINE_BUILD, cmake/OaEngineBuild.cmake); main() sets it. A
    /// replay the Library's background read could not play is read again
    /// under another build. Empty where nothing set it.
    std::string engine_build{};
    /// Empty until main() resolves it when --game-dir is not passed.
    fs::path game_dir;
    /// The command line named the game with `--game`.
    bool game_named = false;
    /// The word `--game` was given, empty when it was not. main() asks the
    /// table of game starts for it; empty leaves the choice to the start. The choice is not
    /// remembered.
    std::string game{};
    /// Every option and switch the command line gave, in order, without the
    /// values the options took. Another game's start refuses the ones it
    /// cannot honour.
    std::vector<std::string> command_words{};
    /// The destination consumed by --join, empty for other starts.
    std::string join_address{};
    /// True when the command line named --game-dir, set before
    /// find_game_directory fills game_dir. That folder is played as it
    /// stands: the content check still runs, and its notice stays closed.
    bool game_dir_named = false;
    /// Opens the folder dialog even when a usable folder is remembered.
    bool choose_game_dir = false;
    /// Where data the engine unpacks is kept (--data-dir); unset: the
    /// platform's per-user data folder.
    std::optional<fs::path> data_dir;
    std::vector<fs::path> archives;
    /// A mod profile (oamod.yaml) resolved instead of the game folder's
    /// (--mod); empty for none.
    fs::path mod_file;
    /// A mod folder layered over the game folder (--mod-dir); empty to play
    /// the one the preferences remember, if any.
    fs::path mod_dir;
    /// Plays the game folder without the remembered mod folder (--base-game).
    bool base_game = false;
    /// Plays this run with no mutators (--no-mutators). A list `--mutator`
    /// or a launch file names is refused and logged, and none is applied.
    /// The last set of each setup is left as it is.
    bool no_mutators = false;
    /// Mutators for this run (--mutator PATH|ID[:OPTION=VALUE,...]), each
    /// value as written, in the order given. Empty applies none.
    std::vector<std::string> mutators;
    /// The version a launch required of each entry of `mutators`. Empty when
    /// the file named none, and for an entry `--mutator` named.
    std::vector<std::string> mutator_versions{};
    /// Uses this layout for one run (--keys ID|PATH): an installed id, a folder
    /// holding oakeys.yaml, or an oakeys.yaml file. Empty uses the preferences.
    /// Nothing is saved.
    std::string keys{};
    /// Plays oa-default with no own changes for one run (--keys-reset). Nothing
    /// is saved. Refused together with `--keys`.
    bool keys_reset = false;
    /// The base game and expansions for this run (--content
    /// GAME[:EXPANSION,...]). Empty when the run uses the remembered choice.
    /// It is not written to the preferences, and the mounted files change
    /// with the next mount.
    std::string content{};
    /// Prints the resolved profile of --mod, or of the --game-dir folder,
    /// with its hashes, then exits (--print-profile).
    bool print_profile = false;
    /// Resolves a profile that turns on hacks this build does not implement
    /// yet, warning about each instead of refusing it, for development
    /// (--accept-unimplemented-hacks).
    bool accept_unimplemented_hacks = false;
    fs::path snapshot;
    /// The installed map named for a headless terrain snapshot.
    std::string terrain_map{};
    /// --input-events: a file of device events a game started by --game
    /// reads and plays at the frames it names; empty when not given.
    fs::path input_events;
    std::optional<fs::path> preferences_file;
    /// The player's own folder, which holds the saved games, screenshots,
    /// films, recordings and mods (--user-folder); unset: the preferences'
    /// key, else "Open Annihilation" in the Documents folder, or beside a
    /// named --preferences-file.
    std::optional<fs::path> user_folder;
    /// A folder the run's log is written into, whatever kind of run it is
    /// (--log-dir): a program that cannot read the game's output, such as
    /// Windows 95's command prompt, reads the file instead.
    std::optional<fs::path> log_dir;
    std::optional<std::size_t> frame_limit;
    std::optional<std::size_t> benchmark_frames;
    /// Headless in-match run: ticks to simulate, output size, per-side army.
    std::optional<std::size_t> match_ticks;
    /// Two seats of a headless brain match: installed ids, folders or builtin
    /// (--brain-match). Empty means this run is not a brain match.
    std::string brain_match;
    /// Levels for those seats (--brain-levels). Empty selects each brain's
    /// first level, and hard for a built-in player.
    std::string brain_levels;
    /// The side each of those seats plays (--brain-sides): two numbers in the
    /// game's side list, 0 for its first side. Empty puts seat 1 on side 0
    /// and seat 2 on side 1. It needs --brain-match.
    std::string brain_sides;
    /// The map the brain match plays (--brain-map).
    std::string brain_map;
    /// A brain that runs beside every computer seat (--brain-shadow). Empty
    /// means this run has no shadow. An id, or a folder path.
    std::string brain_shadow;
    /// Sections the shadow compares (--brain-shadow-sections). Empty compares
    /// every section.
    std::string brain_shadow_sections;
    /// Where the shadow writes its call logs (--brain-shadow-log). Empty
    /// writes none.
    std::string brain_shadow_log;
    int match_width = 640;
    int match_height = 480;
    /// --resolution was given: a run with a window opens it at match_width by
    /// match_height instead of kDefaultWindowWidth by kDefaultWindowHeight.
    bool window_resolution = false;
    /// --stage FILE: after the headless skirmish starts (and any --combat
    /// armies), or in the normal skirmish-battle showcase, the actions the
    /// file lists, one a line: "unit PLAYER TYPE DX
    /// DZ [FROM]" places a finished unit of a player DX, DZ map pixels from
    /// where the first unit of player FROM (the owner by default) stood when
    /// the stage began, "build TYPE DX DZ" queues the last unit placed to
    /// build a type DX, DZ map pixels from it, "stockpile ROUNDS"
    /// has the last unit placed build rounds for its first weapon, and
    /// "console LINE" enters a chat line as the local player. "place PLAYER
    /// TYPE X Z [FACING]" places a finished unit at a map pixel, "group NAME"
    /// gathers the units placed after it, "move GROUP X Z", "patrol GROUP X Z",
    /// "attack GROUP TARGETS", "attack-ground GROUP X Z" and "guard GROUP
    /// GUARDED" order a group's live units, "patrol-all PLAYER X Z
    /// [KEPT_GROUP]" sends every live unit of a player on patrol, "queue TYPE
    /// COUNT" adds to the last placed factory's build queue, and "at TICK"
    /// before any action runs it before that match tick instead. In the normal
    /// window, "view X Z ZOOM YAW PITCH" changes only the presentation
    /// (src/totala/app/README.md).
    fs::path stage_file;
    /// A fresh headless savegame run of a skirmish first gives a factory
    /// queue, a building, a patrol, a guard and a move. A headless campaign
    /// run gives the player's units orders towards the mission's victory, at
    /// its start and every 300 of its ticks, and plays on through the end
    /// screen and, after a victory, into the next mission; a savegame run of
    /// a campaign mission gives those orders once, at its start. Two ticks
    /// before the save, a savegame run also sets a feature burning, starts a
    /// die and a reclamate sequence and clears a feature away.
    bool give_orders = false;
    bool skip_intro = false;
    bool headless_check = false;
    bool mute = false;
    /// Starts a headless skirmish, shuts it down and starts it again, and checks
    /// each match's digest against a fresh process.
    bool check_game_restart = false;
    /// Plays a skirmish, switches to Kingdoms and back in this process, and
    /// checks each match's digest against a fresh process.
    bool check_game_switch = false;
    /// Walks the first-run setup over the main menu: a built-in language, a
    /// pack that fails and then retries, Skip setup, and both online choices.
    bool check_first_run = false;
    /// Walks language, the game and the copy in the pre-game window, then
    /// continues at online features over the main menu. The named --game-dir
    /// is what the menu plays; the window copies the check's install.
    bool check_setup_window = false;
    /// The feed a self-check looks at instead of the published one.
    /// Empty uses the published feed.
    std::optional<std::string> update_feed;
    /// Keys that may sign `update_feed`, each `ID=ed25519:KEY`.
    std::vector<std::string> update_keys;
    /// --update-channel: `stable` or `testing`, the channel this run looks
    /// for a new release on in place of Settings' Update channel. Every
    /// build. Empty reads the setting.
    std::string update_channel;
    /// Serves a feed and checks the question a new release asks.
    bool check_update_offer = false;
    /// The version this start replaced. The first settled main menu says so
    /// once, when this build is newer.
    std::optional<std::string> updated_from;
    /// A folder the self-check installs into, which gives this build a route.
    std::optional<fs::path> update_install_folder;
    /// Checks, downloads and quits, with no prompt. Needs a feed.
    bool update_and_quit = false;
    /// Serves a package and checks the download, the ready prompt and the hand-off.
    bool check_update_download = false;
    /// The version this start replaced by rolling back. Every build. The
    /// settled main menu says it is back on this build.
    std::optional<std::string> rolled_back_from;
    /// Why that roll back happened: `failed-starts` or `player`.
    std::string roll_back_reason;
    /// Checks confirming, the prompt, Roll back… and that a check is not a start.
    bool check_update_roll_back = false;
    /// Which part of --check-update-roll-back to run.
    std::string roll_back_case;
    /// Opens every Open Annihilation screen in English, German, French,
    /// Spanish, Italian and Simplified Chinese, or in the languages
    /// check_languages names, at 640x480 and 1280x720, and fails when any
    /// text is wider than its box or crosses another text.
    bool check_text_fit = false;
    /// --check-game-files: the Game files screen driven through a route by scripted hooks.
    bool check_game_files = false;
    /// --no-game-files-screen: with no usable game folder, the notice with its look-again
    /// button instead of the Game files screen, where the platform offers both.
    bool no_game_files_screen = false;
    /// --game-files-route folder|demo|copy-yourself|manage: the check's route.
    GameFilesRoute game_files_route{};
    /// --game-files-expect main-menu|stopped-kept|resumed|not-a-game|short-space|next-start:
    /// what the check expects the route to reach.
    GameFilesExpect game_files_expect{};
    /// --game-files-source PATH: the folder, or the installer, the check's picker answers.
    fs::path game_files_source{};
    /// --game-files-free-bytes N: the free space the check's hooks report.
    std::optional<uint64_t> game_files_free_bytes{};
    /// --game-files-copy-rate BYTES: the bytes a second the check's copy is held to.
    std::optional<uint64_t> game_files_copy_rate{};
    /// --game-files-stop-after BYTES: the check presses Stop once this much was copied.
    std::optional<uint64_t> game_files_stop_after{};
    /// Drives the Open Annihilation settings through the SDL presenter: the OA
    /// button on the main menu and in the in-game menu, the dialog over each,
    /// its sections, controls, keys, OK, Cancel and Restore defaults, the
    /// preferences it writes, and each setting taking effect.
    bool check_engine_settings = false;
    /// --open FILE and --install-mod FILE, repeated, and the bare arguments
    /// that name a .oamod, .oalang, .oamap, .oamut, .oabrain, .oakeys or .oareg file, any case: files to
    /// open once the main menu shows; absolute, in the order given.
    std::vector<fs::path> open_files;
    /// Opens the Library from the main menu's OA button over a feed of
    /// made-up packages, wears the button's dot while updates wait, carries
    /// out the Library's actions, opens Settings over it and it over
    /// Settings, and keeps the in-match OA button on Settings.
    bool check_library = false;
    /// --renderer=software|hardware-2d|full-3d, or its older
    /// forms --hardware-acceleration=off|basic|full (Software, Hardware 2D,
    /// Full 3D), --hardware-acceleration (Full 3D) and
    /// --no-hardware-acceleration (Software): decides the renderer for the
    /// run whatever the settings say, and is never saved; empty when no flag
    /// was given.
    std::optional<oa::ui::engine_settings::Renderer> renderer;
    /// The level of hardware acceleration the renderer flags' renderer
    /// presents with (RendererInfo::acceleration); empty with renderer.
    std::optional<oa::ui::engine_settings::HardwareAcceleration> hardware_acceleration;
    /// --force-capable, which only --check-render-tiers, --check-build-preview,
    /// --check-dialog-backdrop, --check-engine-settings, --check-kill-board and
    /// Kingdoms' --input-events take: the renderer
    /// counts as one the graphics card could scale the frames on, so that the
    /// accelerated tier runs on SDL's software renderer, and neither the
    /// environment's render driver nor SDL's software renderer locks Hardware
    /// acceleration or Vertical sync. It never lifts the 2 GiB rule.
    bool force_capable = false;
    /// --display-modes MODES, which only unattended runs take: a made-up
    /// monitor in place of the display's own report, for checks on SDL's
    /// dummy video driver, whose display reports no modes. MODES lists them
    /// separated by commas, each WIDTHxHEIGHT, optionally with a rate after an
    /// @ and a density after a /, the first also the desktop's, or is "none"
    /// for a monitor that reports nothing (oa::platform::display_modes::report_from_text).
    /// Empty for the display's own.
    std::string display_modes;
    /// --native-density: for this run the window opens at the display's own
    /// pixel density whatever the Native pixel density setting and the rule
    /// for it say (render_policy::decide_native_density), except under 2 GiB
    /// of memory or with a flag that names Off; it is never saved. With
    /// --check-render-tiers the check runs its density case.
    bool native_density = false;
    /// The platform the game is built for opens every window at the
    /// display's own pixel density (the OA_NATIVE_DENSITY_WINDOWS build
    /// option, which main sets before the run starts); false on the desktop.
    /// The Native pixel density setting is then always on.
    bool native_density_windows = false;
    /// Scripted runs (fixed clock, navigation and menu checks, benchmarks,
    /// frame limits, snapshots, and the extension's): nobody is there to answer
    /// a dialog.
    bool unattended = false;
    /// Set by the checks: no wall-clock input reaches the match or the frame.
    bool fixed_clock = false;
    /// Set by --render-fault create: every render driver but SDL's software
    /// one refuses.
    bool refuse_render_drivers = false;
    /// Installs made-up mod packages through each of the main menu's
    /// questions, by a dropped file and the command line, rolls a mod back in
    /// the Library, and replaces and rolls back the mod played across soft
    /// restarts, checking the player's Mods folder after each.
    bool check_mod_install = false;
    /// An extension's option lets a program on this machine control the run
    /// (option_effect::remote_controlled): the main loop runs every frame
    /// while the window is inactive, and the battle room says the run can be
    /// remote-controlled.
    bool remote_controlled = false;
    /// On Windows, a player's run without the -d switch opens its window full
    /// screen; unattended runs and video captures keep a window.
    bool start_full_screen = false;
    /// Trace stream (oa/sim/match_runtime/match_trace.hpp) of each match the run starts,
    /// and its optional per-slot unit dump; a new match rewrites both files.
    fs::path trace_digest;
    /// Argument for the generator seeder in place of mission start's
    /// performance-counter sum, so two runs start from the same state.
    std::optional<uint32_t> seed;
    /// The MP4 a video capture of the run makes (video_capture.hpp); empty
    /// for none.
    fs::path capture_video;
    /// The switch line chose a window or the full screen itself (-d or -df),
    /// so the remembered window's place and size stay out of the way.
    bool window_mode_named = false;
    /// The recording `--replay-index` names. Empty when that pass was not asked.
    /// Kept here so a game other than Total Annihilation can run the same pass.
    /// Total Annihilation also keeps the path on its own options.
    fs::path shared_replay_index{};
    /// The file `--output` names. The index pass writes the timeline there.
    /// Empty when `--output` was not given.
    fs::path shared_replay_output{};
    /// Jumps `--replay-seek` named, in the order given. Empty when none were.
    std::vector<CommandReplaySeek> replay_seeks{};
};

} // namespace oa::app
