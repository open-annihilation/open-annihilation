// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choose a game, drawn before either game is playing: two cards in the
// setup's frame and colours, laid out in points and drawn through the OA UI
// kit at the display's real pixels. Each card shows its game's main menu,
// names the game, says its state, and offers its main action. A card with no
// full game offers Play the Demo beneath it. No window is opened.
#pragma once

#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/first_run.hpp"
#include "oa/ui/kit/input.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::game_picker {

/// The smallest hit target, in points.
inline constexpr int minimum_target = 44;

/// How far a finger reaches past a button, in points. The same reach a finger
/// has on the other menus.
inline constexpr int finger_reach_points = 22;

/// Default layout width, in points, when opened before a window size is known.
inline constexpr int default_width = 1280;

/// Default layout height, in points, when opened before a window size is known.
inline constexpr int default_height = 800;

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
    bool totala_full{false};       ///< a full Total Annihilation install
    bool kingdoms_full{false};     ///< a full Kingdoms install
    bool totala_demo{false};       ///< the Total Annihilation demo
    bool kingdoms_demo{false};     ///< the Kingdoms demo
    bool phone{false};             ///< a phone, whose missing game says Set up
    std::string totala_folder{};   ///< where Total Annihilation is, as the player reads it
    std::string kingdoms_folder{}; ///< where Kingdoms is, as the player reads it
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
    play,      ///< Play
    locate,    ///< Locate…
    set_up,    ///< Set up…
    play_demo, ///< Play the Demo
    quit       ///< Quit, in the footer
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
    kit::Rect face{}; ///< the button as it is drawn, in points; Quit's is smaller than its hit
    ButtonCaption caption{ButtonCaption::play};
    Action action{Action::none};
};

/// A decoded RGBA picture the screen shows: a game's main menu, or the logo.
struct CardArt {
    uint32_t width{};          ///< pixels across
    uint32_t height{};         ///< pixels down
    std::vector<uint8_t> rgba; ///< width * height * 4 bytes, straight alpha

    /// Tells whether the art holds a whole picture.
    ///
    /// @return true when width and height are positive and rgba holds every pixel
    [[nodiscard]] bool valid() const noexcept {
        return width > 0 && height > 0 &&
               rgba.size() ==
                   static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U;
    }
};

/// One game's card.
struct Card {
    Game game{Game::total_annihilation};
    Presence presence{Presence::not_found};
    const char* name{}; ///< the game's name, in English
    /// Where a cropped menu is cut, from 0 (its top kept) to 100 (its bottom
    /// kept), so a low banner still shows the game's name.
    int menu_crop{36};
    CardArt art{};            ///< the game's main menu; empty shows the neutral well
    kit::Rect bounds{};       ///< card rectangle, in points
    kit::Rect art_bounds{};   ///< art banner at the top of the card, in points
    kit::Rect name_bounds{};  ///< game title box inside the card, in points
    std::string folder{};     ///< where the game is, as the player reads it; empty otherwise
    kit::Rect state_bounds{}; ///< state text box inside the card, in points
};

/// The picker.
struct Screen {
    const char* id{"oa_choose_game"}; ///< the screen's name on the flow map
    const char* title{"Choose a game"};
    int width{default_width};                         ///< layout width, in points
    int height{default_height};                       ///< layout height, in points
    kit::SizeClass size_class{kit::SizeClass::large}; ///< kit size class for this window
    /// The step of the setup this screen stands in, already looked up. A count
    /// of 0, as on a start without the setup, shows none.
    kit::StepLook step{.name = {}, .index = 0, .count = 0, .pattern = {}};
    bool windowed{false};      ///< the window's own title bar names the program
    CardArt logo{};            ///< the header's mark; empty draws the kit's small mark
    kit::Rect title_bounds{};  ///< screen title box, in points
    kit::Rect footer_bounds{}; ///< the footer's note, in points
    std::array<Card, 2> cards{};
    std::array<Control, 5> controls{}; ///< the cards' buttons, then Quit
    int control_count{0};
    int focus{0};  ///< the control keys and the pad act on
    int hover{-1}; ///< the control under the pointer, or -1 for none
};

/// The words for a presence, in English.
///
/// @param presence what the machine has
/// @return Found, Not found, or Demo only
[[nodiscard]] std::string_view state_english(Presence presence) noexcept;

/// The player-facing state line for a card, translated through the interface
/// catalogue.
///
/// Found with a folder gives "Found at <folder>" (or "Found" without one);
/// Demo only gives "Demo only"; Not found gives one line explaining how to
/// locate the game folder or play the demo.
///
/// @param presence what the machine has
/// @param folder where the game is, as the player reads it; empty when it is not found
/// @return the text shown on the card
[[nodiscard]] std::string state_description(Presence presence, std::string_view folder);

/// The setup's frame round this screen: the header with the step, and the
/// footer with Quit at its left.
///
/// @param screen the screen
/// @return the kit's look
[[nodiscard]] kit::SetupChromeLook chrome_look(const Screen& screen);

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

/// Opens Choose a game, laid out for a window of the given size in points.
/// A game with a full install has no demo button.
///
/// @param installs what is on the machine
/// @param width window width, in points
/// @param height window height, in points
/// @return the screen
[[nodiscard]] Screen
open(const Installs& installs, int width = default_width, int height = default_height);

/// Recomputes the cards' and the controls' rectangles for a window size in
/// points, between the setup's header and its footer.
///
/// Each picture is its menu's own shape, four across by three down. A shorter
/// window has narrower cards, and then crops the pictures.
///
/// @param[in,out] screen the screen
/// @param width window width, in points
/// @param height window height, in points
void layout(Screen& screen, int width, int height);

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

/// Updates which control lies under the pointer, without moving keyboard focus.
///
/// @param[in,out] screen the screen; its hover updates
/// @param x the point, in the screen's points
/// @param y the point, in the screen's points
/// @return true when the hovered control changed
bool hover_pointer(Screen& screen, int x, int y) noexcept;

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

/// Draws the picker through the OA UI kit, in the screen's tones.
///
/// @param screen the screen
/// @param canvas where it is drawn
void draw(const Screen& screen, const kit::Canvas& canvas);

} // namespace oa::ui::game_picker
