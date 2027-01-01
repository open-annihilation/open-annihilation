// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Squad state, roster changes and navigator notifications for one seat.

#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <span>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::ai::squads;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/ai/tests/cases/squads_test.txt"
};

enum InitSquadBuffer : int8_t { init_squad_row };

struct InitSquadCase {
    oa::test::Ref target{};
    uint32_t seat{};
    int32_t index{};
    oa::test::Ref result{};
    /// Index into init_squad_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& init_squad_cases = reference_file.cases<InitSquadCase, 1>("init_squad");
inline const auto& init_squad_changes = reference_file.changes<193>("init_squad");

enum ReadFieldBuffer : int8_t { read_field_seat, read_field_table };

struct ReadFieldCase {
    oa::test::Ref player{};
    int32_t index{};
    oa::test::Ref seat_table{};
    int32_t table_first{};
    int32_t table_last{};
    int32_t result{};
};

inline const auto& read_field_cases = reference_file.cases<ReadFieldCase, 7>("read_field");

enum ReadValueBuffer : int8_t { read_value_seat, read_value_table };

struct ReadValueCase {
    oa::test::Ref player{};
    int32_t index{};
    int32_t slot{};
    oa::test::Ref seat_table{};
    int32_t table_first{};
    int32_t table_last{};
    int32_t result{};
};

inline const auto& read_value_cases = reference_file.cases<ReadValueCase, 10>("read_value");

enum WriteValueBuffer : int8_t { write_value_seat, write_value_table };

struct WriteValueCase {
    oa::test::Ref player{};
    int32_t index{};
    int32_t slot{};
    int32_t value{};
    oa::test::Ref seat_table{};
    /// Index into write_value_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& write_value_cases = reference_file.cases<WriteValueCase, 10>("write_value");
inline const auto& write_value_changes = reference_file.changes<12>("write_value");

enum SetMarkBuffer : int8_t { set_mark_seat, set_mark_table };

struct SetMarkCase {
    oa::test::Ref player{};
    int32_t index{};
    int32_t value{};
    oa::test::Ref seat_table{};
    /// Index into set_mark_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_mark_cases = reference_file.cases<SetMarkCase, 8>("set_mark");
inline const auto& set_mark_changes = reference_file.changes<16>("set_mark");

enum AssignSquadBuffer : int8_t {
    assign_squad_unit,
    assign_squad_seat,
    assign_squad_table,
    assign_squad_old,
    assign_squad_next,
    assign_squad_motion,
    assign_squad_nav,
    assign_squad_methods,
    assign_squad_game
};

struct AssignSquadCase {
    const char* name{};
    oa::test::Ref target{};
    int32_t index{};
    oa::test::Ref unit_motion{};
    oa::test::Ref unit_seat{};
    int32_t unit_index{};
    uint32_t unit_flags{};
    uint32_t seat_occupied{};
    oa::test::Ref seat_table{};
    uint8_t seat_status{};
    oa::test::Ref table_zero[3]{};
    oa::test::Ref table_old[3]{};
    oa::test::Ref table_next[3]{};
    oa::test::Ref old_units[4]{};
    uint32_t next_units[4]{};
    oa::test::Ref motion_navigator{};
    oa::test::Ref nav_methods{};
    uint8_t nav_flags{};
    uint8_t game_send{};
    oa::test::Ref match{};
    /// Index into assign_squad_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into assign_squad_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AssignSquadCalled : uint8_t {
    assign_squad_calls_notify,
    assign_squad_calls_reserve,
    assign_squad_calls_release
};

inline const auto& assign_squad_cases = reference_file.cases<AssignSquadCase, 36>("assign_squad");
inline const auto& assign_squad_changes = reference_file.changes<231>("assign_squad");
inline const auto& assign_squad_calls =
    reference_file.calls<AssignSquadCalled, 1, 21>("assign_squad");

/// Applies only the recorded changes, so the comparison covers untouched bytes too.
template <class Record>
void expect_bytes(
    const Record& before, const Record& after, int buffer, const auto& sample, const auto& changes
) {
    auto expected = before;
    auto bytes = std::as_writable_bytes(std::span(&expected, 1));
    for (const auto& change :
         std::span(changes).subspan(sample.first_change, sample.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < bytes.size());
            if (change.offset < bytes.size())
                bytes[change.offset] = static_cast<std::byte>(change.value);
        }
    }
    OA_CHECK(std::memcmp(&after, &expected, sizeof expected) == 0);
}

/// Fills the fields and padding with a nonzero pattern.
void fill_record(auto& record) {
    std::memset(static_cast<void*>(&record), 0xa5, sizeof record);
}

void check_init() {
    for (const auto& c : init_squad_cases) {
        orders::SquadState row{};
        fill_record(row);
        const auto before = row;
        OA_CHECK(c.target.buffer == init_squad_row && c.target.offset == 0);
        auto& result = sim_init_squad_record(row, c.seat, c.index);
        OA_CHECK(c.result.buffer == init_squad_row && c.result.offset == 0 && &result == &row);
        expect_bytes(before, row, init_squad_row, c, init_squad_changes);
    }
}

/// The two buffers of a command are the player and its squad table, in that order.
struct Command {
    KingdomsPlayer seat{};
    SquadTable table{};

    const KingdomsPlayer* prepare(const auto& c) {
        fill_record(table);
        seat.squads = c.seat_table.buffer == 1 ? 0x38001200u : 0u;
        return c.player.buffer == 0 ? &seat : nullptr;
    }
};

void check_values() {
    Command state{};
    for (const auto& c : write_value_cases) {
        const auto* seat = state.prepare(c);
        const auto before = state.table;
        sim_set_squad_dword(seat, c.index, c.slot, c.value, state.table);
        expect_bytes(before, state.table, write_value_table, c, write_value_changes);
    }
    for (const auto& c : read_value_cases) {
        const auto* seat = state.prepare(c);
        state.table[1].values[0] = c.table_first;
        state.table[99].values[7] = c.table_last;
        OA_CHECK(sim_squad_dword(seat, c.index, c.slot, state.table) == c.result);
    }
    for (const auto& c : read_field_cases) {
        const auto* seat = state.prepare(c);
        state.table[1].formation = c.table_first;
        state.table[99].formation = c.table_last;
        OA_CHECK(sim_squad_field(seat, c.index, state.table) == c.result);
    }
    {
        // A changed word marks the squad dirty; the same one, and a number that
        // names no squad, leave it.
        KingdomsPlayer seat{};
        seat.squads = 1;
        SquadTable table{};
        sim_set_squad_formation(&seat, 0, 1, table);
        sim_set_squad_formation(&seat, 100, 1, table);
        sim_set_squad_formation(&seat, 99, 0, table);
        OA_CHECK(table[0].formation == 0 && table[99].dirty == 0);
        sim_set_squad_formation(&seat, 99, 1, table);
        OA_CHECK(sim_squad_field(&seat, 99, table) == 1 && table[99].dirty == 1);
        OA_CHECK(table[99].occupied == 0);
    }
    for (const auto& c : set_mark_cases) {
        const auto* seat = state.prepare(c);
        const auto before = state.table;
        sim_set_squad_mark(seat, c.index, c.value, state.table);
        expect_bytes(before, state.table, set_mark_table, c, set_mark_changes);
    }
}

/// Resolves the fixture's 32-bit positions, including those in the recorded bytes.
constexpr oa_ref32 positions[] = {
    0x38001000u,
    0x38001200u,
    0x38001400u,
    0x38006100u,
    0x38006200u,
    0x38006300u,
    0x38006400u,
    0x38006600u,
    0x38006700u
};

oa_ref32 position(oa::test::Ref ref) {
    return (ref.buffer < 0 ? 0u : positions[ref.buffer]) + static_cast<uint32_t>(ref.offset);
}

void set_bounds(orders::SquadState& row, const oa::test::Ref (&bounds)[3]) {
    row.units_begin = position(bounds[0]);
    row.units_end = position(bounds[1]);
    row.units_limit = position(bounds[2]);
}

struct Notification {
    const KingdomsUnit& unit;
    movement::Navigator& path;
    oa_ref32 navigator{};
    uint32_t index{};
    unsigned count{};
};

void notify(void* context, oa_ref32 navigator) {
    auto& event = *static_cast<Notification*>(context);
    if (event.path.kind == movement::navigator_kind_waypoint_path) {
        OA_CHECK(navigator == positions[assign_squad_nav]);
        event.path.flags |= movement::path_mark_changed;
        return;
    }
    event.navigator = navigator;
    event.index = event.unit.squad_index;
    ++event.count;
}

void check_assignment() {
    for (const auto& c : assign_squad_cases) {
        std::printf("squad assignment: %s\n", c.name);
        KingdomsGame game{};
        game.send_enable = c.game_send;
        KingdomsPlayer seat{};
        seat.squads = position(c.seat_table);
        seat.occupied = c.seat_occupied;
        seat.status = c.seat_status;
        KingdomsUnit unit{};
        unit.flags = c.unit_flags;
        unit.motion = position(c.unit_motion);
        unit.seat = position(c.unit_seat);
        unit.squad_index = static_cast<uint32_t>(c.unit_index);
        movement::Motion motion{};
        motion.navigator = position(c.motion_navigator);
        OA_CHECK(c.match.buffer == assign_squad_game && c.unit_seat.buffer == assign_squad_seat);
        OA_CHECK(
            c.seat_table.buffer == assign_squad_table &&
            c.nav_methods.buffer == assign_squad_methods
        );
        SquadTable table{};
        set_bounds(table[0], c.table_zero);
        set_bounds(table[1], c.table_old);
        set_bounds(table[2], c.table_next);
        std::array<oa_ref32, 4> old{}, next{};
        for (size_t i = 0; i < 4; ++i) {
            old[i] = position(c.old_units[i]);
            next[i] = c.next_units[i];
        }
        SquadLists lists{};
        lists[0] = lists[1] = {positions[assign_squad_old], old};
        lists[2] = lists[99] = {positions[assign_squad_next], next};
        const auto before = unit;
        const auto table_before = table;
        const auto initial_old = old;
        const auto initial_next = next;
        movement::Navigator path{};
        path.kind = c.nav_methods.offset == 60 ? movement::navigator_kind_waypoint_path
                                               : movement::navigator_kind_base;
        path.flags = c.nav_flags;
        const auto path_before = path;
        Notification event{unit, path};
        sim_assign_unit_squad(
            unit,
            position(c.target),
            c.index,
            game,
            seat,
            table,
            lists,
            unit.motion ? &motion : nullptr,
            {&event, notify}
        );
        expect_bytes(path_before, path, assign_squad_nav, c, assign_squad_changes);
        expect_bytes(before, unit, assign_squad_unit, c, assign_squad_changes);
        expect_bytes(table_before, table, assign_squad_table, c, assign_squad_changes);
        expect_bytes(initial_old, old, assign_squad_old, c, assign_squad_changes);
        expect_bytes(initial_next, next, assign_squad_next, c, assign_squad_changes);

        unsigned notifications = 0;
        for (const auto& call : std::span(assign_squad_calls).subspan(c.first_call, c.call_count)) {
            OA_CHECK(call.argument_count == 1);
            switch (call.called) {
            case assign_squad_calls_notify:
                OA_CHECK(event.navigator == position(call.arguments[0]));
                OA_CHECK(event.index == unit.squad_index);
                ++notifications;
                break;
            case assign_squad_calls_reserve:
                OA_CHECK(table[c.index].units_begin == position(call.result));
                OA_CHECK(
                    table[c.index].units_limit - table[c.index].units_begin ==
                    position(call.arguments[0])
                );
                break;
            case assign_squad_calls_release:
                OA_CHECK(table_before[c.index].units_begin == position(call.arguments[0]));
                break;
            }
        }
        OA_CHECK(event.count == notifications);
    }
}

void check_bindings() {
    KingdomsGame game{};
    KingdomsPlayer seat{};
    KingdomsUnit unit{};
    unit.flags = 0x01000000u;
    SquadTable table{};
    SquadLists lists{};
    movement::Motion motion{};
    auto assign = [&](int32_t index, const movement::Motion* resolved) {
        sim_assign_unit_squad(unit, 1, index, game, seat, table, lists, resolved, {});
    };
    oa::test::expect_abort_with("squad unit list", [&] { assign(1, nullptr); });
    oa::test::expect_abort_with("squad unit list", [&] { assign(100, nullptr); });
    unit.squad_index = 100;
    oa::test::expect_abort_with("squad unit list", [&] { assign(-1, nullptr); });
    std::array<oa_ref32, 4> members{};
    lists[1] = {16, std::span(members).first(3)};
    unit.squad_index = 0;
    table[1].units_begin = 16;
    table[1].units_end = table[1].units_limit = 24;
    oa::test::expect_abort_with("squad unit list", [&] { assign(1, nullptr); });
    unit.squad_index = 1;
    table[1].units_end = 32;
    oa::test::expect_abort_with("squad unit list", [&] { assign(-1, nullptr); });
    unit.squad_index = 0;
    lists[2] = {16, members};
    game.send_enable = 1;
    seat.status = 1;
    seat.occupied = 1;
    unit.motion = 8;
    motion.navigator = 4;
    oa::test::expect_abort_with("squad unit motion", [&] { assign(2, nullptr); });
    oa::test::expect_abort_with("notify_navigator", [&] { assign(2, &motion); });
}

} // namespace

void check_squads() {
    check_init();
    check_values();
    check_assignment();
    check_bindings();
}
