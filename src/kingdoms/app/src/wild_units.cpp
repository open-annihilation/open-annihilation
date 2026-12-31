// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Units no player owns. They have a seat of their own, a computer's that
// watches: it has no monarch, no orders from a computer player and no part in
// who wins. Its side is one without a monarch.

#include "match_setup.hpp"

#include "lan.hpp"

#include "oa/base/rand15.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <ostream>

namespace oa::kingdoms::app::match_calls {

namespace {

/// The tick the units appear on. Every machine plays by then.
constexpr uint32_t arrival_tick = 30;

/// The side of the first type that asks for wild units.
std::optional<uint8_t> wild_side(const Setup& setup) {
    for (const auto& type : setup.types.units) {
        if (type.assets.wild_count == 0)
            continue;
        for (int32_t side = 0; side < setup.game.side_count; ++side) {
            const auto& row = setup.game.sides[side];
            if (!row.commander[0] && same_name(row.nameprefix, type.assets.side))
                return static_cast<uint8_t>(side);
        }
    }
    return std::nullopt;
}

/// The first colour no other seat has.
uint8_t free_colour(const Setup& setup) {
    uint8_t colour = 0;
    const auto taken = [&](const KingdomsPlayer& player) {
        return player.occupied && setup.info[player.player_info - 1].colour == colour;
    };
    while (colour + 1 < OA_KINGDOMS_PLAYER_COUNT && std::ranges::any_of(setup.game.players, taken))
        ++colour;
    return colour;
}

/// Tells whether a unit of a player, or a player's start, lies too close to a point.
bool near_a_player(const Setup& setup, uint8_t wild, int32_t x, int32_t z, int32_t distance) {
    const auto close = [&](int32_t other_x, int32_t other_z) {
        return std::abs(other_x - x) < distance && std::abs(other_z - z) < distance;
    };
    return std::ranges::any_of(
               setup.markers, [&](const auto& marker) { return close(marker.x, marker.z); }
           ) ||
           std::ranges::any_of(setup.slots, [&](const KingdomsUnit& unit) {
               return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) && unit.seat_byte != wild &&
                      close(unit.pos_x >> 16, unit.pos_z >> 16);
           });
}

} // namespace

bool wild_seat(const Setup& setup, const KingdomsPlayer& player) {
    return !setup.chapter && player.occupied && player.player_info != 0 &&
           setup.info[player.player_info - 1].side < setup.game.side_count &&
           !setup.game.sides[setup.info[player.player_info - 1].side].commander[0];
}

void mark_wild_seat(Setup& setup, uint8_t seat) {
    setup.game.players[seat].units_live = 0;
    setup.info[seat].flags_hi |= OA_KINGDOMS_INFO_HI_OPEN;
}

void open_wild_seat(Setup& setup, const LanRoom* room, bool resumed) {
    const auto side = wild_side(setup);
    for (uint8_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        const auto& player = setup.game.players[seat];
        if (!player.occupied)
            continue;
        if (room && side && room->computer(seat) && room->watching(seat))
            setup.info[seat].side = *side;
        if (!wild_seat(setup, player))
            continue;
        mark_wild_seat(setup, seat);
        setup.wild_due = !resumed;
        return;
    }
    if (room || resumed || !side)
        return;
    for (uint8_t seat = OA_KINGDOMS_PLAYER_COUNT; seat-- > 0;) {
        if (setup.game.players[seat].occupied)
            continue;
        const uint8_t colour = free_colour(setup);
        name_seat(
            setup, seat, sim::core::tick::seat_mode_remote, static_cast<int8_t>(*side), "Monsters"
        );
        setup.info[seat].colour = colour;
        ++setup.game.player_count;
        mark_wild_seat(setup, seat);
        setup.wild_due = true;
        return;
    }
}

void place_wild_units(Setup& setup) {
    if (!setup.wild_due || setup.game.sim_tick < arrival_tick)
        return;
    setup.wild_due = false;
    const auto seat = std::ranges::find_if(setup.game.players, [&](const KingdomsPlayer& player) {
        return wild_seat(setup, player) && player.status == sim::core::tick::seat_mode_remote;
    });
    if (seat == std::end(setup.game.players))
        return;
    // A stream of its own leaves the match's streams where they were.
    uint32_t random = setup.picture_seed;
    const int32_t wide = setup.game.map_tiles_x, tall = setup.game.map_tiles_y;
    const int32_t cell = OA_KINGDOMS_CELL >> 16;
    int32_t placed = 0;
    for (const auto& type : setup.types.units) {
        const auto& def = setup.definitions[type.def.id];
        for (int32_t left = type.assets.wild_count; left > 0; --left) {
            constexpr int attempts = 60;
            int32_t distance = std::min(wide, tall) * cell / 4;
            for (int attempt = 0; attempt < attempts; ++attempt) {
                // A crowded map lets the units nearer to the players.
                if (attempt % 20 == 19)
                    distance /= 2;
                const auto draw = [&](int32_t limit) {
                    return static_cast<int32_t>(
                        static_cast<int64_t>(oa::base::rand15::rand15_step(&random)) * limit /
                        0x8000
                    );
                };
                const int32_t x = draw(wide), z = draw(tall);
                if (near_a_player(setup, seat->index, x * cell, z * cell, distance))
                    continue;
                const auto& yard = type.assets.yard;
                int32_t height{};
                if (!setup.env.footprint.test_move_cells(
                        setup.env.footprint.context,
                        def,
                        yard.empty() ? nullptr : yard.data(),
                        0,
                        static_cast<uint32_t>(x) | static_cast<uint32_t>(z) << 16,
                        1,
                        0,
                        height,
                        setup.env.map
                    ))
                    continue;
                const auto at = [](int32_t half, int32_t tile) {
                    return static_cast<int32_t>(static_cast<uint32_t>(half + tile * 2) << 19);
                };
                if (sim::core::units::sim_place_unit(
                        setup.env,
                        seat->index,
                        def.id,
                        at(def.footprint_x, x),
                        0,
                        at(def.footprint_z, z),
                        1,
                        1,
                        0,
                        0,
                        1
                    ))
                    ++placed;
                break;
            }
        }
    }
    if (setup.report)
        *setup.report << "Wild units: " << placed << " placed for seat " << +seat->index << '\n';
}

} // namespace oa::kingdoms::app::match_calls
