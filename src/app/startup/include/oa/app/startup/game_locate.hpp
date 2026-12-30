// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where each game's files are found, chosen and copied from: one row a game,
// and the one locator the Library, the setup's game step and Settings share.
// What differs between the games is data and functions in the row, so none
// of those callers asks which game it has.
#pragma once

#include "oa/app/startup/folder_chooser_screen.hpp"
#include "oa/app/game_files/demo_installer.hpp"
#include "oa/app/game_files/game_files_import.hpp"
#include "oa/app/game_switch.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/kit/theme.hpp"
#include "oa/ui/library/library.hpp"

#include <SDL3/SDL.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

struct StartOptions;

using platform::all_games;
using platform::game_count;

/// The game a start plays when nothing chooses another. `--game-dir` with no
/// `--game` names its folder.
inline constexpr GameId usual_game = all_games.front();

/// The preference that names the Total Annihilation folder the setup located
/// in place of a copy. While it is the folder the game is played from, the
/// setup does not show again.
inline constexpr std::string_view setup_folder_key = "open-annihilation.setup-folder";

/// Why a place is asked for.
enum class LocateFor : uint8_t {
    play, ///< the folder is played where it is
    copy, ///< the folder or the installer is copied
};

/// What the locator needs of its caller.
struct LocateRequest {
    const StartOptions* options{};     ///< the parsed command line
    SDL_Window* window{};              ///< the game's window; null for none
    std::filesystem::path player{};    ///< the player's own folder
    std::filesystem::path current{};   ///< where the folder dialog opens; empty for its choice
    ui::first_run::GameOffer* offer{}; ///< for `copy`, takes the place as one of its sources
    /// The colours of what is shown over the window; never null.
    const ui::kit::Tones* tones{&ui::kit::olive_tones};
};

/// What the locator found.
struct Located {
    std::filesystem::path folder{}; ///< for `play`, the game's folder, checked; empty for none
    bool added{};                   ///< for `copy`, a place was added to the offer
    std::string problem{};          ///< why the folder was refused, in the player's language
};

/// Which reader a place to copy from uses.
enum class PlaceKind : uint8_t {
    folder,   ///< a folder of game files
    windows,  ///< the Windows installer
    macos,    ///< the macOS package
    disc,     ///< the disk image
    fixture,  ///< the check's small install
    kingdoms, ///< a place of Kingdoms, which `CopyPlace::kingdoms` names
};

/// A place the game step offered, so the copy can open it again.
struct CopyPlace {
    std::string token{}; ///< the path, as the row keeps it
    PlaceKind kind{PlaceKind::folder};
    std::filesystem::path path{};
    /// For PlaceKind::kingdoms, which of its places it is.
    game_files::KingdomsPlace kingdoms{game_files::KingdomsPlace::none};
};

/// What a search for a game's files looks through.
struct GatherRequest {
    std::filesystem::path player{};              ///< the player's own folder, never a source
    std::filesystem::path found{};               ///< a folder already found; empty for none
    std::vector<std::filesystem::path> chosen{}; ///< only these places; empty for the machine
};

/// What a search found, beside the sources it added to the offer.
struct Gathered {
    std::vector<CopyPlace>* places{}; ///< takes how the copy opens each source
};

/// What copying a game needs.
struct GameCopy {
    std::filesystem::path player{};          ///< the player's own folder
    const ui::first_run::GameOffer* offer{}; ///< the game, with its chosen place
};

/// How a game's full installation was come by.
struct GameFound {
    bool managed{};    ///< it is the player's managed copy
    bool discovered{}; ///< the search of this machine found it
    /// Where it was discovered, as the search says it ("your Steam library",
    /// "GOG", "CrossOver"); empty when it was not discovered.
    std::string from{};
};

/// The installations available to the shell, including demos.
struct GameFolders {
    std::array<std::filesystem::path, ui::library::slot_count> paths{};
    std::array<GameFound, game_count> finds{}; ///< each game's, in the rows' order

    /// Returns how a game's full installation was come by.
    const GameFound& found(GameId game) const { return finds[static_cast<std::size_t>(game)]; }

    /// Returns a game's record to update.
    GameFound& found(GameId game) { return finds[static_cast<std::size_t>(game)]; }

    /// Tells whether no game and no demo was found.
    [[nodiscard]] bool none() const {
        for (const std::filesystem::path& path : paths)
            if (!path.empty())
                return false;
        return true;
    }

    /// Returns the installation for a Library slot.
    const std::filesystem::path& operator[](ui::library::GameSlot slot) const {
        return paths[static_cast<std::size_t>(slot)];
    }

    /// Returns the installation to update for a Library slot.
    std::filesystem::path& operator[](ui::library::GameSlot slot) {
        return paths[static_cast<std::size_t>(slot)];
    }
};

/// What a start the picker did not settle knows of itself.
struct UnpickedStart {
    std::filesystem::path folder{}; ///< the folder the command line named; empty for none
    bool named{};                   ///< the command line named the game
    bool demo_last{};               ///< the game's demo was played last, and is still there
};

/// One game, as the start-up, the setup and the Library's Locate see it. Its ids and
/// its place in the Library come from platform::known_games().
struct GameRow {
    GameId game{};                   ///< which game it is
    std::string_view version{};      ///< version the Library shows for the full game
    std::string_view demo_version{}; ///< version the Library shows for the demo, if known
    const char* environment{};       ///< variable naming the installation
    /// Finds its installation among the places it is kept: the command line,
    /// the environment, the saved folder and the player's own copy, in its
    /// own order. A folder that holds its demo goes to the demo's slot.
    void (*find_installed)(
        const GameRow& row,
        const StartOptions& options,
        const platform::preferences::Values& values,
        const std::filesystem::path& player,
        GameFolders& folders
    ){};
    /// Tells whether a start the picker did not settle plays its demo.
    bool (*starts_demo)(
        const GameRow& row, const GameFolders& folders, const UnpickedStart& start
    ){};
    std::string_view name{};         ///< its name, a catalogue text
    const ui::kit::Tones* tones{};   ///< the colours OA's screens are drawn in over it
    std::string_view step_title{};   ///< the game step's title when it is the only game
    std::string_view folder_title{}; ///< the folder dialog's title for `play`
    std::string_view copy_title{};   ///< the title of the chooser in the window for `copy`
    std::string_view copy_wanted{};  ///< what holds it to `copy`, under that title
    /// The folder dialog's title for `copy`. That dialog marks no file, so it asks for the
    /// folder an installer is in too.
    std::string_view copy_folder_title{};
    std::string_view refusal{}; ///< why a folder that does not hold the game is refused
    /// The preference that keeps the folder the setup located; empty for a
    /// game whose setup is not asked for again.
    std::string_view setup_key{};
    const DemoRelease* demo_files{}; ///< what its demo's installer holds
    std::string_view searching{};    ///< what a slow search for it says, a catalogue text
    /// A folder chosen for it in Settings is played at once: the shell
    /// starts it again from there. Otherwise the folder waits for its next start.
    bool restarts_on_folder{};
    /// The chooser inside the game's window copies into the player's folder, so without one
    /// it does not open.
    bool chooser_needs_player{};
    /// The setup's online and buttons steps follow over its main menu.
    bool menu_steps{};
    /// Tells whether a folder holds the game, ready to play.
    bool (*present)(const std::filesystem::path& folder){};
    /// Chooses its folder inside the game's window, where no dialog opens.
    std::filesystem::path (*choose)(const LocateRequest& request){};
    /// Adds the places it can be copied from to the offer.
    void (*gather)(
        const GatherRequest& request, ui::first_run::GameOffer& offer, Gathered& found
    ){};
    /// Starts its copy into the player's folder, which the copying step shows until it is
    /// checked. False when nothing is copied.
    bool (*copy)(const GameCopy& request){};

    /// Returns its full game's last-played id and automation name.
    [[nodiscard]] std::string_view token() const { return platform::game_identity(game).id; }

    /// Returns its demo's last-played id.
    [[nodiscard]] std::string_view demo_id() const {
        return platform::game_identity(game).demo_bundle_id;
    }

    /// Returns the Library's row of the full game.
    [[nodiscard]] ui::library::GameSlot full() const { return ui::library::slot_of(game, false); }

    /// Returns the Library's row of its demo.
    [[nodiscard]] ui::library::GameSlot demo() const { return ui::library::slot_of(game, true); }
};

/// Returns a game's row.
///
/// @param game the game
/// @return the row, which lives for the process
[[nodiscard]] const GameRow& game_row(GameId game) noexcept;

/// Returns the game a last-played id names.
///
/// @param id the id the preferences keep, a full game's or a demo's
/// @return the game whose token the id begins with; the first game for any other id
[[nodiscard]] GameId game_last_played(std::string_view id) noexcept;

/// Returns the game a start's choice plays.
///
/// @param choice what choose_start settled; nothing while the player is to be asked
/// @return the chosen game, else the usual game
[[nodiscard]] constexpr GameId game_chosen(std::optional<GameId> choice) noexcept {
    return choice.value_or(usual_game);
}

/// Tells whether a game's demo is what was played last and can be played again.
///
/// @param folders the installations found
/// @param game the game
/// @param last the last-played id the preferences keep; empty for none
/// @return true when the id is the demo's and the demo is there
[[nodiscard]] bool
demo_last_played(const GameFolders& folders, GameId game, std::string_view last) noexcept;

/// Leaves a game's full installation out of a start that opens the game
/// files screen, so that the screen is not passed over for it.
///
/// @param[in,out] folders the installations found
/// @param game the game whose files are asked for
/// @param[in,out] named the folder the command line named, which is dropped
///     when it is this game's: with no `--game` it is the usual game's
void leave_out_full_install(GameFolders& folders, GameId game, std::filesystem::path& named);

/// Tells whether a game can be played from what was found.
///
/// @param folders the installations found
/// @param game the game
/// @return true when its full game or its demo is there
[[nodiscard]] bool playable(const GameFolders& folders, GameId game) noexcept;

/// Tells whether every game has its full installation.
///
/// @param folders the installations found
/// @return true when no full game is missing
[[nodiscard]] bool every_game_installed(const GameFolders& folders) noexcept;

/// Asks where a game is.
///
/// To play a game there, the system's folder dialog is asked, or the locator in
/// the game's window where no dialog can open. To copy it, that locator is asked
/// on every desktop: a disk image and an installer can be marked in it, which a
/// folder dialog does not allow. Where the platform brings files in, its own
/// picker is asked, or its Game files screen to play.
/// A folder to play is checked, and so is a place the locator gives to copy
/// from; nothing is remembered.
///
/// @param game the game
/// @param why to play it there, or to copy it
/// @param request the window, the player's folder and the offer
/// @return the folder or that a place was added; neither after a cancel
[[nodiscard]] Located locate_game(GameId game, LocateFor why, const LocateRequest& request);

/// Describes the places a game is copied from, for the chooser in the game's window.
///
/// @param game the game
/// @param player the player's own folder, never such a place
/// @return the game, what to choose, and a test that a place holds the game
[[nodiscard]] PlaceAsk copy_place_ask(GameId game, std::filesystem::path player);

/// Keeps a folder as the one a game is played from.
///
/// @param game the game
/// @param options the parsed command line, for the preferences file
/// @param folder the folder
/// @param by_setup the setup located it, so the setup does not ask again
void remember_located(
    GameId game, const StartOptions& options, const std::filesystem::path& folder, bool by_setup
);

/// Reports whether the setup located a game that is still where it was.
///
/// @param game the game
/// @param options the parsed command line, for the preferences file
/// @return true when the folder the setup kept is the one played from and holds the game
[[nodiscard]] bool setup_located(GameId game, const StartOptions& options);

/// Gives a game its name and the step's title in the language now shown.
///
/// @param game the game
/// @param[in,out] offer the game's place in the step's model
void name_game(GameId game, ui::first_run::GameOffer& offer);

/// Puts a game on the game step. Its places and its folder are added later.
///
/// @param game the game
/// @param[out] offer the game's place in the step's model
void offer_game(GameId game, ui::first_run::GameOffer& offer);

/// Returns the game's data folder: --data-dir, else the platform's.
///
/// @param options the parsed command line
/// @return the folder; nothing when there is none
[[nodiscard]] std::optional<std::filesystem::path> data_folder_of(const StartOptions& options);

/// Finds the games of this machine: the places the command line, the
/// preferences and the player's folder hold, then, while one is missing, a
/// search of the usual places.
///
/// @param options the parsed command line
/// @param values the preference values
/// @return the folder of each full game and each demo; empty where none is
[[nodiscard]] GameFolders
installed_games(const StartOptions& options, const oa::platform::preferences::Values& values);

} // namespace oa::app
