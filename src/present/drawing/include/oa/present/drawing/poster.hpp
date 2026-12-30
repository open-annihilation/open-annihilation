// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/text.hpp"

#include <algorithm>
#include <cstdint>

namespace oa::present::drawing {

/// Requested world rectangle in pixels.
struct PosterRegion {
    int32_t left{};
    int32_t top{};
    int32_t width{};
    int32_t height{};
};

/// Camera origin in pixels and visible span in map cells.
struct PosterView {
    int32_t x{};
    int32_t y{};
    int32_t columns{};
    int32_t rows{};
};

inline constexpr char poster_prefix[] = "BIGSHOT";
inline constexpr int32_t poster_default_width = 3200;
inline constexpr int32_t poster_default_height = 2400;

/// Centres the poster on the view and keeps it inside the map.
/// @param view camera origin in pixels and visible size in cells
/// @param map_width map width in pixels
/// @param map_height map height in pixels
/// @param count number of words including the command name
/// @param integer reads a numeric argument by index
/// @param word reads a word by index or returns empty text when absent
/// @return world rectangle in pixels, limited by the view first and the map last
template <class Integer, class Word>
PosterRegion poster_request(
    PosterView view,
    int32_t map_width,
    int32_t map_height,
    int32_t count,
    Integer integer,
    Word word
) {
    constexpr int32_t width_word = 1;
    constexpr int32_t height_word = 2;
    int32_t width = count > width_word ? integer(width_word) : poster_default_width;
    int32_t height = count > height_word ? integer(height_word) : poster_default_height;
    const bool all = oa::base::text::iequals(word(width_word), "all");
    const auto axis = [all](int32_t origin, int32_t cells, int32_t limit, int32_t& size) {
        constexpr uint32_t cell_pixels = 16;
        const auto visible = static_cast<int32_t>(static_cast<uint32_t>(cells) * cell_pixels);
        size = all ? limit : std::min(std::max(size, visible), limit);
        const auto center =
            static_cast<uint32_t>(origin) + static_cast<uint32_t>(cells) * (cell_pixels / 2);
        const auto first = static_cast<int32_t>(center - static_cast<uint32_t>(size / 2));
        const auto last =
            static_cast<int32_t>(static_cast<uint32_t>(limit) - static_cast<uint32_t>(size));
        return std::min(std::max(first, 0), last);
    };
    const auto x = axis(view.x, view.columns, map_width, width);
    const auto y = axis(view.y, view.rows, map_height, height);
    return {x, y, width, height};
}
} // namespace oa::present::drawing
