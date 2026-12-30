// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/geometry/camera.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/present/drawing/copy.hpp"
#include "oa/present/drawing/display.hpp"
#include "oa/present/scene/minimap_source.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

namespace oa::present::drawing {

/// A radar picture centered in a rectangle, in pixels.
struct RadarFit {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
};

/// Fits a map or source image into the available space with its aspect preserved.
/// @param source_width columns of the image, positive
/// @param source_height rows of the image, positive
/// @param width columns available
/// @param height rows available
/// @return fitted dimensions and near margins, rounding down to whole pixels
[[nodiscard]] constexpr RadarFit
fit_radar(int32_t source_width, int32_t source_height, int32_t width, int32_t height) noexcept {
    using oa::base::game_math::wrap_mul;
    const int32_t across = wrap_mul(source_width, height);
    const int32_t down = wrap_mul(source_height, width);
    if (source_width == source_height) {
        if (width < height)
            return {0, (height - width) / 2, width, width};
        return {(width - height) / 2, 0, height, height};
    }
    if (width == height ? source_width < source_height : across < down) {
        const int32_t fitted = across / source_height;
        return {(width - fitted) / 2, 0, fitted, height};
    }
    const int32_t fitted = down / source_width;
    return {0, (height - fitted) / 2, width, fitted};
}

/// Asks a game's source for its map picture, fits it to the radar panel and
/// hands both to the game's scaling step.
///
/// A picture as wide as it is high holds the map in its top left corner, as
/// far as the map's proportions reach. Any other picture shows the map whole.
/// Without a picture the map's own size is fitted, and the step is called
/// with an empty picture.
///
/// @param source the game's minimap source
/// @param map_width columns of the map in pixels, positive
/// @param map_height rows of the map in pixels, positive
/// @param width columns of the panel
/// @param height rows of the panel
/// @param scale called with the picture, the part of it that shows the map
///     and where that part lies in the panel once fitted
/// @return where the map lies in the panel
template <class Scale>
RadarFit place_radar_picture(
    const scene::MinimapSource& source,
    int32_t map_width,
    int32_t map_height,
    int32_t width,
    int32_t height,
    Scale scale
) {
    const scene::MinimapPicture picture = source.picture(source.context, width, height);
    RadarFit shown{0, 0, picture.width, picture.height};
    if (picture.indices.empty()) {
        shown = {0, 0, map_width, map_height};
    } else if (picture.width == picture.height) {
        const auto area = fit_radar(map_width, map_height, picture.width, picture.height);
        shown = {0, 0, area.width, area.height};
    }
    const auto fit = fit_radar(shown.width, shown.height, width, height);
    scale(picture, shown, fit);
    return fit;
}

/// Retires the three radar images before the caller clears its references.
/// @param picture map picture
/// @param mapped picture with sight applied
/// @param final_image picture including the contact markers
/// @param release caller's release operation on each surface slot
template <class Slot, class Release>
void release_radar_surfaces(Slot picture, Slot mapped, Slot final_image, Release release) {
    release(picture);
    release(mapped);
    release(final_image);
}

/// Samples the sight grid at the resolution of the fitted picture.
/// @param[out] target first pixel of the destination rectangle
/// @param target_stride distance between consecutive destination rows
/// @param picture first pixel of the corresponding map picture
/// @param source_stride distance between consecutive source rows
/// @param width number of pixels per fitted row
/// @param height number of fitted rows
/// @param columns number of sight cells per map row
/// @param rows number of sight rows
/// @param viewer_bit mask of the player looking at the map
/// @param source the game's minimap source; its unexplored index colours a cell never seen
/// @param mapped one mask per sight cell
/// @param coverage current visibility of each cell for the viewer
/// @param grey palette substitution for explored cells outside current sight
inline void map_radar_picture(
    uint8_t* target,
    int32_t target_stride,
    const uint8_t* picture,
    int32_t source_stride,
    int32_t width,
    int32_t height,
    int32_t columns,
    int32_t rows,
    uint16_t viewer_bit,
    const scene::MinimapSource& source,
    const uint16_t* mapped,
    const uint8_t* coverage,
    const uint8_t* grey
) noexcept {
    for (int32_t row = 0; row < height; ++row) {
        const auto first = (row * rows / height) * columns;
        for (int32_t col = 0; col < width; ++col) {
            const auto cell = first + col * columns / width;
            auto colour = source.unexplored;
            if ((mapped[cell] & viewer_bit) != 0) {
                const auto pixel = picture[row * source_stride + col];
                colour = coverage[cell] == 0 ? grey[pixel] : pixel;
            }
            target[row * target_stride + col] = colour;
        }
    }
}

/// The fitted map and screen origins used by the unit and shot passes.
struct RadarProjection {
    int32_t width{};
    int32_t height{};
    int32_t pixels_x{};
    int32_t pixels_y{};
    int32_t inset_x{};
    int32_t inset_y{};
    int32_t origin_x{};
    int32_t origin_y{};

    /// Projects signed 16.16 world coordinates into the map picture.
    /// @param x world column
    /// @param y height above the ground plane
    /// @param z world row
    /// @return picture column and row, before screen placement
    [[nodiscard]] std::pair<int32_t, int32_t>
    project(int32_t x, int32_t y, int32_t z) const noexcept {
        using oa::base::game_math::signed_high_word;
        const auto column = signed_high_word(x);
        const auto row = signed_high_word(z) - (signed_high_word(y) >> 1);
        return {column * width / pixels_x + inset_x, row * height / pixels_y + inset_y};
    }
};

/// The camera's view on the fitted picture: its top-left corner and span.
struct RadarViewBox {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
};

/// Projects the camera's view onto the fitted picture, the same way for
/// every game. The span is the view's cells times the cell size, projected
/// as the origin is. A caller whose view rectangle is inclusive subtracts
/// one from the far edge; a caller that strokes the span as a line strip
/// uses the span as it is.
///
/// @param camera_x camera origin in map pixels
/// @param camera_y camera origin in map pixels
/// @param view_cells_x visible cells across
/// @param view_cells_y visible cells down
/// @param cell_pixels map pixels of one cell
/// @param fitted_width columns of the fitted picture
/// @param fitted_height rows of the fitted picture
/// @param map_width map span in pixels, nonzero
/// @param map_height map span in pixels, nonzero
/// @param offset_x picture column in screen pixels
/// @param offset_y picture row in screen pixels
/// @param inset_x fitted margin inside the picture
/// @param inset_y fitted margin inside the picture
/// @return the view's corner and span on the fitted picture
[[nodiscard]] constexpr RadarViewBox radar_view_box(
    int32_t camera_x,
    int32_t camera_y,
    int32_t view_cells_x,
    int32_t view_cells_y,
    int32_t cell_pixels,
    int32_t fitted_width,
    int32_t fitted_height,
    int32_t map_width,
    int32_t map_height,
    int32_t offset_x,
    int32_t offset_y,
    int32_t inset_x = 0,
    int32_t inset_y = 0
) noexcept {
    using base::geometry::project_view_axis;
    const auto span = [cell_pixels](int32_t cells, int32_t extent, int32_t map_size) {
        const auto pixels =
            static_cast<int32_t>(static_cast<uint32_t>(cells) * static_cast<uint32_t>(cell_pixels));
        return project_view_axis(pixels, extent, map_size, 0);
    };
    return {
        project_view_axis(camera_x, fitted_width, map_width, offset_x, inset_x),
        project_view_axis(camera_y, fitted_height, map_height, offset_y, inset_y),
        span(view_cells_x, fitted_width, map_width),
        span(view_cells_y, fitted_height, map_height)
    };
}

/// A pixel of the radar, in screen coordinates.
struct RadarPoint {
    int32_t x{};
    int32_t y{};

    bool operator==(const RadarPoint&) const = default;
};

/// The closed outline of the ground a turned view shows, on the fitted
/// picture. Four corners cut at the picture's four edges leave at most eight.
struct RadarOutline {
    std::array<RadarPoint, 8> points{};
    std::size_t count{}; ///< zero while none of the map is in view

    bool operator==(const RadarOutline&) const = default;
};

/// Projects the ground a turned view shows onto the fitted picture and cuts
/// it at the picture's edges, whose last column and row it can lie on. A view
/// that is not turned is a radar_view_box.
///
/// @param corners painted map pixels under the view's corners, finite and in order round it
/// @param fitted_width columns of the fitted picture, positive
/// @param fitted_height rows of the fitted picture, positive
/// @param map_width map span in pixels, positive
/// @param map_height map span in pixels, positive
/// @param left the fitted picture's first column in screen pixels
/// @param top the fitted picture's first row in screen pixels
/// @return the outline in screen pixels
[[nodiscard]] inline RadarOutline radar_view_outline(
    const std::array<std::array<float, 2>, 4>& corners,
    int32_t fitted_width,
    int32_t fitted_height,
    int32_t map_width,
    int32_t map_height,
    int32_t left,
    int32_t top
) noexcept {
    using Corner = std::array<double, 2>;
    constexpr std::size_t most = std::tuple_size_v<decltype(RadarOutline::points)>;
    std::array<Corner, most> shape{};
    std::size_t count = corners.size();
    for (std::size_t i = 0; i < count; ++i)
        shape[i] = {corners[i][0], corners[i][1]};
    // Keeps the part of the shape on one side of a line across an axis.
    const auto cut = [&](std::size_t axis, double line, double side) {
        std::array<Corner, most> kept{};
        std::size_t held = 0;
        for (std::size_t i = 0; i < count; ++i) {
            const auto& from = shape[i];
            const auto& to = shape[(i + 1) % count];
            const double before = (from[axis] - line) * side;
            const double after = (to[axis] - line) * side;
            if (before >= 0 && held < most)
                kept[held++] = from;
            if ((before < 0) != (after < 0) && held < most) {
                const double share = before / (before - after);
                Corner crossing{};
                crossing[1 - axis] = from[1 - axis] + (to[1 - axis] - from[1 - axis]) * share;
                crossing[axis] = line;
                kept[held++] = crossing;
            }
        }
        shape = kept;
        count = held;
    };
    cut(0, 0, 1);
    cut(0, map_width, -1);
    cut(1, 0, 1);
    cut(1, map_height, -1);
    const auto pixel = [](double place, int32_t extent, int32_t map_size, int32_t first) {
        const auto found = static_cast<int32_t>(place * extent / map_size);
        return first + std::clamp(found, 0, extent - 1);
    };
    RadarOutline outline;
    outline.count = count;
    for (std::size_t i = 0; i < count; ++i)
        outline.points[i] = {
            pixel(shape[i][0], fitted_width, map_width, left),
            pixel(shape[i][1], fitted_height, map_height, top)
        };
    return outline;
}

/// Visits live contacts in slot order, drawing before adding each pick position.
/// @param units full slot range, including the reserved slot
/// @param map fitted picture and screen placement
/// @param visible tests a slot against this game's contact rules
/// @param position reads its world coordinates
/// @param draw paints the marker and any highlight or range rings
/// @param append records the unit at the resulting screen position
template <class Unit, class Visible, class Position, class Draw, class Append>
void plot_radar_units(
    std::span<const Unit> units,
    const RadarProjection& map,
    Visible visible,
    Position position,
    Draw draw,
    Append append
) {
    for (const auto& unit : units) {
        if (!visible(unit))
            continue;
        const auto point = position(unit);
        const auto [x, y] = map.project(point.x, point.y, point.z);
        draw(unit, x, y);
        using oa::base::game_math::wrap_add;
        append(unit, wrap_add(map.origin_x, x), wrap_add(map.origin_y, y));
    }
}

/// Reads a radar plane for clear_surface.
struct RadarPlaneAccess {
    using Surface = Plane<uint8_t>;
    using Pixel = uint8_t;

    /// @return true: a radar plane is always in memory
    static bool clear_allowed(const Surface&) noexcept { return true; }

    /// @return the first row
    static uint8_t* pixels(const Surface& plane) noexcept { return plane.pixels; }

    /// @return the bytes from one row to the next
    static int32_t pitch(const Surface& plane) noexcept { return plane.pitch; }

    /// @return the height in rows
    static int32_t height(const Surface& plane) noexcept { return plane.height; }
};

/// Composes one radar frame: the base picture, then contacts, then shots.
///
/// The base is the sight-mapped picture copied into the target through
/// the shared clipped copy, or, where the game keeps its mapped and
/// contact pictures apart, a fill with the source's empty index. Contacts
/// are plotted in slot order through plot_radar_units; the game's own
/// step then draws its shots in the source's shot index.
///
/// @param source the game's minimap source, which gives the empty and
///     shot indices this frame is drawn with
/// @param target plane written
/// @param mapped sight-mapped plane to copy, or null to fill the target
/// @param units full slot range, including the reserved slot
/// @param map fitted picture and screen placement
/// @param visible tests a slot against this game's contact rules
/// @param position reads its world coordinates
/// @param draw paints the marker and any highlight or range rings
/// @param append records the unit at the resulting screen position
/// @param shots draws the game's shots, in the index it is handed
template <class Unit, class Visible, class Position, class Draw, class Append, class Shots>
void compose_radar_frame(
    const scene::MinimapSource& source,
    Plane<uint8_t> target,
    const Plane<uint8_t>* mapped,
    std::span<const Unit> units,
    const RadarProjection& map,
    Visible visible,
    Position position,
    Draw draw,
    Append append,
    Shots shots
) {
    if (mapped != nullptr) {
        copy_plane_clipped(target, *mapped, 0, 0, [](uint8_t* out, uint8_t value) {
            *out = value;
        });
    } else {
        (void)clear_surface(RadarPlaneAccess{}, target, source.empty);
    }
    plot_radar_units(units, map, visible, position, draw, append);
    shots(source.shot);
}

} // namespace oa::present::drawing
