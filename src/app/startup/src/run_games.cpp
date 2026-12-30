// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/startup/run_games.hpp"

#include "kingdoms_turn.hpp"
#include "oa/app/game_files/kingdoms_check.hpp"
#include "oa/app/game_switch.hpp"
#include "oa/app/shell/game_picker.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/app/startup/game_files_check.hpp"
#include "oa/app/startup/game_picker_window.hpp"
#include "oa/app/startup/host_display.hpp"
#include "oa/app/startup/library_demo_download.hpp"
#include "oa/app/startup/player_folder.hpp"
#include "oa/app/startup/setup_before_game.hpp"
#include "oa/app/startup/window_handover.hpp"
#include "oa/app/startup/setup_script.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/settings/profile.hpp"
#include "oa/ui/settings/settings.hpp"
#include "status_stream.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

namespace fs = std::filesystem;
namespace menus = oa::ui::settings;
using Slot = oa::ui::library::GameSlot;

/// Whether a window opens at the display's own pixel density by itself.
constexpr bool kNativeDensityWindows = OA_NATIVE_DENSITY_WINDOWS != 0;
/// Whether the build's touch controls are on from the start.
constexpr bool kTouchFirst = OA_TOUCH_FIRST != 0;

/// Moves the settings earlier versions kept for Kingdoms alone into the keys
/// both games read. A later start finds nothing left to move.
///
/// @param file the player's preferences
void move_old_settings(const fs::path& file) {
    namespace prefs = oa::platform::preferences;
    try {
        auto values = prefs::load(file);
        if (oa::ui::settings::move_old_profile_settings(values))
            prefs::save(file, values);
    } catch (const std::exception&) {
        // The regular start reports a damaged preferences file.
    }
}

/// Runs the program's first start in a window of its own: language, the games
/// and copying, before either game has a runtime.
///
/// @param host opens the window, which the caller closes once it knows what
///     comes next
/// @param options the parsed command line
/// @param download brings a demo in
/// @param script a script's presses; null without them
/// @return how it ended
SetupBefore first_start(
    HostDisplay& host,
    const StartOptions& options,
    LibraryDemoDownload& download,
    const SetupScript* script
) {
    const fs::path player = player_folder(options).value_or(fs::path{});
    // A folder the system will not show may already hold the games.
    if (!player.empty() && user_folder_access(player) == UserFolderAccess::refused)
        throw std::runtime_error(refused_user_folder_message(player));
    StartOptions window_options = options;
    window_options.native_density_windows = kNativeDensityWindows;
    host.initialize(window_options);
    SetupDisplay display{host.window, host.renderer_host.renderer(), &host.renderer_host};
    display.entry = SetupEntry::first_start;
    display.games.assign(all_games.begin(), all_games.end());
    display.demos = &download;
    display.script = script;
    return run_setup_before_game(options, display, true, {});
}

/// Tells whether the command line leaves a start that finds no game to the
/// setup. A named folder, archives, a stage or a check say what to play.
///
/// @param options the parsed command line
/// @param lists_content the run only lists a game's content
/// @return true when the setup may ask
bool first_start_allowed(const StartOptions& options, bool lists_content) {
    return options.game_dir.empty() && options.archives.empty() && options.stage_file.empty() &&
           !options.benchmark_frames && !options.check_first_run && !options.check_setup_window &&
           !options.check_library && !options.check_game_files && !options.no_game_files_screen &&
           !lists_content;
}

/// Tells whether the run loop has a row for a registered game: this program
/// then looks for its data, offers it and remembers it.
///
/// @param start the registered game
/// @return false for a game only the command line can name
bool run_loop_plays(const GameStart& start) {
    return std::ranges::any_of(all_games, [&](GameId game) {
        return game_row(game).token() == start.id;
    });
}

/// Starts a registered game the run loop has no row for, with the facts
/// every start is given. No folder is looked for, no picker or Library offers
/// it, and it is not remembered as the game played last.
///
/// @param request the launch, whose command line names the game
/// @return the program's exit status
int start_unlisted_game(const RunRequest& request) {
    StartOptions options = request.parsed;
    request.set_usual_aside(request.program);
    LibraryDemoDownload download(options);
    GameLibrary services(download, options);
    // The command line chose this game, so the Library offers no other.
    services.begin_turn(options, {.command_line_chose = true});
    const auto battle = request.battle(request.program, options);
    const auto status = game_files::start_named_game(
        options,
        request.starts,
        services,
        game_files_hooks(),
        {},
        [](const StartOptions&, const game_files::ImportPaths&, game_files::LocatedInstall&) {
            return false;
        },
        request.room(),
        std::cout,
        battle->renderer(),
        records_place(options)
    );
    if (!status)
        throw std::runtime_error("This build cannot start " + options.game + ".");
    automation::finish_status_lines(*status);
    return *status;
}

/// Tells whether this build can start every game. One that starts a single
/// game looks for no other and shows no picker.
///
/// @param starts the games this build can start
/// @return true when each game's token names a start
bool every_game_starts(std::span<const GameStart> starts) {
    return std::ranges::all_of(all_games, [&](GameId game) {
        return find_game_start(starts, game_row(game).token()) != nullptr;
    });
}

/// Returns the game a launch goes straight to because the search of this
/// machine discovered it while the usual game is missing. The picker, a named
/// game or folder and a remembered game come first.
///
/// @param folders the installations found
/// @param facts how the launch was made; its two install facts are filled here
/// @return the discovered game; nothing when the launch starts as usual
std::optional<GameId> discovered_alone(const GameFolders& folders, menus::Discovery facts) {
    facts.usual_installed = !folders[game_row(usual_game).full()].empty();
    for (const GameId game : all_games) {
        facts.other_found = game != usual_game && folders.found(game).discovered;
        if (facts.start_other())
            return game;
    }
    return std::nullopt;
}

} // namespace

int game_files_status([[maybe_unused]] const StartOptions& options, int status) {
    if constexpr (self_checks_built)
        if (options.check_game_files)
            return finish_files_check(options, status, finish_game_files_check);
    return status;
}

int run_games(const RunRequest& request) {
    namespace prefs = oa::platform::preferences;
    StartOptions& parsed = request.parsed;
    const std::span<const GameStart> starts = request.starts;
    const bool forced = !parsed.game.empty();
    const auto* named = forced ? find_game_start(starts, parsed.game) : nullptr;
    if (forced && !named)
        throw std::runtime_error("--game must be " + game_start_ids(starts));
    if (named && !run_loop_plays(*named))
        return start_unlisted_game(request);
    const bool attended = !parsed.unattended && !parsed.headless_check &&
                          !parsed.remote_controlled && !unattended_display();
    const auto events =
        forced ? std::vector<automation::InputEvent>{} : choice_events(parsed.input_events);
    const SetupScript setup_input = setup_script(parsed.input_events);
    const SetupScript* const setup_presses = setup_input.events.empty() ? nullptr : &setup_input;
    const bool interactive = attended || parsed.remote_controlled || !parsed.input_events.empty();
    const bool profile = !parsed.check_game_restart && !parsed.check_game_switch &&
                         !parsed.check_game_files &&
                         (attended || parsed.preferences_file.has_value());
    if (profile)
        move_old_settings(preference_file(parsed.preferences_file));
    prefs::Values values;
    if (profile && !forced) {
        try {
            values = prefs::load(preference_file(parsed.preferences_file));
        } catch (const std::exception&) {
            // The regular start reports a damaged preferences file.
        }
    }
    std::optional<GameId> remembered;
    auto last = prefs::last_game(values);
    if (last)
        remembered = game_last_played(*last);
    const bool every_game = every_game_starts(starts);
    GameFolders folders;
    if ((interactive || remembered || parsed.check_library) &&
        (!parsed.check_game_files || !events.empty()) && every_game) {
        StartOptions discovery = parsed;
        // A folder named beside another game is that game's, and the
        // usual game's search does not take it.
        if (forced && named->id != game_row(usual_game).token())
            discovery.game_dir.clear();
        folders = installed_games(discovery, values);
    }
    LibraryDemoDownload download(parsed);
    bool set_up_two = false;
    if (!forced && profile && (attended || setup_presses != nullptr) && folders.none() &&
        first_start_allowed(parsed, request.lists_content) && every_game) {
        HostDisplay host(request.frames);
        if (first_start(host, parsed, download, setup_presses) == SetupBefore::quit)
            return 0;
        // Two games lead to the picker below; one starts at once.
        const auto file = preference_file(parsed.preferences_file);
        values = prefs::load(file);
        folders = installed_games(parsed, values);
        const auto set_up = [&folders](GameId game) { return playable(folders, game); };
        const auto ready = std::ranges::count_if(all_games, set_up);
        set_up_two = ready > 1;
        if (ready == 1) {
            const GameId only = *std::ranges::find_if(all_games, set_up);
            const auto& row = game_row(only);
            prefs::remember_last_game(
                values, folders[row.full()].empty() ? row.demo_id() : row.token()
            );
            prefs::save(file, values);
            last = prefs::last_game(values);
            remembered = only;
            keep_window_for_game(only);
        } else
            keep_window_for_next_screen();
    }
    const bool both = every_game_installed(folders);
    const auto choice = choose_start(
        named ? named->id : std::string_view{}, remembered, both, attended || !events.empty()
    );
    // With only one discovered game there is no picker. Announce its
    // folder once, on that first menu, never on a switch from the Library.
    const auto discovered_game = discovered_alone(
        folders,
        {.interactive = attended ||
                        (parsed.preferences_file && !parsed.input_events.empty() && events.empty()),
         .forced = forced,
         .remembered = remembered.has_value(),
         .explicit_folder = !parsed.game_dir.empty()}
    );
    const bool discovered = discovered_game.has_value();
    GameId game = discovered_game.value_or(game_chosen(choice));
    const auto last_demo = [&last, &folders](GameId played) {
        return demo_last_played(folders, played, last.value_or(std::string{}));
    };
    // Let the player locate a missing game or play the other one.
    const bool missing_last =
        remembered && folders[game_row(*remembered).full()].empty() && !last_demo(*remembered);
    const bool ask = !choice || set_up_two ||
                     ((missing_last || (!remembered && !events.empty())) &&
                      (attended || !events.empty()) && every_game);
    bool picked_demo = false;
    bool open_files = false;
    bool open_installer = false;
    if (ask) {
        const auto picked = pick_game(parsed, request.frames, folders, events, set_up_two);
        if (!picked)
            return 0;
        else
            take_the_choice(*picked, game, picked_demo, open_files, open_installer);
    }
    // Locate, and Play the Demo with no demo, open the game files screen.
    // This start does not mount a full install in that screen's place.
    if (open_files || open_installer)
        leave_out_full_install(folders, game, parsed.game_dir);
    if (open_installer)
        parsed.game_files_route = GameFilesRoute::demo;
    const GameRow& starting = game_row(game);
    const bool demo =
        ask ? picked_demo
            : starting.starts_demo(
                  starting,
                  folders,
                  {.folder = parsed.game_dir, .named = forced, .demo_last = last_demo(game)}
              );
    GameLibrary games(download, parsed);
    games.folders = std::move(folders);
    games.playing = demo ? starting.demo() : starting.full();
    games.attended = attended;
    games.setup_input = setup_presses;
    OpenedFiles opened;
    const RunLoop loop{
        .request = request,
        .games = games,
        .opened = opened,
        .rows = {{request.usual, kingdoms_row()}},
        .forced = forced,
        .profile = profile,
        .attended = attended,
        .ask = ask,
        .demo = demo,
        .scripted_choice = !events.empty()
    };
    bool switched = false;
    for (;;) {
        games.requested.reset();
        apply_float_mode(game);
        const RunRow& run = loop.rows[static_cast<std::size_t>(game)];
        GameTurn turn{.loop = loop, .options = parsed, .switched = switched};
        games.begin_turn(
            turn.options,
            {
                .both_installed = every_game_installed(games.folders),
                .command_line_chose = forced,
                .phone = kTouchFirst,
                .playing = game,
                .found_from = discovered && !ask && !switched
                                  ? std::string_view(games.folders.found(game).from)
                                  : std::string_view{},
            }
        );
        // The size of the run's window, whichever game opens it. The
        // other game's menus keep their canvas and are scaled to it.
        if (parsed.window_resolution)
            games.viewport = {parsed.match_width, parsed.match_height};
        // What HostDisplay::initialize reads of the command line for its
        // window's pixel density, for the other game's window.
        games.density = {
            .flag = parsed.hardware_acceleration,
            .platform_native = parsed.native_density_windows,
            .asked = parsed.native_density,
            .unattended = parsed.unattended,
            .capture = !parsed.capture_video.empty()
        };
        // As the other game's window does (HostDisplay::initialize).
        games.remember_window =
            !parsed.unattended && !parsed.window_resolution && !parsed.window_mode_named;
        // The shell reads the result of an update as it binds the menu.
        // Only the first game should apply it.
        if (switched) {
            turn.options.updated_from.reset();
            turn.options.rolled_back_from.reset();
        }
        if (run.bind_menu)
            run.bind_menu(turn);
        if (switched) {
            turn.options.skip_intro = true;
            turn.options.command_words.clear();
            turn.options.game_dir = games.installed(games.playing);
        }
        run.place(turn);
        TurnEnd end = run.start(turn);
        if (end.kind == TurnEnd::Kind::other) {
            // The game that takes the turn over keeps its own settings.
            games.settings = nullptr;
            game = end.other;
            apply_float_mode(game);
            turn.taken_over = true;
            games.request.playing = game;
            games.playing = game_row(game).full();
            end = loop.rows[static_cast<std::size_t>(game)].start(turn);
        }
        if (end.kind == TurnEnd::Kind::left)
            return end.status;
        if (!float_mode_is_active(game))
            throw std::runtime_error("The game changed its floating-point precision");
        if (end.status != 0) {
            automation::finish_status_lines(end.status);
            return end.status;
        }
        if (profile && !forced && (attended || discovered || switched || games.requested || ask)) {
            const auto file = preference_file(parsed.preferences_file);
            auto saved = prefs::load(file);
            const auto& row = game_row(game);
            prefs::remember_last_game(
                saved, games.playing == row.demo() ? row.demo_id() : row.token()
            );
            prefs::save(file, saved);
        }
        if (!games.requested) {
            // The game played last is stored, so the helper starts it again.
            const int status =
                games.shell_updates && !turn.taken_over ? games.shell_updates->finish() : 0;
            automation::finish_status_lines(status);
            return status;
        }
        // A capture is of one game: that game made its video as it closed.
        if (!parsed.capture_video.empty()) {
            std::cout << "video capture: it ends with the switch of game; the game that "
                         "starts now is not captured\n";
            parsed.capture_video.clear();
        }
        games.playing = *games.requested;
        game = game_of(games.playing);
        switched = true;
    }
}

} // namespace oa::app
