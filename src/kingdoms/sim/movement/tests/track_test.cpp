// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The track list, carry links and headings. Expected values are literals.

#include "oa/kingdoms/sim/movement/track.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <type_traits>

#include <cstdio>

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::sim::movement::CarryHooks;
using oa::kingdoms::sim::movement::WorldPoint;
using oa::kingdoms::sim::movement::sim_drop_carried_if_clear;
using oa::kingdoms::sim::movement::sim_heading_between_points;
using oa::kingdoms::sim::movement::sim_link_carried_unit;
using oa::kingdoms::sim::movement::sim_push_track_slot;
using oa::kingdoms::sim::movement::sim_remove_track_slot;

constexpr uint32_t pool_begin = 0x1000;
constexpr uint32_t pool_stride = 0x138;
constexpr uint32_t owner_id = 0x38170010;
constexpr int32_t alive = 0x01000000;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/movement/tests/cases/track_test.txt"};

// clang-format on

// clang-format on

// clang-format off
enum PushTrackSlotBuffer : int8_t { push_track_slot_unit };

struct PushTrackSlotCase {
    oa::test::Ref unit_ref{};
    uint32_t slot{};
    uint16_t unit_slot_index{};
    int8_t unit_track_count{};
    uint16_t unit_track_unit[7]{};
    /// Index into push_track_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& push_track_slot_cases = reference_file.cases<PushTrackSlotCase, 3>("push_track_slot");
inline const auto& push_track_slot_changes = reference_file.changes<3>("push_track_slot");

// clang-format on

// clang-format off
enum RemoveTrackSlotBuffer : int8_t { remove_track_slot_unit };

struct RemoveTrackSlotCase {
    oa::test::Ref unit_ref{};
    uint32_t slot{};
    uint16_t unit_slot_index{};
    int8_t unit_track_count{};
    uint16_t unit_track_unit[7]{};
    /// Index into remove_track_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& remove_track_slot_cases = reference_file.cases<RemoveTrackSlotCase, 5>("remove_track_slot");
inline const auto& remove_track_slot_changes = reference_file.changes<6>("remove_track_slot");

// clang-format on

// clang-format off
enum HeadingBetweenPointsBuffer : int8_t { heading_between_points_from_point, heading_between_points_to_point };

struct HeadingBetweenPointsCase {
    oa::test::Ref from_ref{};
    oa::test::Ref to_ref{};
    int32_t from_point_x{};
    int32_t from_point_y{};
    int32_t from_point_z{};
    int32_t to_point_x{};
    int32_t to_point_y{};
    int32_t to_point_z{};
    int32_t result{};
};

inline const auto& heading_between_points_cases = reference_file.cases<HeadingBetweenPointsCase, 7>("heading_between_points");

// clang-format on

// clang-format off
enum LinkCarriedUnitBuffer : int8_t { link_carried_unit_units, link_carried_unit_game, link_carried_unit_machine, link_carried_unit_table };

struct LinkCarriedUnitCase {
    oa::test::Ref machine_ref{};
    uint32_t slot{};
    int32_t piece{};
    int32_t mode{};
    uint16_t units_u0_slot_index{};
    int16_t units_u0_cell_x{};
    int16_t units_u0_cell_z{};
    uint32_t units_u0_carrier{};
    uint32_t units_u0_definition{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot_index{};
    int16_t units_u1_cell_x{};
    int16_t units_u1_cell_z{};
    uint32_t units_u1_carrier{};
    uint32_t units_u1_definition{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_slot_index{};
    int16_t units_u2_cell_x{};
    int16_t units_u2_cell_z{};
    uint32_t units_u2_carrier{};
    uint32_t units_u2_definition{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_slot_index{};
    int16_t units_u3_cell_x{};
    int16_t units_u3_cell_z{};
    uint32_t units_u3_carrier{};
    uint32_t units_u3_definition{};
    uint32_t units_u3_flags{};
    uint16_t units_u4_slot_index{};
    int16_t units_u4_cell_x{};
    int16_t units_u4_cell_z{};
    uint32_t units_u4_carrier{};
    uint32_t units_u4_definition{};
    uint32_t units_u4_flags{};
    uint16_t units_u5_slot_index{};
    int16_t units_u5_cell_x{};
    int16_t units_u5_cell_z{};
    uint32_t units_u5_carrier{};
    uint32_t units_u5_definition{};
    uint32_t units_u5_flags{};
    uint16_t units_u6_slot_index{};
    int16_t units_u6_cell_x{};
    int16_t units_u6_cell_z{};
    uint32_t units_u6_carrier{};
    uint32_t units_u6_definition{};
    uint32_t units_u6_flags{};
    uint16_t units_u7_slot_index{};
    int16_t units_u7_cell_x{};
    int16_t units_u7_cell_z{};
    uint32_t units_u7_carrier{};
    uint32_t units_u7_definition{};
    uint32_t units_u7_flags{};
    oa::test::Ref game_pool_begin{};
    oa::test::Ref game_pool_end{};
    oa::test::Ref machine_table{};
    uint32_t table_owner{};
    oa::test::Ref game_ref{};
    /// Index into link_carried_unit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LinkCarriedUnitCalled : uint8_t { link_carried_unit_calls_send };

inline const auto& link_carried_unit_cases = reference_file.cases<LinkCarriedUnitCase, 2>("link_carried_unit");
inline const auto& link_carried_unit_calls = reference_file.calls<LinkCarriedUnitCalled, 5, 1>("link_carried_unit");

// clang-format on

// clang-format off
enum DropCarriedIfClearBuffer : int8_t { drop_carried_if_clear_units, drop_carried_if_clear_game, drop_carried_if_clear_machine, drop_carried_if_clear_table };

struct DropCarriedIfClearCase {
    oa::test::Ref machine_ref{};
    uint32_t slot{};
    uint16_t units_u0_slot_index{};
    int16_t units_u0_cell_x{};
    int16_t units_u0_cell_z{};
    uint32_t units_u0_carrier{};
    uint32_t units_u0_definition{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot_index{};
    int16_t units_u1_cell_x{};
    int16_t units_u1_cell_z{};
    uint32_t units_u1_carrier{};
    uint32_t units_u1_definition{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_slot_index{};
    int16_t units_u2_cell_x{};
    int16_t units_u2_cell_z{};
    uint32_t units_u2_carrier{};
    uint32_t units_u2_definition{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_slot_index{};
    int16_t units_u3_cell_x{};
    int16_t units_u3_cell_z{};
    uint32_t units_u3_carrier{};
    uint32_t units_u3_definition{};
    uint32_t units_u3_flags{};
    uint16_t units_u4_slot_index{};
    int16_t units_u4_cell_x{};
    int16_t units_u4_cell_z{};
    uint32_t units_u4_carrier{};
    uint32_t units_u4_definition{};
    uint32_t units_u4_flags{};
    uint16_t units_u5_slot_index{};
    int16_t units_u5_cell_x{};
    int16_t units_u5_cell_z{};
    uint32_t units_u5_carrier{};
    uint32_t units_u5_definition{};
    uint32_t units_u5_flags{};
    uint16_t units_u6_slot_index{};
    int16_t units_u6_cell_x{};
    int16_t units_u6_cell_z{};
    uint32_t units_u6_carrier{};
    uint32_t units_u6_definition{};
    uint32_t units_u6_flags{};
    uint16_t units_u7_slot_index{};
    int16_t units_u7_cell_x{};
    int16_t units_u7_cell_z{};
    uint32_t units_u7_carrier{};
    uint32_t units_u7_definition{};
    uint32_t units_u7_flags{};
    oa::test::Ref game_pool_begin{};
    oa::test::Ref game_pool_end{};
    oa::test::Ref machine_table{};
    uint32_t table_owner{};
    oa::test::Ref game_ref{};
    /// Index into drop_carried_if_clear_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DropCarriedIfClearCalled : uint8_t { drop_carried_if_clear_calls_send, drop_carried_if_clear_calls_test };

inline const auto& drop_carried_if_clear_cases = reference_file.cases<DropCarriedIfClearCase, 3>("drop_carried_if_clear");
inline const auto& drop_carried_if_clear_calls = reference_file.calls<DropCarriedIfClearCalled, 5, 2>("drop_carried_if_clear");

// clang-format on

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
    // A half turn with a negative x difference is -32768, the whole word
    // 4294934528. The mirror (the x difference positive) is +32768.
    expect_heading(point(0, 0, 0), point(1, 0, lowest), 4294934528u);
    expect_heading(point(-22, 0, 14), point(-21, 0, 20876), 4294934528u);
    expect_heading(point(26, 0, 45906), point(30, 0, 145906), 4294934528u);
    expect_heading(point(-21, 0, 14), point(-22, 0, 20876), 32768u);
    // One step past that half turn is negative.
    expect_heading(point(0, 0, 0), point(5, 0, 100000), 4294934529u);
}

struct Send {
    int calls = 0;
    int order = 0;
    KingdomsUnit* child = nullptr;
    KingdomsUnit* parent = nullptr;
    int32_t piece = 0;
    int32_t mode = 0;
    int32_t flag = 0;
};

struct Move {
    int calls = 0;
    int order = 0;
    uint32_t definition = 0;
    uint16_t slot = 0;
    uint32_t cell = 0;
    int32_t select = -1;
    int32_t occupied = -1;
    int32_t result = 0;
};

struct CarryLog {
    int sequence = 0;
    Send send{};
    Move move{};
};

void record_send(
    const oa::kingdoms::sim::movement::CarryLinks& links,
    KingdomsUnit& child,
    KingdomsUnit* parent,
    int32_t piece,
    int32_t mode,
    int32_t flag
) {
    auto* log = static_cast<CarryLog*>(links.context);
    log->send.calls += 1;
    log->send.order = ++log->sequence;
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
    log->move.order = ++log->sequence;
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
        bound.carry.context = &log;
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
}

static_assert(std::is_trivially_copyable_v<KingdomsUnit>);

/// Checks that `after` is `before` with exactly the recorded byte changes applied.
template <typename Change>
void expect_recorded_bytes(
    const unsigned char* before,
    const unsigned char* after,
    std::size_t size,
    const Change* changes,
    uint32_t first,
    uint32_t count
) {
    unsigned char expected[sizeof(KingdomsUnit)];
    std::memcpy(expected, before, size);
    for (uint32_t index = first; index < first + count; ++index)
        expected[changes[index].offset] = changes[index].value;
    OA_CHECK(std::memcmp(expected, after, size) == 0);
}

template <typename Case, typename Change>
void expect_recorded_track(
    void (*routine)(KingdomsUnit&, uint16_t) noexcept, const Case& c, const Change* changes
) {
    KingdomsUnit unit{};
    unit.slot_index = c.unit_slot_index;
    unit.track_count = c.unit_track_count;
    for (int index = 0; index < 7; ++index)
        unit.track_unit[index] = c.unit_track_unit[index];
    unsigned char before[sizeof unit];
    std::memcpy(before, &unit, sizeof unit);
    routine(unit, static_cast<uint16_t>(c.slot));
    unsigned char after[sizeof unit];
    std::memcpy(after, &unit, sizeof unit);
    expect_recorded_bytes(before, after, sizeof unit, changes, c.first_change, c.change_count);
}

void check_recorded_tracks() {
    for (const auto& c : push_track_slot_cases)
        expect_recorded_track(sim_push_track_slot, c, push_track_slot_changes);
    for (const auto& c : remove_track_slot_cases)
        expect_recorded_track(sim_remove_track_slot, c, remove_track_slot_changes);
}

void check_recorded_headings() {
    for (const auto& c : heading_between_points_cases) {
        const WorldPoint from = point(c.from_point_x, c.from_point_y, c.from_point_z);
        const WorldPoint to = point(c.to_point_x, c.to_point_y, c.to_point_z);
        OA_CHECK(sim_heading_between_points(from, to) == c.result);
    }
}

/// The pool the recorded carry cases use: eight units and a base address.
struct RecordedPool {
    static constexpr uint32_t base = 0x20000;
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 8> units{};
    KingdomsUnit owner{};
    CarryLog log{};

    void
    set(int index,
        uint16_t slot_index,
        int16_t cell_x,
        int16_t cell_z,
        uint32_t carrier,
        uint32_t definition,
        uint32_t flags) {
        KingdomsUnit& unit = units[static_cast<std::size_t>(index)];
        unit.slot_index = slot_index;
        unit.cell[0] = cell_x;
        unit.cell[1] = cell_z;
        unit.carrier = carrier;
        unit.def = definition;
        unit.flags = flags;
    }

    template <typename Case>
    void load(const Case& c) {
        set(0,
            c.units_u0_slot_index,
            c.units_u0_cell_x,
            c.units_u0_cell_z,
            c.units_u0_carrier,
            c.units_u0_definition,
            c.units_u0_flags);
        set(1,
            c.units_u1_slot_index,
            c.units_u1_cell_x,
            c.units_u1_cell_z,
            c.units_u1_carrier,
            c.units_u1_definition,
            c.units_u1_flags);
        set(2,
            c.units_u2_slot_index,
            c.units_u2_cell_x,
            c.units_u2_cell_z,
            c.units_u2_carrier,
            c.units_u2_definition,
            c.units_u2_flags);
        set(3,
            c.units_u3_slot_index,
            c.units_u3_cell_x,
            c.units_u3_cell_z,
            c.units_u3_carrier,
            c.units_u3_definition,
            c.units_u3_flags);
        set(4,
            c.units_u4_slot_index,
            c.units_u4_cell_x,
            c.units_u4_cell_z,
            c.units_u4_carrier,
            c.units_u4_definition,
            c.units_u4_flags);
        set(5,
            c.units_u5_slot_index,
            c.units_u5_cell_x,
            c.units_u5_cell_z,
            c.units_u5_carrier,
            c.units_u5_definition,
            c.units_u5_flags);
        set(6,
            c.units_u6_slot_index,
            c.units_u6_cell_x,
            c.units_u6_cell_z,
            c.units_u6_carrier,
            c.units_u6_definition,
            c.units_u6_flags);
        set(7,
            c.units_u7_slot_index,
            c.units_u7_cell_x,
            c.units_u7_cell_z,
            c.units_u7_carrier,
            c.units_u7_definition,
            c.units_u7_flags);
        game->unit_array_begin = base + static_cast<uint32_t>(c.game_pool_begin.offset);
        game->unit_array_end = base + static_cast<uint32_t>(c.game_pool_end.offset);
    }

    CarryHooks hooks(int32_t footprint_result) {
        log.move.result = footprint_result;
        CarryHooks bound{};
        bound.context = &log;
        bound.carry.context = &log;
        bound.send_carry_link = record_send;
        bound.test_move_cells = record_move;
        return bound;
    }

    void live_child(int index) {
        set(index, static_cast<uint16_t>(index), 1, 2, 0, 0x11111111, static_cast<uint32_t>(alive));
    }

    [[nodiscard]] int index_of(const KingdomsUnit* unit) const {
        return static_cast<int>(unit - units.data());
    }
};

template <typename Ref>
uint32_t ref_word(const Ref& ref) {
    return static_cast<uint32_t>(ref.offset);
}

template <typename Call>
void expect_recorded_send(const RecordedPool& pool, const Call& call, uint32_t parent_word) {
    const Send& send = pool.log.send;
    OA_CHECK(send.child != nullptr);
    if (send.child == nullptr)
        return;
    OA_CHECK(
        static_cast<uint32_t>(pool.index_of(send.child)) * 0x138u == ref_word(call.arguments[0])
    );
    OA_CHECK((send.parent != nullptr) == (parent_word != 0));
    OA_CHECK(send.parent == nullptr || send.parent == &pool.owner);
    OA_CHECK(static_cast<uint32_t>(send.piece) == ref_word(call.arguments[2]));
    OA_CHECK(static_cast<uint32_t>(send.mode) == ref_word(call.arguments[3]));
    OA_CHECK(static_cast<uint32_t>(send.flag) == ref_word(call.arguments[4]));
}

void check_recorded_links() {
    for (const auto& c : link_carried_unit_cases) {
        RecordedPool pool;
        pool.load(c);
        const auto before = pool.units;
        sim_link_carried_unit(
            *pool.game,
            pool.units,
            c.table_owner != 0 ? &pool.owner : nullptr,
            c.table_owner,
            static_cast<uint16_t>(c.slot),
            c.piece,
            c.mode,
            pool.hooks(0)
        );
        OA_CHECK(std::memcmp(before.data(), pool.units.data(), sizeof before) == 0);
        OA_CHECK(pool.log.move.calls == 0);
        OA_CHECK(static_cast<uint32_t>(pool.log.send.calls) == c.call_count);
        if (c.call_count == 1 && pool.log.send.calls == 1) {
            const auto& call = link_carried_unit_calls[c.first_call];
            OA_CHECK(call.called == link_carried_unit_calls_send);
            expect_recorded_send(pool, call, ref_word(call.arguments[1]));
            OA_CHECK(ref_word(call.arguments[1]) == c.table_owner);
        }
    }
}

void check_recorded_drops() {
    for (const auto& c : drop_carried_if_clear_cases) {
        RecordedPool pool;
        pool.load(c);
        const auto before = pool.units;
        uint32_t tests = 0;
        uint32_t sends = 0;
        int32_t footprint_result = 0;
        for (uint32_t index = c.first_call; index < c.first_call + c.call_count; ++index) {
            const auto& call = drop_carried_if_clear_calls[index];
            if (call.called == drop_carried_if_clear_calls_test) {
                ++tests;
                footprint_result = static_cast<int32_t>(ref_word(call.result));
            } else {
                ++sends;
            }
        }
        sim_drop_carried_if_clear(
            *pool.game,
            pool.units,
            c.table_owner,
            static_cast<uint16_t>(c.slot),
            pool.hooks(footprint_result)
        );
        OA_CHECK(std::memcmp(before.data(), pool.units.data(), sizeof before) == 0);
        OA_CHECK(static_cast<uint32_t>(pool.log.move.calls) == tests);
        OA_CHECK(static_cast<uint32_t>(pool.log.send.calls) == sends);
        for (uint32_t index = c.first_call; index < c.first_call + c.call_count; ++index) {
            const auto& call = drop_carried_if_clear_calls[index];
            if (call.called == drop_carried_if_clear_calls_test && pool.log.move.calls == 1) {
                const Move& move = pool.log.move;
                OA_CHECK(move.definition == ref_word(call.arguments[0]));
                // The register also holds the high half of another pointer. When the
                // whole word falls inside a case buffer the record is a buffer offset
                // and the slot half is not available; the other records state it.
                if (call.arguments[1].buffer == -1)
                    OA_CHECK(move.slot == (ref_word(call.arguments[1]) & 0xffffu));
                OA_CHECK(move.cell == ref_word(call.arguments[2]));
                OA_CHECK(static_cast<uint32_t>(move.select) == ref_word(call.arguments[3]));
                OA_CHECK(static_cast<uint32_t>(move.occupied) == ref_word(call.arguments[4]));
            } else if (
                call.called == drop_carried_if_clear_calls_send && pool.log.send.calls == 1
            ) {
                expect_recorded_send(pool, call, 0);
                OA_CHECK(pool.log.send.parent == nullptr);
                OA_CHECK(pool.log.move.order < pool.log.send.order);
            }
        }
    }
}

/// A pool whose start plus the slot's offset wraps to zero: nothing is linked.
void check_wrapped_pool() {
    RecordedPool pool;
    pool.live_child(2);
    pool.game->unit_array_begin = 0u - 2 * pool_stride;
    pool.game->unit_array_end = 0xffffffffu;
    sim_link_carried_unit(*pool.game, pool.units, nullptr, 0, 2, 3, 1, pool.hooks(1));
    OA_CHECK(pool.log.send.calls == 0);
    sim_drop_carried_if_clear(*pool.game, pool.units, 0, 2, pool.hooks(1));
    OA_CHECK(pool.log.move.calls == 0);
    OA_CHECK(pool.log.send.calls == 0);

    // Wrapped to a small nonzero address, which is still below the start.
    pool.game->unit_array_begin = 5u - 2 * pool_stride;
    sim_link_carried_unit(*pool.game, pool.units, nullptr, 0, 2, 3, 1, pool.hooks(1));
    OA_CHECK(pool.log.send.calls == 0);
    sim_drop_carried_if_clear(*pool.game, pool.units, 0, 2, pool.hooks(1));
    OA_CHECK(pool.log.move.calls == 0);
    OA_CHECK(pool.log.send.calls == 0);
}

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

void call_hooks_not_reached() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 4> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 3 * pool_stride;
    units[2].flags = static_cast<uint32_t>(alive);
    units[2].slot_index = 2;
    units[2].carrier = 0x99;
    sim_link_carried_unit(*game, units, nullptr, owner_id, 2, 3, 1, CarryHooks{});
    units[2].carrier = owner_id;
    CarryHooks footprint_only{};
    footprint_only.test_move_cells = [](void*, uint32_t, uint16_t, uint32_t, int32_t, int32_t) {
        return int32_t{0};
    };
    sim_drop_carried_if_clear(*game, units, owner_id, 2, footprint_only);
}

void call_pool_edge() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 2> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 5 * pool_stride;
    units[1].flags = static_cast<uint32_t>(alive);
    sim_link_carried_unit(*game, units, nullptr, 0, 2, 1, 1, CarryHooks{});
}

void call_pool_edge_on_drop() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 2> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 5 * pool_stride;
    sim_drop_carried_if_clear(*game, units, 0, 2, CarryHooks{});
}

void call_short_pool_on_drop() {
    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsUnit, 1> units{};
    game->unit_array_begin = pool_begin;
    game->unit_array_end = pool_begin + 5 * pool_stride;
    units[0].flags = static_cast<uint32_t>(alive);
    sim_drop_carried_if_clear(*game, units, 0, 2, CarryHooks{});
}

void expect_missing_pool(const char* routine, void (*call)()) {
    char expected[96];
    std::snprintf(expected, sizeof expected, "%s: missing unit pool\n", routine);
    oa::test::expect_abort(expected, call);
}

void expect_named_end(const char* name, void (*call)()) {
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    oa::test::expect_abort(expected, call);
}

} // namespace

int main() {
    check_layout();
    check_track();
    check_headings();
    check_carry();
    check_recorded_tracks();
    check_recorded_headings();
    check_recorded_links();
    check_recorded_drops();
    check_wrapped_pool();
    expect_named_end("local_route", call_unset_send);
    expect_named_end("test_move_cells", call_unset_move);
    expect_named_end("local_route", call_unset_send_on_drop);
    oa::test::expect_return(call_hooks_not_reached);
    expect_missing_pool("sim_link_carried_unit", call_short_pool);
    expect_missing_pool("sim_drop_carried_if_clear", call_short_pool_on_drop);
    expect_missing_pool("sim_link_carried_unit", call_pool_edge);
    expect_missing_pool("sim_drop_carried_if_clear", call_pool_edge_on_drop);
    return oa::test::check_exit_status();
}
