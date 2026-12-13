// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Flying footprints: the track list, the cells a flyer writes, and the draw
// that picks one flyer when several cover a cell.

#include "oa/kingdoms/sim/movement.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::map::MapPlot;
namespace movement = oa::kingdoms::sim::movement;

struct Event {
    char kind{};
    KingdomsUnit* unit{};
    uint16_t slot{};
};

struct Log {
    KingdomsGame* game{};
    KingdomsUnit* flyer{};
    bool reshape{};
    Event events[32]{};
    int count{};

    void note(char kind, KingdomsUnit* unit, uint16_t slot) {
        OA_CHECK(count < 32);
        events[count] = Event{kind, unit, slot};
        ++count;
    }

    [[nodiscard]] int times(char kind, KingdomsUnit* unit, uint16_t slot) const {
        int found = 0;
        for (int index = 0; index < count; ++index) {
            if (events[index].kind == kind && events[index].unit == unit &&
                events[index].slot == slot)
                ++found;
        }
        return found;
    }
};

void append_track(void* context, KingdomsUnit& unit, uint16_t slot) {
    auto* log = static_cast<Log*>(context);
    if (log->reshape && log->game != nullptr && log->flyer != nullptr) {
        log->game->map_tiles_x = 3;
        log->flyer->footprint_z = 0;
        log->reshape = false;
    }
    log->note('a', &unit, slot);
    if (slot == unit.slot_index)
        return;
    if (unit.track_count == 7)
        unit.track_count = -1;
    if (unit.track_count > 7 || unit.track_count < -1)
        unit.track_count = -1;
    if (unit.track_count == -1)
        return;
    unit.track_unit[unit.track_count] = slot;
    unit.track_count = static_cast<int8_t>(unit.track_count + 1);
}

void remove_track(void* context, KingdomsUnit& unit, uint16_t slot) {
    auto* log = static_cast<Log*>(context);
    log->note('r', &unit, slot);
    if (slot == unit.slot_index)
        return;
    if (unit.track_count > 7 || unit.track_count < -1)
        unit.track_count = -1;
    if (unit.track_count == -1)
        return;
    const int32_t count = unit.track_count;
    const int32_t last = count - 1;
    for (int32_t index = 0; index < last; ++index) {
        if (unit.track_unit[index] == slot) {
            unit.track_unit[index] = unit.track_unit[last];
            break;
        }
    }
    unit.track_count = static_cast<int8_t>(unit.track_count - 1);
}

struct Stage {
    KingdomsGame game{};
    std::array<MapPlot, 16> plots{};
    std::array<KingdomsUnit, 10> units{};
    std::array<KingdomsUnitDef, 8> defs{};
    uint32_t random_state{1};
    Log log{};
    movement::FlyerWorld world{};

    void bind(int tiles_x, int tiles_y, int unit_count) {
        game.map_tiles_x = tiles_x;
        game.map_tiles_y = tiles_y;
        world.plots = std::span<MapPlot>(plots.data(), static_cast<std::size_t>(tiles_x * tiles_y));
        world.units.begin = units.data();
        world.units.end = units.data() + (unit_count - 1);
        world.definitions.items = defs.data();
        world.definitions.count = static_cast<int32_t>(defs.size());
        world.random_state = &random_state;
        world.hooks.context = &log;
        world.hooks.append_track = append_track;
        world.hooks.remove_track = remove_track;
        log.game = &game;
        log.flyer = &units[1];
    }

    [[nodiscard]] MapPlot& at(int x, int z) {
        return plots[static_cast<std::size_t>(z * game.map_tiles_x + x)];
    }
};

void arm(
    KingdomsUnit& unit,
    uint16_t slot,
    int16_t x,
    int16_t z,
    int16_t footprint_x,
    int16_t footprint_z
) {
    unit = KingdomsUnit{};
    unit.slot_index = slot;
    unit.flags = 0x01000002u;
    unit.cell[0] = x;
    unit.cell[1] = z;
    unit.footprint_x = footprint_x;
    unit.footprint_z = footprint_z;
    unit.saved_cell_x = static_cast<uint16_t>(x);
    unit.saved_cell_z = static_cast<uint16_t>(z);
    unit.def = 1;
}

void check_names() {
    std::printf("names\n");
    const auto names = movement::not_implemented_routines();
    OA_CHECK(names.size() == 0);
}

void check_holds() {
    std::printf("holds\n");
    KingdomsUnit unit{};
    OA_CHECK(movement::flyer_track_holds(unit, 4) == 0);

    unit.track_count = -1;
    unit.track_unit[0] = 4;
    OA_CHECK(movement::flyer_track_holds(unit, 4) == 0);

    unit.track_count = static_cast<int8_t>(0x80);
    OA_CHECK(movement::flyer_track_holds(unit, 4) == 0);

    unit.track_count = 8;
    unit.track_unit[0] = 4;
    unit.saved_cell_x = 4;
    OA_CHECK(movement::flyer_track_holds(unit, 4) == 0);

    unit.track_count = 7;
    for (uint16_t entry = 0; entry < 7; ++entry)
        unit.track_unit[entry] = 9;
    unit.track_unit[6] = 4;
    OA_CHECK(movement::flyer_track_holds(unit, 4) == 1);
    OA_CHECK(movement::flyer_track_holds(unit, 3) == 0);

    unit.track_count = 3;
    unit.track_unit[0] = 2;
    unit.track_unit[1] = 5;
    unit.track_unit[2] = 8;
    OA_CHECK(movement::flyer_track_holds(unit, 5) == 1);
    OA_CHECK(movement::flyer_track_holds(unit, 8) == 1);
    OA_CHECK(movement::flyer_track_holds(unit, 1) == 0);
}

void check_dead_and_off_map() {
    std::printf("dead and off map\n");
    Stage stage;
    stage.bind(4, 4, 2);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    stage.units[1].flags = 0;
    stage.units[1].saved_cell_x = 0x1111;
    stage.units[1].saved_cell_z = 0x1111;
    stage.units[1].track_count = 4;
    stage.at(1, 1).air_unit = 0x2222;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.units[1].saved_cell_x == 0x1111);
    OA_CHECK(stage.units[1].saved_cell_z == 0x1111);
    OA_CHECK(stage.units[1].track_count == 4);
    OA_CHECK(stage.at(1, 1).air_unit == 0x2222);
    OA_CHECK(stage.log.count == 0);

    // Bit 0 alone is not the alive bit. The saved cell and the plot stay put.
    arm(stage.units[1], 1, 1, 1, 1, 1);
    stage.units[1].flags = 1;
    stage.units[1].saved_cell_x = 0x1111;
    stage.units[1].saved_cell_z = 0x1111;
    stage.units[1].track_count = 4;
    stage.at(1, 1).air_unit = 0x2222;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.units[1].saved_cell_x == 0x1111);
    OA_CHECK(stage.units[1].saved_cell_z == 0x1111);
    OA_CHECK(stage.units[1].track_count == 4);
    OA_CHECK(stage.at(1, 1).air_unit == 0x2222);
    OA_CHECK(stage.log.count == 0);

    arm(stage.units[1], 1, 1, 1, 1, 1);
    stage.units[1].flags = 0x01000001u;
    stage.at(1, 1).air_unit = 0;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.units[1].saved_cell_x == 0xd8f1);
    OA_CHECK(stage.units[1].saved_cell_z == 0xd8f1);
    OA_CHECK(stage.at(1, 1).air_unit == 0);

    arm(stage.units[1], 1, -1, 1, 1, 1);
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.units[1].saved_cell_x == 0xd8f1);
    OA_CHECK(stage.units[1].saved_cell_z == 0xd8f1);

    arm(stage.units[1], 1, 3, 3, 2, 2);
    stage.at(3, 3).air_unit = 0x44;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.units[1].saved_cell_x == 0xd8f1);
    OA_CHECK(stage.units[1].saved_cell_z == 0xd8f1);
    OA_CHECK(stage.at(3, 3).air_unit == 0x44);
}

void check_empty_footprints() {
    std::printf("empty footprints\n");
    Stage stage;
    stage.bind(4, 4, 2);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 1);
    OA_CHECK(stage.at(0, 1).air_unit == 0);
    OA_CHECK(stage.at(2, 1).air_unit == 0);
    OA_CHECK(stage.units[1].saved_cell_x == 1);
    OA_CHECK(stage.units[1].saved_cell_z == 1);
    OA_CHECK(stage.units[1].track_count == 0);
    OA_CHECK(stage.log.count == 0);
    OA_CHECK(stage.random_state == 1);

    stage.plots = {};
    arm(stage.units[1], 1, 1, 1, 2, 1);
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 1);
    OA_CHECK(stage.at(2, 1).air_unit == 1);
    OA_CHECK(stage.at(0, 1).air_unit == 0);
    OA_CHECK(stage.at(3, 1).air_unit == 0);

    stage.plots = {};
    arm(stage.units[1], 1, 0, 0, 1, 2);
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.plots[0].air_unit == 1);
    OA_CHECK(stage.plots[1].air_unit == 0);
    OA_CHECK(stage.plots[4].air_unit == 1);

    stage.plots = {};
    arm(stage.units[1], 1, 1, 1, 0, 0);
    stage.at(1, 1).air_unit = 4;
    stage.units[1].saved_cell_x = 9;
    stage.units[1].saved_cell_z = 9;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 4);
    OA_CHECK(stage.units[1].saved_cell_x == 1);
    OA_CHECK(stage.units[1].saved_cell_z == 1);
}

void check_occupied_cells() {
    std::printf("occupied cells\n");
    Stage stage;
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    stage.at(1, 1).air_unit = 0xffff;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 0xffff);
    OA_CHECK(stage.units[1].track_count == -1);
    OA_CHECK(stage.units[1].saved_cell_x == 1);
    OA_CHECK(stage.units[1].saved_cell_z == 1);

    stage = {};
    stage.bind(4, 4, 2);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    stage.at(1, 1).air_unit = 5;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 0xffff);
    OA_CHECK(stage.units[1].track_count == -1);
    OA_CHECK(stage.units[1].saved_cell_x == 1);

    stage = {};
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.units[2].track_count = -1;
    stage.at(1, 1).air_unit = 2;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 0xffff);
    OA_CHECK(stage.units[1].track_count == -1);

    stage = {};
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.units[2].track_count = static_cast<int8_t>(0x80);
    stage.at(1, 1).air_unit = 2;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 0xffff);
    OA_CHECK(stage.units[1].track_count == -1);

    stage = {};
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.units[2].track_count = 0;
    stage.at(1, 1).air_unit = 2;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 1);
    OA_CHECK(stage.random_state == 16807);
    OA_CHECK(stage.units[2].track_count == 1);
    OA_CHECK(stage.units[2].track_unit[0] == 1);
    OA_CHECK(stage.units[1].track_count == 1);
    OA_CHECK(stage.units[1].track_unit[0] == 2);
    OA_CHECK(stage.log.times('a', &stage.units[2], 1) == 1);
    OA_CHECK(stage.log.times('a', &stage.units[1], 2) == 1);
    OA_CHECK(stage.units[1].saved_cell_x == 1);
    OA_CHECK(stage.units[1].saved_cell_z == 1);
}

void check_covering_and_overflow() {
    std::printf("covering and overflow\n");
    Stage stage;
    stage.bind(4, 4, 4);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.units[2].track_count = 1;
    stage.units[2].track_unit[0] = 3;
    arm(stage.units[3], 3, 1, 1, 1, 1);
    stage.units[3].saved_cell_x = 3;
    stage.units[3].saved_cell_z = 3;
    stage.at(1, 1).air_unit = 2;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 1);
    OA_CHECK(stage.random_state == 16807);
    OA_CHECK(stage.units[3].track_count == 1);
    OA_CHECK(stage.units[3].track_unit[0] == 1);
    OA_CHECK(stage.log.times('a', &stage.units[3], 1) == 1);
    OA_CHECK(stage.units[1].track_count == 2);
    OA_CHECK(stage.units[1].track_unit[0] == 2);
    OA_CHECK(stage.units[1].track_unit[1] == 3);

    stage = {};
    stage.bind(4, 4, 9);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.units[2].track_count = 6;
    for (uint16_t slot = 3; slot <= 8; ++slot) {
        stage.units[2].track_unit[slot - 3] = slot;
        arm(stage.units[slot], slot, 1, 1, 1, 1);
    }
    stage.at(1, 1).air_unit = 2;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 0xffff);
    OA_CHECK(stage.random_state == 1);
    for (uint16_t slot = 1; slot <= 8; ++slot)
        OA_CHECK(stage.units[slot].track_count == -1);
    OA_CHECK(stage.log.times('a', &stage.units[8], 1) == 0);
    OA_CHECK(stage.units[1].saved_cell_x == 1);
    OA_CHECK(stage.units[1].saved_cell_z == 1);

    stage = {};
    stage.bind(4, 4, 8);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.units[2].track_count = 5;
    for (uint16_t slot = 3; slot <= 7; ++slot) {
        stage.units[2].track_unit[slot - 3] = slot;
        arm(stage.units[slot], slot, 1, 1, 1, 1);
    }
    stage.at(1, 1).air_unit = 2;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 2);
    OA_CHECK(stage.random_state == 16807);
    OA_CHECK(stage.units[1].track_count == 6);
    OA_CHECK(stage.units[3].track_count == 1);
}

void check_reshape() {
    std::printf("reshape\n");
    Stage stage;
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 0, 0, 1, 2);
    arm(stage.units[2], 2, 4, 4, 1, 1);
    stage.at(0, 0).air_unit = 2;
    stage.log.reshape = true;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
    OA_CHECK(stage.plots[3].air_unit == 1);
    OA_CHECK(stage.plots[4].air_unit == 0);
    OA_CHECK(stage.log.times('a', &stage.units[2], 1) == 1);
}

void check_clear_and_restore() {
    std::printf("clear and restore\n");
    Stage stage;
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 0, 0, 1, 2);
    stage.units[1].track_count = 3;
    stage.units[1].track_unit[0] = 2;
    stage.plots[0].air_unit = 1;
    stage.plots[4].air_unit = 9;
    stage.plots[1].air_unit = 0x33;
    movement::sim_step_flyers_first(stage.units[1], stage.game, true, stage.world);
    OA_CHECK(stage.plots[0].air_unit == 0);
    OA_CHECK(stage.plots[4].air_unit == 0);
    OA_CHECK(stage.plots[1].air_unit == 0x33);
    OA_CHECK(stage.units[1].track_count == 0);
    OA_CHECK(stage.log.count == 0);

    stage = {};
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 0, 0, 1, 1);
    stage.units[1].saved_cell_x = 0xffff;
    stage.units[1].track_count = 4;
    stage.units[1].track_unit[0] = 2;
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.units[2].track_count = 1;
    stage.units[2].track_unit[0] = 1;
    stage.defs[2].trait_flags = 0x800;
    stage.units[2].def = 2;
    stage.at(0, 0).air_unit = 1;
    movement::sim_step_flyers_first(stage.units[1], stage.game, false, stage.world);
    OA_CHECK(stage.units[1].track_count == 0);
    OA_CHECK(stage.at(0, 0).air_unit == 1);
    OA_CHECK(stage.units[2].track_count == 1);
    OA_CHECK(stage.log.count == 0);

    stage.units[1].flags = 0;
    stage.units[1].track_count = 5;
    movement::sim_step_flyers_first(stage.units[1], stage.game, true, stage.world);
    OA_CHECK(stage.units[1].track_count == 5);

    stage = {};
    stage.bind(4, 4, 2);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    stage.units[1].track_count = 0;
    stage.at(1, 1).air_unit = 1;
    stage.random_state = 0x12345678;
    movement::sim_step_flyers_first(stage.units[1], stage.game, false, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 0);
    OA_CHECK(stage.random_state == 0x12345678);
    OA_CHECK(stage.units[1].track_count == 0);
    OA_CHECK(stage.log.count == 0);

    stage = {};
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    stage.units[1].track_count = 1;
    stage.units[1].track_unit[0] = 2;
    arm(stage.units[2], 2, 3, 3, 1, 1);
    stage.units[2].saved_cell_x = 1;
    stage.units[2].saved_cell_z = 1;
    stage.at(1, 1).air_unit = 1;
    stage.random_state = 0x12345678;
    movement::sim_step_flyers_first(stage.units[1], stage.game, false, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 2);
    OA_CHECK(stage.random_state == 0x12345678);
    OA_CHECK(stage.units[1].track_count == 0);
    OA_CHECK(stage.log.count == 0);

    stage = {};
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    stage.units[1].track_count = 1;
    stage.units[1].track_unit[0] = 2;
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.units[2].track_count = 1;
    stage.units[2].track_unit[0] = 1;
    stage.at(1, 1).air_unit = 9;
    movement::sim_step_flyers_first(stage.units[1], stage.game, false, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 9);
    OA_CHECK(stage.units[2].track_count == 0);
    OA_CHECK(stage.units[1].track_count == 0);
    OA_CHECK(stage.log.times('r', &stage.units[2], 1) == 1);
}

void check_pool_walk() {
    std::printf("pool walk\n");
    Stage stage;
    stage.bind(4, 4, 6);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    stage.units[1].track_count = -1;
    stage.units[1].def = 1;
    stage.defs[1].trait_flags = 0x800;
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.units[2].def = 2;
    stage.units[2].track_count = 1;
    stage.units[2].track_unit[0] = 1;
    stage.defs[2].trait_flags = 0x800;
    arm(stage.units[3], 3, 0, 0, 1, 1);
    stage.units[3].def = 3;
    stage.units[3].track_count = 1;
    stage.units[3].track_unit[0] = 1;
    // Bit 0 alone is not the fly bit, so this unit keeps the link.
    stage.defs[3].trait_flags = 1;
    stage.units[4].flags = 0;
    stage.units[4].def = 0;
    stage.units[4].slot_index = 4;
    stage.units[4].track_count = 1;
    stage.units[4].track_unit[0] = 1;
    arm(stage.units[5], 5, 0, 0, 1, 1);
    stage.units[5].def = 5;
    stage.units[5].track_count = 0;
    stage.defs[5].trait_flags = 0x800;
    movement::sim_step_flyers_first(stage.units[1], stage.game, false, stage.world);
    OA_CHECK(stage.units[2].track_count == 0);
    OA_CHECK(stage.units[3].track_count == 1);
    OA_CHECK(stage.units[4].track_count == 1);
    OA_CHECK(stage.units[5].track_count == 0);
    OA_CHECK(stage.units[1].track_count == 0);
    OA_CHECK(stage.log.times('r', &stage.units[2], 1) == 1);
    OA_CHECK(stage.log.times('r', &stage.units[3], 1) == 0);

    stage = {};
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    stage.units[1].track_count = 0;
    stage.units[1].def = 1;
    stage.defs[1].trait_flags = 0x800;
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.units[2].def = 2;
    stage.units[2].track_count = 1;
    stage.units[2].track_unit[0] = 1;
    stage.defs[2].trait_flags = 0x800;
    stage.at(1, 1).air_unit = 0xffff;
    movement::sim_step_flyers_first(stage.units[1], stage.game, false, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 0);
    OA_CHECK(stage.units[2].track_count == 0);
    OA_CHECK(stage.log.times('r', &stage.units[2], 1) == 1);

    stage = {};
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 1, 1, 0, 0);
    stage.units[1].track_count = -1;
    stage.units[1].def = 1;
    stage.defs[1].trait_flags = 0x800;
    stage.at(1, 1).air_unit = 4;
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.units[2].def = 2;
    stage.units[2].track_count = 1;
    stage.units[2].track_unit[0] = 1;
    stage.defs[2].trait_flags = 0x800;
    movement::sim_step_flyers_first(stage.units[1], stage.game, false, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 4);
    OA_CHECK(stage.units[2].track_count == 0);
    OA_CHECK(stage.units[1].track_count == 0);

    stage = {};
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    stage.units[1].track_count = 7;
    for (int index = 0; index < 7; ++index)
        stage.units[1].track_unit[index] = static_cast<uint16_t>(index + 2);
    for (uint16_t slot = 2; slot <= 8; ++slot) {
        arm(stage.units[slot], slot, 9, 9, 1, 1);
        stage.units[slot].saved_cell_x = 1;
        stage.units[slot].saved_cell_z = 1;
    }
    stage.bind(4, 4, 9);
    stage.units[1].track_count = 7;
    stage.at(1, 1).air_unit = 1;
    movement::sim_step_flyers_first(stage.units[1], stage.game, false, stage.world);
    OA_CHECK(stage.at(1, 1).air_unit == 2);
    OA_CHECK(stage.random_state == 16807);
}

#ifndef _WIN32
void expect_named_end(std::string_view name, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        call();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[80];
    std::snprintf(
        expected,
        sizeof expected,
        "not implemented: %.*s\n",
        static_cast<int>(name.size()),
        name.data()
    );
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_append() {
    Stage stage;
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.at(1, 1).air_unit = 2;
    stage.world.hooks.append_track = nullptr;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
}

void abort_remove() {
    Stage stage;
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    stage.units[1].track_count = 1;
    stage.units[1].track_unit[0] = 2;
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.units[2].track_count = 1;
    stage.units[2].track_unit[0] = 1;
    stage.at(1, 1).air_unit = 9;
    stage.world.hooks.remove_track = nullptr;
    movement::sim_step_flyers_first(stage.units[1], stage.game, false, stage.world);
}

void abort_random() {
    Stage stage;
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.at(1, 1).air_unit = 2;
    stage.world.random_state = nullptr;
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
}

void abort_definition() {
    Stage stage;
    stage.bind(4, 4, 3);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    stage.units[1].track_count = -1;
    stage.units[1].def = 1;
    stage.defs[1].trait_flags = 0x800;
    arm(stage.units[2], 2, 0, 0, 1, 1);
    stage.units[2].def = 0;
    movement::sim_step_flyers_first(stage.units[1], stage.game, false, stage.world);
}

void abort_units() {
    Stage stage;
    stage.bind(4, 4, 2);
    arm(stage.units[1], 1, 1, 1, 1, 1);
    stage.units[1].track_count = -1;
    stage.units[1].def = 1;
    stage.defs[1].trait_flags = 0x800;
    stage.world.units.begin = nullptr;
    stage.world.units.end = nullptr;
    movement::sim_step_flyers_first(stage.units[1], stage.game, false, stage.world);
}

void abort_plots() {
    Stage stage;
    stage.bind(2, 2, 2);
    arm(stage.units[1], 1, 0, 0, 1, 1);
    stage.world.plots = {};
    movement::sim_step_flyers_second(stage.units[1], stage.game, stage.world);
}

void abort_without_world() {
    KingdomsUnit unit{};
    KingdomsGame game{};
    movement::sim_step_flyers_first(unit, game, false);
}
#endif

} // namespace

int main() {
    check_names();
    check_holds();
    check_dead_and_off_map();
    check_empty_footprints();
    check_occupied_cells();
    check_covering_and_overflow();
    check_reshape();
    check_clear_and_restore();
    check_pool_walk();
#ifndef _WIN32
    std::printf("ends\n");
    expect_named_end("append_track", abort_append);
    expect_named_end("remove_track", abort_remove);
    expect_named_end("random_state", abort_random);
    expect_named_end("unit definition", abort_definition);
    expect_named_end("units", abort_units);
    expect_named_end("plots", abort_plots);
    expect_named_end("sim_step_flyers_first", abort_without_world);
#endif
    return oa::test::check_exit_status();
}
