// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The units a waiting builder sends off its site, and the ones that stay.

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/sim/orders/site_kickout.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>

namespace {
using namespace oa::kingdoms;
namespace orders = sim::orders;
namespace map = sim::map;

constexpr int16_t side = 40;
constexpr int16_t site_cell = 10;
constexpr uint32_t site = static_cast<uint32_t>(site_cell) << 16 | site_cell;
constexpr uint16_t builder = 1, stander = 2;
constexpr uint8_t move_kind = 7, standby_kind = 8, other_kind = 9;

int32_t cell_middle(int32_t cell) {
    return (cell * 16 + 8) << 16;
}

/// A flat map with a builder beside a site of three cells a side, and a unit on the site.
struct Field {
    KingdomsGame game{};
    std::array<map::MapPlot, side * side> plots{};
    std::array<KingdomsUnit, 3> units{};
    std::array<KingdomsUnitDef, 3> definitions{};
    KingdomsUnitDef building{};
    orders::KingdomsOrder order{};
    map::MapWorld world{};
    map::FootprintHooks footprint{};
    bool has_order{};
    int moves{};
    std::array<int32_t, 3> to{};

    /// Lays the map and seats both units with one player.
    Field() {
        game.map_tiles_x = side;
        game.map_tiles_y = side;
        game.sea_level = 0;
        for (auto& plot : plots)
            plot.feature = 0xffff;
        building.footprint_x = 3;
        building.footprint_z = 3;
        for (uint16_t slot : {builder, stander}) {
            auto& type = definitions[slot];
            type.footprint_x = 1;
            type.footprint_z = 1;
            type.bmcode = 1;
            type.max_slope = 20;
            auto& unit = units[slot];
            unit.slot_index = slot;
            unit.def = slot;
            unit.flags = OA_KINGDOMS_UNIT_ALIVE;
            unit.motion = slot;
        }
        units[stander].pos_x = cell_middle(site_cell + 2);
        units[stander].pos_z = cell_middle(site_cell + 1);
        plots[(site_cell + 1) * side + site_cell + 2].ground_unit = stander;
        world.game = &game;
        world.plots = plots.data();
        world.units = units.data();
        world.units_end = units.data() + units.size() - 1;
        world.definitions = definitions.data();
        world.definition_count = static_cast<int32_t>(definitions.size());
    }

    /// Clears the site for the builder.
    ///
    /// @return how many units were sent
    int32_t clear() {
        const orders::SiteKickout env{
            .map = &world,
            .footprint = &footprint,
            .context = this,
            .definition_of = [](void* p, const KingdomsUnit& unit) -> const KingdomsUnitDef* {
                return &static_cast<Field*>(p)->definitions[unit.def];
            },
            .order_of = [](void* p, const KingdomsUnit&) -> const orders::KingdomsOrder* {
                auto& field = *static_cast<Field*>(p);
                return field.has_order ? &field.order : nullptr;
            },
            .kind_named = [](void*, const char* name) -> uint8_t {
                if (std::strcmp(name, "Move_Ground") == 0)
                    return move_kind;
                return std::strcmp(name, "Standby") == 0 ? standby_kind : other_kind + 1;
            },
            .give_move =
                [](void* p, KingdomsUnit& unit, uint8_t kind, const int32_t* point) {
                    auto& field = *static_cast<Field*>(p);
                    OA_CHECK(unit.slot_index == stander && kind == move_kind);
                    ++field.moves;
                    field.to = {point[0], point[1], point[2]};
                }
        };
        return orders::clear_build_site(units[builder], building, site, env);
    }
};

/// Gives the unit on the site an order that ends in a cell, or none, and clears the site.
bool leaves(uint8_t kind, int32_t cell = 0) {
    auto field = std::make_unique<Field>();
    field->has_order = kind != 0;
    field->order.kind = kind;
    field->order.pos_x = field->order.pos_z = cell_middle(cell);
    const int32_t sent = field->clear();
    OA_CHECK(sent == field->moves);
    if (sent == 0)
        return false;
    // It leaves on the side it stands on, off the building's cells.
    OA_CHECK(field->to[0] >> 20 >= site_cell + 3);
    return true;
}

void who_leaves() {
    OA_CHECK(leaves(0));
    OA_CHECK(leaves(standby_kind));
    OA_CHECK(leaves(move_kind, site_cell + 1));
    OA_CHECK(!leaves(move_kind, site_cell + 8));
    OA_CHECK(!leaves(other_kind));
}

/// Another player's unit, and one that cannot move, stay and close the site to the cursor.
void what_closes_a_site() {
    auto field = std::make_unique<Field>();
    auto& unit = field->units[stander];
    const auto open = [&] {
        return orders::only_own_movers(0, field->building, site, field->world);
    };
    OA_CHECK(open());
    unit.seat_byte = 1;
    OA_CHECK(!open() && field->clear() == 0);
    unit.seat_byte = 0;
    unit.motion = 0;
    OA_CHECK(!open() && field->clear() == 0);
}

} // namespace

int main() {
    who_leaves();
    what_closes_a_site();
    return oa::test::check_exit_status();
}
