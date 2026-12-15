// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Tiled picture layers, frames and the profile meters.
#pragma once

#include "oa/kingdoms/present/core/render_core_05.hpp"
#include "oa/kingdoms/present/core/render_core_07.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/ui/hud/playfield.hpp"
#include "oa/kingdoms/ui/text/startup.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::hud {

#pragma pack(push, 1)

/// Radar picture, normal frame, map area and camera footprint, in pixels.
struct RadarPanel {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    int32_t frame_x{};
    int32_t frame_y{};
    int32_t frame_width{};
    int32_t frame_height{};
    int32_t tile_width{};
    int32_t tile_height{};
    int32_t inset_x{};
    int32_t inset_y{};
    int32_t map_width{};
    int32_t map_height{};
    int32_t camera_x{};
    int32_t camera_y{};
    int32_t camera_width{};
    int32_t camera_height{};
    uint8_t dirty{};
    int32_t blink_ticks{};
    uint8_t blink_on{};
    uint8_t expanded{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(RadarPanel, 0x4f);
static_assert(sizeof(RadarPanel) == sizeof(Radar::view_and_blink));
OA_ASSERT_OFFSET(RadarPanel, x, 0x0);
OA_ASSERT_OFFSET(RadarPanel, y, 0x4);
OA_ASSERT_OFFSET(RadarPanel, width, 0x8);
OA_ASSERT_OFFSET(RadarPanel, height, 0xc);
OA_ASSERT_OFFSET(RadarPanel, frame_x, 0x10);
OA_ASSERT_OFFSET(RadarPanel, frame_y, 0x14);
OA_ASSERT_OFFSET(RadarPanel, frame_width, 0x18);
OA_ASSERT_OFFSET(RadarPanel, frame_height, 0x1c);
OA_ASSERT_OFFSET(RadarPanel, tile_width, 0x20);
OA_ASSERT_OFFSET(RadarPanel, tile_height, 0x24);
OA_ASSERT_OFFSET(RadarPanel, inset_x, 0x28);
OA_ASSERT_OFFSET(RadarPanel, inset_y, 0x2c);
OA_ASSERT_OFFSET(RadarPanel, map_width, 0x30);
OA_ASSERT_OFFSET(RadarPanel, map_height, 0x34);
OA_ASSERT_OFFSET(RadarPanel, camera_x, 0x38);
OA_ASSERT_OFFSET(RadarPanel, camera_y, 0x3c);
OA_ASSERT_OFFSET(RadarPanel, camera_width, 0x40);
OA_ASSERT_OFFSET(RadarPanel, camera_height, 0x44);
OA_ASSERT_OFFSET(RadarPanel, dirty, 0x48);
OA_ASSERT_OFFSET(RadarPanel, blink_ticks, 0x49);
OA_ASSERT_OFFSET(RadarPanel, blink_on, 0x4d);
OA_ASSERT_OFFSET(RadarPanel, expanded, 0x4e);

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

/// Borrowed renderer resources for both layers. The bound tile holds up to
/// 512 by 512 palette indices, the largest texture the radar requests.
struct RadarDraw {
    present::core::HandlerDrawHooks draw{};
    RadarDrawHooks hooks{};
    std::span<uint8_t> tile{};
    oa_ref32 expanded_surface{};
    oa_ref32 frame_texture{};
    bool single_texel{};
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

/// Names this part of the battle display still has to implement.
[[nodiscard]] std::span<const std::string_view> not_implemented_plates() noexcept;

} // namespace oa::kingdoms::ui::hud
