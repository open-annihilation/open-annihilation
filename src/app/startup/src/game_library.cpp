// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/startup/game_library.hpp"

#include "oa/app/game_files/kingdoms_check.hpp"
#include "oa/app/game_files/kingdoms_start.hpp"
#include "oa/app/shell/game_starts.hpp"
#include "oa/app/shell/graphics_report.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/app/startup/game_files_paint.hpp"
#include "oa/app/startup/long_work.hpp"
#include "oa/app/startup/player_folder.hpp"
#include "oa/app/startup/setup_before_game.hpp"
#include "oa/app/startup/window_handover.hpp"
#include "oa/app/startup/start_settings.hpp"
#include "oa/data/languages.hpp"
#include "oa/platform/locale.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/oa_layer.hpp"

#include <iostream>
#include <memory>
#include <stdexcept>
#include <system_error>
#include <tuple>
#include <utility>

namespace oa::app {

namespace fs = std::filesystem;
namespace library = oa::ui::library;
namespace engine = oa::ui::engine_settings;
namespace game_switch = oa::ui::game_switch;
using Slot = library::GameSlot;

void KingdomsFileCheck::leave() {
    cancel();
    if (worker.joinable())
        worker.join();
}

void KingdomsFileCheck::start(std::function<ContentCheck(const std::atomic<bool>& stop)> check) {
    leave();
    stop.store(false);
    finished.store(false);
    result = {};
    failure = nullptr;
    const auto read = [this, check = std::move(check)] {
        try {
            result = check(stop);
        } catch (...) {
            failure = std::current_exception();
        }
        finished.store(true);
    };
    try {
        worker = std::thread(read);
    } catch (const std::system_error&) {
        // A machine without a spare thread must still check the files.
        read();
    }
}

std::optional<ContentCheck> KingdomsFileCheck::take() {
    if (!finished.exchange(false))
        return std::nullopt;
    if (worker.joinable())
        worker.join();
    if (failure)
        std::rethrow_exception(failure);
    return std::move(result);
}

void GameLibrary::ask_for(Slot slot) {
    requested = slot;
    keep_window_for_game(game_of(slot));
}

SDL_Window* GameLibrary::running_window() {
    if (SDL_Window* focused = SDL_GetKeyboardFocus())
        return focused;
    if (SDL_Window* under = SDL_GetMouseFocus())
        return under;
    int count = 0;
    const std::unique_ptr<SDL_Window*, decltype(&SDL_free)> windows(
        SDL_GetWindows(&count), SDL_free
    );
    for (int at = 0; windows && at < count; ++at)
        if (SDL_GetRenderer(windows.get()[at]) != nullptr)
            return windows.get()[at];
    return nullptr;
}

void GameLibrary::begin_turn(StartOptions& options, const game_switch::OpenRequest& menus) {
    active_options = &options;
    request = menus;
    offers_folders = false;
    settings = nullptr;
    settings_file.clear();
    shell_updates.reset();
    start_files.emplace();
}

std::string GameLibrary::choose_folder(GameId game, std::string& problem) {
    auto& current = full_folder(game);
    const Located found = locate_game(
        game,
        LocateFor::play,
        {.options = &launch,
         .window = running_window(),
         .player = player_folder(launch).value_or(fs::path{}),
         .current = current,
         .tones = game_row(game_of(playing)).tones}
    );
    problem = found.problem;
    if (found.folder.empty())
        return {};
    remember_located(game, launch, found.folder, false);
    current = found.folder;
    folders.found(game).managed = false;
    if (const GameRow& row = game_row(game); row.restarts_on_folder)
        ask_for(row.full());
    return path_to_utf8(current);
}

void GameLibrary::restart(const fs::path& folder) {
    folders[playing] = folder;
    ask_for(playing);
}

void GameLibrary::open_settings(bool use_profile) {
    namespace prefs = oa::platform::preferences;
    StartOptions& options = *active_options;
    settings_file = use_profile ? preference_file(options.preferences_file) : fs::path{};
    request.profile = settings_file.empty() ? nullptr : &settings_file;
    // Before the settings are read: going back to a kept version puts its own back.
    static_cast<void>(updates());
    auto inputs = start_inputs(options, engine::desktop_screen_size);
    if (const auto* game = find_game_start(registered_game_starts(), "kingdoms"))
        inputs.units_per_player = game->units_per_player;
    const prefs::Values profile = use_profile ? prefs::load(settings_file) : prefs::Values{};
    // A renderer's word the game has no more reads as the renderer that
    // draws in its place, and the next save of the settings writes that
    // renderer's word (move_retired_renderer).
    if (const auto word = profile.find(std::string(engine::key::renderer)); word != profile.end())
        if (const auto* retired = engine::retired_renderer(word->second))
            std::cout << graphics_log_prefix << "the renderer " << retired->word << " is now "
                      << engine::renderer_text(retired->now)
                      << "; the preferences take it at the next save\n"
                      << std::flush;
    stored = oa::ui::settings::read_profile_settings(profile, inputs);
    if (!options.renderer)
        options.renderer = oa::ui::settings::starting_renderer(
            stored, use_profile && attended && !options.preferences_file
        );
    settings = &stored;
}

ManagedContent GameLibrary::kingdoms_content() const {
    return managed_content_of(
        GameId::kingdoms, player_folder(launch).value_or(fs::path{}), launch, *this
    );
}

bool GameLibrary::managed_kingdoms(const fs::path& user, const fs::path& folder) {
    const auto copy = game_files::kingdoms_copy_folder(user);
    std::error_code error;
    return !user.empty() && (folder == copy || fs::equivalent(folder, copy, error));
}

game_switch::GameFileProblem
GameLibrary::entry_problem(const fs::path& folder, const ContentCheck& checked) const {
    const auto user = kingdoms_content().folder;
    const bool managed = managed_kingdoms(user, folder);
    const auto refusal = stock_files_refusal(checked, user, {}, managed ? fs::path{} : folder);
    return {refusal.file, refusal.folder, refusal.stray, !managed, refusal.sentence};
}

void GameLibrary::fill_content(engine::Dialog& dialog) {
    fill_game_content(dialog, kingdoms_content());
}

bool GameLibrary::refresh_content(engine::Dialog& dialog) {
    // The shell keeps no answer of its own for this game.
    std::optional<ContentCheck> checked;
    return refresh_game_content_rows(dialog, checked);
}

void GameLibrary::take_content(engine::Dialog& dialog, engine::DialogAction action) {
    take_game_content_request(dialog, action, running_window(), kingdoms_content());
}

oa::ui::kit::Question GameLibrary::ask_stray(const engine::GameContentStray& stray) {
    return stray_removal_question(stray);
}

void GameLibrary::remove_stray(engine::Dialog* dialog, const engine::GameContentStray& stray) {
    remove_game_content_stray(dialog, stray, kingdoms_content());
}

void GameLibrary::finish_content() {
    finish_game_content();
}

game_switch::GameFileProblem GameLibrary::entry_files(const fs::path& folder, bool quiet) {
    if (quiet && !managed_kingdoms(kingdoms_content().folder, folder))
        return {};
    // Launch, Ready and reports need the verdict before they can go on.
    // Leave input alone on a warm check. A first read or a changed
    // archive uses the shell's moving progress dialog.
    if (auto cached = game_files::cached_kingdoms_check(folder))
        return entry_problem(folder, *cached);
    SDL_Window* window = running_window();
    const auto& tones = *game_row(game_of(playing)).tones;
    ContentCheck checked;
    bool started = false;
    const auto read = [&](LongWork& work) {
        started = true;
        checked = game_files::check_kingdoms_folder(folder, nullptr, nullptr, &work.stop, true);
    };
    try {
        std::ignore = run_long_work(
            window,
            window ? SDL_GetRenderer(window) : nullptr,
            nullptr,
            "Open Annihilation",
            "Checking Kingdoms' files…",
            [&tones](oa::ui::paint::Canvas& canvas) {
                fill_progress_behind(canvas, nullptr, tones);
            },
            tones,
            read
        );
    } catch (const std::system_error&) {
        // Only retry a worker that could not start, never a failed read.
        if (started)
            throw;
        LongWork work;
        read(work);
    }
    return entry_problem(folder, checked);
}

std::optional<game_switch::GameFileProblem>
GameLibrary::follow_entry_files(const fs::path& folder, game_switch::EntryAction action) {
    using game_switch::EntryAction;
    if (action == EntryAction::cancel) {
        entry_check.cancel();
        return std::nullopt;
    }
    if (action == EntryAction::check)
        entry_check.start([folder](const std::atomic<bool>& stop) {
            return game_files::check_kingdoms_folder(folder, nullptr, nullptr, &stop, true);
        });
    const auto checked = entry_check.take();
    if (!checked)
        return std::nullopt;
    return entry_problem(folder, *checked);
}

game_switch::GameUpdates& GameLibrary::updates() {
    if (!shell_updates)
        shell_updates.emplace(*active_options, settings_file);
    return *shell_updates;
}

const oa::data::languages::Language& GameLibrary::system_language() const {
    return oa::data::languages::preferred_language(oa::platform::locale::preferred_locales());
}

void GameLibrary::show_language(std::string_view choice) {
    apply_interface_language(choice);
}

void GameLibrary::show_pack_words(std::span<const fs::path> packs) {
    oa::app::show_pack_words(packs);
}

game_switch::SetupDone GameLibrary::take_setup() {
    return {
        .continues = setup_continues_in(game_of(playing)),
        .asked_language = setup_menu_step() != oa::ui::first_run::Step::language,
        .by_keys = setup_menu_by_keys()
    };
}

void GameLibrary::drop_unfinished_copy() const {
    if (!attended && !launch.user_folder && !launch.preferences_file)
        return;
    if (const auto user = player_folder(launch))
        game_files::drop_unfinished_kingdoms_copy(*user);
}

void GameLibrary::place_waiting_files() {
    if (!attended && !launch.user_folder && !launch.preferences_file)
        return;
    // A check that still reads holds its archive open.
    entry_check.leave();
    if (start_files)
        start_files->check.leave();
    if (const auto user = player_folder(launch))
        game_files::place_waiting_files(*user);
}

void GameLibrary::follow_start(const fs::path& folder, const game_switch::UpdateScene& scene) {
    KingdomsStartFiles& start = *start_files;
    start.at_menu = scene.at_menu;
    if (!std::exchange(start.followed, true)) {
        drop_unfinished_copy();
        if (attended && !active_options->game_dir_named &&
            managed_kingdoms(kingdoms_content().folder, folder))
            start.check.start([folder](const std::atomic<bool>& stop) {
                return game_files::check_kingdoms_at_start(folder, &stop);
            });
    }
    try {
        if (auto checked = start.check.take())
            start.found = std::move(*checked);
    } catch (const std::exception& failure) {
        std::cerr << "open-annihilation: Kingdoms' files could not be checked: " << failure.what()
                  << '\n';
    }
    if (start.closed || !scene.settled || scene.layer == nullptr ||
        !content_notice_due(start.found) || scene.layer->waiting(content_notice_word))
        return;
    // The next start tells of them again, while they differ.
    show_content_notice_over(
        *scene.layer,
        oa::ui::oa_layer::GameScreen{scene.main_menu},
        start.found,
        [&start] { start.closed = true; },
        [&start] { return !start.at_menu; }
    );
}

fs::path GameLibrary::installed(Slot slot) const {
    const auto& added = download.installed(slot);
    return added.empty() ? folders[slot] : added;
}

void GameLibrary::mounted(const GameDirectory& directory) {
    const bool demo =
        directory.demo.outcome == DemoOutcome::ready ||
        (directory.archives.size() == 1 &&
         game_files::same_game_file_name(
             path_to_utf8(directory.archives.front().filename()), demo_1997.archive_name
         ));
    playing = demo ? library::slot_of(oa::platform::GameId::totala, true)
                   : library::slot_of(oa::platform::GameId::totala, false);
    if (demo)
        folders[library::slot_of(oa::platform::GameId::totala, true)] = directory.installation;
    else if (!directory.installation.empty()) {
        folders[library::slot_of(oa::platform::GameId::totala, false)] = directory.installation;
        folders.found(GameId::totala).managed = directory.source == GameDirectorySource::managed;
    }
    drop_unfinished_copy();
}

library::Games GameLibrary::games() const {
    library::Games games;
    for (const GameId game : all_games) {
        const auto& install = game_row(game);
        for (const auto slot : {install.full(), install.demo()}) {
            auto& row = games.rows[static_cast<size_t>(slot)];
            row.playing = slot == playing;
            row.installed = row.playing || !installed(slot).empty();
            if (row.installed)
                row.version = slot == install.full() ? install.version : install.demo_version;
        }
    }
    download.update(games);
    games.command_line_chose = request.command_line_chose;
    return games;
}

bool GameLibrary::press(Slot slot) {
    if (slot == game_row(game_of(slot)).demo() && installed(slot).empty()) {
        download.press(slot);
        return false;
    }
    if (installed(slot).empty() && (attended || setup_input != nullptr))
        return install(slot, running_window());
    ask_for(slot);
    return true;
}

game_switch::PackageActionResult GameLibrary::act_on_package(
    library::Action action, const library::Library& model, const library::EntryId& entry
) {
    const bool remembers = action == library::Action::play_now ||
                           action == library::Action::switch_off ||
                           action == library::Action::uninstall;
    namespace prefs = oa::platform::preferences;
    std::optional<prefs::Values> values;
    if (remembers && !settings_file.empty())
        values = prefs::load(settings_file);
    auto chosen = played_mod;
    const auto done = content::act_on_library_package(
        player_folder(*active_options).value_or(fs::path{}),
        chosen,
        action,
        model,
        entry,
        values ? &*values : nullptr,
        &removal
    );
    if (done.reload) {
        if (values)
            prefs::save(settings_file, *values);
        played_mod = std::move(chosen);
    }
    return told(done);
}

game_switch::PackageActionResult GameLibrary::end_package_action() {
    return told(end_removal());
}

content::LibraryActionResult GameLibrary::end_removal() {
    if (removal.worker.busy() && !removal.worker.ended())
        return {.waiting = true};
    if (settings_file.empty())
        return content::end_library_removal(removal, played_mod, nullptr);
    namespace prefs = oa::platform::preferences;
    auto values = prefs::load(settings_file);
    auto done = content::end_library_removal(removal, played_mod, &values);
    if (done.reload)
        prefs::save(settings_file, values);
    return done;
}

void GameLibrary::leave_removal() {
    removal.worker.stop();
    try {
        std::ignore = end_removal();
    } catch (const std::exception& failure) {
        std::cerr << "open-annihilation: library: " << failure.what() << '\n';
    }
}

game_switch::PackageActionResult GameLibrary::told(const content::LibraryActionResult& done) {
    game_switch::PackageActionResult result;
    result.reload = done.reload;
    result.waiting = done.waiting;
    if (done.removal) {
        result.problem = done.removal->problem;
        result.blocked = done.removal->blocked;
    }
    return result;
}

bool GameLibrary::install(Slot slot, SDL_Window* window) {
    namespace prefs = oa::platform::preferences;
    if (window == nullptr)
        return false;
    const GameId game = game_of(slot);
    const fs::path player = player_folder(launch).value_or(fs::path{});
    // A folder the system will not show may already hold the game.
    if (!player.empty() && user_folder_access(player) == UserFolderAccess::refused) {
        SDL_ShowSimpleMessageBox(
            SDL_MESSAGEBOX_WARNING,
            "Open Annihilation",
            refused_user_folder_message(player).c_str(),
            window
        );
        return false;
    }

    // The menu draws its own pointer; the setup uses the system's.
    struct Cursor {
        bool restore{!SDL_CursorVisible() && SDL_ShowCursor()};

        ~Cursor() {
            if (restore)
                (void)SDL_HideCursor();
        }
    } cursor;

    SetupDisplay display{window, SDL_GetRenderer(window)};
    display.entry = SetupEntry::install;
    display.games = {game};
    display.demos = &download;
    display.script = setup_input;
    display.tones = game_row(game_of(playing)).tones;
    const SetupBefore end = run_setup_before_game(launch, display, true, {});
    if (end != SetupBefore::copied && end != SetupBefore::located)
        return false;
    // The game that runs keeps its own folder; only the new one is read again.
    // A folder named on the command line is the running game's.
    StartOptions discovery = launch;
    discovery.game_dir.clear();
    const GameFolders found =
        installed_games(discovery, prefs::load(preference_file(launch.preferences_file)));
    const GameRow& row = game_row(game);
    folders[row.full()] = found[row.full()];
    folders[row.demo()] = found[row.demo()];
    folders.found(game).managed = found.found(game).managed;
    const Slot ready = installed(row.full()).empty() ? row.demo() : row.full();
    if (installed(ready).empty())
        return false;
    ask_for(ready);
    return true;
}

} // namespace oa::app
