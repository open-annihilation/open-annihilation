// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This game's records as the shared drawing code reads them
// (oa/present/drawing/access.hpp): the Surface and Sprite every 8-bit draw
// uses, and the DisplayContext of display.hpp.
#pragma once

#include "oa/present/display.hpp"
#include "oa/present/surface/drawing_access.hpp"

#include <cstdint>

namespace oa::present {

/// Reads and writes Surface, Sprite and DisplayContext for the shared drawing code.
struct GameDrawingAccess : SurfaceDrawingAccess {
    using Display = DisplayContext;

    /// @return use_active_surface
    static int32_t use_active_surface(const DisplayContext& display) noexcept {
        return display.use_active_surface;
    }

    /// Stores use_active_surface.
    static void set_use_active_surface(DisplayContext& display, int32_t use) noexcept {
        display.use_active_surface = use;
    }

    /// @return the active surface
    static Surface* active_surface(const DisplayContext& display) noexcept {
        return display.active_surface;
    }

    /// Stores the active surface.
    static void set_active_surface(DisplayContext& display, Surface* surface) noexcept {
        display.active_surface = surface;
    }

    /// @return the back buffer, which a lock copies when the display does
    ///     not draw on its active surface
    static const Surface* idle_surface(const DisplayContext& display) noexcept {
        return &display.back_buffer;
    }
};

/// The access every draw of this game passes to the shared drawing code.
inline constexpr GameDrawingAccess game_drawing{};

} // namespace oa::present
