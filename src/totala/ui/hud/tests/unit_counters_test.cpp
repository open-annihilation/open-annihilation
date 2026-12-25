// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "check.hpp"
#include "fixtures.hpp"

#include "oa/ui/hud/unit_counters.hpp"

using namespace oa;
using namespace oa::ui::hud;

namespace {

constexpr UnitCounterOptions both{true, true};

// ui.unit-counters: the stockpiled shots of every weapon that has them, and
// the shots still queued.
void stockpile_line() {
    hud_test::TestWorld w;
    auto& weapons = *w.world;
    weapons.game.weapon_defs[1].flags = OA_WEAPON_FLAG_STOCKPILE;
    Unit& unit = weapons.units[1];
    unit.def = oa_ref_from_index(1);
    unit.health = 100;
    unit.weapons[0].def = oa_ref_from_index(1);
    unit.weapons[0].stockpile = 3;
    unit.weapons[1].def = oa_ref_from_index(2); // not a stockpiled weapon
    unit.weapons[1].stockpile = 9;
    CHECK(unit_counter_lines(weapons, unit, 2, both).stockpile == "3 +2");
    unit.weapons[2].def = oa_ref_from_index(1);
    unit.weapons[2].stockpile = 1;
    CHECK(unit_counter_lines(weapons, unit, 0, both).stockpile == "4 +0");
    CHECK(unit_counter_lines(weapons, unit, 0, {false, true}).stockpile.empty());
    unit.weapons[0].stockpile = unit.weapons[2].stockpile = 0;
    CHECK(unit_counter_lines(weapons, unit, 0, both).stockpile.empty());
    CHECK(unit_counter_lines(weapons, unit, 1, both).stockpile == "0 +1");
    unit.health = 0;
    CHECK(unit_counter_lines(weapons, unit, 1, both).stockpile.empty());
    // A unit that stockpiles nothing shows nothing, whatever it builds.
    unit.health = 100;
    unit.weapons[0].def = unit.weapons[2].def = 0;
    CHECK(unit_counter_lines(weapons, unit, 5, both).stockpile.empty());
}

// The units a transport carries, of the most it can.
void transport_line() {
    hud_test::TestWorld w;
    auto& world = *w.world;
    world.unit_defs[1].transport_capacity = 5;
    Unit& unit = world.units[1];
    unit.def = oa_ref_from_index(1);
    unit.health = 100;
    CHECK(unit_counter_lines(world, unit, 0, both).transport.empty());
    unit.attach_first_child = oa_unit_ref_from_slot(2);
    world.units[2].attach_next = oa_unit_ref_from_slot(3);
    CHECK(unit_counter_lines(world, unit, 0, both).transport == "2/5");
    CHECK(unit_counter_lines(world, unit, 0, {true, false}).transport.empty());
    // A list that runs back on itself still ends.
    world.units[3].attach_next = oa_unit_ref_from_slot(2);
    CHECK(unit_counter_lines(world, unit, 0, both).transport == "2/5");
    // An aircraft that lifts one unit at a time shows none; a ship does.
    world.units[2].attach_next = 0;
    world.unit_defs[1].transport_capacity = 1;
    CHECK(unit_counter_lines(world, unit, 0, both).transport == "1/1");
    world.unit_defs[1].flags = OA_UNIT_DEF_FLAG_CAN_FLY;
    CHECK(unit_counter_lines(world, unit, 0, both).transport.empty());
}

} // namespace

int main() {
    stockpile_line();
    transport_line();
    return 0;
}
