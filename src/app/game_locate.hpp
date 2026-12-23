// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where each game's files are found, chosen and copied from: one row a game,
// and the one locator the Library, the setup's game step and Settings share.
// What differs between the games is data and functions in the row, so none
// of those callers asks which game it has.
#pragma once

#include "oa/app/demo_installer.hpp"
#include "oa/app/game_switch.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/first_run/first_run.hpp"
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

struct Options;

/// How many games a row describes.
inline constexpr std::size_t game_count = ui::first_run::most_games;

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
    const Options* options{};          ///< the parsed command line; `copy` needs none
    SDL_Window* window{};              ///< the game's window; null for none
    std::filesystem::path player{};    ///< the player's own folder
    std::filesystem::path current{};   ///< where the folder dialog opens; empty for its choice
    ui::first_run::GameOffer* offer{}; ///< for `copy`, takes the place as one of its sources
};

/// What the locator found.
struct Located {
    std::filesystem::path folder{}; ///< for `play`, the game's folder, checked; empty for none
    bool added{};                   ///< for `copy`, a place was added to the offer
    std::string problem{};          ///< why the folder was refused, in the player's language
};

/// Which reader a place to copy from uses.
enum class PlaceKind : uint8_t {
    folder,  ///< a folder of game files
    windows, ///< the Windows installer
    macos,   ///< the macOS package
    disc,    ///< the disk image
    fixture, ///< the check's small install
};

/// A place the game step offered, so the copy can open it again.
struct CopyPlace {
    std::string token{}; ///< the path, as the row keeps it
    PlaceKind kind{PlaceKind::folder};
    std::filesystem::path path{};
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
    std::filesystem::path folder{};   ///< a folder the game can be played from; empty for none
};

/// What copying a game needs.
struct GameCopy {
    const Options* options{};                ///< the parsed command line
    SDL_Window* window{};                    ///< the game's window
    std::filesystem::path player{};          ///< the player's own folder
    const ui::first_run::GameOffer* offer{}; ///< the game, with its chosen place
};

/// How a copy began.
enum class CopyStart : uint8_t {
    failed,  ///< nothing was copied
    running, ///< the copying step shows it until it is checked
    done,    ///< the game is there
};

/// The installations available to the shell, including demos.
struct GameFolders {
    std::array<std::filesystem::path, game_count * 2> paths{};
    bool ta_managed{};     ///< TA came from the player's managed copy
    bool found_kingdoms{}; ///< Kingdoms was discovered on this machine

    /// Returns the installation for a Library slot.
    const std::filesystem::path& operator[](ui::library::GameSlot slot) const {
        return paths[static_cast<std::size_t>(slot)];
    }

    /// Returns the installation to update for a Library slot.
    std::filesystem::path& operator[](ui::library::GameSlot slot) {
        return paths[static_cast<std::size_t>(slot)];
    }
};

/// One game, as the setup and the Library's Locate see it.
struct GameRow {
    std::string_view token{};        ///< its full game's last-played id and automation name
    std::string_view demo_id{};      ///< the demo's last-played id
    std::string_view version{};      ///< version the Library shows for the full game
    std::string_view demo_version{}; ///< version the Library shows for the demo, if known
    const char* environment{};       ///< variable naming the installation
    /// Overrides the environment and saved folder search for a game with extra locations.
    void (*search)(
        const GameRow&,
        const Options&,
        const platform::preferences::Values&,
        const std::filesystem::path&,
        GameFolders&
    ){};
    std::string_view name{};         ///< its name, a catalogue text
    std::string_view step_title{};   ///< the game step's title when it is the only game
    std::string_view folder_title{}; ///< the folder dialog's title for `play`
    std::string_view copy_title{};   ///< the folder dialog's title for `copy`
    std::string_view refusal{};      ///< why a folder that does not hold the game is refused
    platform::preferences::GameScope scope{}; ///< whose install folder the choice is kept as
    /// The preference that keeps the folder the setup located; empty for a
    /// game whose setup is not asked for again.
    std::string_view setup_key{};
    ui::library::GameSlot full{};    ///< the Library's row of the full game
    ui::library::GameSlot demo{};    ///< the Library's row of its demo
    const DemoRelease* demo_files{}; ///< what its demo's installer holds
    std::string_view searching{};    ///< what a slow search for it says, a catalogue text
    bool copy_asks{};                ///< its copy asks for the place itself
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
    /// Copies it into the player's folder.
    CopyStart (*copy)(const GameCopy& request){};
};

/// Returns a game's row.
///
/// @param game the game
/// @return the row, which lives for the process
[[nodiscard]] const GameRow& game_row(GameId game) noexcept;

/// Asks where a game is.
///
/// The system's dialog is asked, or the platform's own picker where it brings
/// files in. To play a game there, the platform's Game files screen opens
/// instead, and the locator in the game's window opens where no dialog can.
/// A folder to play is checked; nothing is remembered.
///
/// @param game the game
/// @param why to play it there, or to copy it
/// @param request the window, the player's folder and the offer
/// @return the folder or that a place was added; neither after a cancel
[[nodiscard]] Located locate_game(GameId game, LocateFor why, const LocateRequest& request);

/// Keeps a folder as the one a game is played from.
///
/// @param game the game
/// @param options the parsed command line, for the preferences file
/// @param folder the folder
/// @param by_setup the setup located it, so the setup does not ask again
void remember_located(
    GameId game, const Options& options, const std::filesystem::path& folder, bool by_setup
);

/// Reports whether the setup located a game that is still where it was.
///
/// @param game the game
/// @param options the parsed command line, for the preferences file
/// @return true when the folder the setup kept is the one played from and holds the game
[[nodiscard]] bool setup_located(GameId game, const Options& options);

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
[[nodiscard]] std::optional<std::filesystem::path> data_folder_of(const Options& options);

} // namespace oa::app
