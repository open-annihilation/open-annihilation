// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cmath>
#include <cstdint>
#include <string>

namespace oa::kingdoms::app {

/// A command from the battle menu or its exit dialog.
enum class BattleAction : uint8_t {
    none,
    resume,
    save,
    load,
    options,
    exit_dialog,
    confirm_exit,
    cancel,
    main_menu,
    quit,
    restart,
    /// The briefing key opens the mission's game information.
    information,
    /// The menu's button opens the diplomacy dialog of a network battle.
    diplomacy,
    /// The menu's button opens the host's control dialog.
    control
};

/// One pointer or key event, in the menu's 640x480 coordinates.
struct MenuEvent {
    /// What happened.
    enum class Kind : uint8_t {
        move,         ///< the pointer moved to (x, y)
        press,        ///< a pointer button went down at (x, y)
        release,      ///< a pointer button came up at (x, y)
        key,          ///< a key went down
        key_up,       ///< a key came up
        pad,          ///< a gamepad button went down
        wheel,        ///< the wheel turned over (x, y)
        accept_exit,  ///< the system exit question was accepted
        decline_exit, ///< the system exit question was dismissed
        text,         ///< characters were typed into a field that takes them
        battle_menu,  ///< the game menu was asked for, whatever key opens it
    };
    Kind kind{};
    int32_t x{}; ///< the pointer's column
    int32_t y{}; ///< the pointer's row
    /// A key's SDL code or a gamepad button's SDL number.
    int32_t key{};
    bool system{};            ///< system key chord during a movie
    bool focused{true};       ///< keyboard focus when the pointer event arrived
    bool right{};             ///< secondary mouse button on a press or release
    bool settings_shortcut{}; ///< platform shortcut for the Settings dialog
    bool double_click{};      ///< second click of a double click
    float notches{};          ///< vertical wheel travel, positive towards the top
    bool primary{};           ///< Control or Command was held for this key
    uint16_t scancode{};      ///< SDL scancode of a key, zero when the event has none
    bool shift{};             ///< Shift was held
    bool num_lock{};          ///< Num Lock was on for this key
    bool middle{};            ///< the middle mouse button on a press or release
    bool finger{};            ///< the press, release or move came from a finger
    uint64_t finger_id{};     ///< which finger, so two held at once stay apart
    bool released{};          ///< a gamepad button came up (kind stays pad)
    bool repeat{};            ///< a held key's repeat, not a press of its own
    std::string text{};       ///< the characters typed, UTF-8, on a text event
    /// `key` is a key as the installed key table numbers it, which a touch or
    /// a pad button asks for whatever key the player's layout gives the action.
    bool table_key{};
    int32_t window_x{}; ///< the pointer's column in the window's own pixels, or zero
    int32_t window_y{}; ///< the pointer's row there
    uint8_t clicks{1};  ///< full click or tap count for Open Annihilation screens
    /// A finger, a pad or a screen made the event, not a mouse or a key: its
    /// button and its key are the game's own, whatever the player's layout says.
    bool made{};
};

/// A focused pointer event at a column and a row, before its kind is set.
///
/// @param x the column
/// @param y the row
/// @return the event
[[nodiscard]] inline MenuEvent pointer_event_at(float x, float y) {
    MenuEvent event;
    event.x = static_cast<int32_t>(std::lround(x));
    event.y = static_cast<int32_t>(std::lround(y));
    event.focused = true;
    return event;
}

} // namespace oa::kingdoms::app
