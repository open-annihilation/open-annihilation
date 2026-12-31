// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/orders/site_kickout.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/sim/site_clearing.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace oa::kingdoms::sim::orders {

namespace {

namespace clearing = oa::sim::site_clearing;

constexpr int32_t cell_units = 16;
constexpr int32_t pixel_shift = 16;

/// A building's cells on the map.
struct Site {
    int32_t x{};
    int32_t z{};
    int32_t width{};
    int32_t depth{};

    [[nodiscard]] bool holds(int32_t cell_x, int32_t cell_z) const noexcept {
        return cell_x >= x && cell_x < x + width && cell_z >= z && cell_z < z + depth;
    }
};

[[nodiscard]] Site site_of(const KingdomsUnitDef& built, uint32_t cells) noexcept {
    return {
        static_cast<int16_t>(cells & 0xffff),
        static_cast<int16_t>(cells >> 16),
        built.footprint_x,
        built.footprint_z
    };
}

[[nodiscard]] int32_t whole(int32_t position) noexcept {
    return position >> pixel_shift;
}

[[nodiscard]] int32_t fixed(int32_t units) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(units) << pixel_shift);
}

/// Calls `visit` with the live unit on each of a site's cells. False from it ends the walk.
template <class Visit>
bool each_occupant(const Site& site, const map::MapWorld& world, Visit&& visit) {
    const int32_t columns = world.game->map_tiles_x;
    const int32_t rows = world.game->map_tiles_y;
    for (int32_t z = std::max(site.z, 0); z < std::min(site.z + site.depth, rows); ++z)
        for (int32_t x = std::max(site.x, 0); x < std::min(site.x + site.width, columns); ++x) {
            const uint16_t slot = world.plots[z * columns + x].ground_unit;
            if (slot == 0 || slot > world.units_end - world.units)
                continue;
            auto& unit = world.units[slot];
            if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && !visit(unit))
                return false;
        }
    return true;
}

/// Whether a unit has nothing to do: no order, or only the one a waiting unit stands by.
[[nodiscard]] bool stands_by(const KingdomsOrder* order, const SiteKickout& env) {
    if (order == nullptr)
        return true;
    return std::ranges::any_of(
        std::array{"Standby", "Standby_Wander", "VTOL_Standby"},
        [&](const char* name) { return order->kind == env.kind_named(env.context, name); }
    );
}

/// The nearest free spot for a unit, on the side of the site it stands on.
[[nodiscard]] std::optional<std::array<int32_t, 2>> spot_for(
    const KingdomsUnit& unit, const KingdomsUnitDef& type, const Site& site, const SiteKickout& env
) {
    const int32_t middle_x = (site.x * 2 + site.width) * (cell_units / 2);
    const int32_t middle_z = (site.z * 2 + site.depth) * (cell_units / 2);
    const uint16_t away =
        oa::base::game_math::direction(whole(unit.pos_x) - middle_x, whole(unit.pos_z) - middle_z);
    const auto& world = *env.map;
    const int32_t radius = std::max(site.width, site.depth) * clearing::search_radius_per_cell;
    return clearing::find_spot(middle_x, middle_z, radius, away, [&](int32_t x, int32_t z) {
        if (x < clearing::edge_margin || z < clearing::edge_margin ||
            x >= (world.game->map_tiles_x - 1) * cell_units ||
            z >= (world.game->map_tiles_y - 1) * cell_units)
            return false;
        const int32_t first_x = x / cell_units - type.footprint_x / 2;
        const int32_t first_z = z / cell_units - type.footprint_z / 2;
        const uint32_t cells = static_cast<uint32_t>(static_cast<uint16_t>(first_z)) << 16 |
                               static_cast<uint16_t>(first_x);
        constexpr int32_t walk_cells = 1, empty_only = 0;
        int32_t height{};
        return map::map_test_move_cells(
                   type,
                   nullptr,
                   unit.slot_index,
                   cells,
                   walk_cells,
                   empty_only,
                   height,
                   world,
                   *env.footprint
               ) != 0;
    });
}

} // namespace

bool only_own_movers(
    uint8_t seat, const KingdomsUnitDef& built, uint32_t cells, const map::MapWorld& world
) {
    return each_occupant(site_of(built, cells), world, [&](const KingdomsUnit& unit) {
        return unit.motion != 0 && unit.seat_byte == seat;
    });
}

int32_t clear_build_site(
    const KingdomsUnit& builder,
    const KingdomsUnitDef& built,
    uint32_t cells,
    const SiteKickout& env
) {
    const Site site = site_of(built, cells);
    int32_t sent = 0;
    each_occupant(site, *env.map, [&](KingdomsUnit& unit) {
        if (unit.motion == 0 || unit.seat_byte != builder.seat_byte || &unit == &builder)
            return true;
        const auto& type = *env.definition_of(env.context, unit);
        if (type.bmcode == 0)
            return true;
        const uint8_t move = env.kind_named(
            env.context,
            (type.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0 ? "VTOL_Move" : "Move_Ground"
        );
        const auto* order = env.order_of(env.context, unit);
        const bool stays_here =
            order != nullptr && order->kind == move && order->next == 0 &&
            site.holds(whole(order->pos_x) / cell_units, whole(order->pos_z) / cell_units);
        if (move == 0 || (!stands_by(order, env) && !stays_here))
            return true;
        const auto spot = spot_for(unit, type, site, env);
        if (!spot)
            return true;
        const auto& game = *env.map->game;
        const std::span plots(
            env.map->plots, static_cast<std::size_t>(game.map_tiles_x) * game.map_tiles_y
        );
        const int32_t x = fixed((*spot)[0]), z = fixed((*spot)[1]);
        const int32_t point[] = {x, fixed(map::map_ground_height(game, plots, {x, z, 0})), z};
        env.give_move(env.context, unit, move, point);
        ++sent;
        return true;
    });
    return sent;
}

} // namespace oa::kingdoms::sim::orders
