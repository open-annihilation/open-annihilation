// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit values and service calls.
#include "oa/kingdoms/sim/script.hpp"

#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/sim/debris_pool.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace {

namespace script = oa::kingdoms::sim::script;
namespace values = script::values;
namespace map = oa::kingdoms::sim::map;
namespace movement = oa::kingdoms::sim::movement;
namespace orders = oa::kingdoms::sim::orders;
namespace calls = script::calls;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using script::calls::FlyingSlot;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/script/tests/cases/values_test.txt"
};

enum ReadValueBuffer : int8_t {
    read_value_machine,
    read_value_table,
    read_value_unit,
    read_value_definition,
    read_value_world,
    read_value_units,
    read_value_point
};

struct ReadValueCase {
    oa::test::Ref self{};
    int32_t selector{};
    int32_t first{};
    int32_t second{};
    int32_t third{};
    int32_t fourth{};
    uint8_t unit_activity{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint16_t unit_heading{};
    int16_t unit_health{};
    /// Bit pattern.
    uint32_t unit_remaining{};
    uint32_t definition_maximum{};
    int32_t definition_height{};
    int32_t units_x{};
    int32_t units_y{};
    int32_t units_z{};
    uint32_t units_flags{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    oa::test::Ref game{};
    int32_t result{};
    /// Index into read_value_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadValueCalled : uint8_t {
    read_value_calls_piece,
    read_value_calls_heading,
    read_value_calls_ground
};

using ReadValueCall = oa::test::Call<ReadValueCalled, 3>;

inline const auto& read_value_cases = reference_file.cases<ReadValueCase, 52>("read_value");
inline const auto& read_value_calls = reference_file.calls<ReadValueCalled, 3, 5>("read_value");

struct World {
    KingdomsUnit units[3]{};
    KingdomsUnitDef definitions[2]{};
};

/// Checks the kind and order of each GET service call before supplying its result.
struct ReadServices {
    const ReadValueCase& row;
    World& world;
    const values::ValueWorld& services;
    static inline ReadServices* active{};
    uint32_t count{};

    const ReadValueCall* next(ReadValueCalled kind) {
        OA_CHECK(count < row.call_count);
        if (count >= row.call_count)
            return nullptr;
        const auto& call = read_value_calls[row.first_call + count++];
        OA_CHECK(call.called == kind);
        return &call;
    }

    static script::calls::WorldVec
    piece(const KingdomsUnit& unit, const calls::PieceTable& table, int32_t index) noexcept {
        auto& service = *active;
        OA_CHECK(&table == &service.services.table);
        OA_CHECK(&unit == &service.world.units[0]);
        if (const auto* call = service.next(read_value_calls_piece)) {
            OA_CHECK(call->argument_count == 3);
            OA_CHECK(call->arguments[0].buffer == -2);
            OA_CHECK(call->arguments[1].buffer == read_value_unit);
            OA_CHECK(call->arguments[2].offset == static_cast<uint32_t>(index));
            OA_CHECK(call->result.buffer == read_value_point);
        }
        return {service.row.point_x, service.row.point_y, service.row.point_z};
    }

    static uint16_t heading(int32_t x, int32_t z) noexcept {
        auto& service = *active;
        const auto* call = service.next(read_value_calls_heading);
        if (!call)
            return 0;
        OA_CHECK(call->argument_count == 2);
        OA_CHECK(call->arguments[0].offset == static_cast<uint32_t>(x));
        OA_CHECK(call->arguments[1].offset == static_cast<uint32_t>(z));
        return static_cast<uint16_t>(call->result.offset);
    }

    static int32_t
    ground(const KingdomsGame& game, std::span<const map::MapPlot>, const map::CellPoint& point) {
        auto& service = *active;
        OA_CHECK(&game == service.services.grid.game);
        const auto* call = service.next(read_value_calls_ground);
        if (!call)
            return 0;
        OA_CHECK(call->argument_count == 1);
        OA_CHECK(call->arguments[0].buffer == -2);
        OA_CHECK(point.x == 196608);
        OA_CHECK(point.z == -262144);
        return static_cast<int32_t>(call->result.offset);
    }
};

/// Checks all twenty common selectors and the unused selector ranges.
void check_reads() {
    for (const auto& row : read_value_cases) {
        World world{};
        auto& unit = world.units[0];
        unit.activity = row.unit_activity;
        unit.flags = row.unit_flags;
        unit.script_bits = row.unit_bits;
        unit.heading = row.unit_heading;
        unit.health = row.unit_health;
        unit.build_remaining = std::bit_cast<float>(row.unit_remaining);
        world.definitions[1].max_damage = row.definition_maximum;
        world.definitions[1].extent_or_model = row.definition_height;
        unit.def = 1;
        auto& target = world.units[1];
        target.def = 1;
        // A live record beyond the inclusive end must never supply a position.
        world.units[2].flags = 0x01000000;
        world.units[2].pos_x = 65536;
        target.pos_x = row.units_x;
        target.pos_y = row.units_y;
        target.pos_z = row.units_z;
        target.flags = row.units_flags;
        const auto before = world;
        KingdomsGame game{};
        values::ValueWorld services{};
        services.grid = {
            .game = &game,
            .units = world.units,
            .units_end = world.units + 1,
            .definitions = world.definitions,
            .definition_count = 2
        };
        ReadServices calls{row, world, services};
        ReadServices::active = &calls;
        services.piece_world = ReadServices::piece;
        services.direction = ReadServices::heading;
        services.ground = ReadServices::ground;
        const auto result =
            values::cob_query_unit_value(services, unit, row.selector, row.first, row.second);
        ReadServices::active = nullptr;
        OA_CHECK(result == row.result);
        OA_CHECK(calls.count == row.call_count);
        OA_CHECK(std::memcmp(&before, &world, sizeof world) == 0);
    }
}

enum WriteValueBuffer : int8_t { write_value_machine, write_value_table, write_value_unit };

struct WriteValueCase {
    oa::test::Ref self{};
    int32_t selector{};
    int32_t value{};
    uint8_t unit_bits{};
    uint32_t unit_dirty{};
    uint32_t unit_flags{};
    uint16_t unit_first{};
    uint16_t unit_second{};
    uint16_t unit_third{};
    /// Index into write_value_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into write_value_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WriteValueCalled : uint8_t { write_value_calls_activity, write_value_calls_yard };

inline const auto& write_value_cases = reference_file.cases<WriteValueCase, 18>("write_value");
inline const auto& write_value_changes = reference_file.changes<23>("write_value");
inline const auto& write_value_calls = reference_file.calls<WriteValueCalled, 3, 6>("write_value");

/// Builds the complete expected record so that unrelated writes also fail the check.
template <class Record, class Change, size_t N, class Case>
Record changed(Record before, const Change (&changes)[N], const Case& row, int8_t buffer) {
    auto bytes = std::as_writable_bytes(std::span{&before, 1});
    for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < bytes.size());
            if (change.offset < bytes.size())
                bytes[change.offset] = static_cast<std::byte>(change.value);
        }
    }
    return before;
}

/// Sets up a unit with different flags in all three slots.
KingdomsUnit writing_unit(const auto& row) {
    KingdomsUnit unit{};
    unit.script_bits = row.unit_bits;
    unit.dirty_bits = row.unit_dirty;
    unit.flags = row.unit_flags;
    unit.weapons[0].flags = row.unit_first;
    unit.weapons[1].flags = row.unit_second;
    unit.weapons[2].flags = row.unit_third;
    unit.script_machine = 1;
    return unit;
}

/// Checks activity calls and the raw yard request before SET marks its owner.
/// A blocked yard leaves only the change bit for these cases.
void check_writes() {
    for (const auto& row : write_value_cases) {
        values::ValueWorld world{};
        auto unit = writing_unit(row);
        const auto expected = changed(unit, write_value_changes, row, write_value_unit);
        uint32_t count = 0;
        auto observe =
            [&](WriteValueCalled kind, const KingdomsUnit& owner, uint32_t value, uint32_t mask) {
                OA_CHECK(&owner == &unit);
                OA_CHECK(owner.dirty_bits == row.unit_dirty);
                OA_CHECK(count < row.call_count);
                if (count >= row.call_count)
                    return;
                const auto& call = write_value_calls[row.first_call + count++];
                OA_CHECK(call.called == kind);
                OA_CHECK(call.arguments[0].buffer == write_value_unit);
                if (kind == write_value_calls_activity) {
                    OA_CHECK(call.argument_count == 3);
                    OA_CHECK(call.arguments[1].offset == mask);
                    OA_CHECK(call.arguments[2].offset == value);
                } else {
                    OA_CHECK(call.argument_count == 2);
                    OA_CHECK(call.arguments[1].offset == value);
                }
            };
        world.orders.context = &observe;
        world.activity = [](KingdomsUnit& owner,
                            uint32_t mask,
                            uint32_t enabled,
                            const orders::IssueOrderHooks& hooks) {
            (*static_cast<decltype(observe)*>(hooks.context))(
                write_value_calls_activity, owner, enabled, mask
            );
        };
        world.footprint.context = &observe;
        world.clear = [](const KingdomsUnit& owner,
                         int32_t request,
                         const map::MapWorld&,
                         const map::FootprintHooks& hooks) {
            (*static_cast<decltype(observe)*>(hooks.context))(
                write_value_calls_yard, owner, static_cast<uint32_t>(request), 0
            );
            return 0;
        };
        values::cob_set_unit_value(world, unit, row.selector, row.value);
        OA_CHECK(count == row.call_count);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
    }
}

enum ReadExtraBuffer : int8_t {
    read_extra_machine,
    read_extra_table,
    read_extra_unit,
    read_extra_definition,
    read_extra_world,
    read_extra_units,
    read_extra_point,
    read_extra_motion,
    read_extra_methods
};

struct ReadExtraCase {
    oa::test::Ref self{};
    int32_t selector{};
    int32_t first{};
    int32_t second{};
    int32_t third{};
    int32_t fourth{};
    uint8_t unit_activity{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint16_t unit_heading{};
    int16_t unit_health{};
    /// Bit pattern.
    uint32_t unit_remaining{};
    oa::test::Ref unit_motion{};
    uint32_t definition_maximum{};
    int32_t definition_height{};
    int32_t world_wind{};
    uint16_t world_direction{};
    int32_t units_x{};
    int32_t units_y{};
    int32_t units_z{};
    uint32_t units_flags{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    uint16_t motion_flags{};
    oa::test::Ref game{};
    int32_t result{};
    /// Index into read_extra_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadExtraCalled : uint8_t {
    read_extra_calls_speed,
    read_extra_calls_signed_speed,
    read_extra_calls_turn,
    read_extra_calls_level,
    read_extra_calls_position,
    read_extra_calls_angle
};

inline const auto& read_extra_cases = reference_file.cases<ReadExtraCase, 38>("read_extra");
inline const auto& read_extra_calls = reference_file.calls<ReadExtraCalled, 3, 16>("read_extra");

enum WriteExtraBuffer : int8_t { write_extra_machine, write_extra_table, write_extra_unit };

struct WriteExtraCase {
    oa::test::Ref self{};
    int32_t selector{};
    int32_t value{};
    uint8_t unit_bits{};
    uint32_t unit_dirty{};
    uint32_t unit_flags{};
    uint16_t unit_first{};
    uint16_t unit_second{};
    uint16_t unit_third{};
    /// Index into write_extra_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& write_extra_cases = reference_file.cases<WriteExtraCase, 10>("write_extra");
inline const auto& write_extra_changes = reference_file.changes<20>("write_extra");

enum YardBuffer : int8_t { yard_unit };

struct YardCase {
    oa::test::Ref owner{};
    int32_t value{};
    uint32_t unit_cell{};
    uint32_t unit_extent{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    /// Index into yard_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into yard_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum YardCalled : uint8_t { yard_calls_clear, yard_calls_stamp, yard_calls_refresh };

using YardCall = oa::test::Call<YardCalled, 2>;

inline const auto& yard_cases = reference_file.cases<YardCase, 6>("yard");
inline const auto& yard_changes = reference_file.changes<9>("yard");
inline const auto& yard_calls = reference_file.calls<YardCalled, 2, 16>("yard");

enum YardSetBuffer : int8_t { yard_set_machine, yard_set_table, yard_set_unit };

struct YardSetCase {
    oa::test::Ref self{};
    int32_t selector{};
    int32_t value{};
    uint32_t unit_cell{};
    uint32_t unit_extent{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint32_t unit_dirty{};
    /// Index into yard_set_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into yard_set_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum YardSetCalled : uint8_t { yard_set_calls_clear, yard_set_calls_stamp, yard_set_calls_refresh };

using YardSetCall = oa::test::Call<YardSetCalled, 2>;

inline const auto& yard_set_cases = reference_file.cases<YardSetCase, 6>("yard_set");
inline const auto& yard_set_changes = reference_file.changes<15>("yard_set");
inline const auto& yard_set_calls = reference_file.calls<YardSetCalled, 2, 16>("yard_set");

/// Logs each call at the map boundary. Clearance uses actual occupied plots.
/// Stamping stops at its entry so the footprint flag is still visible.
struct YardRun {
    KingdomsUnit& unit;
    const KingdomsUnit& stamped;
    std::span<const YardCall> calls;
    std::span<const YardSetCall> outer;
    size_t count{};

    const YardCall* next(YardCalled kind, YardSetCalled service, uint8_t arguments) {
        OA_CHECK(count < calls.size() && count < outer.size());
        if (count >= calls.size() || count >= outer.size())
            return nullptr;
        const auto& request = outer[count];
        const auto& call = calls[count++];
        OA_CHECK(call.called == kind && request.called == service);
        OA_CHECK(call.argument_count == arguments && request.argument_count == arguments);
        if (kind != yard_calls_refresh) {
            OA_CHECK(call.arguments[0].buffer == yard_unit);
            OA_CHECK(request.arguments[0].buffer == yard_set_unit);
            OA_CHECK(call.arguments[0].offset == 0 && request.arguments[0].offset == 0);
        }
        return &call;
    }

    static int32_t clear(
        const KingdomsUnit& owner,
        int32_t value,
        const map::MapWorld& grid,
        const map::FootprintHooks& hooks
    ) {
        auto& run = *static_cast<YardRun*>(hooks.context);
        OA_CHECK(&owner == &run.unit);
        const auto result = map::map_footprint_clear_of_units(owner, value, grid, hooks);
        if (const auto* call = run.next(yard_calls_clear, yard_set_calls_clear, 2)) {
            OA_CHECK(call->arguments[1].offset == static_cast<uint32_t>(value));
            OA_CHECK(call->result.offset == result);
            const auto& request = run.outer[run.count - 1];
            OA_CHECK(request.arguments[1].offset == static_cast<uint32_t>(value));
            OA_CHECK(request.result.offset == result);
        }
        return result;
    }

    static void stamp(KingdomsUnit& owner, const map::MapWorld&, const map::FootprintHooks& hooks) {
        auto& run = *static_cast<YardRun*>(hooks.context);
        OA_CHECK(&owner == &run.unit);
        OA_CHECK(std::memcmp(&owner, &run.stamped, sizeof owner) == 0);
        run.next(yard_calls_stamp, yard_set_calls_stamp, 1);
    }

    static void refresh(void* context, uint32_t origin, uint32_t extent) {
        auto& run = *static_cast<YardRun*>(context);
        if (const auto* call = run.next(yard_calls_refresh, yard_set_calls_refresh, 2)) {
            OA_CHECK(call->arguments[0].offset == origin);
            OA_CHECK(call->arguments[1].offset == extent);
            const auto& request = run.outer[run.count - 1];
            OA_CHECK(request.arguments[0].offset == origin);
            OA_CHECK(request.arguments[1].offset == extent);
        }
    }
};

void check_yard_service() {
    KingdomsGame game{};
    game.map_tiles_x = 8;
    game.map_tiles_y = 8;
    map::MapPlot plots[64]{};
    KingdomsUnit units[2]{};
    units[1].flags = 0x01000000;
    values::ValueWorld world{};
    world.grid = {.game = &game, .plots = plots, .units = units, .units_end = units + 1};
    OA_CHECK(world.clear == map::map_footprint_clear_of_units);
    OA_CHECK(world.stamp == map::map_stamp_footprint);
    world.clear = YardRun::clear;
    world.stamp = YardRun::stamp;
    world.footprint.refresh_window = YardRun::refresh;
    world.footprint.yard_bytes = [](void*, const KingdomsUnit&) -> const uint8_t* {
        static constexpr uint8_t yard[15] = {2, 4};
        return yard;
    };
    // Only the first attempt has another live unit in the yard.
    plots[26].ground_unit = 1;
    // Pair the yard service at stamp time with the complete SET at return.
    static_assert(
        oa::test::row_count<decltype(yard_cases)> == oa::test::row_count<decltype(yard_set_cases)>
    );
    for (size_t i = 0; i < std::size(yard_cases); ++i) {
        const auto& row = yard_cases[i];
        const auto& request = yard_set_cases[i];
        OA_CHECK(request.value == row.value);
        OA_CHECK(request.unit_cell == row.unit_cell && request.unit_extent == row.unit_extent);
        OA_CHECK(request.unit_bits == row.unit_bits && request.unit_flags == row.unit_flags);
        auto& unit = units[0];
        unit.dirty_bits = request.unit_dirty;
        unit.script_bits = row.unit_bits;
        unit.flags = row.unit_flags;
        unit.cell[0] = static_cast<int16_t>(row.unit_cell);
        unit.cell[1] = static_cast<int16_t>(row.unit_cell >> 16);
        unit.footprint_x = static_cast<int16_t>(row.unit_extent);
        unit.footprint_z = static_cast<int16_t>(row.unit_extent >> 16);
        const auto stamped = changed(unit, yard_changes, row, yard_unit);
        const auto expected = changed(unit, yard_set_changes, request, yard_set_unit);
        YardRun run{
            unit,
            stamped,
            std::span{yard_calls}.subspan(row.first_call, row.call_count),
            std::span{yard_set_calls}.subspan(request.first_call, request.call_count)
        };
        world.footprint.context = &run;
        values::cob_set_unit_value(world, unit, request.selector, request.value);
        OA_CHECK(run.count == row.call_count);
        OA_CHECK(run.count == request.call_count);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
        plots[26].ground_unit = 0;
    }
}

/// Each service supplies the recorded reply only after checking the observed
/// receiver, arguments and call order. The match functions have no context slot.
struct ExtraRun {
    const ReadExtraCase& row;
    const KingdomsUnit& unit;
    const values::ValueWorld& world;
    const movement::Motion& motion;
    uint32_t count{};
    static inline ExtraRun* active{};

    int32_t observe(ReadExtraCalled kind, std::initializer_list<oa::test::Ref> args) {
        OA_CHECK(count < row.call_count);
        if (count >= row.call_count)
            return 0;
        const auto& call = read_extra_calls[row.first_call + count++];
        OA_CHECK(call.called == kind);
        OA_CHECK(call.argument_count == args.size());
        size_t i = 0;
        for (const auto& arg : args) {
            OA_CHECK(call.arguments[i].buffer == arg.buffer);
            OA_CHECK(call.arguments[i].offset == arg.offset);
            ++i;
        }
        return static_cast<int32_t>(call.result.offset);
    }

    template <ReadExtraCalled Kind>
    static int32_t percent(
        const movement::Motion& state, const KingdomsUnit& owner, const movement::UnitLinks& links
    ) {
        OA_CHECK(&state == &active->motion);
        OA_CHECK(&owner == &active->unit);
        OA_CHECK(&links == &active->world.links);
        return active->observe(Kind, {{read_extra_motion, 0}, {read_extra_unit, 0}});
    }

    static int32_t level(void* context, const KingdomsUnit& owner) {
        OA_CHECK(context == active);
        OA_CHECK(&owner == &active->unit);
        return active->observe(read_extra_calls_level, {{read_extra_unit, 0}});
    }

    template <ReadExtraCalled Kind>
    static int32_t piece(const calls::PieceTable& table, uint32_t index, uint32_t axis) noexcept {
        OA_CHECK(&table == &active->world.table);
        return active->observe(Kind, {{read_extra_machine, 0}, {-1, index}, {-1, axis}});
    }
};

void check_extra_selectors() {
    values::ValueWorld world{};
    KingdomsGame game{};
    movement::Motion motion{};
    world.grid.game = &game;
    world.links.motion = &motion;
    OA_CHECK(world.speed == movement::sim_speed_percent);
    OA_CHECK(world.signed_speed == movement::sim_signed_speed_percent);
    OA_CHECK(world.turn == movement::sim_turn_rate_percent);
    OA_CHECK(world.angle == values::cob_read_script_short);
    OA_CHECK(world.position == values::cob_read_static_var);
    world.speed = ExtraRun::percent<read_extra_calls_speed>;
    world.signed_speed = ExtraRun::percent<read_extra_calls_signed_speed>;
    world.turn = ExtraRun::percent<read_extra_calls_turn>;
    world.veteran_level = ExtraRun::level;
    world.angle = ExtraRun::piece<read_extra_calls_angle>;
    world.position = ExtraRun::piece<read_extra_calls_position>;
    for (const auto& row : read_extra_cases) {
        KingdomsUnit unit{};
        unit.heading = row.unit_heading;
        unit.flags = row.unit_flags;
        unit.motion = row.unit_motion.buffer == read_extra_motion ? 1u : 0u;
        motion.flags = row.motion_flags;
        game.wind_speed = row.world_wind;
        game.wind_dir = static_cast<int16_t>(row.world_direction);
        const auto before = unit;
        ExtraRun run{row, unit, world, motion};
        ExtraRun::active = &run;
        world.health_context = &run;
        const auto result =
            values::cob_query_unit_value(world, unit, row.selector, row.first, row.second);
        ExtraRun::active = nullptr;
        OA_CHECK(result == row.result);
        OA_CHECK(run.count == row.call_count);
        OA_CHECK(std::memcmp(&unit, &before, sizeof unit) == 0);
    }
    for (const auto& row : write_extra_cases) {
        auto unit = writing_unit(row);
        calls::PieceMachine table{};
        world.machines = {&table, 1};
        const auto expected_unit = changed(unit, write_extra_changes, row, write_extra_unit);
        const auto expected_table = changed(table, write_extra_changes, row, write_extra_table);
        values::cob_set_unit_value(world, unit, row.selector, row.value);
        OA_CHECK(std::memcmp(&unit, &expected_unit, sizeof unit) == 0);
        OA_CHECK(std::memcmp(&table, &expected_table, sizeof table) == 0);
    }
}

enum PiecePositionBuffer : int8_t { piece_position_machine, piece_position_table };

struct PiecePositionCase {
    oa::test::Ref self{};
    int32_t piece{};
    int32_t axis{};
    uint32_t table_valid{};
    uint32_t table_refresh{};
    int32_t table_x{};
    int32_t table_y{};
    int32_t table_z{};
    uint16_t table_pitch{};
    uint16_t table_heading{};
    uint16_t table_bank{};
    uint16_t table_marker{};
    uint16_t table_flags{};
    int32_t result{};
};

inline const auto& piece_position_cases =
    reference_file.cases<PiecePositionCase, 4>("piece_position");

enum PieceAngleBuffer : int8_t { piece_angle_machine, piece_angle_table };

struct PieceAngleCase {
    oa::test::Ref self{};
    int32_t piece{};
    int32_t axis{};
    uint32_t table_valid{};
    uint32_t table_refresh{};
    int32_t table_x{};
    int32_t table_y{};
    int32_t table_z{};
    uint16_t table_pitch{};
    uint16_t table_heading{};
    uint16_t table_bank{};
    uint16_t table_marker{};
    uint16_t table_flags{};
    int32_t result{};
};

inline const auto& piece_angle_cases = reference_file.cases<PieceAngleCase, 4>("piece_angle");

enum MovePieceBuffer : int8_t { move_piece_machine, move_piece_table };

struct MovePieceCase {
    oa::test::Ref self{};
    int32_t piece{};
    int32_t axis{};
    int32_t value{};
    uint32_t table_valid{};
    uint32_t table_refresh{};
    int32_t table_x{};
    int32_t table_y{};
    int32_t table_z{};
    uint16_t table_pitch{};
    uint16_t table_heading{};
    uint16_t table_bank{};
    uint16_t table_marker{};
    uint16_t table_flags{};
    /// Index into move_piece_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& move_piece_cases = reference_file.cases<MovePieceCase, 6>("move_piece");
inline const auto& move_piece_changes = reference_file.changes<41>("move_piece");

/// Two consecutive pieces follow their existing machine prefix.
struct PieceFixture {
    calls::PieceMachine machine{};
    calls::ScriptPiece pieces[2]{};
};

static_assert(sizeof(PieceFixture) == 572);

PieceFixture piece_fixture(const auto& row) {
    PieceFixture fixture{};
    fixture.machine.draw_count = row.table_valid;
    fixture.machine.transform_dirty = row.table_refresh;
    auto& piece = fixture.pieces[1];
    piece.offset = {row.table_x, row.table_y, row.table_z};
    piece.pitch = static_cast<int16_t>(row.table_pitch);
    piece.heading = static_cast<int16_t>(row.table_heading);
    piece.bank = static_cast<int16_t>(row.table_bank);
    piece.transform_stamp = row.table_marker;
    piece.flags = row.table_flags;
    return fixture;
}

void check_piece_values() {
    for (const auto& row : piece_position_cases) {
        const auto fixture = piece_fixture(row);
        OA_CHECK(
            values::cob_read_static_var(
                {fixture.pieces}, static_cast<uint32_t>(row.piece), static_cast<uint32_t>(row.axis)
            ) == row.result
        );
    }
    for (const auto& row : piece_angle_cases) {
        const auto fixture = piece_fixture(row);
        OA_CHECK(
            values::cob_read_script_short(
                {fixture.pieces}, static_cast<uint32_t>(row.piece), static_cast<uint32_t>(row.axis)
            ) == row.result
        );
    }
    for (const auto& row : move_piece_cases) {
        auto fixture = piece_fixture(row);
        const auto expected = changed(fixture, move_piece_changes, row, move_piece_table);
        values::cob_write_static_var(
            fixture.machine,
            fixture.pieces,
            static_cast<uint32_t>(row.piece),
            static_cast<uint32_t>(row.axis),
            row.value
        );
        OA_CHECK(std::memcmp(&fixture, &expected, sizeof fixture) == 0);
    }
}

/// Numbers a script can hold that name no weapon slot and no piece of a three-piece unit.
constexpr int32_t outside_three[] = {3, -1, 1 << 20};

/// A weapon slot the unit does not have changes no byte of the unit but the change bit.
void check_missing_weapon_slots() {
    for (const int32_t selector : {21, 22, 23})
        for (const int32_t slot : outside_three) {
            values::ValueWorld world{};
            const auto unit = std::make_unique<KingdomsUnit>();
            // Bits 3 and 4 are clear and bits 5 and 7 set, so each selector would change its flags.
            std::memset(static_cast<void*>(unit.get()), 0xa5, sizeof *unit);
            unit->dirty_bits = 0;
            auto expected = *unit;
            expected.dirty_bits = OA_KINGDOMS_UNIT_SCRIPT_DIRTY;
            values::cob_set_unit_value(world, *unit, selector, slot);
            const bool same = std::memcmp(unit.get(), &expected, sizeof expected) == 0;
            if (!same)
                std::printf("selector %d wrote for weapon slot %d\n", selector, slot);
            OA_CHECK(same);
        }
}

/// A piece the unit does not have reads as zero and is not moved.
void check_missing_pieces() {
    std::vector<calls::ScriptPiece> pieces(3);
    for (auto& piece : pieces)
        std::memset(static_cast<void*>(&piece), 0x5a, sizeof piece);
    const auto before = pieces;
    values::ValueWorld world{};
    world.table.pieces = pieces;
    KingdomsUnit unit{};
    for (int32_t selector = 40; selector <= 45; ++selector) {
        OA_CHECK(values::cob_query_unit_value(world, unit, selector, 2, 0) != 0);
        for (const int32_t piece : outside_three)
            OA_CHECK(values::cob_query_unit_value(world, unit, selector, piece, 0) == 0);
    }
    calls::PieceMachine machine{};
    const auto still = machine;
    for (const int32_t piece : outside_three)
        values::cob_write_static_var(machine, pieces, static_cast<uint32_t>(piece), 1, 77);
    OA_CHECK(std::memcmp(&machine, &still, sizeof machine) == 0);
    OA_CHECK(std::memcmp(pieces.data(), before.data(), 3 * sizeof before[0]) == 0);
}

void check_release_occupied() {
    namespace pool = oa::sim::debris_pool;
    FlyingSlot slots[100];
    for (int32_t index = 0; index < 100; ++index) {
        slots[index].live = false;
        slots[index].block = 0x5a5a0000u + static_cast<uint32_t>(index);
    }
    slots[0].live = true;
    slots[0].block = 11;
    slots[7].live = true;
    slots[7].block = 22;
    slots[99].live = true;
    slots[99].block = 33;

    uint32_t seen[3] = {};
    int32_t count = 0;
    pool::release_all(slots, 100, &FlyingSlot::live, [&](FlyingSlot& slot) {
        OA_CHECK(slot.live);
        OA_CHECK(count < 3);
        if (count < 3)
            seen[count] = slot.block;
        count += 1;
    });
    OA_CHECK(count == 3);
    OA_CHECK(seen[0] == 11);
    OA_CHECK(seen[1] == 22);
    OA_CHECK(seen[2] == 33);
    OA_CHECK(slots[0].live == false);
    OA_CHECK(slots[7].live == false);
    OA_CHECK(slots[99].live == false);
    OA_CHECK(slots[0].block == 11);
    OA_CHECK(slots[1].live == false);
    OA_CHECK(slots[1].block == 0x5a5a0001);
    OA_CHECK(slots[98].live == false);
    OA_CHECK(slots[98].block == 0x5a5a0062);

    FlyingSlot full[100];
    for (int32_t index = 0; index < 100; ++index) {
        full[index].live = true;
        full[index].block = static_cast<uint32_t>(index);
    }
    uint32_t order[100] = {};
    int32_t walked = 0;
    pool::release_all(full, 100, &FlyingSlot::live, [&](FlyingSlot& slot) {
        OA_CHECK(slot.live);
        OA_CHECK(walked < 100);
        if (walked < 100)
            order[walked] = slot.block;
        walked += 1;
    });
    OA_CHECK(walked == 100);
    OA_CHECK(order[0] == 0);
    OA_CHECK(order[50] == 50);
    OA_CHECK(order[99] == 99);
    OA_CHECK(full[0].live == false);
    OA_CHECK(full[99].live == false);
    std::printf("flying slots released=%d walked=%d\n", count, walked);
}

} // namespace

/// Checks the Kingdoms unit values, piece state and shutdown.
void check_values() {
    OA_CHECK(values::last_unit_value == 46);
    check_piece_values();
    check_reads();
    check_writes();
    check_extra_selectors();
    check_missing_weapon_slots();
    check_missing_pieces();
    check_yard_service();
    check_release_occupied();
}
