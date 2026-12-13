// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A display's draw target, over the caller's display and surface records
// (access.hpp): locking a copy of it, choosing the active surface, and
// clearing a surface.
#pragma once

#include "oa/present/drawing/access.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace oa::present::drawing {

/// Copies the display's draw target descriptor for drawing.
///
/// While the display draws on its active surface (use_active_surface is not
/// 0 and the active surface is set) the active surface is copied; otherwise
/// the access's idle surface, and nothing when that is null.
///
/// @param access the caller's record access
/// @param display the display
/// @param[out] out receives the descriptor
/// @return 1
template <typename Access>
int32_t lock_display_surface(
    const Access& access, const typename Access::Display& display, typename Access::Surface& out
) noexcept {
    const typename Access::Surface* active = access.active_surface(display);
    const typename Access::Surface* source =
        access.use_active_surface(display) != 0 && active != nullptr ? active
                                                                     : access.idle_surface(display);
    if (source != nullptr) {
        out = *source;
    }
    return 1;
}

/// Ends a lock_display_surface section. Nothing is held, so nothing is released.
///
/// @return 1
[[nodiscard]] constexpr int32_t unlock_display_surface() noexcept {
    return 1;
}

/// Makes a surface the display's draw target.
///
/// @param access the caller's record access
/// @param[in,out] display the display; use_active_surface becomes 1
/// @param surface the surface draws go to
template <typename Access>
void set_active_surface(
    const Access& access, typename Access::Display& display, typename Access::Surface* surface
) noexcept {
    access.set_use_active_surface(display, 1);
    access.set_active_surface(display, surface);
}

/// Fills a surface's pitch times height bytes with one pixel.
///
/// @param access the caller's record access
/// @param[in,out] surface surface to fill; nothing is filled when it has no
///     pixels, or its pitch or height is not positive
/// @param color the pixel
/// @return 0 when the access does not allow the surface to be cleared, else 1
template <typename Access>
int32_t clear_surface(
    const Access& access, typename Access::Surface& surface, typename Access::Pixel color
) noexcept {
    if (!access.clear_allowed(surface)) {
        return 0;
    }
    auto* pixels = access.pixels(surface);
    const int32_t pitch = access.pitch(surface);
    const int32_t height = access.height(surface);
    if (pixels == nullptr || pitch <= 0 || height <= 0) {
        return 1;
    }
    const std::size_t bytes = static_cast<std::size_t>(pitch) * static_cast<std::size_t>(height);
    std::fill_n(pixels, bytes / sizeof(color), color);
    return 1;
}

/// Runs a draw on a target, or on a locked copy of the display's target when it is null.
///
/// @param access the caller's record access
/// @param display the display; null with a null target draws nothing
/// @param target target surface; null for the display's
/// @param draw called with the surface to draw on
template <typename Access, typename Draw>
void with_target(
    const Access& access,
    const typename Access::Display* display,
    typename Access::Surface* target,
    Draw draw
) noexcept {
    if (target != nullptr) {
        draw(*target);
        return;
    }
    if (display == nullptr) {
        return;
    }
    typename Access::Surface locked{};
    if (lock_display_surface(access, *display, locked) != 0) {
        draw(locked);
        (void)unlock_display_surface();
    }
}

} // namespace oa::present::drawing
