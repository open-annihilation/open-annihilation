// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Keys, a pad and the 44-point check. Choose a game and the menu medallions
// both move this way, so the steps live here once.
#pragma once

#include <cstddef>

namespace oa::ui::game_picker::shared {

/// Moves the focus by `step`, wrapping at either end. An empty screen stays.
///
/// @param[in,out] screen the screen; its focus may move
/// @param step how far to move, negative towards the first control
/// @return none
template <typename Screen>
auto move_focus(Screen& screen, int step) -> decltype(screen.controls[0].action) {
    using Action = decltype(screen.controls[0].action);
    if (screen.control_count <= 0)
        return Action::none;
    int index = screen.focus + step;
    if (index < 0)
        index = screen.control_count - 1;
    if (index >= screen.control_count)
        index = 0;
    screen.focus = index;
    return Action::none;
}

/// The action of the focused control, or none when the focus is off the list.
///
/// @param screen the screen
/// @return what the focused control does
template <typename Screen>
auto activate(const Screen& screen) -> decltype(screen.controls[0].action) {
    using Action = decltype(screen.controls[0].action);
    if (screen.focus < 0 || screen.focus >= screen.control_count)
        return Action::none;
    return screen.controls[static_cast<std::size_t>(screen.focus)].action;
}

/// Moves or activates with a key.
///
/// @param[in,out] screen the screen; its focus may move
/// @param key the key
/// @return what the key did
template <typename Screen, typename Key>
auto press_key(Screen& screen, Key key) -> decltype(screen.controls[0].action) {
    using Action = decltype(screen.controls[0].action);
    switch (key) {
    case Key::up:
    case Key::left:
    case Key::back_tab:
        return move_focus(screen, -1);
    case Key::down:
    case Key::right:
    case Key::tab:
        return move_focus(screen, 1);
    case Key::enter:
    case Key::space:
        return activate(screen);
    case Key::escape:
        return Action::cancel;
    default:
        return Action::none;
    }
}

/// Moves or activates with a pad button.
///
/// @param[in,out] screen the screen; its focus may move
/// @param button the button
/// @return what the button did
template <typename Screen, typename Button>
auto press_pad(Screen& screen, Button button) -> decltype(screen.controls[0].action) {
    using Action = decltype(screen.controls[0].action);
    switch (button) {
    case Button::up:
    case Button::left:
        return move_focus(screen, -1);
    case Button::down:
    case Button::right:
        return move_focus(screen, 1);
    case Button::accept:
        return activate(screen);
    case Button::cancel:
        return Action::cancel;
    }
    return Action::none;
}

/// Reports whether every control's hit target is at least `minimum` points.
///
/// @param screen the screen
/// @param minimum the smallest hit, in points
/// @return true when every hit is large enough
template <typename Screen>
bool controls_fit(const Screen& screen, int minimum) noexcept {
    for (int index = 0; index < screen.control_count; ++index) {
        const auto& control = screen.controls[static_cast<std::size_t>(index)];
        if (control.width < minimum || control.height < minimum)
            return false;
    }
    return true;
}

} // namespace oa::ui::game_picker::shared
