// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The marks of the allied whiteboard over a Kingdoms battlefield.
#pragma once

#include "oa/kingdoms/ui/hud/order_marks.hpp"
#include "oa/ui/whiteboard.hpp"

#include <cstdint>
#include <span>
#include <string>

namespace oa::kingdoms::ui::hud {

/// What is drawn of a whiteboard.
struct WhiteboardPicture {
    const oa::ui::whiteboard::Whiteboard& board;
    const oa::ui::whiteboard::WhiteboardInput& input;
    /// Each player colour as the device takes it, by its number. A mark of a
    /// colour past the end is drawn in white.
    std::span<const uint32_t> colours{};
    uint32_t own_colour{};     ///< the colour the open editor writes in
    const std::string& edited; ///< the open editor's text, its caret included
};

/// Draws the lines, the dots and the text markers whose place is in the view
/// or near it.
///
/// A mark's place is the battlefield pixel it was drawn over, seen from above
/// at the map's own scale.
///
/// @param view battlefield rectangle and drawing services
/// @param frame pixel origin
/// @param shown the marks and the colours
void draw_whiteboard(const MarkView& view, const OrderFrame& frame, const WhiteboardPicture& shown);

} // namespace oa::kingdoms::ui::hud
