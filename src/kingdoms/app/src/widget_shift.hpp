// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Moves a parsed control and every child by the same amount.
#pragma once

#include "oa/formats/gui.hpp"

namespace oa::kingdoms::app {

/// Adds the same offset to a control and each descendant. Child positions are absolute.
inline void shift_widget(formats::gui::Widget& widget, int32_t dx, int32_t dy) {
    widget.x += dx;
    widget.y += dy;
    for (auto& child : widget.children)
        shift_widget(child, dx, dy);
}

} // namespace oa::kingdoms::app
