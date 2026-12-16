// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>

namespace oa::kingdoms::app {

/// One pointer or key event, in the menu's 640x480 coordinates.
struct MenuEvent {
    /// What happened.
    enum class Kind : uint8_t {
        move,    ///< the pointer moved to (x, y)
        press,   ///< a pointer button went down at (x, y)
        release, ///< a pointer button came up at (x, y)
        key,     ///< a key went down
        key_up,  ///< a key came up
        pad,     ///< a gamepad button went down
    };
    Kind kind{};
    int32_t x{}; ///< the pointer's column
    int32_t y{}; ///< the pointer's row
    /// A key's SDL code or a gamepad button's SDL number.
    int32_t key{};
    bool system{};      ///< system key chord during a movie
    bool focused{true}; ///< keyboard focus when the pointer event arrived
    bool right{};       ///< secondary mouse button on a press or release
};

} // namespace oa::kingdoms::app
