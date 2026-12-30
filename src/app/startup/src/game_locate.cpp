// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/startup/game_locate.hpp"

#include "oa/app/startup/player_folder.hpp"
#include "oa/app/startup/game_directory_dialog.hpp"

#include "oa/app/startup/folder_chooser_screen.hpp"
#include "oa/app/startup/game_files_screen.hpp"
#include "oa/app/shell/start_options.hpp"
#include "oa/app/game_files/content_copy.hpp"
#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/game_files/game_files_import.hpp"
#include "oa/app/game_files/kingdoms_start.hpp"
#include "oa/app/startup/setup_before_game.hpp"
#include "oa/app/shell/game_files_hooks.hpp"
#include "oa/app/shell/settings_folder.hpp"
#include "oa/data/content_bundles.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/platform/machine.hpp"
#include "oa/platform/system.hpp"
#include "oa/ui/library/text.hpp"

#include <exception>
#include <iostream>
#include <span>
#include <utility>

namespace oa::app {
namespace {

namespace fs = std::filesystem;
namespace first_run = oa::ui::first_run;
namespace prefs = oa::platform::preferences;
using oa::data::languages::interface_text;

/// What a platform's picker answers.
struct PickWait {
    bool done{false};
    bool quit{false};
    std::vector<std::string> paths{};
    std::string error{};
};

void picker_done(void* userdata, const std::vector<std::string>& paths, bool, const char* error) {
    auto* wait = static_cast<PickWait*>(userdata);
    wait->paths = paths;
    if (error != nullptr)
        wait->error = error;
    wait->done = true;
}

/// Pumps until the picker answers. A quit is pushed back for the caller.
bool pump_until_picked(PickWait& wait) {
    while (!wait.done) {
        SDL_Event event;
        if (!SDL_WaitEventTimeout(&event, 50))
            continue;
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
            wait.quit = true;
            wait.done = true;
            SDL_PushEvent(&event);
            break;
        }
    }
    return !wait.quit && !wait.paths.empty() && wait.error.empty();
}

/// Shows Game files on the game's window.
///
/// @param request the window and the player's folder
/// @param destination the folder the files are copied into
/// @param selection takes the game and folder picked; null for Total Annihilation's screen
/// @return true when the player chose Play
bool ask_game_files(
    const LocateRequest& request, const fs::path& destination, game_files::LocatedInstall* selection
) {
    if (destination.empty() || request.window == nullptr)
        return false;
    const GameFilesScreenRequest screen{
        .window = request.window,
        .renderer = SDL_GetRenderer(request.window),
        .paths = game_files::import_paths(
            destination, data_folder_of(*request.options).value_or(fs::path{})
        ),
        .version = game_files_version_text(),
        .preferences_file = request.options->preferences_file,
        .user_folder = request.player,
        .selection = selection,
        .tones = request.tones,
    };
    return run_game_files_screen(screen) == GameFilesEnd::play;
}

void search_totala(
    const GameRow& row,
    const StartOptions& options,
    const prefs::Values& values,
    const fs::path& player,
    GameFolders& folders
) {
    auto& full = folders[row.full()];
    const auto& demo = *row.demo_files;
    full = options.game_dir;
    if (full.empty()) {
        if (const auto stored = stored_game_directory(values))
            full = path_from_utf8(*stored);
        else if (const auto env = oa::platform::environment_value(row.environment))
            full = path_from_utf8(*env);
    }
    const auto& hooks = game_files_hooks();
    std::string folder;
    if (hooks.game_folder && hooks.game_folder(hooks.context, &folder) && !folder.empty())
        full = path_from_utf8(folder);
    if (!full.empty()) {
        if (archive_matches(full / std::string(demo.archive_name), demo))
            folders[row.demo()] = std::exchange(full, {});
        else if (!row.present(full))
            full.clear();
    }
    if (full.empty() && !player.empty()) {
        const auto* base = oa::data::content_bundles::find_bundle(row.token());
        if (base) {
            const auto managed = bundle_folder(player, *base);
            if (row.present(managed)) {
                full = managed;
                folders.found(row.game).managed = true;
            }
        }
    }
}

/// Kingdoms is named by its variable, else it is the folder Game files kept.
void search_kingdoms(
    const GameRow& row,
    const StartOptions& options,
    const prefs::Values&,
    const fs::path&,
    GameFolders& folders
) {
    auto& full = folders[row.full()];
    const auto& demo = *row.demo_files;
    if (const auto env = oa::platform::environment_value(row.environment))
        full = path_from_utf8(*env);
    if (!full.empty() && !row.present(full)) {
        if (archive_matches(full / std::string(demo.archive_name), demo))
            folders[row.demo()] = full;
        full.clear();
    }
    if (full.empty()) {
        StartOptions search;
        search.preferences_file = options.preferences_file;
        search.user_folder = options.user_folder;
        search.unattended = true;
        if (const auto saved = game_files::kingdoms_files(search, game_files_hooks(), {}))
            full = saved->folder;
    }
}

/// The folder named is the demo's, or none is and the demo was played last.
bool starts_totala_demo(
    const GameRow& row, const GameFolders& folders, const UnpickedStart& start
) {
    return start.folder.empty() ? start.demo_last : start.folder == folders[row.demo()];
}

/// The demo was played last, or `--game` came with a folder that holds no
/// full installation.
bool starts_kingdoms_demo(const GameRow& row, const GameFolders&, const UnpickedStart& start) {
    return start.demo_last || (start.named && !start.folder.empty() && !row.present(start.folder));
}

bool totala_present(const fs::path& folder) {
    return usable(inspect_game_install(folder));
}

bool kingdoms_present(const fs::path& folder) {
    return oa::inspect_kingdoms_install(folder).present;
}

/// Total Annihilation's locator on the desktop, and Game files on a device.
fs::path choose_totala(const LocateRequest& request) {
    const GameFilesHooks& hooks = game_files_hooks();
    if (game_files_import_offered(hooks)) {
        std::string folder;
        if (!hooks.game_folder(hooks.context, &folder))
            return {};
        const fs::path destination = path_from_utf8(folder);
        return ask_game_files(request, destination, nullptr) ? destination : fs::path{};
    }
    FolderChooserDisplayHooks display{};
    display.context = request.window;
    display.window = [](void* window) { return static_cast<SDL_Window*>(window); };
    display.renderer = [](void* window) {
        return SDL_GetRenderer(static_cast<SDL_Window*>(window));
    };
    display.tones = request.tones;
    GameFilesNeeded needed{.needed = true, .chooser = true, .stored_folder = request.current};
    std::optional<GameDirectory> chosen;
    if (!run_folder_chooser_until_resolved(*request.options, display, needed, chosen) || !chosen)
        return {};
    return chosen->installation;
}

/// Kingdoms' folder is chosen in the locator on the desktop. On a device it comes from Game
/// files, which copies it or takes it in place.
fs::path choose_kingdoms(const LocateRequest& request) {
    if (!game_files_import_offered(game_files_hooks())) {
        const GameRow& row = game_row(GameId::kingdoms);
        const PlaceAsk ask{
            .game = row.token(),
            .title = row.folder_title,
            .wanted = "Choose the Kingdoms folder that holds data.hpi.",
            .refusal = row.refusal,
            .accepts = row.present,
            .tones = request.tones,
        };
        return run_place_chooser(*request.options, request.window, ask);
    }
    game_files::LocatedInstall selected;
    if (!ask_game_files(request, game_files::kingdoms_copy_folder(request.player), &selected))
        return {};
    return selected.folder;
}

/// Copies Kingdoms' parts while the copying step shows them.
bool copy_kingdoms(const GameCopy& request) {
    return setup_begin_kingdoms_copy(request.player, *request.offer);
}

/// Copies Total Annihilation's bundles while the copying step shows them.
bool copy_totala(const GameCopy& request) {
    return setup_begin_copy(request.player, *request.offer);
}

} // namespace

const GameRow& game_row(GameId game) noexcept {
    static const GameRow rows[game_count]{
        {
            .game = GameId::totala,
            .version = "3.1c",
            .demo_version = "",
            .environment = "OA_GAME_DIR",
            .find_installed = search_totala,
            .starts_demo = starts_totala_demo,
            .name = "Total Annihilation",
            .tones = &oa::ui::kit::olive_tones,
            .step_title = "Locate Total Annihilation Game Files",
            .folder_title = oa::platform::total_annihilation().choose_game_folder,
            .copy_title = "Choose the folder or installer of Total Annihilation",
            .copy_wanted = "The game's folder or disc, or an installer of the Commander Pack.",
            .copy_folder_title = "Choose the folder that holds Total Annihilation or its installer",
            .refusal = "Choose a playable Total Annihilation installation.",
            .setup_key = setup_folder_key,
            .demo_files = &demo_1997,
            .searching = "Checking your copy of Total Annihilation",
            .restarts_on_folder = false,
            .chooser_needs_player = false,
            .menu_steps = true,
            .present = totala_present,
            .choose = choose_totala,
            .gather = setup_gather_totala,
            .copy = copy_totala,
        },
        {
            .game = GameId::kingdoms,
            .version = "v4.0BB",
            .demo_version = "v2.0",
            .environment = "OA_KINGDOMS_GAME_DIR",
            .find_installed = search_kingdoms,
            .starts_demo = starts_kingdoms_demo,
            .name = oa::platform::kingdoms().name,
            .tones = &oa::ui::kit::parchment_tones,
            .step_title = "Locate Total Annihilation: Kingdoms Game Files",
            .folder_title = "Choose the Kingdoms folder",
            .copy_title = "Choose the folder or installer of Kingdoms",
            .copy_wanted = "The game's folder or disc, or GOG's application, disk image or "
                           "installer of Kingdoms.",
            .copy_folder_title = "Choose the folder that holds Kingdoms or its installer",
            .refusal = "Choose a Kingdoms installation with a readable data.hpi.",
            .setup_key = {},
            .demo_files = &kingdoms_demo,
            .searching = "Checking…",
            .restarts_on_folder = true,
            .chooser_needs_player = true,
            .menu_steps = false,
            .present = kingdoms_present,
            .choose = choose_kingdoms,
            .gather = setup_gather_kingdoms,
            .copy = copy_kingdoms,
        },
    };
    return rows[static_cast<std::size_t>(game)];
}

GameId game_last_played(std::string_view id) noexcept {
    for (const GameId game : all_games)
        if (id.starts_with(game_row(game).token()))
            return game;
    return usual_game;
}

bool demo_last_played(const GameFolders& folders, GameId game, std::string_view last) noexcept {
    const GameRow& row = game_row(game);
    return last == row.demo_id() && !folders[row.demo()].empty();
}

void leave_out_full_install(GameFolders& folders, GameId game, fs::path& named) {
    folders[game_row(game).full()].clear();
    folders.found(game).managed = false;
    if (game == usual_game)
        named.clear();
}

bool playable(const GameFolders& folders, GameId game) noexcept {
    const GameRow& row = game_row(game);
    return !folders[row.full()].empty() || !folders[row.demo()].empty();
}

bool every_game_installed(const GameFolders& folders) noexcept {
    for (const GameId game : all_games)
        if (folders[game_row(game).full()].empty())
            return false;
    return true;
}

PlaceAsk copy_place_ask(GameId game, fs::path player) {
    const GameRow& row = game_row(game);
    return {
        .game = row.token(),
        .title = row.copy_title,
        .wanted = row.copy_wanted,
        .refusal = "The game cannot be copied from this place:",
        .files = true,
        .dialog_title = row.copy_folder_title,
        .accepts = [&row, player = std::move(player)](const fs::path& place) {
            first_run::GameOffer offer;
            std::vector<CopyPlace> places;
            Gathered found{&places};
            row.gather({.player = player, .chosen = {place}}, offer, found);
            return !offer.sources.empty();
        }
    };
}

Located locate_game(GameId game, LocateFor why, const LocateRequest& request) {
    const GameRow& row = game_row(game);
    const GameFilesHooks& hooks = game_files_hooks();
    const bool playing = why == LocateFor::play;
    // A device's Game files screen brings a game in to play it there.
    const bool device_files = playing && game_files_import_offered(hooks);
    Located found;
    std::vector<fs::path> picked;
    if (hooks.show_picker != nullptr && !device_files) {
        PickWait wait;
        hooks.show_picker(hooks.context, PickKind::game_folder, picker_done, &wait);
        if (!pump_until_picked(wait))
            return found;
        for (const std::string& path : wait.paths)
            picked.push_back(path_from_utf8(path));
    } else {
        const std::string title(interface_text(playing ? row.folder_title : row.copy_folder_title));
        // A folder dialog marks no disk image and no installer, so a place to copy from is
        // chosen in the window's own locator.
        const bool in_window = !playing && request.window != nullptr;
        const auto dialog = [&](fs::path& choice, std::string& error) {
            if (in_window || device_files || oa::platform::running_in_steam_game_mode())
                return false;
            return pick_folder_with_dialog(
                       request.current, title, &choice, &error, request.window
                   ) != FolderPick::unavailable;
        };
        fs::path folder = choose_settings_folder(
            request.window,
            row.chooser_needs_player,
            found.problem,
            dialog,
            [&] { return request.player; },
            [&](const fs::path&) {
                if (playing)
                    return row.choose(request);
                PlaceAsk ask = copy_place_ask(game, request.player);
                ask.tones = request.tones;
                return run_place_chooser(*request.options, request.window, ask);
            }
        );
        if (!folder.empty())
            picked.push_back(std::move(folder));
    }
    if (picked.empty())
        return found;
    if (!playing) {
        if (request.offer == nullptr)
            return found;
        const std::size_t before = request.offer->sources.size();
        Gathered gathered;
        row.gather(
            {.player = request.player, .chosen = std::move(picked)}, *request.offer, gathered
        );
        found.added = request.offer->sources.size() != before;
        return found;
    }
    if (!row.present(picked.front())) {
        found.problem = interface_text(row.refusal);
        return found;
    }
    found.folder = std::move(picked.front());
    return found;
}

void remember_located(
    GameId game, const StartOptions& options, const fs::path& folder, bool by_setup
) {
    const GameRow& row = game_row(game);
    const fs::path profile = preference_file(options.preferences_file);
    prefs::Values values = prefs::load(profile);
    remember_game_directory(values, folder, game);
    if (by_setup && !row.setup_key.empty())
        if (const auto kept = stored_game_directory(values, game))
            values[std::string(row.setup_key)] = *kept;
    prefs::save(profile, values);
}

bool setup_located(GameId game, const StartOptions& options) {
    const GameRow& row = game_row(game);
    if (row.setup_key.empty())
        return false;
    try {
        const prefs::Values values = prefs::load(preference_file(options.preferences_file));
        const auto kept = values.find(std::string(row.setup_key));
        const auto played = stored_game_directory(values, game);
        return kept != values.end() && played && kept->second == *played &&
               row.present(path_from_utf8(*played));
    } catch (const std::exception&) {
        return false;
    }
}

void name_game(GameId game, first_run::GameOffer& offer) {
    const GameRow& row = game_row(game);
    offer.name = interface_text(row.name);
    offer.title = interface_text(row.step_title);
}

void offer_game(GameId game, first_run::GameOffer& offer) {
    const GameRow& row = game_row(game);
    offer = {};
    offer.token = row.token();
    name_game(game, offer);
    offer.offered = true;
}

std::optional<fs::path> data_folder_of(const StartOptions& options) {
    if (options.data_dir)
        return *options.data_dir;
    try {
        return prefs::data_directory();
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

namespace {

/// Finds a demo only when its complete archive matches the release.
fs::path installed_demo(const fs::path& player, const DemoRelease& release) {
    const auto folder = demo_bundle_directory(player, release);
    if (!folder.empty() && archive_matches(folder / std::string(release.archive_name), release))
        return folder;
    return {};
}

} // namespace

GameFolders
installed_games(const StartOptions& options, const oa::platform::preferences::Values& values) {
    GameFolders result;
    const auto player = player_folder(options).value_or(fs::path{});
    for (const GameId game : all_games) {
        const auto& row = game_row(game);
        result[row.demo()] = installed_demo(player, *row.demo_files);
        row.find_installed(row, options, values, player, result);
    }
    if (!every_game_installed(result)) {
        for (const auto& found : game_files::locate_game_folders_here()) {
            for (const GameId game : all_games) {
                const auto& row = game_row(game);
                if (found.game_id == row.token() && result[row.full()].empty() &&
                    row.present(found.folder)) {
                    result[row.full()] = found.folder;
                    result.found(game).discovered = true;
                    result.found(game).from = found.where;
                }
            }
        }
    }
    return result;
}

} // namespace oa::app
