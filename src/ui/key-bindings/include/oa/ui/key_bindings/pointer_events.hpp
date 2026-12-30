// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One step of the numpad pointer, as motion and button edges. The caller
// sends those edges. This header reads no clock and does not link SDL.
#pragma once

#include "oa/ui/key_bindings/helpers.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <ostream>

namespace oa::ui::key_bindings {

/// The width of the picture a pointer step is measured on, in pixels.
inline constexpr float pointer_step_width = 640.F;

/// The height of the picture a pointer step is measured on, in pixels.
inline constexpr float pointer_step_height = 480.F;

/// A move of the numpad pointer.
struct PointerKeysMotion {
    float x{};            ///< the column after the step
    float y{};            ///< the row after the step
    uint32_t buttons{};   ///< the buttons already down
    uint32_t window_id{}; ///< the window the event names
    uint32_t which{};     ///< the synthetic mouse
    uint64_t time_ns{};   ///< the event's time, in nanoseconds
};

/// A button edge of the numpad pointer.
struct PointerKeysClick {
    float x{};            ///< the column
    float y{};            ///< the row
    uint8_t button{};     ///< the button
    bool down{};          ///< the button went down
    uint8_t clicks{};     ///< the click count
    uint32_t buttons{};   ///< the buttons down after this edge
    uint32_t window_id{}; ///< the window the event names
    uint32_t which{};     ///< the synthetic mouse
    uint64_t time_ns{};   ///< the event's time, in nanoseconds
};

/// The mask bit a pointer button contributes, or 0. Left is 1 and right is 4,
/// which are SDL's left and right button masks.
///
/// @param button the button number
/// @return the mask bit
[[nodiscard]] inline uint32_t pointer_key_button_mask(uint8_t button) noexcept {
    if (button == pointer_keys_left)
        return 1;
    if (button == pointer_keys_right)
        return 4;
    return 0;
}

/// Prints one synthetic event when input is being traced.
///
/// @param which the synthetic mouse
/// @param kind motion or button
/// @param x the pointer's column
/// @param y the pointer's row
/// @param button the button, for a button event
/// @param down the button went down
/// @param trace true when tracing is on
inline void trace_pointer_keys(
    uint32_t which, const char* kind, float x, float y, uint8_t button, bool down, bool trace
) {
    if (!trace)
        return;
    std::cerr << "input pointer-keys which=0x" << std::hex << which << std::dec << ' ' << kind
              << " x=" << x << " y=" << y;
    if (kind[0] == 'b')
        std::cerr << " button=" << static_cast<int>(button) << " down=" << (down ? 1 : 0);
    std::cerr << '\n';
}

/// Moves the numpad pointer by one step and reports the edges.
///
/// The step is in points of the 640 by 480 picture and is scaled onto
/// `canvas_w` by `canvas_h`. The first step with `seen` at the origin starts
/// in the middle. A `seen` that has moved is adopted. The pointer stays on
/// the picture. Nothing here warps a system cursor.
///
/// @param step the movement and the button edges
/// @param x the pointer's column, kept between steps
/// @param y the pointer's row, kept between steps
/// @param known whether x and y have been placed
/// @param buttons the buttons already down
/// @param seen_x where the game last put the pointer
/// @param seen_y where the game last put the pointer
/// @param canvas_w the picture's width
/// @param canvas_h the picture's height
/// @param window_id the window the events name
/// @param which the synthetic mouse
/// @param time_ns the events' time, in nanoseconds
/// @param trace true when tracing is on
/// @param send_motion takes one move
/// @param send_click takes one button edge
template <typename SendMotion, typename SendClick>
void emit_pointer_keys_step(
    PointerStep step,
    float& x,
    float& y,
    bool& known,
    uint32_t& buttons,
    float seen_x,
    float seen_y,
    float canvas_w,
    float canvas_h,
    uint32_t window_id,
    uint32_t which,
    uint64_t time_ns,
    bool trace,
    SendMotion send_motion,
    SendClick send_click
) {
    const float scale_x = canvas_w / pointer_step_width;
    const float scale_y = canvas_h / pointer_step_height;
    if (!known) {
        if (seen_x == 0.0F && seen_y == 0.0F) {
            x = canvas_w / 2.0F;
            y = canvas_h / 2.0F;
        } else {
            x = seen_x;
            y = seen_y;
        }
        known = true;
    } else if (std::fabs(seen_x - x) > 0.5F || std::fabs(seen_y - y) > 0.5F) {
        // A real mouse, or another pointer, moved. Continue from where it is.
        x = seen_x;
        y = seen_y;
    }
    x = std::clamp(x + step.dx * scale_x, 0.0F, std::max(0.0F, canvas_w - 1.0F));
    y = std::clamp(y + step.dy * scale_y, 0.0F, std::max(0.0F, canvas_h - 1.0F));

    const bool place = std::fabs(seen_x - x) > 0.5F || std::fabs(seen_y - y) > 0.5F;
    if (place) {
        trace_pointer_keys(which, "motion", x, y, 0, false, trace);
        send_motion(PointerKeysMotion{x, y, buttons, window_id, which, time_ns});
    }
    if (step.down) {
        const uint8_t button = *step.down;
        const uint8_t clicks = step.clicks == 0 ? uint8_t{1} : step.clicks;
        buttons |= pointer_key_button_mask(button);
        trace_pointer_keys(which, "button", x, y, button, true, trace);
        send_click(
            PointerKeysClick{x, y, button, true, clicks, buttons, window_id, which, time_ns}
        );
    }
    if (step.up) {
        const uint8_t button = *step.up;
        buttons &= ~pointer_key_button_mask(button);
        trace_pointer_keys(which, "button", x, y, button, false, trace);
        send_click(PointerKeysClick{x, y, button, false, 1, buttons, window_id, which, time_ns});
    }
}

} // namespace oa::ui::key_bindings
