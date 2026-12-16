// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/present/core/render_core_01.hpp"
#include "oa/kingdoms/present/core/render_core_05.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/kingdoms/ui/hud/playfield.hpp"

namespace oa::kingdoms::ui::hud {

/// Surface lookup and display operations common to the two radar textures.
struct RadarDisplay {
    present::core::PictureAccess pixels{};
    void* context{};
    /// Resolves a live surface slot owned by this radar.
    present::core::PictureSurface& (*surface)(void*, oa_ref32){};
    /// Acquires the display, uploads the named texture and releases the display.
    void (*upload)(void*, oa_ref32){};
};

/// Moves the camera marker after the origin has been clamped.
/// @param game match with nonzero visible map spans
/// @param[in,out] radar receives the projected position in screen coordinates
void render_project_view_to_widget(const KingdomsGame& game, Radar& radar) noexcept;

/// Converts a pointer on the radar to a map pixel.
/// @param game match with the map spans in pixels
/// @param panel radar with nonzero fitted width and height
/// @param mouse pointer in screen pixels
/// @return map coordinates before clipping to the terrain
[[nodiscard]] present::core::PicturePoint render_project_widget_to_world(
    const KingdomsGame& game, const RadarPanel& panel, present::core::PicturePoint mouse
) noexcept;

/// Updates the fitted map rectangle when sight has changed.
/// @param game match with the current seat and terrain dimensions
/// @param[in,out] radar owns the dirty byte and picture references
/// @param sight word grid and current coverage of each seat
/// @param grey terrain palette for cells outside the viewer's sight
/// @param display resolves and updates the radar pictures
void radar_fill_mapped(
    const KingdomsGame& game,
    Radar& radar,
    const sim::visibility::SightBuffers& sight,
    const uint8_t* grey,
    const RadarDisplay& display
);

/// Live match ranges. Definitions and weapons include their reserved zero entry.
struct RadarContacts {
    std::span<const KingdomsUnit> units{};
    std::span<const KingdomsUnitDef> definitions{};
    std::span<const KingdomsPlayerInfo> players{};
    std::span<const KingdomsShot> shots{};
    std::span<const KingdomsWeapon> weapons{};
    std::span<sim::orders::PlotMark> plots{};
    const sim::visibility::SightBuffers& sight;
    const KingdomsMatchSettings& settings;
    bool reveal{};
};

/// Drawing services for the final texture.
struct RadarMarkers {
    RadarDisplay display{};
    const present::core::CursorDisplay& palette;
    const present::core::CursorHooks& pictures;
    /// Looks up a frame using the display context. An absent ordinary blip is not drawn.
    const present::core::Picture* (*frame)(void*, oa_ref32 sequence, int32_t colour){};
};

/// Clears the front picture and plots visible units and weapon markers.
/// @param[in,out] game the plot count follows the written pick records
/// @param radar the fitted map, fitted surface and five marker pairs
/// @param contacts live units, weapons, local sight and writable picks
/// @param markers supplies the picture store, display and frame lookup
void match_plot_visible_units(
    KingdomsGame& game,
    const Radar& radar,
    const RadarContacts& contacts,
    const RadarMarkers& markers
);

} // namespace oa::kingdoms::ui::hud
