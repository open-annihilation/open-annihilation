// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How far out the battlefield's view zooms and how far past the map's edges
// it moves: the zoom floor for each Maximum zoom out choice, the zoom at
// which the whole map fits the battlefield, and the places the view's centre
// may take. Pure: no window and no match.
#pragma once

#include "oa/ui/engine_settings.hpp"

#include <cstdint>
#include <optional>

namespace oa::app {

/// The farthest any view zooms out, whatever the map and the window, in
/// screen pixels per map pixel. It is the fit of the largest map, 2040
/// attribute cells (32,640 map pixels), on the 640 by 480 battlefield,
/// which is 416 pixels down, so Whole map shows the whole of that map and
/// a larger one stops here.
inline constexpr float furthest_battlefield_zoom =
    static_cast<float>(static_cast<double>(416) / static_cast<double>(2040 * 16));

/// Returns the zoom at which the whole shown map fits the battlefield: the
/// lesser of the battlefield's width over the map's and its height over the
/// map's, so that the map fills the battlefield in one direction and fits
/// within it in the other.
///
/// @param map_width map pixels across the shown map
/// @param map_height map pixels down it
/// @param battlefield_width screen pixels across the battlefield
/// @param battlefield_height screen pixels down it
/// @return screen pixels per map pixel; 0 for an empty map or battlefield
[[nodiscard]] float whole_map_zoom(
    int32_t map_width, int32_t map_height, int32_t battlefield_width, int32_t battlefield_height
) noexcept;

/// Returns the zoom floor of the battlefield's view for a Maximum zoom out
/// choice.
///
/// Automatic keeps the floor the drawing sets, `automatic_floor`, as the
/// view always has. Every other choice stops at its share of normal size
/// (oa::ui::engine_settings::zoom_out_share), Whole map at none, or where
/// the whole map fits the battlefield (whole_map_zoom) if that comes first,
/// and never past furthest_battlefield_zoom; none of them forces a zoom in,
/// so the floor is at most normal size. Without a map or a battlefield every
/// choice keeps Automatic's floor.
///
/// @param limit the Maximum zoom out choice
/// @param automatic_floor Automatic's floor: kMinFullBattlefieldZoom while
///        the graphics card draws the battlefield, else kMinBattlefieldZoom
/// @param map_width map pixels across the shown map
/// @param map_height map pixels down it
/// @param battlefield_width screen pixels across the battlefield
/// @param battlefield_height screen pixels down it
/// @return the least zoom the view may take, screen pixels per map pixel
[[nodiscard]] float least_battlefield_zoom(
    oa::ui::engine_settings::ZoomOutLimit limit,
    float automatic_floor,
    int32_t map_width,
    int32_t map_height,
    int32_t battlefield_width,
    int32_t battlefield_height
) noexcept;

// ---------------------------------------------------------------------------
// How far past the map's edges the view goes

/// The places the centre of the battlefield's view may take along one
/// axis, in map pixels.
struct ViewCentreSpan {
    double least{}; ///< the farthest toward the map's start
    double most{};  ///< the farthest toward its end
};

/// Returns how far the centre of the battlefield's view may go along one
/// axis.
///
/// Where the view shows no more of the axis than the map holds, at most
/// `share` of the view lies past either of the map's edges: at a half the
/// view's centre stays on the map, so that the map's edges and corners can
/// be brought to the middle of the battlefield, and at none the view stays
/// on the map. Where the view shows more than the map holds, the map's
/// centre stays within `share` of the view of the view's centre: at a half
/// it stays in the view, and at none the map is centred. The two meet where
/// the view is the map's size, so the span grows smoothly with the zoom.
///
/// @param map map pixels the shown map holds along the axis
/// @param visible map pixels the view shows along the axis
/// @param share the share of the view that may lie past the map's edge,
///        0 to 0.5 (oa::ui::engine_settings::past_map_edge_share)
/// @return the span, least at most most
[[nodiscard]] ViewCentreSpan view_centre_span(double map, double visible, double share) noexcept;

/// Returns where a view held within its limits lies along one axis.
///
/// The view's centre is held within view_centre_span, widened to take in
/// `from`: the centre of the view the limits held last, which may lie
/// past them, as a zoom about a point of the map leaves it. A view held so
/// never moves back toward the map; it only stops going further from it.
///
/// @param view the map pixel at the view's start along the axis, exact
/// @param visible map pixels the view shows along the axis
/// @param map map pixels the shown map holds along the axis
/// @param share the share of the view that may lie past the map's edge
///        (view_centre_span)
/// @param from the centre of the view held last, in map pixels; none holds
///        the view within the span alone
/// @return the view's start, held
[[nodiscard]] double held_view(
    double view, double visible, double map, double share, std::optional<double> from
) noexcept;

/// Returns the whole map pixel a camera held within the view's limits takes
/// along one axis (held_view): the camera itself when the limits leave it
/// or hold it by less than a map pixel, as the camera taken from an exact
/// place within them is, else the nearest whole map pixel within them.
///
/// @param camera the camera's map pixel along the axis
/// @param visible map pixels the view shows along the axis
/// @param map map pixels the shown map holds along the axis
/// @param share the share of the view that may lie past the map's edge
///        (view_centre_span)
/// @param from the centre of the view held last, in map pixels, or none
/// @return the camera's map pixel, held
[[nodiscard]] int32_t held_camera(
    int32_t camera, double visible, double map, double share, std::optional<double> from
) noexcept;

/// Returns the whole map pixels a battlefield's width or height shows.
///
/// @param battlefield the battlefield's width or height, in screen pixels
/// @param zoom screen pixels per map pixel
/// @return the map pixels across it, rounded to the nearest, at least 1
[[nodiscard]] int32_t visible_map_pixels(int32_t battlefield, float zoom) noexcept;

/// Tells whether a frame at a zoom draws the far view: farther out than the
/// zoom its units are drawn whole at, which is Automatic's floor for the
/// tier drawing it.
///
/// @param zoom the frame's zoom, screen pixels per map pixel
/// @param detail_floor the least zoom the tier draws units whole at
/// @return true below `detail_floor`
[[nodiscard]] constexpr bool far_view_zoom(float zoom, float detail_floor) noexcept {
    return zoom > 0.0F && zoom < detail_floor;
}

} // namespace oa::app
