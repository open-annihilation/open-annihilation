// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/ground_orders/search_trace.hpp"

#include "oa/sim/ai_shared/path_search.hpp"

namespace oa::sim::ground_orders {

ai_shared::RouteCorners reconstruct_search_corners(
    uint32_t width,
    uint32_t height,
    std::array<int16_t, 2> start,
    std::array<int16_t, 2> finish,
    std::span<const SearchMapCell> cells
) {
    if (cells.size() < std::size_t(width) * height)
        return {};
    constexpr int32_t no_direction = -1;
    // A walk longer than the map has cells goes round in a circle.
    std::size_t visited = 0;
    return ai_shared::trace_route(
        {start[0], start[1]},
        {finish[0], finish[1]},
        [&](ai_shared::RouteCell) { ++visited; },
        [&](ai_shared::RouteCell cell) -> int32_t {
            const auto x = static_cast<uint32_t>(int32_t{cell.x});
            const auto z = static_cast<uint32_t>(int32_t{cell.y});
            if (x >= width || z >= height || visited > cells.size())
                return no_direction;
            return cells[static_cast<std::size_t>(z) * width + x].predecessor;
        }
    );
}

std::vector<std::array<int16_t, 2>> reconstruct_search_path(
    uint32_t width,
    uint32_t height,
    std::array<int16_t, 2> start,
    std::array<int16_t, 2> finish,
    int16_t footprint_x,
    int16_t footprint_z,
    std::span<const SearchMapCell> cells
) {
    const auto corners = reconstruct_search_corners(width, height, start, finish, cells);
    std::vector<std::array<int16_t, 2>> result;
    ai_shared::emit_route(corners, footprint_x, footprint_z, [&](int16_t x, int16_t z) {
        result.push_back({x, z});
    });
    return result;
}
} // namespace oa::sim::ground_orders
