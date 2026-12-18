// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choose a game, drawn before either game is playing. Two cards in the
// neutral tones. Each card names the game, says whether it was found, and
// offers its main action with Play the Demo beneath it. No window is opened.
#pragma once

#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/input.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::ui::game_picker {

/// The smallest hit target, in points.
inline constexpr int minimum_target = 44;

/// How far a finger reaches past a button, in points. The same reach a finger
/// has on the other menus.
inline constexpr int finger_reach_points = 22;

/// Which game a card is for.
enum class Game : uint8_t {
    total_annihilation, ///< Total Annihilation
    kingdoms,           ///< Total Annihilation: Kingdoms
};

/// What the machine has for one game.
enum class Presence : uint8_t {
    found,     ///< a full install is on the machine
    not_found, ///< neither a full install nor a demo
    demo_only, ///< a demo, and no full install
};

/// Which installs the picker is showing.
struct Installs {
    bool totala_full{false};   ///< a full Total Annihilation install
    bool kingdoms_full{false}; ///< a full Kingdoms install
    bool totala_demo{false};   ///< the Total Annihilation demo
    bool kingdoms_demo{false}; ///< the Kingdoms demo
    bool phone{false};         ///< a phone, whose missing game says Set up
};

/// What choosing a control does.
enum class Action : uint8_t {
    none,               ///< the press missed, or focus only moved
    play_totala,        ///< start Total Annihilation
    play_kingdoms,      ///< start Kingdoms
    locate_totala,      ///< Total Annihilation's game files
    locate_kingdoms,    ///< Kingdoms' game files
    play_totala_demo,   ///< start the Total Annihilation demo
    play_kingdoms_demo, ///< start the Kingdoms demo
    installer_totala,   ///< the Total Annihilation demo's installer
    installer_kingdoms, ///< the Kingdoms demo's installer
    cancel,             ///< leave without choosing
};

/// The words on a button. ButtonCaption keeps this apart from the GUI page's
/// caption record, which is also named Caption.
enum class ButtonCaption : uint8_t {
    play,     ///< Play
    locate,   ///< Locate…
    set_up,   ///< Set up…
    play_demo ///< Play the Demo
};

/// Where a choice goes.
enum class Place : uint8_t {
    stay,                ///< nothing was chosen
    totala_first,        ///< Total Annihilation's main menu
    kingdoms_first,      ///< Kingdoms' intro, then its main menu
    totala_demo_first,   ///< the Total Annihilation demo's main menu
    kingdoms_demo_first, ///< the Kingdoms demo's intro, then its main menu
    game_files,          ///< the game files screen
    installer_chooser,   ///< Choose installer, until demos are fetched
    cancel,              ///< the player left
};

/// A key the screen moves with.
using Key = kit::Key;

/// A pad button the screen moves with.
enum class PadButton : uint8_t { up, down, left, right, accept, cancel };

/// One control the player can reach.
struct Control {
    const char* id{}; ///< a stable name
    int x{};          ///< hit left, in points
    int y{};          ///< hit top, in points
    int width{};      ///< hit width, in points
    int height{};     ///< hit height, in points
    ButtonCaption caption{ButtonCaption::play};
    Action action{Action::none};
};

/// One game's card.
struct Card {
    Game game{Game::total_annihilation};
    Presence presence{Presence::not_found};
    const char* name{}; ///< the game's name, in English
};

/// The picker.
struct Screen {
    const char* id{"oa_choose_game"}; ///< the screen's name on the flow map
    kit::ToneSet tone{kit::ToneSet::neutral};
    const char* title{"Choose a game"};
    std::array<Card, 2> cards{};
    std::array<Control, 4> controls{};
    int control_count{0};
    int focus{0}; ///< the control keys and the pad act on
};

/// The words for a presence, in English.
///
/// @param presence what the machine has
/// @return Found, Not found, or Demo only
[[nodiscard]] std::string_view state_english(Presence presence) noexcept;

/// The words for a button, in English.
///
/// @param caption which button
/// @return its caption
[[nodiscard]] std::string_view caption_english(ButtonCaption caption) noexcept;

/// What the machine has for one game. A full install is found, even when a
/// demo is there too.
///
/// @param full a full install is present
/// @param demo a demo is present
/// @return the card's state
[[nodiscard]] Presence presence_of(bool full, bool demo) noexcept;

/// Opens Choose a game in the neutral tones.
///
/// @param installs what is on the machine
/// @return the screen
[[nodiscard]] Screen open(const Installs& installs);

/// The screen a choice opens.
///
/// Play on a full install opens that game. Play on a demo, and Play the Demo
/// when that demo is installed, open the demo. Locate and Set up open the
/// game files screen. Play the Demo with no demo opens the installer chooser.
///
/// @param action what the player chose
/// @return where it goes
[[nodiscard]] Place place_of(Action action) noexcept;

/// Moves or activates with a key.
///
/// @param[in,out] screen the screen; its focus may move
/// @param key the key
/// @return what the key did
[[nodiscard]] Action press_key(Screen& screen, Key key);

/// Moves or activates with a pad button.
///
/// @param[in,out] screen the screen; its focus may move
/// @param button the button
/// @return what the button did
[[nodiscard]] Action press_pad(Screen& screen, PadButton button);

/// Activates the control under a pointer, or nothing when the point misses.
/// A pointer has to land on the control.
///
/// @param[in,out] screen the screen; its focus moves to the control that was hit
/// @param x the point, in the screen's points
/// @param y the point, in the screen's points
/// @return what the control does
[[nodiscard]] Action press_pointer(Screen& screen, int x, int y);

/// Activates the control under a finger, or the nearest control within a
/// finger's reach.
///
/// @param[in,out] screen the screen; its focus moves to the control that was hit
/// @param x the finger, in the screen's points
/// @param y the finger, in the screen's points
/// @return what the control does
[[nodiscard]] Action press_touch(Screen& screen, int x, int y);

/// Reports whether every control's hit target is at least minimum_target.
///
/// @param screen the screen
/// @return true when every hit is large enough
[[nodiscard]] bool targets_fit(const Screen& screen) noexcept;

/// Draws the picker in the neutral tones, on the host's 640 by 480 canvas.
///
/// @param screen the screen
/// @param canvas where it is drawn
void draw(const Screen& screen, const kit::Canvas& canvas);

} // namespace oa::ui::game_picker
