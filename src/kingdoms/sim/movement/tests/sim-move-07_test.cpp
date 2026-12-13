// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Coordinate steps, the track list, carry links and headings.
// Expected values are literals.

#include "oa/kingdoms/sim/movement/track.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::sim::movement::CarryHooks;
using oa::kingdoms::sim::movement::WorldPoint;
using oa::kingdoms::sim::movement::sim_drop_carried_if_clear;
using oa::kingdoms::sim::movement::sim_heading_between_points;
using oa::kingdoms::sim::movement::sim_heading_or_keep;
using oa::kingdoms::sim::movement::sim_link_carried_unit;
using oa::kingdoms::sim::movement::sim_push_track_slot;
using oa::kingdoms::sim::movement::sim_remove_track_slot;
using oa::kingdoms::sim::movement::util_max_axis_delta;
using oa::kingdoms::sim::movement::util_octant_from_signs;
using oa::kingdoms::sim::movement::util_step_coord_pair;
using oa::kingdoms::sim::movement::util_step_pair_closer;
using oa::kingdoms::sim::movement::util_step_toward;

constexpr uint32_t pool_begin = 0x1000;
constexpr uint32_t pool_stride = 0x138;
constexpr uint32_t owner_id = 0x38170010;
constexpr int32_t alive = 0x01000000;

void expect_step(int32_t current, int32_t target, int32_t step, uint32_t eax) {
    const int32_t got = util_step_toward(current, target, step);
    OA_CHECK(static_cast<uint32_t>(got) == eax);
}

void check_steps() {
    expect_step(0, 10, 3, 3);
    expect_step(0, 10, 10, 10);
    expect_step(0, 10, 11, 10);
    expect_step(10, 0, 3, 7);
    expect_step(10, 0, 10, 0);
    expect_step(10, 0, 11, 0);
    expect_step(5, 5, 3, 5);
    expect_step(5, 5, 0, 5);
    expect_step(-5, 5, 3, 4294967294u);
    expect_step(5, -5, 3, 2);
    expect_step(-20, -5, 7, 4294967283u);
    expect_step(2147483647, 2147483647, 1, 2147483647u);
    expect_step(-2, 2, -3, 4294967291u);
    expect_step(1, 100, 0, 1);
    expect_step(100, 1, 0, 100);
    expect_step(-1, 0, 1, 0);
    expect_step(0, -1, 1, 4294967295u);
    const int32_t lowest = static_cast<int32_t>(-2147483647 - 1);
    expect_step(lowest, 0, 1, 2147483649u);
    expect_step(0, lowest, 1, 4294967295u);
}

void expect_pair(uint32_t from, uint32_t toward, uint32_t step, uint32_t eax) {
    OA_CHECK(util_step_coord_pair(from, toward, step) == eax);
}

void check_pairs() {
    expect_pair(0, 0x000a000a, 3, 196611u);
    expect_pair(0x000a000a, 0, 3, 458759u);
    expect_pair(0x00050005, 0x00050005, 3, 327685u);
    expect_pair(0x000a0000, 0x0000000a, 4, 393220u);
    expect_pair(0x00010001, 0x00080001, 3, 262145u);
    expect_pair(0x00010008, 0x00010001, 3, 65541u);
    expect_pair(0x0002fffc, 0xfffa0001, 3, 4294967295u);
    expect_pair(0, 0x00010001, 0, 0);
    expect_pair(6553700u, 0, 1000, 4236049532u);
    expect_pair(0, 0x00010001, 0x00050003, 196611u);
    expect_pair(0x80007fff, 0x7fff8000, 1, 2147581950u);
    expect_pair(0x00020001, 0x00020001, 9, 131073u);
    expect_pair(0x00050000, 0x00010000, 2, 196608u);
}

void expect_delta(uint32_t left, uint32_t right, int32_t eax) {
    OA_CHECK(util_max_axis_delta(left, right) == eax);
}

void check_deltas() {
    expect_delta(0, 0, 0);
    expect_delta(0x00040003, 0, 4);
    expect_delta(0, 0x00040003, 4);
    expect_delta(0x0005fffe, 0xffff0004, 6);
    expect_delta(0x80007fff, 0x7fff8000, 65535);
    expect_delta(1, 0, 1);
    expect_delta(0xffff0000, 0, 1);
    expect_delta(0xffffffff, 0x00010001, 2);
}

void expect_closer(uint32_t point, uint32_t first, uint32_t second, uint32_t eax) {
    uint32_t stored = point;
    OA_CHECK(util_step_pair_closer(stored, first, second) == eax);
    OA_CHECK(stored == eax);
}

void check_closer() {
    expect_closer(0, 0x0000000a, 0x000a0000, 10u);
    expect_closer(0, 0x000a0000, 0x0000000a, 655360u);
    expect_closer(0x00050005, 0, 0x000a000a, 327685u);
    expect_closer(0x00010001, 0x00010001, 0x00010008, 65537u);
    expect_closer(0, 0x0002fffc, 0xfffd0006, 196608u);
    expect_closer(0x00090009, 0, 0x00010000, 0u);
    expect_closer(0, 0, 0, 0u);
    expect_closer(3, 0, 6, 3u);
}

void expect_octant(uint32_t from, uint32_t to, uint32_t eax) {
    OA_CHECK(static_cast<uint32_t>(util_octant_from_signs(from, to)) == eax);
}

void check_octants() {
    expect_octant(0, 0, 0);
    expect_octant(0, 1, 6);
    expect_octant(0, 0x00010001, 5);
    expect_octant(0, 0x00010000, 4);
    expect_octant(0, 0x0001ffff, 3);
    expect_octant(0, 0x0000ffff, 2);
    expect_octant(0, 0xffffffff, 4294967041u);
    expect_octant(0, 0xffff0000, 4294967040u);
    expect_octant(0, 0xffff0001, 4294967047u);
    expect_octant(0x00050005, 0x00050005, 0);
    expect_octant(0, 0xff380001, 4294967047u);
    expect_octant(0, 0xff00ffff, 4294967041u);
    expect_octant(0, 0xff000000, 4294967040u);
    expect_octant(0x000a000a, 0, 4294967041u);
    expect_octant(0x0004fffd, 0xfff70008, 4294967047u);
    expect_octant(0, 0x012c0001, 261u);
    expect_octant(0, 0x012c0000, 260u);
}

void check_layout() {
    OA_CHECK(sizeof(WorldPoint) == 12);
    OA_CHECK(offsetof(WorldPoint, x) == 0);
    OA_CHECK(offsetof(WorldPoint, y) == 4);
    OA_CHECK(offsetof(WorldPoint, z) == 8);
}

struct Tracks {
    uint16_t slot[7]{};
};

void fill(KingdomsUnit& unit, uint16_t self, int count, Tracks tracks) {
    unit = KingdomsUnit{};
    unit.slot_index = self;
    unit.track_count = static_cast<int8_t>(count);
    for (int index = 0; index < 7; ++index)
        unit.track_unit[index] = tracks.slot[index];
}

void expect_tracks(const KingdomsUnit& unit, int count, Tracks tracks) {
    OA_CHECK(static_cast<uint8_t>(unit.track_count) == static_cast<uint8_t>(count));
    for (int index = 0; index < 7; ++index)
        OA_CHECK(unit.track_unit[index] == tracks.slot[index]);
}

void check_track() {
    KingdomsUnit unit{};
    fill(unit, 4, 0, {});
    sim_push_track_slot(unit, 4);
    expect_tracks(unit, 0, {});

    fill(unit, 2, 0, {});
    sim_push_track_slot(unit, 4);
    expect_tracks(unit, 1, {{4}});

    fill(unit, 1, 3, {{9, 8, 7}});
    sim_push_track_slot(unit, 7);
    expect_tracks(unit, 4, {{9, 8, 7, 7}});

    fill(unit, 1, 7, {{1, 2, 3, 4, 5, 6, 7}});
    sim_push_track_slot(unit, 9);
    expect_tracks(unit, 255, {{1, 2, 3, 4, 5, 6, 7}});

    fill(unit, 1, -1, {});
    sim_push_track_slot(unit, 4);
    expect_tracks(unit, 255, {});

    fill(unit, 1, 8, {});
    sim_push_track_slot(unit, 4);
    expect_tracks(unit, 255, {});

    fill(unit, 1, -2, {});
    sim_push_track_slot(unit, 4);
    expect_tracks(unit, 255, {});

    fill(unit, 1, -128, {});
    sim_push_track_slot(unit, 4);
    expect_tracks(unit, 255, {});

    fill(unit, 1, 6, {{1, 2, 3, 4, 5, 6}});
    sim_push_track_slot(unit, 9);
    expect_tracks(unit, 7, {{1, 2, 3, 4, 5, 6, 9}});

    fill(unit, 4, 3, {{1, 2, 3}});
    sim_remove_track_slot(unit, 4);
    expect_tracks(unit, 3, {{1, 2, 3}});

    fill(unit, 1, 3, {{4, 5, 6}});
    sim_remove_track_slot(unit, 5);
    expect_tracks(unit, 2, {{4, 6, 6}});

    fill(unit, 1, 3, {{4, 5, 6}});
    sim_remove_track_slot(unit, 6);
    expect_tracks(unit, 2, {{4, 5, 6}});

    fill(unit, 1, 3, {{4, 5, 6}});
    sim_remove_track_slot(unit, 9);
    expect_tracks(unit, 2, {{4, 5, 6}});

    fill(unit, 1, 1, {{4}});
    sim_remove_track_slot(unit, 4);
    expect_tracks(unit, 0, {{4}});

    fill(unit, 1, 1, {{4}});
    sim_remove_track_slot(unit, 9);
    expect_tracks(unit, 0, {{4}});

    fill(unit, 1, 0, {});
    sim_remove_track_slot(unit, 4);
    expect_tracks(unit, 255, {});

    fill(unit, 1, 2, {{4, 4}});
    sim_remove_track_slot(unit, 4);
    expect_tracks(unit, 1, {{4, 4}});

    fill(unit, 1, 7, {{1, 2, 3, 4, 5, 6, 7}});
    sim_remove_track_slot(unit, 3);
    expect_tracks(unit, 6, {{1, 2, 7, 4, 5, 6, 7}});

    fill(unit, 1, -1, {{1}});
    sim_remove_track_slot(unit, 9);
    expect_tracks(unit, 255, {{1}});

    fill(unit, 1, 8, {{1}});
    sim_remove_track_slot(unit, 9);
    expect_tracks(unit, 255, {{1}});
}

WorldPoint point(int32_t x, int32_t y, int32_t z) {
    return WorldPoint{x, y, z};
}

void expect_heading(WorldPoint from, WorldPoint to, uint32_t eax) {
    OA_CHECK(static_cast<uint32_t>(sim_heading_between_points(from, to)) == eax);
}

void expect_keep(WorldPoint from, WorldPoint to, int32_t heading, uint32_t eax) {
    OA_CHECK(static_cast<uint32_t>(sim_heading_or_keep(from, to, heading)) == eax);
}

void check_headings() {
    const int32_t lowest = static_cast<int32_t>(-2147483647 - 1);
    expect_heading(point(0, 0, 0), point(0, 0, 0), 0);
    expect_heading(point(0, 0, 0), point(1, 0, 0), 4294950912u);
    expect_heading(point(0, 0, 0), point(0, 9, 1), 32768u);
    expect_heading(point(10, 0, 10), point(0, 0, 0), 8192u);
    expect_heading(point(5, 3, 5), point(5, 8, 5), 0);
    expect_heading(point(-100, 0, 40), point(20, 0, -10), 4294955030u);
    expect_heading(point(1, 0, 0), point(0, 0, 0), 16384u);
    expect_heading(point(0, 0, 1), point(0, 0, 0), 0);
    expect_heading(point(100000, 0, -100000), point(0, 0, 0), 24576u);
    expect_heading(point(0, 0, 0), point(0, 0, 1), 32768u);
    expect_heading(point(0, 0, 0), point(0, 0, -1), 0);
    expect_heading(point(0, 0, 0), point(-1, 0, 0), 16384u);
    expect_heading(point(0, 0, 0), point(-1, 0, -1), 8192u);
    expect_heading(point(0, 0, 0), point(1, 0, -1), 4294959104u);
    expect_heading(point(0, 0, 0), point(-1, 0, 1), 24576u);
    expect_heading(point(0, 0, 0), point(0, 0, 2), 32768u);
    expect_heading(point(0, 0, 0), point(-1, 0, 100000), 32768u);
    expect_heading(point(0, 0, 0), point(1, 0, -100000), 0);
    expect_heading(point(0, 0, 0), point(lowest, 0, -1), 4294950912u);
    expect_heading(point(0, 0, 0), point(-2147483647, 0, 0), 16384u);
    expect_heading(point(0, 0, 0), point(0, 0, lowest), 32768u);
    expect_heading(point(0, 0, 0), point(lowest, 0, 1), 4294950912u);
    expect_heading(point(0, 0, 0), point(-2, 0, -1), 11548u);
    expect_heading(point(0, 0, 0), point(-100, 0, -1), 16280u);
    expect_heading(point(1, 2, 3), point(4, 5, 6), 4294942720u);
    // Half turn whose sixteen bits match both signs. The shared heading keeps
    // the positive value.
    expect_heading(point(0, 0, 0), point(1, 0, lowest), 32768u);
    // One step past that half turn is negative.
    expect_heading(point(0, 0, 0), point(5, 0, 100000), 4294934529u);

    expect_keep(point(3, 0, 4), point(3, 0, 4), 109517, 43981u);
    expect_keep(point(0, 0, 0), point(1, 0, 0), 4369, 4294950912u);
    expect_keep(point(0, 0, 1), point(0, 0, 0), 7, 0);
    expect_keep(point(4, 0, 9), point(4, 0, 9), 0x8000, 32768u);
    expect_keep(point(4, 0, 9), point(4, 0, 9), 0x18000, 32768u);
    expect_keep(point(1, 0, 2), point(3, 0, 4), 0, 4294942720u);
}

struct Send {
    int calls = 0;
    KingdomsUnit* child = nullptr;
    KingdomsUnit* parent = nullptr;
    int32_t piece = 0;
    int32_t mode = 0;
    int32_t flag = 0;
};

struct Move {
    int calls = 0;
    uint32_t definition = 0;
    uint16_t slot = 0;
    uint32_t cell = 0;
    int32_t select = -1;
    int32_t occupied = -1;
    int32_t result = 0;
};

struct CarryLog {
    Send send{};
    Move move{};
};

void record_send(
    void* context,
    KingdomsUnit& child,
    KingdomsUnit* parent,
    int32_t piece,
    int32_t mode,
    int32_t flag
) {
    auto* log = static_cast<CarryLog*>(context);
    log->send.calls += 1;
    log->send.child = &child;
    log->send.parent = parent;
    log->send.piece = piece;
    log->send.mode = mode;
    log->send.flag = flag;
}

int32_t record_move(
    void* context,
    uint32_t definition,
    uint16_t slot,
    uint32_t cell,
    int32_t select,
    int32_t occupied
) {
    auto* log = static_cast<CarryLog*>(context);
    log->move.calls += 1;
    log->move.definition = definition;
    log->move.slot = slot;
    log->move.cell = cell;
    log->move.select = select;
    log->move.occupied = occupied;
    return log->move.result;
}

struct Pool {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 6> units{};
    KingdomsUnit owner{};
    CarryLog log{};

    Pool() {
        game->unit_array_begin = pool_begin;
        game->unit_array_end = pool_begin + 3 * pool_stride;
    }

    CarryHooks hooks(int32_t move_result) {
        log.move.result = move_result;
        CarryHooks bound{};
        bound.context = &log;
        bound.send_carry_link = record_send;
        bound.test_move_cells = record_move;
        return bound;
    }

    void live(int slot, uint32_t carrier, int16_t cell_x, int16_t cell_z) {
        units[static_cast<std::size_t>(slot)].flags = static_cast<uint32_t>(alive);
        units[static_cast<std::size_t>(slot)].slot_index = static_cast<uint16_t>(slot);
        units[static_cast<std::size_t>(slot)].carrier = carrier;
        units[static_cast<std::size_t>(slot)].def = 0x11111111;
        units[static_cast<std::size_t>(slot)].cell[0] = cell_x;
        units[static_cast<std::size_t>(slot)].cell[1] = cell_z;
    }
};

void expect_send(
    const Send& send, KingdomsUnit* child, KingdomsUnit* parent, int32_t piece, int32_t mode
) {
    OA_CHECK(send.calls == 1);
    OA_CHECK(send.child == child);
    OA_CHECK(send.parent == parent);
    OA_CHECK(send.piece == piece);
    OA_CHECK(send.mode == mode);
    OA_CHECK(send.flag == 1);
}

void expect_move(const Move& move, uint16_t slot, uint32_t cell) {
    OA_CHECK(move.calls == 1);
    OA_CHECK(move.definition == 286331153u);
    OA_CHECK(move.slot == slot);
    OA_CHECK(move.cell == cell);
    OA_CHECK(move.select == 1);
    OA_CHECK(move.occupied == 0);
}

void check_carry() {
    {
        Pool pool;
        pool.live(2, 0, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 2, 3, 1, pool.hooks(0)
        );
        expect_send(pool.log.send, &pool.units[2], &pool.owner, 3, 1);
        OA_CHECK(pool.log.move.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, owner_id, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 2, 4, 2, pool.hooks(0)
        );
        expect_send(pool.log.send, &pool.units[2], &pool.owner, 4, 2);
    }
    {
        Pool pool;
        pool.live(2, 0x99, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 2, 3, 1, pool.hooks(0)
        );
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, 0, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 0, 3, 1, pool.hooks(0)
        );
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(0, 0, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 0, 3, 1, pool.hooks(0)
        );
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.units[2].slot_index = 2;
        pool.units[2].flags = 0;
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 2, 3, 1, pool.hooks(0)
        );
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(5, 0, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 5, 3, 1, pool.hooks(0)
        );
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(4, 0, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 4, 3, 1, pool.hooks(0)
        );
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.game->unit_array_end = pool_begin + 4 * pool_stride - 1;
        pool.live(4, 0, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 4, 3, 1, pool.hooks(0)
        );
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, 0, 1, 2);
        sim_link_carried_unit(*pool.game, pool.units, nullptr, 0, 2, 7, 0, pool.hooks(0));
        expect_send(pool.log.send, &pool.units[2], nullptr, 7, 0);
    }
    {
        Pool pool;
        pool.live(2, owner_id, 1, 2);
        sim_link_carried_unit(*pool.game, pool.units, nullptr, 0, 2, 7, 0, pool.hooks(0));
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, 0, 1, 2);
        sim_link_carried_unit(
            *pool.game, pool.units, &pool.owner, owner_id, 2, 0x105, 0x203, pool.hooks(0)
        );
        expect_send(pool.log.send, &pool.units[2], &pool.owner, 261, 515);
    }
    {
        Pool pool;
        pool.live(2, owner_id, 1, 2);
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 2, pool.hooks(1));
        expect_move(pool.log.move, 2, 131073u);
        expect_send(pool.log.send, &pool.units[2], nullptr, -1, 1);
    }
    {
        Pool pool;
        pool.live(2, owner_id, 1, 2);
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 2, pool.hooks(0));
        expect_move(pool.log.move, 2, 131073u);
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, 0, 1, 2);
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 2, pool.hooks(1));
        OA_CHECK(pool.log.move.calls == 0);
        OA_CHECK(pool.log.send.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, 0x99, 1, 2);
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 2, pool.hooks(1));
        OA_CHECK(pool.log.move.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, owner_id, 1, 2);
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 0, pool.hooks(1));
        OA_CHECK(pool.log.move.calls == 0);
    }
    {
        Pool pool;
        pool.units[2].flags = 0;
        pool.units[2].carrier = owner_id;
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 2, pool.hooks(1));
        OA_CHECK(pool.log.move.calls == 0);
    }
    {
        Pool pool;
        pool.live(2, 0, 1, 2);
        sim_drop_carried_if_clear(*pool.game, pool.units, 0, 2, pool.hooks(1));
        expect_move(pool.log.move, 2, 131073u);
        expect_send(pool.log.send, &pool.units[2], nullptr, -1, 1);
    }
    {
        Pool pool;
        pool.live(1, owner_id, 3, -2);
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 1, pool.hooks(7));
        expect_move(pool.log.move, 1, 4294836227u);
        expect_send(pool.log.send, &pool.units[1], nullptr, -1, 1);
    }
    {
        Pool pool;
        pool.live(3, owner_id, 1, 2);
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 3, pool.hooks(256));
        expect_move(pool.log.move, 3, 131073u);
        expect_send(pool.log.send, &pool.units[3], nullptr, -1, 1);
    }
    {
        Pool pool;
        pool.live(2, 0x99, 1, 2);
        CarryHooks hooks{};
        sim_link_carried_unit(*pool.game, pool.units, &pool.owner, owner_id, 2, 3, 1, hooks);
    }
    {
        Pool pool;
        pool.live(2, owner_id, 1, 2);
        CarryHooks hooks{};
        hooks.test_move_cells = record_move;
        hooks.context = &pool.log;
        pool.log.move.result = 0;
        sim_drop_carried_if_clear(*pool.game, pool.units, owner_id, 2, hooks);
        OA_CHECK(pool.log.send.calls == 0);
        OA_CHECK(pool.log.move.calls == 1);
    }
}

#ifndef _WIN32
void call_unset_send() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 4> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 3 * pool_stride;
    units[2].flags = static_cast<uint32_t>(alive);
    units[2].slot_index = 2;
    sim_link_carried_unit(*game, units, nullptr, 0, 2, 3, 1, CarryHooks{});
}

int32_t move_open(void*, uint32_t, uint16_t, uint32_t, int32_t, int32_t) {
    return 1;
}

void call_unset_move() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 4> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 3 * pool_stride;
    units[2].flags = static_cast<uint32_t>(alive);
    units[2].slot_index = 2;
    sim_drop_carried_if_clear(*game, units, 0, 2, CarryHooks{});
}

void call_unset_send_on_drop() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 4> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 3 * pool_stride;
    units[2].flags = static_cast<uint32_t>(alive);
    units[2].slot_index = 2;
    CarryHooks hooks{};
    hooks.test_move_cells = move_open;
    sim_drop_carried_if_clear(*game, units, 0, 2, hooks);
}

void call_short_pool() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 1> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 5 * pool_stride;
    sim_link_carried_unit(*game, units, nullptr, 0, 2, 1, 1, CarryHooks{});
}

void expect_program_end(const char* expected, void (*call)()) {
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
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void expect_named_end(const char* name, void (*call)()) {
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    expect_program_end(expected, call);
}
#endif

} // namespace

int main() {
    check_layout();
    check_steps();
    check_pairs();
    check_deltas();
    check_closer();
    check_octants();
    check_track();
    check_headings();
    check_carry();
#ifndef _WIN32
    expect_named_end("send_carry_link", call_unset_send);
    expect_named_end("test_move_cells", call_unset_move);
    expect_named_end("send_carry_link", call_unset_send_on_drop);
    expect_named_end("unit pool", call_short_pool);
#endif
    return oa::test::check_exit_status();
}
