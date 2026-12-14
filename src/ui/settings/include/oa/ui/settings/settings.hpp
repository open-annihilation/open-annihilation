// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game switch as the player meets it: the first-start choice, the
// question before a switch, the Games section, and the medallions on the
// main menu and the F2 menus. Hit targets are at least 44 points. The
// drawn medallion stays the size the screen gives it. No window is opened.
#pragma once

#include "oa/ui/kit/canvas.hpp"

#include <array>

#include <cstdint>
#include <memory>

namespace oa::ui::settings {

/// The smallest hit target, in points.
inline constexpr int minimum_target = 44;

/// The game identified by a menu or by the Playing badge.
enum class GameShown : uint8_t { totala, kingdoms };

/// Why a switch is refused. `none` means it may go ahead.
enum class SwitchRefusal : uint8_t {
    none,            ///< the switch may go ahead
    during_match,    ///< a match is running; the main menu can switch
    command_line,    ///< the command line named this run's game
    missing_install, ///< the other game's folder is not set
    already_there,   ///< that game is already the one running
};

/// What a control does when it is chosen.
enum class Action : uint8_t {
    none,            ///< nothing
    choose_totala,   ///< play Total Annihilation
    choose_kingdoms, ///< play Total Annihilation: Kingdoms
    confirm_switch,  ///< leave this game and start the other
    cancel,          ///< leave the question without switching
    open_settings,   ///< open the settings
    ask_switch,      ///< ask before switching games
    play_this_game,  ///< ask, from the Games section
    locate,          ///< find a folder that is not set yet
};

/// A key the screens move with.
enum class Key : uint8_t { up, down, left, right, tab, enter, escape };

/// A pad button the screens move with.
enum class PadButton : uint8_t { up, down, left, right, accept, cancel };

/// One control the player can reach.
struct Control {
    const char* id{};        ///< a stable name
    int x{};                 ///< hit left, in points
    int y{};                 ///< hit top, in points
    int width{};             ///< hit width, in points
    int height{};            ///< hit height, in points
    int drawn_width{};       ///< the mark's width; 0 when the hit is the mark
    int drawn_height{};      ///< the mark's height; 0 when the hit is the mark
    const char* label_key{}; ///< the English words, as the language file keys them
    Action action{Action::none};
};

/// One screen of the switch.
struct Screen {
    const char* id{};                  ///< the screen's name on the flow map
    kit::ToneSet tone{};               ///< the tone set the screen draws with
    const char* title{};               ///< the English title, or null
    const char* message{};             ///< the English message, or null
    const char* locked{};              ///< why a switch is refused, or null
    const char* exit_caption{};        ///< the Exit caption, or null
    GameShown playing{};               ///< the game with the playing badge
    const char* playing_badge{};       ///< "Playing" on the game that is running, or null
    std::array<Control, 2> controls{}; ///< one action per game, or a pair of dialog buttons
    int control_count{0};
    int focus{0}; ///< the control keys and the pad act on
};

/// What the player has installed, and whether a switch is locked.
struct OpenRequest {
    bool both_installed{false};     ///< both games have a usable folder
    bool during_match{false};       ///< a match is running
    bool command_line_chose{false}; ///< `--game` named this run
    bool phone{false};              ///< an iPhone or an iPad, whose missing folder says Set up
    GameShown playing{GameShown::totala};

    /// Checks the current restrictions before offering or accepting a switch.
    [[nodiscard]] SwitchRefusal may_switch(GameShown target) const noexcept;
};

/// Opens Choose a game, in the neutral tones.
///
/// @return the screen
[[nodiscard]] Screen
open_choose_game(bool ta_ready = true, bool kingdoms_ready = true, bool phone = false);

/// Opens the question before leaving `leaving`.
///
/// @param leaving the game that would close
/// @return the screen, in that game's tones
[[nodiscard]] Screen open_switch_box(GameShown leaving);

/// Opens the Games section.
///
/// @param request which game is playing, and whether a switch is locked
/// @return the screen, in the playing game's tones
[[nodiscard]] Screen open_games(const OpenRequest& request);

/// Opens the medallions patched onto a menu.
///
/// `mainmenu` and `mainmenu1` are Kingdoms' main menu. `oa_ta_main_menu` is
/// Total Annihilation's. The three F2 menus offer settings only. The switch
/// medallion is there when both games are installed, and not during a match.
///
/// @param menu the screen's name
/// @param request which game is playing, and whether both are installed
/// @return the screen
[[nodiscard]] Screen open_menu(const char* menu, const OpenRequest& request);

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

/// Activates the control under a point, or nothing when the point misses.
///
/// @param[in,out] screen the screen; its focus moves to the control that was hit
/// @param x the point, in the screen's points
/// @param y the point, in the screen's points
/// @return what the control does
[[nodiscard]] Action press_touch(Screen& screen, int x, int y);

/// Reports whether every control's hit target is at least minimum_target.
///
/// @param screen the screen
/// @return true when every hit is large enough
[[nodiscard]] bool targets_fit(const Screen& screen) noexcept;

/// What the shell supplies for the duration of one game.
struct SwitchHooks {
    OpenRequest request{};
    void* context{};
    void (*switch_game)(void*){};
};

/// Binds the current menu to the shell. An empty table detaches it.
void set_switch_hooks(const SwitchHooks& hooks) noexcept;

/// The current game's settings and folder availability.
[[nodiscard]] OpenRequest current_request() noexcept;

/// Checks the request again at confirmation. Only Locate can open a missing install.
[[nodiscard]] bool request_switch(Action action);

/// Draws the picker, Games or the confirmation in the host's 640 by 480 canvas.
void draw_screen(const Screen& screen, const kit::Canvas& canvas);

/// The controls on a game's menu and the modal screens above it.
/// An input method returns true when the overlay consumed the event.
class Overlay {
  public:

    /// Attaches to a main menu or a pause menu.
    void open_menu(const char* name);
    /// Routes a keyboard press.
    bool key(Key key);
    /// Routes a pad press.
    bool pad(PadButton button);
    /// Moves the pointer highlight and reports whether it changed.
    bool hover(int x, int y);
    /// Routes a click or a tap, in menu points.
    bool touch(int x, int y);

    /// True while the game below must not handle input.
    [[nodiscard]] bool modal() const noexcept { return page_ != Page::menu; }

    /// True when the shell should finish this game.
    [[nodiscard]] bool switching() const noexcept { return switching_; }

    /// The screen taking input.
    [[nodiscard]] const Screen& screen() const noexcept { return screen_; }

    /// Composes the kit's pixels over the game's picture.
    void draw(void* context, void (*pixel)(void*, int, int, uint8_t, uint8_t, uint8_t)) const;

  private:

    enum class Page : uint8_t { menu, games, question };
    Page page_{};
    bool from_games_{};
    bool switching_{};
    Screen screen_{};
    Screen menu_{};
    OpenRequest request_{};
    std::unique_ptr<oa::platform::text_font::FontStack> fonts_{};

    /// Opens or closes a dialog, or asks the shell to change games.
    bool handle(Action action);
};

} // namespace oa::ui::settings
