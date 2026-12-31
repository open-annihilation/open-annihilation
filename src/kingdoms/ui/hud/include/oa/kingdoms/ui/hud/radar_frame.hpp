// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Tiled picture layers, frames and the profile meters.
#pragma once

#include "oa/kingdoms/present/core/interface_drawing.hpp"
#include "oa/kingdoms/present/core/picture_points.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/ui/hud/radar_blips.hpp"
#include "oa/kingdoms/ui/text/startup.hpp"
#include "oa/present/drawing/radar.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace oa::kingdoms::ui::hud {

/// Backend calls in addition to the interface's sprite operations.
struct RadarDrawHooks {
    void* context{};
    /// Resolves a picture slot to its surface. Null ends a tiled draw.
    const present::core::PictureSurface& (*picture)(void*, oa_ref32){};
    /// Resolves a surface's pixel slot to its packed rows. Null ends a tiled draw.
    std::span<const uint8_t> (*pixels)(void*, oa_ref32){};
    /// Refreshes the backend surface from its bound tile. Null ends a tiled draw.
    void (*refresh)(void*, oa_ref32 backend, oa_ref32 surface){};
    /// Sets a backend texture state to a full word. Null ends the draw.
    void (*stage)(void*, oa_ref32 backend, int32_t state, uint32_t value){};
    /// Submits a fan or line strip to the backend. Null ends the draw.
    void (*primitive)(
        void*,
        oa_ref32 backend,
        int32_t kind,
        std::span<const present::core::HandlerVertex> vertices
    ){};
};

/// Where another player looks, on the radar.
struct SharedCameraBox {
    oa::present::drawing::RadarViewBox box{}; ///< the corner in screen pixels, and the span
    uint32_t colour{};                        ///< the player's, opaque
};

/// Borrowed renderer resources for both layers. The bound tile holds up to
/// 512 by 512 palette indices, the largest texture the radar requests.
struct RadarDraw {
    present::core::HandlerDrawHooks draw{};
    RadarDrawHooks hooks{};
    std::span<uint8_t> tile{};
    oa_ref32 expanded_surface{};
    oa_ref32 frame_texture{};
    bool single_texel{};
    /// The ground a turned or zoomed view shows, outlined in place of the
    /// panel's camera box; null while the view lies pixel on pixel.
    const oa::present::drawing::RadarOutline* outline{};
    /// Other players' camera boxes, drawn under this player's own (ui.camera-sharing).
    std::span<const SharedCameraBox> shared{};
};

/// Draws a radar picture directly or uploads and draws its tiles in row order.
/// @param panel screen placement and texture dimensions in pixels
/// @param picture source picture slot, resolved only for tiled pictures
/// @param surface bound texture handle
/// @param render backend and writable tile storage
void ui_hud_draw_rect_edge(
    const RadarPanel& panel, oa_ref32 picture, oa_ref32 surface, const RadarDraw& render
);

/// Draws the radar surround, mapped and final pictures, margins and camera outline.
/// @param radar panel geometry and both pairs of picture and surface slots
/// @param render backend and writable tile storage
void ui_hud_draw_rect_frame(const Radar& radar, const RadarDraw& render);

/// Projects a world point onto the radar, lowering its screen row by half the elevation.
/// @param panel map dimensions and inset in pixels
/// @param game match supplying the two nonzero map divisors
/// @param point world position in 16.16 units
/// @return screen coordinates in pixels
[[nodiscard]] present::core::PicturePoint ui_hud_project_radar_point(
    const RadarPanel& panel, const KingdomsGame& game, const sim::map::CellPoint& point
);

/// Services for the timing display. Each missing call ends the program when needed.
struct ProfileHooks {
    void* context{};
    /// Returns the current text lock's slot.
    oa_ref32 (*holder)(void*){};
    /// Enters the lock recursively and returns its interface object.
    const KingdomsUi& (*enter)(void*, oa_ref32 lock){};
    /// Drops one acquisition of the text lock.
    void (*leave)(void*, oa_ref32 lock){};
    /// The interface toolkit's text_measure_string. Writes pixel dimensions
    /// through both outputs when a text service is installed.
    void (*measure_string)(int32_t font, const char* text, int32_t* width, int32_t* height){};
    /// Draws the panel outline in the supplied colour.
    void (*outline)(void*, const present::core::PictureRect&, uint32_t colour){};
    /// Fills a current or peak bar in the supplied colour.
    void (*bar)(void*, const present::core::PictureRect&, uint32_t colour){};
    text::startup::StartupHooks text{};
    sim::core::phases::PhaseClockHooks clock{};
};

/// Frame samples and optional rendering statistics for the battle display.
struct ProfileMeters {
    std::array<double, 10> history{};
    uint32_t cursor{};
    double fps{};
    double seconds{};
    bool details{};
    float target{};
    float odds{};
    int32_t rendered{};
};

/// Draws a timing label, positive duration in tenths of a millisecond and two bars.
/// @param timer phase samples and held flags
/// @param label running phase caption
/// @param held caption while the phase is held
/// @param slot phase number, or 43 for the total
/// @param row screen row starting at zero
/// @param hooks interface and drawing operations
/// @quirk Slot zero draws the outline even though its row is last on screen.
void ui_hud_format_tenths(
    const KingdomsPhaseTimer& timer,
    const char* label,
    const char* held,
    int32_t slot,
    uint32_t row,
    const ProfileHooks& hooks
);

/// Updates the frame-rate history and draws the enabled timing and rendering statistics.
/// @param[in,out] game match counters and phase clock to stamp
/// @param[in,out] meters current frame readings and ten-sample ring
/// @param hooks clock, interface and drawing operations
void ui_hud_draw_profile_meters(
    KingdomsGame& game, ProfileMeters& meters, const ProfileHooks& hooks
);

} // namespace oa::kingdoms::ui::hud
