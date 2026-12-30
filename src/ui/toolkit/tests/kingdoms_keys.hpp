// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The key codes the tests over Kingdoms records pass to the shared bodies.
#pragma once

#include "oa/ui/toolkit/records.hpp"

/// Navigation codes one above the online client's; Backspace, Tab, Enter and
/// Escape are the character codes.
[[nodiscard]] constexpr oa::ui::toolkit::KeyCodes kingdoms_keys() noexcept {
    return {
        .backspace = 8,
        .tab = 9,
        .enter = 13,
        .escape = 27,
        .del = 0x18e,
        .home = 0x18f,
        .end = 0x190,
        .page_up = 0x191,
        .page_down = 0x192,
        .left = 0x193,
        .up = 0x194,
        .right = 0x195,
        .down = 0x196,
        .f6 = 0x197,
        .shift = 0x198,
        .control = 0x199,
        .alt = 0x19a,
        .system = 0x19b,
    };
}
