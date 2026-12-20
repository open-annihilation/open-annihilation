// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shell opens Choose a game in the neutral tones and turns a choice
// into the start that follows: a game, its demo, the game files screen, or
// the installer chooser.
#pragma once

#include "oa/app/game_switch.hpp"
#include "oa/ui/game_picker/picker.hpp"
#include "oa/ui/kit/layout.hpp"

#include <cstdint>
#include <filesystem>
#include <iosfwd>

namespace oa::ui::kit {
struct Canvas;
}

namespace oa::app {

/// Which game a choice names.
enum class PickerGame : uint8_t {
    totala,   ///< Total Annihilation
    kingdoms, ///< Total Annihilation: Kingdoms
};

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

    Kind kind{Kind::stay};               ///< what follows
    PickerGame game{PickerGame::totala}; ///< which game
    bool demo{false};                    ///< play starts the demo
};

/// Opens Choose a game in the neutral tones, laid out for a window of the
/// given size in points.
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

/// What the picker found on this machine.
///
/// @param totala_full a full Total Annihilation install is present
/// @param kingdoms_full a full Kingdoms install is present
/// @param totala_demo the Total Annihilation demo is present
/// @param kingdoms_demo the Kingdoms demo is present
/// @param phone the machine leads with touch
/// @param totala_folder Total Annihilation's folder, when found
/// @param kingdoms_folder Kingdoms' folder, when found
/// @return the install record the picker opens from
[[nodiscard]] oa::ui::game_picker::Installs installs_present(
    bool totala_full,
    bool kingdoms_full,
    bool totala_demo,
    bool kingdoms_demo,
    bool phone,
    const std::filesystem::path& totala_folder = {},
    const std::filesystem::path& kingdoms_folder = {}
);

/// Loads each card's game art from the player's installed or demo data, when
/// present. A missing or unreadable archive leaves that card's art empty.
///
/// @param[in,out] screen the open picker whose cards receive decoded art
/// @param totala_folder full Total Annihilation folder, or empty
/// @param totala_demo Total Annihilation demo folder, or empty
/// @param kingdoms_folder full Kingdoms folder, or empty
/// @param kingdoms_demo Kingdoms demo folder, or empty
void load_picker_art(
    oa::ui::game_picker::Screen& screen,
    const std::filesystem::path& totala_folder,
    const std::filesystem::path& totala_demo,
    const std::filesystem::path& kingdoms_folder,
    const std::filesystem::path& kingdoms_demo
);

/// Writes the line the running choice check reads.
///
/// Quiet skips the line. Otherwise the line is the screen, the neutral tone,
/// each control's id and size, a caption that is not Play, and each card's
/// state.
///
/// @param out where the line is written
/// @param screen the open picker
/// @param quiet true writes nothing
void note_the_picker(std::ostream& out, const oa::ui::game_picker::Screen& screen, bool quiet);

/// Draws the picker.
///
/// @param screen the open picker
/// @param canvas where it is drawn
void show_the_picker(const oa::ui::game_picker::Screen& screen, const oa::ui::kit::Canvas& canvas);

/// Converts one SDL window coordinate into picker layout points.
///
/// @param value coordinate reported by SDL
/// @param points_span layout width or height, in points
/// @param sdl_span SDL window width or height along the same axis
/// @return coordinate in layout points
[[nodiscard]] int picker_layout_point(float value, int points_span, int sdl_span) noexcept;

/// The kit viewport the picker draws in: the window's own pixels, at the
/// window's density, at the kit's own scale for that room.
///
/// @param pixel_width the window's width, in pixels
/// @param pixel_height the window's height, in pixels
/// @param density pixels per window point
/// @return the viewport; frame_of gives the layout area in points
[[nodiscard]] oa::ui::kit::Viewport
picker_viewport(int32_t pixel_width, int32_t pixel_height, float density) noexcept;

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

/// Clears a full install when this start opens the game files screen, and
/// names the installer route when Play the Demo has no demo.
///
/// @param game which game
/// @param files open the game files screen
/// @param installer open the demo's installer
/// @param kingdoms that game's folder
/// @param ta Total Annihilation's folder
/// @param ta_managed Total Annihilation's folder is a managed copy
/// @param game_dir the folder this start was given
/// @param demo_route set when the installer route should open
template <typename Folder>
void prepare_mounted_game(
    GameId game,
    bool files,
    bool installer,
    Folder& kingdoms,
    Folder& ta,
    bool& ta_managed,
    Folder& game_dir,
    bool& demo_route
) {
    demo_route = installer;
    if (!files && !installer)
        return;
    if (game == GameId::kingdoms)
        kingdoms.clear();
    else {
        ta.clear();
        ta_managed = false;
        game_dir.clear();
    }
}

/// Tells whether this start plays a demo.
///
/// The picker choosing Play the Demo, or Play on a demo-only card, plays the
/// demo. A later start that already remembers the demo plays it too. A demo
/// is its own install and plays by the full game's rules.
///
/// @param ask the picker was shown
/// @param picked_demo the picker chose a demo
/// @param game which game
/// @param game_dir the folder this start was given
/// @param ta_demo the Total Annihilation demo's folder
/// @param last_ta_demo the remembered game is the Total Annihilation demo
/// @param last_tak_demo the remembered game is the Kingdoms demo
/// @param forced the command line named a game
/// @param kingdoms_present the given folder is a full Kingdoms install
/// @return true when the start plays a demo
[[nodiscard]] bool starts_as_demo(
    bool ask,
    bool picked_demo,
    GameId game,
    const std::filesystem::path& game_dir,
    const std::filesystem::path& ta_demo,
    bool last_ta_demo,
    bool last_tak_demo,
    bool forced,
    bool kingdoms_present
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
