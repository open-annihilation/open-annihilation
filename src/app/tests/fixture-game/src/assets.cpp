// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "assets.hpp"

#include "oa/test/three_do_bytes.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace oa::fixture_game {
namespace {

using Rgb = std::array<uint8_t, 3>;

/// The colours, in Ink's order.
constexpr std::array<Rgb, ink_count> colours{{
    {0, 0, 0},
    {72, 136, 56},
    {48, 104, 40},
    {136, 128, 112},
    {32, 64, 32},
    {216, 40, 40},
    {48, 80, 224},
    {184, 176, 152},
    {112, 104, 88},
    {96, 255, 96},
    {255, 224, 32},
    {255, 128, 0},
    {56, 56, 72},
    {24, 32, 64},
    {120, 72, 144},
}};

// The hill: its middle, its reach and its top, in map pixels.
constexpr int32_t hill_x = 656;
constexpr int32_t hill_z = 336;
constexpr int32_t hill_reach = 96;
constexpr int32_t hill_height = 48;

/// Writes the tower: a box 32 map pixels wide and 40 high, open below, whose
/// top wears its team's picture. A model's z runs north, against the map's.
std::vector<std::byte> tower_bytes() {
    using namespace oa::test::three_do;
    constexpr int32_t unit = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    constexpr int32_t half = 16 * unit;
    constexpr int32_t top = 40 * unit;
    constexpr std::size_t corners = 4;
    constexpr std::array<std::array<int32_t, 3>, 8> points{{
        {-half, 0, half},
        {half, 0, half},
        {half, 0, -half},
        {-half, 0, -half},
        {-half, top, half},
        {half, top, half},
        {half, top, -half},
        {-half, top, -half},
    }};

    struct Side {
        std::array<uint16_t, corners> points{};
        uint8_t ink{}; ///< 0 for the side with the picture
    };

    // Each goes round clockwise as it is seen from outside.
    constexpr std::array<Side, 5> sides{{
        {{5, 4, 0, 1}, ink_shade},
        {{6, 5, 1, 2}, ink_shade},
        {{4, 7, 3, 0}, ink_wall},
        {{7, 6, 2, 3}, ink_wall},
        {{4, 5, 6, 7}, 0},
    }};
    constexpr std::size_t points_at = object_bytes;
    constexpr std::size_t sides_at = points_at + points.size() * vertex_bytes;
    constexpr std::size_t indices_at = sides_at + sides.size() * primitive_bytes;
    constexpr std::size_t name_at = indices_at + sides.size() * corners * 2;
    constexpr std::size_t picture_at = name_at + 8;
    std::vector<std::byte> file(picture_at + 8);
    header(
        file,
        0,
        static_cast<int32_t>(points.size()),
        static_cast<int32_t>(sides.size()),
        -1,
        0,
        0,
        0,
        static_cast<int32_t>(name_at),
        static_cast<int32_t>(points_at),
        static_cast<int32_t>(sides_at),
        0,
        0
    );
    for (std::size_t point = 0; point < points.size(); ++point)
        for (std::size_t axis = 0; axis < 3; ++axis)
            put32(file, points_at + point * vertex_bytes + axis * 4, points[point][axis]);
    for (std::size_t side = 0; side < sides.size(); ++side) {
        const auto at = sides_at + side * primitive_bytes;
        const auto listed = indices_at + side * corners * 2;
        put32(file, at, sides[side].ink);
        put32(file, at + 4, corners);
        put32(file, at + 12, static_cast<int32_t>(listed));
        put32(file, at + 16, sides[side].ink == 0 ? static_cast<int32_t>(picture_at) : 0);
        put32(file, at + 28, sides[side].ink == 0 ? 0 : 1);
        for (std::size_t corner = 0; corner < corners; ++corner)
            put16(file, listed + corner * 2, sides[side].points[corner]);
    }
    put_string(file, name_at, "tower");
    put_string(file, picture_at, "Emblem");
    return file;
}

} // namespace

uint32_t ground_at(int32_t x, int32_t y) noexcept {
    constexpr int32_t middle = cell_pixels / 2;
    if (height_at(x * cell_pixels + middle, y * cell_pixels + middle) > 0)
        return 2;
    return static_cast<uint32_t>((x + y) & 1);
}

int32_t height_at(int32_t x, int32_t z) noexcept {
    if (x < 0 || z < 0 || x >= map_cells_x * cell_pixels || z >= map_cells_y * cell_pixels)
        return 0;
    const int32_t away = std::max(std::abs(x - hill_x), std::abs(z - hill_z));
    return std::max(0, (hill_reach - away) * hill_height / hill_reach);
}

std::unique_ptr<Assets> fixture_generate_assets() {
    auto made = std::make_unique<Assets>();
    for (std::size_t ink = 0; ink < colours.size(); ++ink)
        std::ranges::copy(
            colours[ink], made->palette.begin() + static_cast<std::ptrdiff_t>(ink * 4)
        );
    for (std::size_t at = 0; at < made->shade.size(); ++at)
        made->shade[at] = static_cast<uint8_t>(at);
    constexpr std::array<uint8_t, ground_pictures> grounds{ink_grass, ink_moss, ink_rock};
    for (std::size_t picture = 0; picture < grounds.size(); ++picture)
        for (std::size_t at = 0; at < made->ground[picture].size(); ++at)
            made->ground[picture][at] = at % cell_pixels == 0 || at / cell_pixels == 0
                                            ? uint8_t{ink_edge}
                                            : grounds[picture];
    constexpr int32_t across = map_cells_x * radar_cell;
    for (std::size_t at = 0; at < made->radar.size(); ++at) {
        const auto place = static_cast<int32_t>(at);
        made->radar[at] =
            grounds[ground_at(place % across / radar_cell, place / across / radar_cell)];
    }
    // An arrow whose point is its hot spot: each row a pixel longer.
    for (int32_t row = 0; row < cursor_side; ++row)
        for (int32_t column = 0; column <= row; ++column)
            made->cursor[static_cast<std::size_t>(row * cursor_side + column)] = ink_cursor;
    made->emblems[0].fill(ink_red);
    made->emblems[1].fill(ink_blue);
    auto loaded = oa::formats::objects3d::load_3do(tower_bytes());
    if (!loaded.ok())
        throw std::runtime_error("The fixture's model was refused.");
    made->tower = std::make_shared<const oa::formats::objects3d::Model>(std::move(*loaded.value));
    return made;
}

} // namespace oa::fixture_game
