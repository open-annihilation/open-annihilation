// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/present/core/picture_points.hpp"
#include "oa/kingdoms/present/core/sprites.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/kingdoms/ui/hud/radar_blips.hpp"
#include "oa/present/drawing/radar.hpp"
#include "oa/present/scene/minimap_source.hpp"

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

/// The match data the game's minimap source reads. The caller keeps it
/// alive for the source's use.
struct RadarMinimapContext {
    const KingdomsGame* game{};
    const Radar* radar{};
    const RadarDisplay* display{};
    /// Resolves the minimap or full-screen picture slot; null gives no picture.
    const present::core::Picture& (*lookup)(void*, oa_ref32){};
    void* lookup_context{};
    /// The map as ui.megamap redraws it, in place of the game's own picture.
    /// Null shows the game's.
    const present::core::Picture* redrawn{};
};

/// Builds this game's one minimap source over a context. Its picture is
/// the map's minimap, or the full-screen picture when the radar is
/// expanded and the game has one. A map file holds both as plain planes of
/// palette indices, so a picture in any other form gives none. Its indices
/// are the game's unseen, empty and shot indices.
///
/// @param context match data the source reads, kept alive by the caller
/// @return the source the shared radar compositor draws with
[[nodiscard]] oa::present::scene::MinimapSource radar_minimap_source(RadarMinimapContext& context);

/// Projects a view the size of this machine's onto the fitted map, in screen coordinates.
/// @param game match with nonzero visible map spans
/// @param panel radar with the current map fit
/// @param view_x the view's left edge in map pixels
/// @param view_y the view's top edge in map pixels
/// @return the marker's corner and span
[[nodiscard]] oa::present::drawing::RadarViewBox radar_box_at(
    const KingdomsGame& game, const RadarPanel& panel, int32_t view_x, int32_t view_y
) noexcept;

/// Projects the camera's view onto the fitted map, in screen coordinates.
/// The marker is stroked over the whole span and may pass the map's edges.
/// @param game match with nonzero visible map spans
/// @param panel radar with the current map fit
/// @return the marker's corner and span
[[nodiscard]] oa::present::drawing::RadarViewBox
radar_camera_box(const KingdomsGame& game, const RadarPanel& panel) noexcept;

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
    void* over_context{};
    /// Draws over the units and shots before the picture is shown. Null draws
    /// nothing more.
    void (*over)(
        void* context,
        present::core::PictureSurface& target,
        const oa::present::drawing::RadarProjection& map
    ){};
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
