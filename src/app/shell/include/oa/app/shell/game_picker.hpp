// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shell opens Choose a game in the setup's colours and turns a choice
// into the start that follows: a game, its demo, the game files screen, or
// the installer chooser.
#pragma once

#include "oa/app/game_switch.hpp"
#include "oa/ui/game_picker/picker.hpp"
#include "oa/ui/kit/layout.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <span>

namespace oa::ui::kit {
struct Canvas;
}

namespace oa::app {

/// What the shell does with a choice.
struct PickerLaunch {
    /// The kind of start.
    enum class Kind : uint8_t {
        stay,       ///< focus moved, or the press missed
        cancel,     ///< the player left
        play,       ///< start a game or its demo
        game_files, ///< the game files screen
        installer,  ///< the demo's installer, on the game files screen
    };

    Kind kind{Kind::stay};       ///< what follows
    GameId game{GameId::totala}; ///< which game
    bool demo{false};            ///< play starts the demo
};

/// Opens Choose a game in the setup's colours, laid out for a window of the
/// given size in points, with its pictures: each game's main menu on its card,
/// whether or not that game is on the machine, and the Open Annihilation logo.
///
/// @param installs what is on the machine
/// @param width window width, in points
/// @param height window height, in points
/// @return the screen
[[nodiscard]] oa::ui::game_picker::Screen open_game_picker(
    const oa::ui::game_picker::Installs& installs,
    int width = oa::ui::game_picker::default_width,
    int height = oa::ui::game_picker::default_height
);

/// The start a choice asks for.
///
/// Play on a full install starts that game. Play on a demo, and Play the
/// Demo when that demo is installed, start the demo. Locate and Set up open
/// the game files screen. Play the Demo with no demo opens the installer
/// chooser. A demo is its own install and plays by the full game's rules.
///
/// @param action what the player chose
/// @return the start
[[nodiscard]] PickerLaunch launch_for(oa::ui::game_picker::Action action);

/// What was found of one game.
struct PickerInstall {
    std::filesystem::path full{}; ///< the full game's folder; empty when it is missing
    bool demo{false};             ///< the demo is present
};

/// The player's folders, which a card names instead of a path.
struct PickerPlaces {
    std::filesystem::path home{};      ///< the home folder; empty when it is unknown
    std::filesystem::path documents{}; ///< the Documents folder; empty when it is unknown
};

/// Where a game is, as the setup words it: "Documents › Open Annihilation"
/// for a copy in that folder or in its Games folder, and that phrase plus
/// the folder's own name when the copy sits in another folder inside it
/// ("Documents › Open Annihilation › Kingdoms"). Anywhere else is its path
/// with ~ for the home folder.
///
/// @param folder the game's folder; empty when it is missing
/// @param places the player's folders
/// @return the words; empty for an empty folder
[[nodiscard]] std::string
picker_place(const std::filesystem::path& folder, const PickerPlaces& places);

/// What the picker found on this machine.
///
/// @param games what was found of each game, in the order of platform::known_games()
/// @param places the player's folders, for the words that say where a game is
/// @param phone the machine leads with touch
/// @return the install record the picker opens from
[[nodiscard]] oa::ui::game_picker::Installs installs_present(
    std::span<const PickerInstall, platform::game_count> games,
    const PickerPlaces& places,
    bool phone
);

/// Returns the picture of Total Annihilation's main menu the game embeds.
///
/// @return a JPEG file of 640 by 480 pixels, which lasts as long as the program
[[nodiscard]] std::span<const uint8_t> totala_menu_jpeg();

/// Returns the picture of Kingdoms' main menu the game embeds.
///
/// @return a JPEG file of 640 by 480 pixels, which lasts as long as the program
[[nodiscard]] std::span<const uint8_t> kingdoms_menu_jpeg();

/// Writes the line the running choice check reads.
///
/// Quiet skips the line. Otherwise the line is the screen, each control's id
/// and size, a caption that is not Play, and each card's state.
///
/// @param out where the line is written
/// @param screen the open picker
/// @param quiet true writes nothing
void note_the_picker(std::ostream& out, const oa::ui::game_picker::Screen& screen, bool quiet);

/// The colours Choose a game is drawn in, the setup's: no game runs yet.
inline constexpr const oa::ui::kit::Tones& picker_tones = oa::ui::kit::olive_tones;

/// Draws the picker.
///
/// @param screen the open picker
/// @param canvas where it is drawn, in picker_tones
void show_the_picker(const oa::ui::game_picker::Screen& screen, const oa::ui::kit::Canvas& canvas);

/// Converts one SDL window coordinate into picker layout points.
///
/// @param value coordinate reported by SDL
/// @param sdl_span SDL window width or height along the same axis
/// @param pixel_span that width or height in the pixels drawn into
/// @param scale_percent the layout's pixels a point, in percent
/// @param origin the layout's left or top, in points
/// @return coordinate in layout points
[[nodiscard]] int picker_layout_point(
    float value, int sdl_span, int pixel_span, int32_t scale_percent, int origin
) noexcept;

/// The start the picker chose, in the game the process launches.
struct ChosenStart {
    GameId game{GameId::totala}; ///< which game
    bool demo{false};            ///< start that game's demo
    bool files{false};           ///< open the game files screen
    bool installer{false};       ///< open the demo's installer
};

/// A choice, and whether the picker is still waiting.
struct PickerChoice {
    /// Whether the press left the picker.
    enum class Kind : uint8_t {
        stay,   ///< focus moved, or the press missed
        cancel, ///< the player left
        ready,  ///< a game, the game files screen, or the installer
    };

    Kind kind{Kind::stay}; ///< whether the press left the picker
    ChosenStart start{};   ///< the start, when the press left it

    /// Tells whether the picker is still waiting.
    ///
    /// @return true when the press did not leave
    [[nodiscard]] bool stays() const noexcept { return kind == Kind::stay; }

    /// Tells whether the player left without choosing.
    ///
    /// @return true when the player left
    [[nodiscard]] bool leaves() const noexcept { return kind == Kind::cancel; }
};

/// The choice a launch asks for.
///
/// @param launch the start the shell named
/// @return the choice, including a start that is still waiting
[[nodiscard]] PickerChoice choice_from(const PickerLaunch& launch);

/// Copies a chosen start into the variables the launch keeps.
///
/// @param chosen the start
/// @param game which game
/// @param demo start that game's demo
/// @param files open the game files screen
/// @param installer open the demo's installer
void take_the_choice(
    const ChosenStart& chosen, GameId& game, bool& demo, bool& files, bool& installer
);

/// Tells whether Total Annihilation should take the folder it is playing.
///
/// A demo chosen on the picker replaces a full install named for this start.
///
/// @param kingdoms Kingdoms is the game about to play
/// @param switched the player switched games in this process
/// @param ask the picker was shown
/// @param demo the start plays a demo
/// @param dir_empty this start was not given a folder
/// @return true when the playing folder should be used
[[nodiscard]] bool
use_playing_folder(bool kingdoms, bool switched, bool ask, bool demo, bool dir_empty);

} // namespace oa::app
