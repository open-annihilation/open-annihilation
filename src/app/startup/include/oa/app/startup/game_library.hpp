// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the Library, Settings and the menus of either game reach of the shell
// while a program plays one game after another: the four destinations, the
// checks of Kingdoms' files and the packages an action changes.
#pragma once

#include "oa/app/content/library.hpp"
#include "oa/app/content/package_changes.hpp"
#include "oa/app/game_files/content_copy.hpp"
#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/shell/start_options.hpp"
#include "oa/app/startup/game_content_rows.hpp"
#include "oa/app/startup/game_locate.hpp"
#include "oa/app/startup/library_demo_download.hpp"
#include "oa/app/startup/setup_script.hpp"
#include "oa/app/update/shell_updates.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/library/games.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/settings/settings.hpp"

#include <SDL3/SDL.h>

#include <atomic>
#include <exception>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace oa::app {

/// Checks Kingdoms' files at the start and on the way into the War Room. A worker reads
/// the archives so the game goes on and Cancel works.
struct KingdomsFileCheck {
    std::atomic<bool> stop{false};
    std::atomic<bool> finished{false};
    ContentCheck result{};
    std::exception_ptr failure{}; ///< raised again on the game's thread
    std::thread worker{};

    KingdomsFileCheck() = default;
    KingdomsFileCheck(const KingdomsFileCheck&) = delete;
    KingdomsFileCheck& operator=(const KingdomsFileCheck&) = delete;

    /// Ends a check still under way.
    ~KingdomsFileCheck() { leave(); }

    /// Asks the check to end, without waiting for a read that is under way.
    void cancel() { stop.store(true); }

    /// Ends the check and waits for its thread.
    void leave();

    /// Starts a check, once one that was cancelled has left.
    ///
    /// @param check reads the files, and ends early once its flag is set
    void start(std::function<ContentCheck(const std::atomic<bool>& stop)> check);

    /// Returns the check once, when it has finished.
    std::optional<ContentCheck> take();
};

/// Kingdoms' files as its start finds them.
struct KingdomsStartFiles {
    KingdomsFileCheck check{};
    ContentCheck found{};
    bool followed{}; ///< the start has been seen
    bool at_menu{};  ///< the main menu is up
    bool closed{};   ///< the player has closed the notice
};

/// The services both games are started with. It holds the four destinations
/// across teardown and startup, including a switch from one edition to another
/// of the same game.
struct GameLibrary final : oa::ui::game_switch::GameServices {
    /// @param demos brings the demos in; it outlives this
    /// @param options the launch's command line, which outlives this
    GameLibrary(LibraryDemoDownload& demos, const StartOptions& options)
        : download(demos), launch(options) {}

    GameFolders folders{};
    oa::ui::library::GameSlot playing{};
    std::optional<oa::ui::library::GameSlot> requested{};
    LibraryDemoDownload& download;
    const StartOptions& launch;
    bool attended{};                  ///< someone is there to use the setup's window
    const SetupScript* setup_input{}; ///< a script's presses for the setup; null without them
    StartOptions* active_options{};   ///< this turn's copy of the command line
    KingdomsFileCheck entry_check{};  ///< Kingdoms' files, on the way into the War Room

    std::optional<KingdomsStartFiles> start_files{}; ///< made anew for each turn
    std::optional<ShellUpdates> shell_updates{};     ///< made for a game that asks for updates()

    /// Forgets what the last game was given, for the turn of the next.
    ///
    /// @param options the turn's copy of the command line, which outlives the turn
    /// @param menus what the game's menus are opened with
    void begin_turn(StartOptions& options, const oa::ui::game_switch::OpenRequest& menus);

    /// Has the outer loop start `slot` once the game that runs has closed, in
    /// the same window.
    void ask_for(oa::ui::library::GameSlot slot);

    /// Returns the game's own window: the focused one, else the one that draws.
    static SDL_Window* running_window();

    /// Returns where a full game's folder is kept.
    std::filesystem::path& full_folder(GameId game) { return folders[game_row(game).full()]; }

    /// Walks the setup's game step and copying for a full game the Library
    /// lacks, in the window of the game that is running. A cancel leaves that
    /// game as it was.
    ///
    /// @param slot the full game's row
    /// @param window the running game's window
    /// @return true when the game is there to play
    bool install(oa::ui::library::GameSlot slot, SDL_Window* window);

    std::filesystem::path settings_file{};
    oa::ui::settings::ProfileSettings stored{};
    /// The Kingdoms mod this process is playing. It is not written as the
    /// Total Annihilation mod folder.
    std::filesystem::path played_mod{};

    /// Reads the settings both games share and the few Kingdoms keeps for
    /// itself, and gives them to the turn's game. Command-line rendering takes
    /// precedence over the profile, and fills the turn's options.
    ///
    /// @param use_profile the start reads the player's preferences
    void open_settings(bool use_profile);

    /// Returns what Game Content lists while Kingdoms runs.
    [[nodiscard]] ManagedContent kingdoms_content() const;

    /// Tells whether a folder is Open Annihilation's own copy of Kingdoms.
    static bool
    managed_kingdoms(const std::filesystem::path& user, const std::filesystem::path& folder);

    /// Returns what a check of Kingdoms' files found against online play.
    [[nodiscard]] oa::ui::game_switch::GameFileProblem
    entry_problem(const std::filesystem::path& folder, const ContentCheck& checked) const;

    /// Removes what a copy that never finished left in the player's folder. A run nobody
    /// watches does so only in a folder it was given.
    void drop_unfinished_copy() const;

    /// Puts the files a repair left waiting into the games, while neither has its archives
    /// open. A run nobody watches does so only in a folder it was given.
    void place_waiting_files();

    // GameServices, whose header says what each does. A block here says what the
    // program does beyond that.
    oa::ui::library::Games games() const override;
    std::filesystem::path installed(oa::ui::library::GameSlot slot) const override;
    /// The folder counts as the player's own from then on. Only a game whose row
    /// says so starts afresh in it.
    std::string choose_folder(GameId game, std::string& problem) override;
    /// Keeps `folder` as that of the game in play. The run loop starts it once
    /// this game has closed.
    void restart(const std::filesystem::path& folder) override;
    /// Stores a changed choice of mod in the preferences, and keeps the mod for
    /// the next start.
    oa::ui::game_switch::PackageActionResult act_on_package(
        oa::ui::library::Action action,
        const oa::ui::library::Library& model,
        const oa::ui::library::EntryId& entry
    ) override;
    /// Stores that a removed package's choice is gone.
    oa::ui::game_switch::PackageActionResult end_package_action() override;
    const oa::data::languages::Language& system_language() const override;
    void show_language(std::string_view choice) override;
    void show_pack_words(std::span<const std::filesystem::path> packs) override;
    oa::ui::game_switch::SetupDone take_setup() override;

    // The content and the files are Kingdoms' in these, whichever game is in play:
    // Total Annihilation's Settings list its own.

    void fill_content(oa::ui::engine_settings::Dialog& dialog) override;
    bool refresh_content(oa::ui::engine_settings::Dialog& dialog) override;
    void take_content(
        oa::ui::engine_settings::Dialog& dialog, oa::ui::engine_settings::DialogAction action
    ) override;
    oa::ui::kit::Question
    ask_stray(const oa::ui::engine_settings::GameContentStray& stray) override;
    void remove_stray(
        oa::ui::engine_settings::Dialog* dialog,
        const oa::ui::engine_settings::GameContentStray& stray
    ) override;
    void finish_content() override;
    /// Answers at once from a check already kept. Otherwise a progress window
    /// shows while the files are read.
    oa::ui::game_switch::GameFileProblem
    entry_files(const std::filesystem::path& folder, bool quiet) override;
    std::optional<oa::ui::game_switch::GameFileProblem> follow_entry_files(
        const std::filesystem::path& folder, oa::ui::game_switch::EntryAction action
    ) override;
    /// Checks Open Annihilation's own copy alone: a folder the player keeps or
    /// named is theirs to change. The first call also removes what an unfinished
    /// copy left.
    void follow_start(
        const std::filesystem::path& folder, const oa::ui::game_switch::UpdateScene& scene
    ) override;

    /// Made at the first call of a turn, and kept until the next turn begins.
    oa::ui::game_switch::GameUpdates& updates() override;

    /// Use the files actually mounted, including after setup or a change in Active.
    void mounted(const GameDirectory& directory);

    /// Takes in an Uninstall that has ended, and stores that the package's choice is gone.
    content::LibraryActionResult end_removal();

    /// Gives up an Uninstall that still waits, as the game closes, so that
    /// nothing changes the folders the next start settles.
    void leave_removal();

    /// Puts what an action did in the menu's words.
    static oa::ui::game_switch::PackageActionResult told(const content::LibraryActionResult& done);

    content::PackageRemoval removal{}; ///< the Uninstall under way

  private:

    /// Play and Locate wait for the outer run loop, which acts once the old
    /// game stops. A full game that is missing is set up first, while it waits;
    /// a missing demo is downloaded, and the game goes on.
    bool press(oa::ui::library::GameSlot slot) override;
};

} // namespace oa::app
