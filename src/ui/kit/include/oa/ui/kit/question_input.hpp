// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/ui/kit/input.hpp"

namespace oa::ui::kit {

/// Walks a question built from controls in tab order. Both answer keys
/// press the focused control. A switch can keep its own horizontal steps.
///
/// @param[in,out] interaction the ring on the question
/// @param list the controls of the question alone
/// @param pressed the key
/// @param steps whether Left and Right change the focused value
/// @return a move, a press or no change
[[nodiscard]] inline KeyOutcome question_control_key(
    Interaction& interaction, const DisplayList& list, Key pressed, bool steps = false
) {
    switch (pressed) {
    case Key::left:
    case Key::right:
        if (steps)
            return key(interaction, list, pressed);
        [[fallthrough]];
    case Key::up:
    case Key::down:
        pressed = pressed == Key::up || pressed == Key::left ? Key::back_tab : Key::tab;
        break;
    case Key::enter:
    case Key::space:
        pressed = Key::space;
        break;
    case Key::tab:
    case Key::back_tab:
        break;
    default:
        return {};
    }
    return key(interaction, list, pressed);
}

} // namespace oa::ui::kit
