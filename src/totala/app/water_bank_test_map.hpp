// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// A made-up map for the tests of the water's effects: dry grass on the
// left, a bank painted as rock sunk below the sea, a band of lighter
// shallows and a deep river painted blue, with one rock painted on the
// river's bed, and one blue cell and one patch of four by four blue cells
// painted on the bank.

#include "oa/formats/tnt.hpp"
#include <array>
#include <cstddef>
#include <cstdint>

namespace oa::app::water_bank_test {

inline constexpr uint8_t deep_index = 1;    ///< the river's blue
inline constexpr uint8_t shallow_index = 2; ///< the shallows' lighter blue
inline constexpr uint8_t grass_index = 3;   ///< the land's green
inline constexpr uint8_t rock_index = 4;    ///< the bank's brown

inline constexpr uint32_t cells_across = 40; ///< picture and height cells
inline constexpr uint32_t cells_down = 24;
inline constexpr uint32_t cell = 16;      ///< map pixels a cell
inline constexpr uint32_t sea_level = 40; ///< map pixels

/// The first column of the bank, of the shallows and of the deep river.
inline constexpr uint32_t bank_column = 10;
inline constexpr uint32_t shallow_column = 18;
inline constexpr uint32_t deep_column = 20;

/// The ground's height in each band, in map pixels: the bank lies 15 under
/// the sea, the shallows 30 and the river 40.
inline constexpr uint8_t land_height = 60;
inline constexpr uint8_t bank_height = 25;
inline constexpr uint8_t shallow_height = 10;
inline constexpr uint8_t deep_height = 0;

/// The cell, column then row, of the rock painted on the river's bed and
/// of the blue cell painted on the bank.
inline constexpr std::array<uint32_t, 2> bed_rock{28, 8};
inline constexpr std::array<uint32_t, 2> bank_water{12, 12};
/// The top left cell of the patch of four by four blue cells on the bank.
inline constexpr std::array<uint32_t, 2> bank_pool{12, 16};

/// Gives the map pixel at the middle of a cell, across or down.
/// @param index the cell's column or row
/// @return map pixels
inline float middle(uint32_t index) {
    return float(index * cell + cell / 2);
}

/// Makes the map: its heights by band, and its tiles' art, a colour a
/// tile, but for the tile under the bed's rock and the one under the bank's
/// blue cell, whose top left quarter differs.
/// @return the map
inline formats::tnt::Map river_map() {
    namespace layout = formats::tnt::layout;
    formats::tnt::Map map;
    map.attribute_width = cells_across;
    map.attribute_height = cells_down;
    map.tile_width = cells_across / 2;
    map.tile_height = cells_down / 2;
    map.sea_level = sea_level;
    map.attributes.resize(std::size_t(cells_across) * cells_down);
    for (uint32_t row = 0; row < cells_down; ++row)
        for (uint32_t column = 0; column < cells_across; ++column)
            map.attributes[std::size_t(row) * cells_across + column].height =
                column < bank_column      ? land_height
                : column < shallow_column ? bank_height
                : column < deep_column    ? shallow_height
                                          : deep_height;
    // Tiles: grass, rock, shallows, deep water, deep water with a rock in
    // its top left quarter, and rock with deep water there.
    constexpr std::array<uint8_t, 6> colours{
        grass_index, rock_index, shallow_index, deep_index, deep_index, rock_index
    };
    map.tile_count = uint32_t(colours.size());
    map.tile_palette_indices.resize(colours.size() * layout::tile_bytes);
    for (std::size_t tile = 0; tile < colours.size(); ++tile)
        for (std::size_t y = 0; y < layout::tile_edge_pixels; ++y)
            for (std::size_t x = 0; x < layout::tile_edge_pixels; ++x) {
                const bool quarter = x < cell && y < cell;
                uint8_t colour = colours[tile];
                if (tile == 4 && quarter)
                    colour = rock_index;
                if (tile == 5 && quarter)
                    colour = deep_index;
                map.tile_palette_indices
                    [tile * layout::tile_bytes + y * layout::tile_edge_pixels + x] = colour;
            }
    map.tile_indices.resize(std::size_t(map.tile_width) * map.tile_height);
    for (uint32_t row = 0; row < map.tile_height; ++row)
        for (uint32_t column = 0; column < map.tile_width; ++column) {
            const uint32_t first = column * 2;
            uint16_t tile = first < bank_column      ? 0
                            : first < shallow_column ? 1
                            : first < deep_column    ? 2
                                                     : 3;
            if (first == bed_rock[0] && row * 2 == bed_rock[1])
                tile = 4;
            if (first == bank_water[0] && row * 2 == bank_water[1])
                tile = 5;
            if (first >= bank_pool[0] && first < bank_pool[0] + 4 && row * 2 >= bank_pool[1] &&
                row * 2 < bank_pool[1] + 4)
                tile = 3;
            map.tile_indices[std::size_t(row) * map.tile_width + column] = tile;
        }
    return map;
}

/// Makes the palette the map is painted in: red, green and blue bytes,
/// three an entry, the four colours set and the rest black.
/// @return the palette
inline std::array<uint8_t, 256 * 3> river_palette() {
    std::array<uint8_t, 256 * 3> palette{};
    const auto set = [&](uint8_t index, uint8_t red, uint8_t green, uint8_t blue) {
        palette[index * 3U] = red;
        palette[index * 3U + 1] = green;
        palette[index * 3U + 2] = blue;
    };
    set(deep_index, 23, 71, 231);
    set(shallow_index, 103, 127, 255);
    set(grass_index, 43, 103, 19);
    set(rock_index, 120, 90, 50);
    return palette;
}
} // namespace oa::app::water_bank_test
