// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/present/card_scene/runtime_full.hpp"
#include "world_draws.hpp"
#include "oa/present/scene/sight.hpp"
#include "oa/present/world_renderer/world_fog.hpp"
#include "oa/sim/visibility_state.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace oa::app::renderer_live_sight {

/// Separates undiscovered ground from mapped ground outside current sight.
enum class Fog : uint8_t { seen, grey, black };

/// Reads mapping before line of sight, so unexplored cells stay black.
/// @param sight the current mapping, player coverage and allied sight policy
/// @param x the east-west fog-sampling coordinate, in world pixels
/// @param z the north-south fog-sampling coordinate, in world pixels
/// @return seen, grey or black under the policy; cells absent from enabled mapping stay black
inline Fog fog_at(const full::SightView& sight, int32_t x, int32_t z) {
    if (!sight.mapping && !sight.line_of_sight)
        return Fog::seen;
    constexpr int32_t fog_edge = present::world_renderer::fog_cell_pixels;
    const int32_t column = x / fog_edge;
    const int32_t row = z / fog_edge;
    if (x < 0 || z < 0 || column >= sight.width || row >= sight.height)
        return sight.mapping ? Fog::black : Fog::seen;
    const std::size_t index = static_cast<std::size_t>(row) * sight.width + column;
    if (sight.mapping &&
        (index >= sight.player_bits.size() || (sight.player_bits[index] & sight.mapped_bits) == 0))
        return Fog::black;
    const present::scene::FogOptions options{sight.line_of_sight, sight.mapping, sight.shared_bits};
    const bool visible = present::scene::cell_shown_in_sight(
        index < sight.coverage.size() ? sight.coverage[index] : uint16_t{0},
        index < sight.player_bits.size() ? sight.player_bits[index] : uint16_t{0},
        static_cast<uint16_t>(sight.mapped_bits & ~sight.shared_bits),
        options
    );
    return present::scene::view_greys(options) && !visible ? Fog::grey : Fog::seen;
}

/// Reads the whole sight grid once, a row of cells at a time, as fog_at reads
/// each cell.
///
/// @param sight the current mapping, player coverage and allied sight policy
/// @param[out] cells a Fog for each cell, row by row; empty without cells
inline void read_fog_cells(const full::SightView& sight, std::vector<uint8_t>& cells) {
    const auto across = static_cast<std::size_t>(std::max(sight.width, 0));
    const auto down = static_cast<std::size_t>(std::max(sight.height, 0));
    const std::size_t count = across * down;
    constexpr auto seen = static_cast<uint8_t>(Fog::seen);
    constexpr auto grey = static_cast<uint8_t>(Fog::grey);
    constexpr auto black = static_cast<uint8_t>(Fog::black);
    cells.resize(count);
    if (!sight.mapping && !sight.line_of_sight) {
        std::fill(cells.begin(), cells.end(), seen);
        return;
    }
    if (sight.coverage.size() < count || sight.player_bits.size() < count) {
        // A grid shorter than its size says: each cell as fog_at takes it.
        constexpr int32_t fog_edge = present::world_renderer::fog_cell_pixels;
        for (std::size_t index = 0; index < count; ++index)
            cells[index] = static_cast<uint8_t>(fog_at(
                sight,
                static_cast<int32_t>(index % across) * fog_edge,
                static_cast<int32_t>(index / across) * fog_edge
            ));
        return;
    }
    const uint16_t* stamps = sight.coverage.data();
    const uint16_t* players = sight.player_bits.data();
    uint8_t* out = cells.data();
    const bool greys =
        present::scene::view_greys({sight.line_of_sight, sight.mapping, sight.shared_bits});
    // Every cell counts as mapped without the mapping rule, and as in sight
    // where the views grey nothing.
    const uint16_t shown = sight.mapping ? sight.mapped_bits : uint16_t{0xFFFF};
    const uint16_t always_shown = sight.mapping ? uint16_t{0} : uint16_t{1};
    const auto own = static_cast<uint16_t>(sight.mapped_bits & ~sight.shared_bits);
    const uint16_t* in_sight = sight.line_of_sight ? stamps : players;
    const uint16_t in_sight_bits = sight.line_of_sight ? uint16_t{0xFFFF} : own;
    const uint8_t unseen = greys ? grey : seen;
    for (std::size_t index = 0; index < count; ++index) {
        const bool mapped = ((players[index] & shown) | always_shown) != 0;
        const bool visible = (in_sight[index] & in_sight_bits) != 0;
        out[index] = mapped ? (visible ? seen : unseen) : black;
    }
}

} // namespace oa::app::renderer_live_sight
