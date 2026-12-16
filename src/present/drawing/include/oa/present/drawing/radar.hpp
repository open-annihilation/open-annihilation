// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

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
    const auto product = [](int32_t a, int32_t b) {
        return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b));
    };
    const int32_t across = product(source_width, height);
    const int32_t down = product(source_height, width);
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
/// @param source first pixel of the corresponding map picture
/// @param source_stride distance between consecutive source rows
/// @param width number of pixels per fitted row
/// @param height number of fitted rows
/// @param columns number of sight cells per map row
/// @param rows number of sight rows
/// @param viewer_bit mask of the player looking at the map
/// @param unseen colour for a cell this player has never seen
/// @param mapped one mask per sight cell
/// @param coverage current visibility of each cell for the viewer
/// @param grey palette substitution for explored cells outside current sight
inline void map_radar_picture(
    uint8_t* target,
    int32_t target_stride,
    const uint8_t* source,
    int32_t source_stride,
    int32_t width,
    int32_t height,
    int32_t columns,
    int32_t rows,
    uint16_t viewer_bit,
    uint8_t unseen,
    const uint16_t* mapped,
    const uint8_t* coverage,
    const uint8_t* grey
) noexcept {
    for (int32_t row = 0; row < height; ++row) {
        const auto first = (row * rows / height) * columns;
        for (int32_t col = 0; col < width; ++col) {
            const auto cell = first + col * columns / width;
            auto colour = unseen;
            if ((mapped[cell] & viewer_bit) != 0) {
                const auto pixel = source[row * source_stride + col];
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
        const auto high = [](int32_t fixed) { return fixed >> 16; };
        const auto column = high(x);
        const auto row = high(z) - (high(y) >> 1);
        return {column * width / pixels_x + inset_x, row * height / pixels_y + inset_y};
    }
};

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
        const auto add = [](int32_t a, int32_t b) {
            return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
        };
        append(unit, add(map.origin_x, x), add(map.origin_y, y));
    }
}

} // namespace oa::present::drawing
