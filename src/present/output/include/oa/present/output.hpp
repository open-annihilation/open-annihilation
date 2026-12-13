// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where a frame is drawn in the window: a letterbox, or whole steps.
#pragma once

namespace oa::present::output {

/// Where a frame sits in the window, in window pixels.
struct Place {
    float x{};      ///< left edge
    float y{};      ///< top edge
    float width{};  ///< width
    float height{}; ///< height
};

/// Places a frame in a window.
///
/// Whole steps use the greatest whole scale that fits, at least 1, and centre
/// the frame. Otherwise the frame fills the window's width or its height,
/// whichever keeps the frame's shape, and the other side is centred. A window
/// of the frame's own shape is filled. An empty size places nothing.
///
/// @param output_width the window's width, in pixels
/// @param output_height the window's height, in pixels
/// @param frame_width the frame's width, in its own pixels
/// @param frame_height the frame's height, in its own pixels
/// @param whole_steps true for whole steps
/// @return the frame's place; empty when a size is empty
[[nodiscard]] Place place(
    int output_width, int output_height, int frame_width, int frame_height, bool whole_steps
) noexcept;

} // namespace oa::present::output
