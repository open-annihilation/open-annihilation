// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "kingdoms_turn.hpp"

#include "oa/app/game_files/game_files_import.hpp"
#include "oa/app/game_files/kingdoms_check.hpp"
#include "oa/app/game_files/kingdoms_start.hpp"
#include "oa/app/shell/game_files_hooks.hpp"
#include "oa/app/startup/game_files_check.hpp"
#include "oa/app/startup/game_files_screen.hpp"
#include "oa/app/startup/host_display.hpp"
#include "oa/app/startup/player_folder.hpp"
#include "oa/app/startup/setup_before_game.hpp"
#include "oa/app/startup/window_handover.hpp"
#include "oa/app/startup/setup_script.hpp"
#include "oa/app/startup/start_settings.hpp"
#include "oa/app/update/start_count.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/platform/system.hpp"
#include "status_stream.hpp"

#include <filesystem>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa::app {

namespace {

namespace fs = std::filesystem;

/// Kingdoms' menus are drawn over the shell's own Settings and Library.
void bind_kingdoms_menu(GameTurn& turn) {
    const RunLoop& loop = turn.loop;
    GameLibrary& games = loop.games;
    turn.player_files = player_folder(loop.request.parsed);
    games.request.files = turn.player_files ? &*turn.player_files : nullptr;
    games.request.ta_folder =
        &games.folders[oa::ui::library::slot_of(oa::platform::GameId::totala, false)];
    games.offers_folders = loop.profile && loop.attended;
    games.open_settings(loop.profile);
}

/// Kingdoms plays the Library's folder unless the command line named the
/// game, and is told of a skipped intro in its own words.
void place_kingdoms(GameTurn& turn) {
    const GameLibrary& games = turn.loop.games;
    if (turn.switched)
        turn.options.command_words.emplace_back("--skip-intro");
    if (!turn.loop.forced)
        turn.options.game_dir = games.installed(games.playing);
    else
        turn.options.game_dir_named = !turn.options.game_dir.empty();
}

/// Sets Kingdoms up for a start that has no folder for it: in the setup's own
/// window, as Total Annihilation is, or on a device's Game files screen.
///
/// @param options the start's options
/// @param policy how the window is sized and scaled
/// @param download brings its demo in
/// @param script a script's presses for the setup; null without them
/// @param paths the copy's destination
/// @param[out] selection the game and folder Play starts
/// @return true when the player chose Play
[[nodiscard]] bool choose_kingdoms_files(
    const StartOptions& options,
    const FramePolicy& policy,
    LibraryDemoDownload& download,
    const SetupScript* script,
    const game_files::ImportPaths& paths,
    game_files::LocatedInstall& selection
) {
    if (!options.check_game_files && !game_files_import_offered(game_files_hooks())) {
        HostDisplay host(policy);
        host.initialize(options);
        SetupDisplay setup{host.window, host.renderer_host.renderer(), &host.renderer_host};
        setup.entry = SetupEntry::first_start;
        setup.games = {GameId::kingdoms};
        setup.demos = &download;
        setup.script = script;
        setup.tones = game_row(GameId::kingdoms).tones;
        const SetupBefore end = run_setup_before_game(options, setup, true, {});
        if (end != SetupBefore::copied && end != SetupBefore::located)
            return false;
        const GameRow& row = game_row(GameId::kingdoms);
        const GameFolders found = installed_games(
            options, oa::platform::preferences::load(preference_file(options.preferences_file))
        );
        selection.folder = found[found[row.full()].empty() ? row.demo() : row.full()];
        selection.game_id = row.token();
        if (selection.folder.empty())
            return false;
        keep_window_for_game(GameId::kingdoms);
        return true;
    }
    GameFilesScreenCheckHooks check;
    if constexpr (self_checks_built) {
        if (options.check_game_files) {
            set_game_files_hooks(
                kingdoms_check().install(path_to_utf8(fs::absolute(options.game_files_source)))
            );
            check = {&kingdoms_check(), KingdomsCheck::pass<GameFilesScreen>};
        }
    }
    // The screen refuses to add a game while an earlier copy's files are there.
    game_files::drop_unfinished_kingdoms_copy(paths.documents);
    HostDisplay display(policy);
    display.initialize(options);
    const GameFilesScreenRequest request{
        .window = display.window,
        .renderer = display.renderer_host.renderer(),
        .host = &display.renderer_host,
        .paths = game_files::import_paths(
            paths.game_folder, data_folder_of(options).value_or(fs::path{})
        ),
        .version = game_files_version_text(),
        .preferences_file = options.preferences_file,
        .user_folder = paths.documents,
        .selection = &selection,
        .tones = game_row(GameId::kingdoms).tones,
        .check = check,
    };
    return run_game_files_screen(request) == GameFilesEnd::play;
}

/// Starts Kingdoms through the start table, with the setup first when it has no
/// folder. A device's Game files may choose Total Annihilation in its place.
TurnEnd start_kingdoms(GameTurn& turn) {
    const RunLoop& loop = turn.loop;
    GameLibrary& games = loop.games;
    const GameRow& row = game_row(GameId::kingdoms);
    StartOptions& options = turn.options;
    loop.request.set_usual_aside(loop.request.program);
    options.game = row.token();
    // As the usual game's start does: macOS and Windows count
    // an unconfirmed start before any game file is touched.
    if (guard_unconfirmed_start(loop.request.argc, loop.request.argv, options) == 0)
        return {.kind = TurnEnd::Kind::left};
    if (loop.opened.take(options))
        return {.kind = TurnEnd::Kind::left};
    // The menu keeps its canvas. The shell sizes the window and dialogs.
    if (options.window_resolution)
        std::erase(options.command_words, "--resolution");
    apply_stored_interface_language(options);
    // What a stop left half done in the player's folder, before the mod is
    // looked for. A run nobody watches does so only in a folder it was given.
    if (loop.attended || options.user_folder || options.preferences_file)
        recover_package_installs(options);
    games.place_waiting_files();
    bool cancelled = false;
    const auto battle = loop.request.battle(loop.request.program, options);
    // A native check can answer Settings' folder picker on the dummy display.
    std::optional<GameFilesHooks> saved_hooks;
    if constexpr (self_checks_built) {
        if (options.user_folder && options.preferences_file && !options.input_events.empty()) {
            const auto source = events_member(options.input_events, "copy_from");
            if (source && source->string()) {
                saved_hooks = game_files_hooks();
                set_game_files_hooks(kingdoms_check().install(*source->string()));
            }
        }
    }
    std::optional<int> result = game_files::start_named_game(
        options,
        loop.request.starts,
        games,
        game_files_hooks(),
        loop.forced ? oa::platform::environment_value(row.environment).value_or("") : "",
        [&](const StartOptions&,
            const game_files::ImportPaths& paths,
            game_files::LocatedInstall& selected) {
            cancelled = !choose_kingdoms_files(
                options, loop.request.frames, games.download, games.setup_input, paths, selected
            );
            if (!cancelled && selected.game_id == row.token()) {
                const DemoRelease& demo = *row.demo_files;
                games.playing =
                    archive_matches(selected.folder / std::string(demo.archive_name), demo)
                        ? row.demo()
                        : row.full();
                games.folders[games.playing] = selected.folder;
            }
            return !cancelled;
        },
        loop.request.room(),
        std::cout,
        battle->renderer(),
        records_place(options)
    );
    if (saved_hooks)
        set_game_files_hooks(*saved_hooks);
    games.leave_removal();
    // The outgoing game has now closed the archives of the mod being replaced.
    finish_package_changes();
    games.place_waiting_files();
    if (cancelled) {
        automation::finish_status_lines(0);
        return {.kind = TurnEnd::Kind::left};
    }
    if (result)
        result = game_files_status(options, *result);
    if (!options.remote_controlled)
        loop.request.parsed.input_events.clear();
    if (!result)
        return {.kind = TurnEnd::Kind::other, .other = GameId::totala};
    return {.status = *result};
}

} // namespace

RunRow kingdoms_row() noexcept {
    return {
        .bind_menu = bind_kingdoms_menu,
        .place = place_kingdoms,
        .start = start_kingdoms,
    };
}

} // namespace oa::app
