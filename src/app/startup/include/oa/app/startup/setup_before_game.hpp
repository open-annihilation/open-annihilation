// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Steps 1 to 3 of the setup, before the game is mounted: language, where the
// games are, and the copy with its check. A player who already has a game
// does not see them. The menu welcome continues at online features when this
// start set the game up and the welcome is not finished. The Library's
// Install walks the game and copying alone, over the game that is running.

#pragma once

#include "oa/app/shell/start_options.hpp"
#include "oa/app/game_switch.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/game_files.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/theme.hpp"

#include <SDL3/SDL.h>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace oa::app {

class LibraryDemoDownload;
class RendererHost;
struct GatherRequest;
struct Gathered;
struct SetupScript;

namespace content {
struct DemoSource;
struct Snapshot;
} // namespace content

/// Input and local sources for a walk through the setup window.
struct SetupCheckHooks {
    void* context{};
    /// Receives the controls after a frame. Null uses the standard window check.
    void (*pass)(
        void* context,
        const ui::first_run::Model& model,
        const ui::first_run::Scene& scene,
        const ui::kit::Frame& frame
    ){};
    const content::DemoSource* demos{}; ///< null keeps the check offline
    bool no_installs{};                 ///< leave out the setup check's local install
};

/// Which start or button opened the setup.
enum class SetupEntry : uint8_t {
    game_start,  ///< a game's own start, which has no copy to play
    first_start, ///< the program's first start, with no game found
    install,     ///< Install in the Library, over the game that is running
};

/// How the setup reaches the game's window, which the caller opens first.
struct SetupDisplay {
    SDL_Window* window{};                      ///< the game's window
    SDL_Renderer* renderer{};                  ///< its renderer
    RendererHost* host{};                      ///< what made the renderer; may be null
    SetupCheckHooks check{};                   ///< empty for players
    SetupEntry entry{SetupEntry::game_start};  ///< what opened it
    std::vector<GameId> games{GameId::totala}; ///< the games the game step offers
    LibraryDemoDownload* demos{};              ///< brings a demo in; null offers none
    const SetupScript* script{};               ///< drives the window; null for players
    /// The colours the setup is drawn in: its own, or the game's it opens over; never null.
    const ui::kit::Tones* tones{&ui::kit::olive_tones};
};

/// How the pre-game setup ended.
enum class SetupBefore : uint8_t {
    not_run, ///< this start does not show the game steps
    skipped, ///< Skip: the silent copy may still run
    copied,  ///< a copy finished on the copying step, or a demo arrived
    located, ///< a game is played from the folder the player located
    quit,    ///< the player left before the game was copied
};

/// Reports whether this start should show language, the game and copying
/// before the game is mounted. A named --game-dir, --check-first-run, and an
/// unattended start do not. --check-setup-window does: the window copies the
/// check's install, and the menu still plays the named folder.
///
/// @param options the parsed command line
/// @param mount_copy true when this start plays the player's copy
/// @return true when the caller should open the window and show the steps
[[nodiscard]] bool setup_before_game_due(const StartOptions& options, bool mount_copy);

/// Puts the language the preferences store in effect, before a line is drawn.
///
/// @param options the parsed command line
void apply_stored_interface_language(const StartOptions& options);

/// Puts a language in effect for the shared words of a game that does not
/// read the catalogue itself, stored or not.
///
/// @param choice a tag, or the operating system's choice
void apply_interface_language(std::string_view choice);

/// Reads the interface's words again, with those of the installed language packs.
///
/// The language shown stays. Nothing is read when no pack has words, now or before.
///
/// @param folders the packs' folders; a later one's words replace an earlier one's
void show_pack_words(std::span<const std::filesystem::path> folders);

/// Returns how far a copy has come, in the language the interface shows, such
/// as "363 MB of 1.04 GB · 34%".
///
/// @param done the bytes copied
/// @param total the bytes to copy
/// @return the line
[[nodiscard]] std::string setup_copy_line(uint64_t done, uint64_t total);

/// SHOW AGAIN walks language, online features and the buttons. It does not
/// continue a five-step walk that already copied the game on this start.
void setup_welcome_again() noexcept;

/// Shows language, the games and copying. A game's own start shows them when
/// it has no managed copy and did not name --game-dir. --check-first-run
/// walks those steps with the menu instead, so a player who named a folder
/// never sees them here. The first start and the Library's Install have
/// already found their games missing.
///
/// @param options the parsed command line
/// @param display the window, opened by the caller
/// @param mount_copy true when this start plays the player's copy
/// @param found_install a folder already found, listed with the other sources
/// @return how it ended
[[nodiscard]] SetupBefore run_setup_before_game(
    const StartOptions& options,
    SetupDisplay display,
    bool mount_copy,
    const std::filesystem::path& found_install
);

/// Keeps the renderer's safe area as well as the window's. Interactive
/// content stays inside both. A failed read leaves the window's area.
///
/// @param renderer the window's renderer
/// @param[in,out] viewport the window's pixels and the area kept clear
void absorb_render_safe(SDL_Renderer* renderer, oa::ui::game_files::Viewport& viewport);

/// The frame the setup's window is laid out in, and Choose a game after it:
/// the safe pixels, at the scale the steps over a game's menu have
/// (setup_window_scale), shrunk so the drawing cannot pass the canvas.
///
/// @param viewport the window's pixels, density and safe area
/// @param interface_percent the Interface size (setup_interface_percent)
/// @return the frame
[[nodiscard]] oa::ui::kit::Frame
setup_window_frame(const oa::ui::game_files::Viewport& viewport, int32_t interface_percent);

/// The step the menu welcome opens on after this function's copy.
///
/// @return online when the five-step walk continues; language otherwise
[[nodiscard]] oa::ui::first_run::Step setup_menu_step() noexcept;

/// The walk the menu welcome continues after this function's copy.
///
/// @return setup after a copy the copying step showed, located after a game
/// that needed none, welcome when nothing was set up on this start
[[nodiscard]] oa::ui::first_run::Walk setup_menu_walk() noexcept;

/// The left button the menu's continuation of this walk shows.
///
/// A first start that copied here keeps Quit. A re-run keeps Skip. When this
/// window did not run, the five-step walk says Quit.
///
/// @return the word for every step of that continuation
[[nodiscard]] oa::ui::first_run::Leave setup_menu_leave() noexcept;

/// Tells whether the setup's window ended with a key, so its last steps over
/// the menu open with the focus ring.
///
/// @return true after a key; false after a press of the pointer
[[nodiscard]] bool setup_menu_by_keys() noexcept;

/// Tells, once, whether the setup on this start set a game up, so the welcome
/// over that game's own menu goes on with the setup's last two steps.
///
/// @param game the game whose menu opens
/// @return true the first time it is asked after the game was set up
[[nodiscard]] bool setup_continues_in(GameId game) noexcept;

/// Reports whether this start already copied on the copying step.
///
/// @return true when the silent copy must not run again
[[nodiscard]] bool setup_copied_this_start() noexcept;

/// Puts the check's small install into the model, under the player's folder.
///
/// @param user_folder the player's folder
/// @param[in,out] model the game step's model
void setup_install_check_source(
    const std::filesystem::path& user_folder, oa::ui::first_run::Model& model
);

/// Starts the copy of a game's chosen source on a side thread.
///
/// @param user_folder the player's folder
/// @param offer the game, with a source chosen
/// @return false when nothing was chosen or the source cannot be opened
[[nodiscard]] bool setup_begin_copy(
    const std::filesystem::path& user_folder, const oa::ui::first_run::GameOffer& offer
);

/// Starts the copy of Kingdoms' chosen source on a side thread, into the
/// player's Kingdoms folder. The copying step shows it as setup_begin_copy's.
///
/// @param user_folder the player's folder
/// @param offer the game, with a source chosen
/// @return false when nothing was chosen or the source is not Kingdoms'
[[nodiscard]] bool setup_begin_kingdoms_copy(
    const std::filesystem::path& user_folder, const oa::ui::first_run::GameOffer& offer
);

/// Pauses the copy, or lets it continue.
///
/// @param paused true to pause
void setup_set_paused(bool paused);

/// Asks the copy to stop and return to the game step.
void setup_request_cancel();

/// Copies the copying step's progress into `view`.
///
/// @param[out] view the progress
/// @return true when it changed since the last pull
[[nodiscard]] bool setup_pull_copy(oa::ui::first_run::CopyView& view);

/// Waits for a copy that is still running, after the setup has closed.
void setup_stop_join();

/// Lists the places Total Annihilation can be copied from, fullest first, and
/// chooses the first new one.
///
/// A folder that is not a game installation is not a row. Installer files
/// found directly inside it are. A few rows are kept, after the rank, so the
/// fullest stay. The search of the machine calls this on its own thread and
/// passes its own list; nothing here touches the list the game step is
/// drawing unless that list is null.
///
/// @param request where to look
/// @param[in,out] offer the game, which takes the rows
/// @param[in,out] gathered takes how the copy opens each row
void setup_gather_totala(
    const GatherRequest& request, oa::ui::first_run::GameOffer& offer, Gathered& gathered
);

/// Lists the places Kingdoms can be copied from, as setup_gather_totala does
/// for Total Annihilation: folders of the game, GOG's application, its disk
/// image and its offline installer. No package is hashed until it is copied.
///
/// @param request where to look
/// @param[in,out] offer the game, which takes the rows
/// @param[in,out] gathered takes how the copy opens each row
void setup_gather_kingdoms(
    const GatherRequest& request, oa::ui::first_run::GameOffer& offer, Gathered& gathered
);

/// Ends access a system picker gave, after a copy no longer reads the place.
void setup_release_located();

} // namespace oa::app
