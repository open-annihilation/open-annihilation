// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks turns, piece queries, sea occupancy, flying pieces and required calls.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/kingdoms/sim/core/cache.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <new>
#include <span>
#include <string_view>
#include <vector>

namespace {

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::sim::script::calls::PackedPieceAngles;
using oa::kingdoms::sim::script::calls::ScriptCallHooks;
using oa::kingdoms::sim::script::calls::ScriptPiece;
using oa::kingdoms::sim::script::calls::ScriptVertex;
using oa::kingdoms::sim::script::calls::TurnStep;
using oa::kingdoms::sim::script::calls::WorldVec;
using oa::kingdoms::sim::script::calls::pack_piece_angles;
using oa::kingdoms::sim::script::calls::query_blood_point;
using oa::kingdoms::sim::script::calls::turn_direction;
using oa::kingdoms::sim::script::calls::update_sfx_occupy;

/// Apply the changed bytes to a copy of the record as it stood before the call.
template <class Record, class Case, class Change>
void apply_script_changes(Record& out, int8_t buffer, const Case& row, const Change* changes) {
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        if (change.buffer != buffer)
            continue;
        OA_CHECK(change.offset < sizeof out);
        if (change.offset < sizeof out)
            reinterpret_cast<uint8_t*>(&out)[change.offset] = change.value;
    }
}

struct Started {
    TurnStep* turn{};
    KingdomsUnit* unit{};
    int calls{};
    oa_ref32 script{};
    char name[32]{};
    int32_t value{};
    int16_t degrees_during{};
    uint32_t stored_during{};
};

int32_t record_start(
    void* context,
    oa_ref32 script,
    const char* name,
    oa_ref32 callback,
    int32_t run_now,
    int32_t argument_count,
    int32_t first,
    int32_t second,
    int32_t third,
    int32_t fourth
) {
    OA_CHECK(callback == 0);
    OA_CHECK(run_now == 1);
    OA_CHECK(argument_count == 1);
    OA_CHECK(second == 0);
    OA_CHECK(third == 0);
    OA_CHECK(fourth == 0);
    auto& started = *static_cast<Started*>(context);
    ++started.calls;
    started.script = script;
    std::snprintf(started.name, sizeof started.name, "%s", name ? name : "");
    started.value = first;
    if (started.turn != nullptr)
        started.degrees_during = started.turn->started_degrees;
    if (started.unit != nullptr)
        started.stored_during = started.unit->sfx_occupy;
    return 1;
}

void check_published() {
    using oa::kingdoms::sim::script::calls::air_occupy_code;
    using oa::kingdoms::sim::script::calls::query_weapon_name;
    using oa::kingdoms::sim::script::calls::script_piece_array_offset;
    namespace script = oa::kingdoms::sim::script;
    OA_CHECK(std::strcmp(query_weapon_name, "QueryWeapon") == 0);
    OA_CHECK(air_occupy_code == 5);
    OA_CHECK(script_piece_array_offset == 0x1cc);
    OA_CHECK(sizeof(ScriptPiece) == 0x38);
}

TurnStep fresh_turn(int16_t started) {
    TurnStep turn{};
    std::memset(turn.carried, 0x5a, sizeof turn.carried);
    turn.started_degrees = started;
    turn.clamped_step = 99;
    return turn;
}

void check_turn_case(
    const char* name,
    int16_t step,
    int32_t in_place,
    uint16_t steering,
    uint16_t turn_rate,
    uint16_t standing_rate,
    int32_t road,
    int32_t water,
    uint16_t heading,
    uint32_t flags,
    int16_t started,
    int16_t want_clamped,
    uint16_t want_heading,
    uint32_t want_flags,
    int16_t want_started,
    int want_calls,
    int32_t want_degrees
) {
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    unit.heading = heading;
    unit.flags = flags;
    unit.script = 0x11;
    definition.turn_rate = turn_rate;
    definition.turn_in_place_rate = standing_rate;
    definition.road_multiplier = road;
    definition.water_multiplier = water;
    TurnStep turn = fresh_turn(started);
    Started recorded{};
    recorded.turn = &turn;
    ScriptCallHooks hooks{};
    hooks.context = &recorded;
    hooks.start_named_script = record_start;
    turn_direction(turn, unit, definition, steering, step, in_place, hooks);
    if (turn.clamped_step != want_clamped || unit.heading != want_heading ||
        unit.flags != want_flags || turn.started_degrees != want_started ||
        recorded.calls != want_calls) {
        std::printf(
            "%s clamped %d heading %u flags %u started %d calls %d\n",
            name,
            static_cast<int>(turn.clamped_step),
            static_cast<unsigned>(unit.heading),
            static_cast<unsigned>(unit.flags),
            static_cast<int>(turn.started_degrees),
            recorded.calls
        );
    }
    OA_CHECK(turn.clamped_step == want_clamped);
    OA_CHECK(unit.heading == want_heading);
    OA_CHECK(unit.flags == want_flags);
    OA_CHECK(turn.started_degrees == want_started);
    OA_CHECK(recorded.calls == want_calls);
    OA_CHECK(std::memcmp(turn.carried, fresh_turn(0).carried, sizeof turn.carried) == 0);
    if (recorded.calls != 0) {
        OA_CHECK(recorded.script == 0x11);
        OA_CHECK(std::strcmp(recorded.name, "TurnDirection") == 0);
        OA_CHECK(recorded.value == want_degrees);
        OA_CHECK(recorded.degrees_during == started);
    }
}

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/script/tests/cases/calls_test.txt"
};

enum TurnBuffer : int8_t { turn_step, turn_unit, turn_motion, turn_def };

struct TurnCase {
    const char* name{};
    oa::test::Ref p_step{};
    oa::test::Ref p_unit{};
    int16_t request{};
    int32_t selector{};
    uint16_t motion_steering{};
    uint16_t def_rate{};
    uint16_t def_standing{};
    int32_t def_road{};
    int32_t def_water{};
    /// Index into turn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into turn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TurnCalled : uint8_t { turn_calls_start };

inline const auto& turn_cases = reference_file.cases<TurnCase, 5>("turn");
inline const auto& turn_changes = reference_file.changes<18>("turn");
inline const auto& turn_calls = reference_file.calls<TurnCalled, 9, 1>("turn");

void check_turns() {
    for (const auto& row : turn_cases) {
        TurnStep step = fresh_turn(0);
        KingdomsUnit unit{};
        apply_script_changes(step, turn_step, row, turn_changes);
        apply_script_changes(unit, turn_unit, row, turn_changes);
        const int32_t degrees =
            row.call_count == 0
                ? 0
                : static_cast<int32_t>(turn_calls[row.first_call].arguments[5].offset);
        check_turn_case(
            row.name,
            row.request,
            row.selector,
            row.motion_steering,
            row.def_rate,
            row.def_standing,
            row.def_road,
            row.def_water,
            0,
            0,
            0,
            step.clamped_step,
            unit.heading,
            unit.flags,
            step.started_degrees,
            static_cast<int>(row.call_count),
            degrees
        );
    }

    // step, in place, steering, turn rate, standing rate, road, water, heading,
    // flags, started, want clamped, heading, flags, started, calls, degrees.
    check_turn_case(
        "zero leaves the heading",
        0,
        0,
        0,
        100,
        8,
        0,
        0,
        40,
        0x01000000u,
        0,
        0,
        40,
        0x01000000u,
        0,
        0,
        0
    );
    check_turn_case(
        "zero still starts when the count was set",
        0,
        0,
        0,
        100,
        8,
        0,
        0,
        40,
        0,
        4,
        0,
        40,
        0,
        0,
        1,
        0
    );
    check_turn_case("inside the rate", 50, 0, 0, 100, 8, 0, 0, 10, 0, 0, 50, 60, 0x4000u, 0, 0, 0);
    check_turn_case("above the rate", 80, 0, 0, 30, 8, 0, 0, 10, 1u, 0, 30, 40, 0x4001u, 0, 0, 0);
    check_turn_case("below the rate", -40, 0, 0, 10, 8, 0, 0, 100, 0, 0, -10, 90, 0x4000u, 0, 0, 0);
    check_turn_case(
        "standing rate when the selector is one",
        50,
        1,
        0,
        100,
        8,
        0,
        0,
        0,
        0,
        0,
        8,
        8,
        0x4000u,
        0,
        0,
        0
    );
    check_turn_case(
        "standing rate when the selector is two",
        50,
        2,
        0,
        100,
        8,
        0,
        0,
        0,
        0,
        0,
        8,
        8,
        0x4000u,
        0,
        0,
        0
    );
    check_turn_case(
        "a stored count starts on a zero degree step",
        50,
        0,
        0,
        100,
        8,
        0,
        0,
        0,
        0,
        3,
        50,
        50,
        0x4000u,
        0,
        1,
        0
    );
    check_turn_case(
        "rate above 32767 does not limit",
        100,
        0,
        0,
        40000,
        8,
        0,
        0,
        1,
        0,
        0,
        100,
        101,
        0x4000u,
        0,
        0,
        0
    );
    check_turn_case(
        "road scale", 30, 0, 0x800, 20, 20, 32768, 131072, 0, 0, 0, 10, 10, 0x4000u, 0, 0, 0
    );
    check_turn_case(
        "water scale", 30, 0, 0x1000, 20, 20, 32768, 131072, 0, 0, 0, 30, 30, 0x4000u, 0, 0, 0
    );
    check_turn_case(
        "road wins over water",
        30,
        0,
        0x1800,
        20,
        20,
        32768,
        131072,
        0,
        0,
        0,
        10,
        10,
        0x4000u,
        0,
        0,
        0
    );
    check_turn_case(
        "truncated scale keeps the low half",
        20000,
        0,
        0x800,
        40000,
        1,
        131072,
        0,
        0,
        0,
        0,
        14464,
        14464,
        0x4000u,
        109,
        1,
        109
    );
    check_turn_case(
        "just under a whole step", 5, 0, 0x800, 2, 1, 65535, 0, 0, 0, 0, 1, 1, 0x4000u, 0, 0, 0
    );
    check_turn_case(
        "degrees of 364", 364, 0, 0, 1000, 1, 0, 0, 0, 0, -3, 364, 364, 0x4000u, 2, 1, 2
    );
    check_turn_case(
        "same sign does not start", 364, 0, 0, 1000, 1, 0, 0, 0, 0, 3, 364, 364, 0x4000u, 3, 0, 0
    );
    check_turn_case(
        "degrees of 181 stay zero", 181, 0, 0, 1000, 1, 0, 0, 7, 0, 0, 181, 188, 0x4000u, 0, 0, 0
    );
    check_turn_case("heading wraps", 1, 0, 0, 100, 1, 0, 0, 65535, 0, 0, 1, 0, 0x4000u, 0, 0, 0);
    check_turn_case(
        "a zero scale stores zero", 5, 0, 0x800, 100, 1, 0, 0, 10, 0, 0, 0, 10, 0x4000u, 0, 0, 0
    );
    check_turn_case(
        "a zero scale stores zero below",
        -5,
        0,
        0x800,
        100,
        1,
        0,
        0,
        10,
        0,
        0,
        0,
        10,
        0x4000u,
        0,
        0,
        0
    );
    check_turn_case(
        "an exact scale of one", 5, 0, 0x800, 1, 1, 65536, 0, 0, 0, 0, 1, 1, 0x4000u, 0, 0, 0
    );
    check_turn_case(
        "a negative scale leaves the step",
        50,
        0,
        0x800,
        1,
        1,
        -65536,
        0,
        0,
        0,
        0,
        50,
        50,
        0x4000u,
        0,
        0,
        0
    );
    check_turn_case(
        "a negative scale leaves a negative step",
        -40,
        0,
        0x800,
        1,
        1,
        -65536,
        0,
        0,
        0,
        0,
        -40,
        65496,
        0x4000u,
        0,
        0,
        0
    );
    check_turn_case(
        "rate 32768 keeps a step of -32768",
        -32768,
        0,
        0,
        32768,
        1,
        0,
        0,
        0,
        0,
        -180,
        -32768,
        32768,
        0x4000u,
        -180,
        0,
        0
    );
    check_turn_case(
        "rate 32767 changes -32768",
        -32768,
        0,
        0,
        32767,
        1,
        0,
        0,
        0,
        0,
        -180,
        -32767,
        32769,
        0x4000u,
        -180,
        0,
        0
    );
    check_turn_case(
        "degrees come from the request", 400, 0, 0, 30, 1, 0, 0, 0, 0, -1, 30, 30, 0x4000u, 2, 1, 2
    );
    check_turn_case(
        "degrees of 363", 363, 0, 0, 1000, 1, 0, 0, 0, 0, -3, 363, 363, 0x4000u, 1, 1, 1
    );
    check_turn_case(
        "one negative degree starts",
        -182,
        0,
        0,
        1000,
        1,
        0,
        0,
        0,
        0,
        0,
        -182,
        65354,
        0x4000u,
        -1,
        1,
        -1
    );
    check_turn_case(
        "same negative sign does not start",
        -182,
        0,
        0,
        1000,
        1,
        0,
        0,
        0,
        0,
        -1,
        -182,
        65354,
        0x4000u,
        -1,
        0,
        0
    );
}

enum AnglesBuffer : int8_t { angles_angles, angles_unit, angles_machine };

struct AnglesCase {
    oa::test::Ref p_angles{};
    oa::test::Ref p_unit{};
    int32_t piece_index{};
    uint16_t unit_bank{};
    uint16_t unit_heading{};
    uint16_t unit_pitch{};
    int16_t machine_bank{};
    int16_t machine_heading{};
    int16_t machine_pitch{};
    oa::test::Ref result{};
    /// Index into angles_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& angles_cases = reference_file.cases<AnglesCase, 1>("angles");
inline const auto& angles_changes = reference_file.changes<4>("angles");

// clang-format off
enum PassengerAnglesBuffer : int8_t { passenger_angles_angles, passenger_angles_unit, passenger_angles_machine };

struct PassengerAnglesCase {
    oa::test::Ref p_angles{};
    oa::test::Ref p_unit{};
    int32_t piece_index{};
    uint16_t unit_bank{};
    uint16_t unit_heading{};
    uint16_t unit_pitch{};
    int16_t machine_bank{};
    int16_t machine_heading{};
    int16_t machine_pitch{};
    oa::test::Ref result{};
    /// Index into passenger_angles_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& passenger_angles_cases = reference_file.cases<PassengerAnglesCase, 4>("passenger_angles");
inline const auto& passenger_angles_changes = reference_file.changes<20>("passenger_angles");

// clang-format on

void check_angles() {
    for (const auto& row : passenger_angles_cases) {
        KingdomsUnit unit{};
        unit.bank = row.unit_bank;
        unit.heading = row.unit_heading;
        unit.pitch = row.unit_pitch;
        oa::kingdoms::KingdomsModelObject model{};
        const std::array turns{row.machine_pitch, row.machine_heading, row.machine_bank};
        std::memcpy(&model.background, turns.data(), sizeof turns);
        PackedPieceAngles expected{};
        apply_script_changes(expected, passenger_angles_angles, row, passenger_angles_changes);
        PackedPieceAngles packed{};
        OA_CHECK(pack_piece_angles(packed, unit, model, {}, row.piece_index) == &packed);
        OA_CHECK(packed.bank == expected.bank);
        OA_CHECK(packed.heading == expected.heading);
        OA_CHECK(packed.pitch == expected.pitch);
    }
    for (const auto& row : angles_cases) {
        KingdomsUnit unit{};
        unit.bank = row.unit_bank;
        unit.heading = row.unit_heading;
        unit.pitch = row.unit_pitch;
        ScriptPiece pieces[2]{};
        pieces[0].bank = 9;
        pieces[0].heading = 9;
        pieces[0].pitch = 9;
        pieces[1].bank = row.machine_bank;
        pieces[1].heading = row.machine_heading;
        pieces[1].pitch = row.machine_pitch;
        PackedPieceAngles expected{};
        apply_script_changes(expected, angles_angles, row, angles_changes);
        PackedPieceAngles packed{};
        OA_CHECK(pack_piece_angles(packed, unit, {}, pieces, row.piece_index) == &packed);
        OA_CHECK(packed.bank == expected.bank);
        OA_CHECK(packed.heading == expected.heading);
        OA_CHECK(packed.pitch == expected.pitch);

        // A piece the carrier does not have turns like one at rest.
        PackedPieceAngles resting{};
        (void)pack_piece_angles(resting, unit, {}, std::array<ScriptPiece, 1>{}, 0);
        const std::vector<ScriptPiece> carrier(std::begin(pieces), std::end(pieces));
        for (const int32_t outside : {2, -2, 1 << 20}) {
            (void)pack_piece_angles(packed, unit, {}, carrier, outside);
            OA_CHECK(packed.bank == resting.bank);
            OA_CHECK(packed.heading == resting.heading);
            OA_CHECK(packed.pitch == resting.pitch);
        }
    }
}

enum BloodBuffer : int8_t {
    blood_unit,
    blood_machine,
    blood_vertices,
    blood_point,
    blood_direction
};

struct BloodCase {
    oa::test::Ref p_unit{};
    oa::test::Ref p_point{};
    oa::test::Ref p_direction{};
    int32_t unit_pos[3]{};
    int32_t vertices_first[3]{};
    int32_t vertices_second[3]{};
    uint8_t result{};
    /// Index into blood_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into blood_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BloodCalled : uint8_t { blood_calls_query, blood_calls_refresh };

inline const auto& blood_cases = reference_file.cases<BloodCase, 1>("blood");
inline const auto& blood_changes = reference_file.changes<10>("blood");
inline const auto& blood_calls = reference_file.calls<BloodCalled, 6, 2>("blood");

struct Blood {
    KingdomsUnit* unit{};
    ScriptPiece* named_piece{};
    ScriptVertex vertices[2]{};
    int32_t index{};
    int queries{};
    int refreshes{};
    int resolutions{};
};

int32_t record_query(
    void* context,
    oa_ref32 script,
    const char* name,
    int32_t* first,
    int32_t* second,
    int32_t* third,
    int32_t* fourth
) {
    auto& blood = *static_cast<Blood*>(context);
    ++blood.queries;
    OA_CHECK(script == 0x22);
    OA_CHECK(name != nullptr && std::strcmp(name, "QueryBlood") == 0);
    OA_CHECK(first != nullptr && *first == -1);
    OA_CHECK(second == nullptr);
    OA_CHECK(third == nullptr);
    OA_CHECK(fourth == nullptr);
    if (blood.index == -1 || first == nullptr)
        return 0;
    *first = blood.index;
    return 1;
}

void record_refresh(void* context, KingdomsUnit* unit) {
    auto& blood = *static_cast<Blood*>(context);
    OA_CHECK(unit == blood.unit);
    OA_CHECK(blood.queries == 1);
    ++blood.refreshes;
    blood.named_piece->vertices = 0x77;
}

const ScriptVertex* record_resolve(void* context, oa_ref32 vertices) {
    auto& blood = *static_cast<Blood*>(context);
    OA_CHECK(blood.refreshes == 1);
    OA_CHECK(vertices == 0x77);
    ++blood.resolutions;
    return blood.vertices;
}

void check_blood() {
    for (const auto& row : blood_cases) {
        KingdomsUnit unit{};
        unit.script = 0x22;
        unit.pos_x = row.unit_pos[0];
        unit.pos_y = row.unit_pos[1];
        unit.pos_z = row.unit_pos[2];
        ScriptPiece pieces[3]{};
        Blood blood{};
        blood.unit = &unit;
        blood.vertices[0] = {row.vertices_first[0], row.vertices_first[1], row.vertices_first[2]};
        blood.vertices[1] = {
            row.vertices_second[0], row.vertices_second[1], row.vertices_second[2]
        };
        ScriptCallHooks hooks{};
        hooks.context = &blood;
        hooks.query_script = record_query;
        hooks.refresh_piece_transforms = record_refresh;
        hooks.resolve_vertices = record_resolve;

        WorldVec point{};
        WorldVec direction{};
        OA_CHECK(!query_blood_point(nullptr, pieces, point, direction, hooks));
        OA_CHECK(blood.queries == 0);

        WorldVec expected_point{};
        WorldVec expected_direction{};
        apply_script_changes(expected_point, blood_point, row, blood_changes);
        apply_script_changes(expected_direction, blood_direction, row, blood_changes);
        OA_CHECK(blood_calls[row.first_call].called == blood_calls_query);
        OA_CHECK(blood_calls[row.first_call + 1].called == blood_calls_refresh);
        for (int32_t index : {1, 2}) {
            blood.index = index;
            blood.named_piece = pieces + index;
            blood.queries = 0;
            blood.refreshes = 0;
            blood.resolutions = 0;
            point = {};
            direction = {};
            OA_CHECK(
                query_blood_point(&unit, pieces, point, direction, hooks) == (row.result != 0)
            );
            OA_CHECK(blood.queries + blood.refreshes == static_cast<int>(row.call_count));
            OA_CHECK(blood.resolutions == 1);
            OA_CHECK(point.x == expected_point.x);
            OA_CHECK(point.y == expected_point.y);
            OA_CHECK(point.z == expected_point.z);
            OA_CHECK(direction.x == expected_direction.x);
            OA_CHECK(direction.y == expected_direction.y);
            OA_CHECK(direction.z == expected_direction.z);
        }

        blood.index = -1;
        blood.queries = 0;
        blood.refreshes = 0;
        blood.resolutions = 0;
        point = {};
        OA_CHECK(!query_blood_point(&unit, pieces, point, direction, hooks));
        OA_CHECK(blood.queries == 1);
        OA_CHECK(blood.refreshes == 0);
        OA_CHECK(blood.resolutions == 0);
        OA_CHECK(point.x == 0);
        OA_CHECK(point.y == 0);
        OA_CHECK(point.z == 0);
        OA_CHECK(direction.x == 10);
        OA_CHECK(direction.y == 20);
        OA_CHECK(direction.z == -3);

        // Neither a piece the unit does not have nor one without two points sprays.
        const std::vector<ScriptPiece> owned(std::begin(pieces), std::end(pieces));
        for (const int32_t outside : {3, -2, 1 << 20}) {
            blood.index = outside;
            blood.queries = 0;
            OA_CHECK(!query_blood_point(&unit, owned, point, direction, hooks));
            OA_CHECK(blood.queries == 1 && blood.refreshes == 0 && blood.resolutions == 0);
        }
        hooks.refresh_piece_transforms = [](void*, KingdomsUnit*) {};
        hooks.resolve_vertices = [](void*, oa_ref32) -> const ScriptVertex* { return nullptr; };
        blood.index = 1;
        OA_CHECK(!query_blood_point(&unit, owned, point, direction, hooks));
        OA_CHECK(point.x == 0 && point.y == 0 && point.z == 0);
    }
}

void check_occupy_case(
    const char* label,
    uint32_t flags,
    int32_t pos_y,
    uint32_t stored,
    uint8_t waterline,
    int32_t model,
    uint8_t sea,
    uint32_t want,
    int want_calls
) {
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    unit.flags = flags;
    unit.pos_y = pos_y;
    unit.sfx_occupy = stored;
    unit.script = 0x33;
    definition.waterline = waterline;
    definition.extent_or_model = model;
    Started seen{};
    seen.unit = &unit;
    ScriptCallHooks hooks{};
    hooks.context = &seen;
    hooks.start_named_script = record_start;
    update_sfx_occupy(unit, definition, sea, hooks);
    if (unit.sfx_occupy != want || seen.calls != want_calls)
        std::printf("%s code %u calls %d\n", label, unit.sfx_occupy, seen.calls);
    OA_CHECK(unit.sfx_occupy == want);
    OA_CHECK(seen.calls == want_calls);
    OA_CHECK(unit.flags == flags);
    if (seen.calls == 0)
        return;
    OA_CHECK(seen.script == 0x33);
    OA_CHECK(std::strcmp(seen.name, "setSFXoccupy") == 0);
    OA_CHECK(seen.value == static_cast<int32_t>(want));
    OA_CHECK(seen.stored_during == stored);
}

enum OccupyBuffer : int8_t { occupy_unit, occupy_def, occupy_game };

struct OccupyCase {
    const char* name{};
    oa::test::Ref p_unit{};
    uint32_t unit_flags{};
    int32_t unit_pos_y{};
    uint32_t unit_stored{};
    uint8_t def_waterline{};
    int32_t def_model{};
    uint8_t game_sea{};
    oa::test::Ref world{};
    /// Index into occupy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into occupy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OccupyCalled : uint8_t { occupy_calls_start };

inline const auto& occupy_cases = reference_file.cases<OccupyCase, 1>("occupy");
inline const auto& occupy_changes = reference_file.changes<1>("occupy");
inline const auto& occupy_calls = reference_file.calls<OccupyCalled, 9, 1>("occupy");

void check_occupy() {
    for (const auto& row : occupy_cases) {
        KingdomsUnit expected{};
        expected.sfx_occupy = row.unit_stored;
        apply_script_changes(expected, occupy_unit, row, occupy_changes);
        OA_CHECK(occupy_calls[row.first_call].arguments[5].offset == expected.sfx_occupy);
        check_occupy_case(
            row.name,
            row.unit_flags,
            row.unit_pos_y,
            row.unit_stored,
            row.def_waterline,
            row.def_model,
            row.game_sea,
            expected.sfx_occupy,
            static_cast<int>(row.call_count)
        );
    }
    check_occupy_case("above", 1, 21 * 65536, 0, 0, 0, 20, 4, 1);
    check_occupy_case("height equals sea", 1, 20 * 65536, 0, 1, 100 * 65536, 20, 1, 1);
    check_occupy_case("waterline over surface", 1, 18 * 65536, 0, 2, 5 * 65536, 20, 2, 1);
    check_occupy_case("submerged over waterline", 1, 18 * 65536, 0, 2, 0, 20, 3, 1);
    check_occupy_case("none keeps stored", 1, 10 * 65536, 7, 0, 20 * 65536, 20, 7, 0);
    check_occupy_case("five below keeps stored", 1, 15 * 65536, 6, 0, 20 * 65536, 20, 6, 0);
    check_occupy_case("four below is surface", 1, 16 * 65536, 0, 0, 20 * 65536, 20, 1, 1);
    check_occupy_case("air above is 5", 2, 100 * 65536, 0, 0, 0, 20, 5, 1);
    check_occupy_case("air below is 5", 2, 0, 1, 0, 0, 20, 5, 1);
    check_occupy_case("no layer is 0", 0, 100 * 65536, 4, 0, 0, 0, 0, 1);
    check_occupy_case("layer 3 is 0", 3, 100 * 65536, 4, 0, 0, 0, 0, 1);
    check_occupy_case("flag bits stay ground", 0x4001, 21 * 65536, 0, 0, 0, 20, 4, 1);
    check_occupy_case("same code is quiet", 1, 21 * 65536, 4, 0, 0, 20, 4, 0);
    check_occupy_case("low word of height ignored", 1, (10 * 65536) + 65535, 0, 0, 0, 20, 3, 1);
    check_occupy_case("negative height", 1, -1 * 65536, 0, 0, 0, 0, 3, 1);
    check_occupy_case(
        "waterline below sea is not first", 1, 10 * 65536, 7, 5, 15 * 65536, 20, 7, 0
    );
    check_occupy_case("unsigned waterline", 1, -180 * 65536, 9, 200, 200 * 65536, 20, 2, 1);
    check_occupy_case("unsigned sea", 1, 10 * 65536, 0, 0, 0, 200, 3, 1);
    check_occupy_case("model low word ignored", 1, 18 * 65536, 0, 0, (3 * 65536) + 65535, 20, 1, 1);

    KingdomsUnit quiet{};
    KingdomsUnitDef definition{};
    quiet.flags = 1;
    quiet.pos_y = 21 * 65536;
    quiet.sfx_occupy = 4;
    ScriptCallHooks hooks{};
    update_sfx_occupy(quiet, definition, 20, hooks);
    OA_CHECK(quiet.sfx_occupy == 4);
}

enum CountTreeBuffer : int8_t { count_tree_arena, count_tree_sums };

struct CountTreeCase {
    oa::test::Ref owner{};
    oa::test::Ref root{};
    oa::test::Ref pieces{};
    oa::test::Ref vertices{};
    int32_t arena_count0{};
    int32_t arena_count1{};
    int32_t arena_count2{};
    int32_t sums_pieces{};
    int32_t sums_vertices{};
    /// Index into count_tree_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& count_tree_cases = reference_file.cases<CountTreeCase, 1>("count_tree");
inline const auto& count_tree_changes = reference_file.changes<2>("count_tree");

enum CopyTreeBuffer : int8_t { copy_tree_arena };

struct CopyTreeCase {
    oa::test::Ref owner{};
    oa::test::Ref root{};
    oa::test::Ref pieces{};
    oa::test::Ref vertices{};
    /// Index into copy_tree_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& copy_tree_cases = reference_file.cases<CopyTreeCase, 1>("copy_tree");
inline const auto& copy_tree_changes = reference_file.changes<15>("copy_tree");

enum BoxTreeBuffer : int8_t { box_tree_arena, box_tree_bounds };

struct BoxTreeCase {
    oa::test::Ref owner{};
    oa::test::Ref root{};
    oa::test::Ref low{};
    oa::test::Ref high{};
    int32_t arena_count0{};
    int32_t arena_count1{};
    int32_t arena_count2{};
    int32_t arena_vertices[15]{};
    int32_t bounds_low[3]{};
    int32_t bounds_high[3]{};
    /// Index into box_tree_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& box_tree_cases = reference_file.cases<BoxTreeCase, 4>("box_tree");
inline const auto& box_tree_changes = reference_file.changes<50>("box_tree");

enum HideTreeBuffer : int8_t { hide_tree_arena };

struct HideTreeCase {
    oa::test::Ref owner{};
    oa::test::Ref root{};
    uint16_t arena_shown0{};
    uint16_t arena_shown1{};
    uint16_t arena_shown2{};
    /// Index into hide_tree_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& hide_tree_cases = reference_file.cases<HideTreeCase, 1>("hide_tree");
inline const auto& hide_tree_changes = reference_file.changes<3>("hide_tree");

enum FreeSlotBuffer : int8_t { free_slot_pool };

struct FreeSlotCase {
    oa::test::Ref owner{};
    uint32_t pool_first{};
    uint32_t pool_second{};
    uint32_t pool_last{};
    uint32_t pool_past{};
    int32_t result{};
};

inline const auto& free_slot_cases = reference_file.cases<FreeSlotCase, 4>("free_slot");

enum ReleaseBuffer : int8_t { release_pool, release_block, release_emitter };

struct ReleaseCase {
    oa::test::Ref owner{};
    int32_t index{};
    oa::test::Ref block_emitter{};
    /// Index into release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReleaseCalled : uint8_t { release_calls_drop, release_calls_free };

inline const auto& release_cases = reference_file.cases<ReleaseCase, 2>("release");
inline const auto& release_changes = reference_file.changes<4>("release");
inline const auto& release_calls = reference_file.calls<ReleaseCalled, 2, 5>("release");

enum FlightBuffer : int8_t {
    flight_pool,
    flight_block,
    flight_emitter,
    flight_match,
    flight_options
};

struct FlightCase {
    const char* name{};
    oa::test::Ref owner{};
    int32_t block_vy{};
    int32_t block_life{};
    uint32_t block_flags{};
    int32_t block_y{};
    oa::test::Ref block_emitter{};
    int32_t options_alternate{};
    int32_t options_disabled{};
    oa::test::Ref world{};
    /// Index into flight_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlightCalled : uint8_t {
    flight_calls_ground,
    flight_calls_effect,
    flight_calls_step,
    flight_calls_drop,
    flight_calls_free
};

inline const auto& flight_cases = reference_file.cases<FlightCase, 9>("flight");
inline const auto& flight_changes = reference_file.changes<47>("flight");
inline const auto& flight_calls = reference_file.calls<FlightCalled, 4, 25>("flight");

enum LaunchBuffer : int8_t {
    launch_pool,
    launch_request,
    launch_unit,
    launch_definition,
    launch_machine,
    launch_models,
    launch_vertices,
    launch_config,
    launch_options,
    launch_emitter,
    launch_block
};

struct LaunchCase {
    const char* name{};
    oa::test::Ref owner{};
    oa::test::Ref input{};
    uint32_t request_flags{};
    uint8_t options_blood{};
    oa::test::Ref settings{};
    /// Index into launch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into launch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LaunchCalled : uint8_t {
    launch_calls_carve,
    launch_calls_query,
    launch_calls_reserve,
    launch_calls_make,
    launch_calls_place
};

using LaunchCall = oa::test::Call<LaunchCalled, 6>;

inline const auto& launch_cases = reference_file.cases<LaunchCase, 4>("launch");
inline const auto& launch_changes = reference_file.changes<8>("launch");
inline const auto& launch_calls = reference_file.calls<LaunchCalled, 6, 9>("launch");

namespace calls = oa::kingdoms::sim::script::calls;
namespace terrain = oa::kingdoms::sim::map;
using oa::kingdoms::KingdomsGame;

/// Three source pieces. The copied order differs from the order in the unit.
struct TreeFixture {
    ScriptPiece pieces[3]{};
    calls::PieceModel models[3]{};
    ScriptVertex vertices[6]{};
    calls::PieceLinks links{
        this,
        [](void* context, oa_ref32 ref) {
            auto& tree = *static_cast<TreeFixture*>(context);
            OA_CHECK(ref == 1280 || ref == 1336 || ref == 1392);
            return &tree.pieces[(ref - 1280) / 56];
        },
        [](void* context, oa_ref32 ref) -> const calls::PieceModel* {
            auto& tree = *static_cast<TreeFixture*>(context);
            OA_CHECK(ref == 512 || ref == 552 || ref == 592);
            return &tree.models[(ref - 512) / 40];
        },
        [](void* context, oa_ref32 ref) -> const ScriptVertex* {
            auto& tree = *static_cast<TreeFixture*>(context);
            if (ref >= 1024)
                return tree.vertices + 5;
            OA_CHECK(ref == 768 || ref == 792 || ref == 804);
            return tree.vertices + (ref - 768) / 12;
        }
    };

    TreeFixture() {
        pieces[0].model = 512;
        pieces[1].model = 552;
        pieces[2].model = 592;
        pieces[0].vertices = 1024;
        pieces[1].vertices = 1048;
        pieces[2].vertices = 1060;
        pieces[0].child = 1392;
        pieces[0].sibling = 1336;
        pieces[0].flags = 32771;
        pieces[1].flags = 4661;
        pieces[2].flags = 65535;
        models[0].vertices = 768;
        models[1].vertices = 792;
        models[2].vertices = 804;
        vertices[5] = {700, 800, 900};
        counts(2, 1, 2);
    }

    void counts(int32_t first, int32_t second, int32_t third) {
        models[0].vertex_count = first;
        models[1].vertex_count = second;
        models[2].vertex_count = third;
    }
};

enum ModelPositionBuffer : int8_t { model_position_result, model_position_arena };

struct ModelPositionCase {
    oa::test::Ref out{};
    oa::test::Ref unit{};
    int32_t index{};
    oa::test::Ref arena_machine{};
    int32_t arena_count{};
    uint16_t arena_turn[3]{};
    int32_t arena_rest0[3]{};
    int32_t arena_shift0[3]{};
    int16_t arena_angles0[3]{};
    int32_t arena_rest1[3]{};
    int32_t arena_shift1[3]{};
    int16_t arena_angles1[3]{};
    int32_t arena_rest2[3]{};
    int32_t arena_shift2[3]{};
    int16_t arena_angles2[3]{};
    oa::test::Ref result{};
    /// Index into model_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& model_position_cases =
    reference_file.cases<ModelPositionCase, 10>("model_position");
inline const auto& model_position_changes = reference_file.changes<39>("model_position");

enum LevelPositionBuffer : int8_t { level_position_result, level_position_arena };

struct LevelPositionCase {
    oa::test::Ref out{};
    oa::test::Ref unit{};
    int32_t index{};
    oa::test::Ref arena_machine{};
    int32_t arena_count{};
    uint16_t arena_turn[3]{};
    int32_t arena_rest0[3]{};
    int32_t arena_shift0[3]{};
    int16_t arena_angles0[3]{};
    int32_t arena_rest1[3]{};
    int32_t arena_shift1[3]{};
    int16_t arena_angles1[3]{};
    int32_t arena_rest2[3]{};
    int32_t arena_shift2[3]{};
    int16_t arena_angles2[3]{};
    oa::test::Ref result{};
    /// Index into level_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into level_position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LevelPositionCalled : uint8_t { level_position_calls_turn };

inline const auto& level_position_cases =
    reference_file.cases<LevelPositionCase, 1>("level_position");
inline const auto& level_position_changes = reference_file.changes<10>("level_position");
inline const auto& level_position_calls =
    reference_file.calls<LevelPositionCalled, 3, 2>("level_position");

enum WorldPositionBuffer : int8_t { world_position_result, world_position_arena };

struct WorldPositionCase {
    oa::test::Ref out{};
    oa::test::Ref unit{};
    int32_t index{};
    int32_t arena_origin[3]{};
    int32_t arena_point[3]{};
    oa::test::Ref result{};
    /// Index into world_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into world_position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WorldPositionCalled : uint8_t { world_position_calls_model };

inline const auto& world_position_cases =
    reference_file.cases<WorldPositionCase, 3>("world_position");
inline const auto& world_position_changes = reference_file.changes<24>("world_position");
inline const auto& world_position_calls =
    reference_file.calls<WorldPositionCalled, 3, 3>("world_position");

enum PieceCenterBuffer : int8_t { piece_center_result, piece_center_arena };

struct PieceCenterCase {
    oa::test::Ref unit{};
    oa::test::Ref out{};
    int32_t index{};
    int32_t arena_origin[3]{};
    int32_t arena_count{};
    int32_t arena_vertices[12]{};
    /// Index into piece_center_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& piece_center_cases = reference_file.cases<PieceCenterCase, 5>("piece_center");
inline const auto& piece_center_changes = reference_file.changes<48>("piece_center");

/// The root is piece 1. Piece 0 is its child and piece 2 its grandchild.
struct PositionTree {
    KingdomsUnit unit{};
    TreeFixture tree{};
    std::array<oa_ref32, 2> parents{};
    size_t visits{};

    template <class Row>
    calls::PieceTable setup(const Row& row) {
        unit.script_machine = static_cast<oa_ref32>(row.arena_machine.offset);
        unit.bank = row.arena_turn[0];
        unit.heading = row.arena_turn[1];
        unit.pitch = row.arena_turn[2];
        auto place = [&](int i, const int32_t* rest, const int32_t* shift, const int16_t* angles) {
            tree.models[i].offset = {rest[0], rest[1], rest[2]};
            auto& piece = tree.pieces[i];
            piece.offset = {shift[0], shift[1], shift[2]};
            piece.pitch = angles[0];
            piece.heading = angles[1];
            piece.bank = angles[2];
        };
        place(0, row.arena_rest0, row.arena_shift0, row.arena_angles0);
        place(1, row.arena_rest1, row.arena_shift1, row.arena_angles1);
        place(2, row.arena_rest2, row.arena_shift2, row.arena_angles2);
        tree.pieces[0].parent = 1336;
        tree.pieces[2].parent = 1280;
        calls::PieceLinks links{};
        links.context = this;
        links.piece = [](void* context, oa_ref32 ref) {
            auto& p = *static_cast<PositionTree*>(context);
            if (p.visits < p.parents.size())
                p.parents[p.visits] = ref;
            ++p.visits;
            return p.tree.links.piece(&p.tree, ref);
        };
        links.model = [](void* context, oa_ref32 ref) {
            auto& source = static_cast<PositionTree*>(context)->tree;
            return source.links.model(&source, ref);
        };
        return {
            std::span<const ScriptPiece>(tree.pieces, static_cast<size_t>(row.arena_count)), links
        };
    }
};

template <class Row, class Change>
void check_position_result(WorldVec point, const Row& row, const Change* changes) {
    WorldVec expected{};
    apply_script_changes(expected, row.out.buffer, row, changes);
    OA_CHECK(point.x == expected.x);
    OA_CHECK(point.y == expected.y);
    OA_CHECK(point.z == expected.z);
}

void check_piece_positions() {
    for (const auto& row : model_position_cases) {
        PositionTree source;
        const auto table = source.setup(row);
        const auto* unit = row.unit.buffer < 0 ? nullptr : &source.unit;
        const auto point = calls::piece_model_position(unit, table, row.index);
        check_position_result(point, row, model_position_changes);
        if (row.index < 0 || row.index >= row.arena_count || !unit || !unit->script_machine)
            OA_CHECK(source.visits == 0);
    }
    for (const auto& row : level_position_cases) {
        PositionTree source;
        const auto table = source.setup(row);
        const auto point = calls::piece_model_position(&source.unit, table, row.index);
        check_position_result(point, row, level_position_changes);
        OA_CHECK(source.visits == row.call_count);
        OA_CHECK(source.parents[0] == 1280 && source.parents[1] == 1336);
        for (uint32_t i = 0; i < row.call_count; ++i)
            OA_CHECK(level_position_calls[row.first_call + i].called == level_position_calls_turn);
    }
    for (const auto& row : world_position_cases) {
        PositionTree source;
        const auto table = source.setup(model_position_cases[0]);
        auto& unit = source.unit;
        unit.pos_x = row.arena_origin[0];
        unit.pos_y = row.arena_origin[1];
        unit.pos_z = row.arena_origin[2];
        OA_CHECK(row.call_count == 1);
        const auto& call = world_position_calls[row.first_call];
        OA_CHECK(call.called == world_position_calls_model);
        OA_CHECK(call.arguments[1].buffer == row.unit.buffer);
        OA_CHECK(call.arguments[2].offset == static_cast<uint32_t>(row.index));
        const auto model = calls::piece_model_position(&unit, table, row.index);
        OA_CHECK(model.x == row.arena_point[0]);
        OA_CHECK(model.y == row.arena_point[1]);
        OA_CHECK(model.z == row.arena_point[2]);
        const auto point = calls::piece_world_position(unit, table, row.index);
        check_position_result(point, row, world_position_changes);
    }
    for (const auto& row : piece_center_cases) {
        TreeFixture tree;
        KingdomsUnit unit{};
        unit.script_machine = 820;
        unit.pos_x = row.arena_origin[0];
        unit.pos_y = row.arena_origin[1];
        unit.pos_z = row.arena_origin[2];
        tree.models[1].vertex_count = row.arena_count;
        tree.pieces[1].vertices = row.arena_count > 0 ? 768 : 0;
        for (int i = 0; i < 4; ++i) {
            const auto* v = row.arena_vertices + 3 * i;
            tree.vertices[i] = {v[0], v[1], v[2]};
        }
        const calls::PieceTable table{tree.pieces, tree.links};
        const auto point = calls::piece_box_center(unit, table, row.index);
        check_position_result(point, row, piece_center_changes);
        for (const int32_t outside : {static_cast<int32_t>(std::size(tree.pieces)), -1, 1 << 20}) {
            const auto missing = calls::piece_box_center(unit, table, outside);
            OA_CHECK(missing.x == unit.pos_x);
            OA_CHECK(missing.y == unit.pos_y);
            OA_CHECK(missing.z == unit.pos_z);
        }
    }
}

enum WeaponPositionBuffer : int8_t {
    weapon_position_unit,
    weapon_position_answer,
    weapon_position_point,
    weapon_position_machine,
    weapon_position_model,
    weapon_position_first,
    weapon_position_second
};

struct WeaponPositionCase {
    oa::test::Ref p_unit{};
    oa::test::Ref p_point{};
    uint32_t slot{};
    int32_t piece_index{};
    uint32_t unit_script{};
    int32_t answer_piece{};
    /// Index into weapon_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into weapon_position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WeaponPositionCalled : uint8_t { weapon_position_calls_query };

inline const auto& weapon_position_cases =
    reference_file.cases<WeaponPositionCase, 5>("weapon_position");
inline const auto& weapon_position_changes = reference_file.changes<20>("weapon_position");
inline const auto& weapon_position_calls =
    reference_file.calls<WeaponPositionCalled, 6, 3>("weapon_position");

enum SweetPositionBuffer : int8_t {
    sweet_position_unit,
    sweet_position_answer,
    sweet_position_point,
    sweet_position_machine,
    sweet_position_model,
    sweet_position_first,
    sweet_position_second
};

struct SweetPositionCase {
    oa::test::Ref p_unit{};
    oa::test::Ref p_point{};
    uint32_t unit_script{};
    int32_t answer_piece{};
    /// Index into sweet_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sweet_position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SweetPositionCalled : uint8_t { sweet_position_calls_query };

inline const auto& sweet_position_cases =
    reference_file.cases<SweetPositionCase, 2>("sweet_position");
inline const auto& sweet_position_changes = reference_file.changes<8>("sweet_position");
inline const auto& sweet_position_calls =
    reference_file.calls<SweetPositionCalled, 6, 2>("sweet_position");

enum NanoPositionBuffer : int8_t {
    nano_position_unit,
    nano_position_answer,
    nano_position_point,
    nano_position_machine,
    nano_position_model,
    nano_position_first,
    nano_position_second
};

struct NanoPositionCase {
    oa::test::Ref p_unit{};
    oa::test::Ref p_point{};
    uint32_t unit_script{};
    int32_t answer_piece{};
    /// Index into nano_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into nano_position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NanoPositionCalled : uint8_t { nano_position_calls_query };

inline const auto& nano_position_cases = reference_file.cases<NanoPositionCase, 3>("nano_position");
inline const auto& nano_position_changes = reference_file.changes<12>("nano_position");
inline const auto& nano_position_calls =
    reference_file.calls<NanoPositionCalled, 6, 3>("nano_position");

/// A script reply can replace both the selected piece and the weapon slot.
/// AimFrom's fallback must ask QueryWeapon with the original slot.
template <class Call>
struct PieceReply {
    const Call* expected{};
    uint32_t count{};
    uint32_t seen{};
    const char* first_name{};
    int32_t slot{};
    int32_t piece{};

    static int32_t
    ask(void* context,
        oa_ref32 script,
        const char* name,
        int32_t* first,
        int32_t* second,
        int32_t* third,
        int32_t* fourth) {
        auto& reply = *static_cast<PieceReply*>(context);
        const uint32_t index = reply.seen++;
        OA_CHECK(index < reply.count);
        if (index >= reply.count)
            return 0;
        const auto& call = reply.expected[index];
        const auto* args = call.arguments;
        const char* wanted = index == 0 ? reply.first_name : "QueryWeapon";
        OA_CHECK(call.argument_count == 6);
        OA_CHECK(script == args[0].offset);
        OA_CHECK(args[1].buffer == -3 && name && std::strcmp(name, wanted) == 0);
        OA_CHECK(args[2].buffer == -2 && first != nullptr);
        OA_CHECK(first == nullptr || *first == (std::strcmp(wanted, "AimFrom") == 0 ? -1 : 0));
        OA_CHECK((second != nullptr) == (args[3].buffer == -2));
        OA_CHECK(second == nullptr || (second != first && *second == reply.slot));
        OA_CHECK(third == nullptr && args[4].offset == 0);
        OA_CHECK(fourth == nullptr && args[5].offset == 0);
        if (call.result.offset == 0)
            return 0;
        if (first)
            *first = reply.piece;
        if (second)
            *second = 7;
        return 1;
    }
};

/// Supply two distinct piece offsets and two distinct transformed vertex sets.
struct QueryModel {
    KingdomsUnit unit{};
    ScriptPiece pieces[2]{};
    calls::PieceModel model{};
    ScriptVertex vertices[2]{{-21, 33, 45}, {47, 59, -67}};

    QueryModel() {
        unit.script_machine = 1;
        unit.pos_x = 100;
        unit.pos_y = 200;
        unit.pos_z = 300;
        model.vertex_count = 1;
        model.offset = {10, 20, 30};
        pieces[0].model = 1;
        pieces[0].vertices = 1;
        pieces[0].offset = {1, 2, 3};
        pieces[1].model = 1;
        pieces[1].vertices = 2;
        pieces[1].offset = {4, 5, 6};
    }

    calls::PieceTable table() {
        calls::PieceLinks links{};
        links.context = this;
        links.model = [](void* context, oa_ref32 ref) -> const calls::PieceModel* {
            OA_CHECK(ref == 1);
            return &static_cast<QueryModel*>(context)->model;
        };
        links.vertices = [](void* context, oa_ref32 ref) -> const ScriptVertex* {
            OA_CHECK(ref == 1 || ref == 2);
            return &static_cast<QueryModel*>(context)->vertices[ref == 2 ? 1 : 0];
        };
        return {pieces, links};
    }
};

template <class Row, class Call, class Run>
auto run_piece_query(
    const Row& row, const Call* expected, const char* name, uint32_t slot, Run run
) {
    PieceReply<Call> reply{
        expected + row.first_call,
        row.call_count,
        0,
        name,
        static_cast<int32_t>(slot & 0xffu),
        row.answer_piece
    };
    ScriptCallHooks hooks{};
    hooks.context = &reply;
    hooks.query_script = PieceReply<Call>::ask;
    QueryModel model;
    model.unit.script = row.unit_script;
    const auto result = run(model, hooks);
    OA_CHECK(reply.seen == row.call_count);
    return result;
}

template <class Row, class Change>
void check_query_point(WorldVec actual, const Row& row, const Change* changes) {
    WorldVec expected{};
    apply_script_changes(expected, row.p_point.buffer, row, changes);
    OA_CHECK(actual.x == expected.x);
    OA_CHECK(actual.y == expected.y);
    OA_CHECK(actual.z == expected.z);
}

void check_script_queries() {
    for (const auto& row : weapon_position_cases) {
        const auto point = run_piece_query(
            row,
            weapon_position_calls,
            "QueryWeapon",
            row.slot,
            [&](QueryModel& model, const ScriptCallHooks& hooks) {
                return calls::query_weapon_world(
                    model.unit, model.table(), row.slot, row.piece_index, hooks
                );
            }
        );
        check_query_point(point, row, weapon_position_changes);
    }
    for (const auto& row : sweet_position_cases) {
        const auto point = run_piece_query(
            row,
            sweet_position_calls,
            "SweetSpot",
            0,
            [](QueryModel& model, const ScriptCallHooks& hooks) {
                return calls::sim_query_sweet_spot(model.unit, model.table(), hooks);
            }
        );
        check_query_point(point, row, sweet_position_changes);
    }
    for (const auto& row : nano_position_cases) {
        const auto point = run_piece_query(
            row,
            nano_position_calls,
            "QueryNanoPiece",
            0,
            [](QueryModel& model, const ScriptCallHooks& hooks) {
                return calls::sim_query_nano_piece(model.unit, model.table(), hooks);
            }
        );
        check_query_point(point, row, nano_position_changes);
    }
}

void check_walks() {
    for (const auto& row : count_tree_cases) {
        TreeFixture tree;
        tree.counts(row.arena_count0, row.arena_count1, row.arena_count2);
        std::array<int32_t, 2> sums{row.sums_pieces, row.sums_vertices};
        auto expected = sums;
        apply_script_changes(expected, count_tree_sums, row, count_tree_changes);
        calls::count_piece_tree(tree.pieces[0], sums[0], sums[1], tree.links);
        OA_CHECK(sums == expected);
    }
    for (const auto& row : box_tree_cases) {
        TreeFixture tree;
        tree.counts(row.arena_count0, row.arena_count1, row.arena_count2);
        for (int i = 0; i < 5; ++i) {
            const auto* v = row.arena_vertices + 3 * i;
            tree.vertices[i] = {v[0], v[1], v[2]};
        }
        ScriptVertex box[2]{
            {row.bounds_low[0], row.bounds_low[1], row.bounds_low[2]},
            {row.bounds_high[0], row.bounds_high[1], row.bounds_high[2]}
        };
        ScriptVertex expected[]{box[0], box[1]};
        apply_script_changes(expected, box_tree_bounds, row, box_tree_changes);
        ScriptVertex mesh_box[]{box[0], box[1]};
        auto separate = tree.links;
        separate.model_vertices = tree.links.vertices;
        separate.vertices = nullptr;
        calls::expand_piece_box(tree.pieces[0], mesh_box[0], mesh_box[1], separate);
        OA_CHECK(std::memcmp(mesh_box, expected, sizeof mesh_box) == 0);
        calls::expand_piece_box(tree.pieces[0], box[0], box[1], tree.links);
        OA_CHECK(std::memcmp(box, expected, sizeof box) == 0);
    }
    for (const auto& row : copy_tree_cases) {
        TreeFixture tree;
        alignas(4) std::array<uint8_t, 256> bytes{};
        oa_ref32 node = 16;
        oa_ref32 vertex = 184;
        std::fill_n(bytes.begin() + 184, 60, uint8_t{0xa5});
        // The source and destination have the same model references.
        for (const auto offset : {16, 72, 128}) {
            const oa_ref32 model = offset == 16 ? 512u : offset == 72 ? 592u : 552u;
            std::memcpy(bytes.data() + offset, &model, 4);
        }
        auto expected = bytes;
        std::memcpy(expected.data(), &node, 4);
        std::memcpy(expected.data() + 4, &vertex, 4);
        apply_script_changes(expected, copy_tree_arena, row, copy_tree_changes);
        calls::copy_piece_tree(tree.pieces[0], bytes, node, vertex, tree.links);
        std::memcpy(bytes.data(), &node, 4);
        std::memcpy(bytes.data() + 4, &vertex, 4);
        OA_CHECK(bytes == expected);
    }
    for (const auto& row : hide_tree_cases) {
        TreeFixture tree;
        tree.pieces[0].flags = row.arena_shown0;
        tree.pieces[1].flags = row.arena_shown1;
        tree.pieces[2].flags = row.arena_shown2;
        std::array<uint8_t, 1536> expected{};
        std::memcpy(expected.data() + row.root.offset, tree.pieces, sizeof tree.pieces);
        apply_script_changes(expected, hide_tree_arena, row, hide_tree_changes);
        for (int i = 0; i < 2; ++i) {
            calls::hide_piece_tree(tree.pieces[0], tree.links);
            OA_CHECK(
                std::memcmp(expected.data() + row.root.offset, tree.pieces, sizeof tree.pieces) == 0
            );
        }
    }
}

void check_free_slots() {
    OA_CHECK(calls::flying_cache_bytes == 100000);
    OA_CHECK(calls::flying_capacity == 100);
    for (const auto& row : free_slot_cases) {
        calls::FlyingPool pool{};
        std::fill_n(pool.slots, 100, 16843009u);
        pool.slots[0] = row.pool_first;
        pool.slots[1] = row.pool_second;
        pool.slots[99] = row.pool_last;
        OA_CHECK(calls::find_flying_slot(pool) == row.result);
    }
}

/// Captures effects in order and checks the slot before each release.
struct FlightFixture {
    calls::FlyingPool pool{};
    alignas(4) std::array<uint8_t, 1024> bytes{};
    calls::FlyingStore store{pool, bytes};
    calls::FlyingBlock& block = *new (bytes.data() + 8) calls::FlyingBlock{};
    std::array<FlightCalled, 6> events{};
    int64_t arguments[6][2]{};
    size_t count{};

    void event(FlightCalled name, int64_t first = 0, int64_t second = 0) {
        OA_CHECK(pool.slots[99] == 8);
        OA_CHECK(count < events.size());
        if (count >= events.size())
            return;
        events[count] = name;
        arguments[count][0] = first;
        arguments[count][1] = second;
        ++count;
    }

    FlightFixture() {
        pool.slots[99] = 8;
        pool.capacity = 1024;
    }

    calls::FlyingHooks hooks{
        this,
        [](void* context,
           calls::FlyingPool& owner,
           const WorldVec& point,
           int32_t kind,
           int32_t delay) {
            auto& f = *static_cast<FlightFixture*>(context);
            OA_CHECK(&owner == &f.pool);
            OA_CHECK(&point == &f.block.request.position);
            OA_CHECK(f.block.request.lifetime == 1);
            f.event(flight_calls_effect, kind, static_cast<uint32_t>(delay));
        },
        nullptr,
        nullptr,
        [](void* context, oa_ref32 ref) -> uint8_t {
            auto& f = *static_cast<FlightFixture*>(context);
            OA_CHECK(ref == 77);
            OA_CHECK(f.block.request.velocity.y == -349525);
            OA_CHECK(f.block.request.position.y == 2031616);
            OA_CHECK(f.block.root.pitch == -32766);
            f.event(flight_calls_step);
            return 1;
        },
        [](void* context, oa_ref32 ref, uint8_t flags) {
            auto& f = *static_cast<FlightFixture*>(context);
            OA_CHECK(ref == 77);
            f.event(flight_calls_drop, flags);
            return ref;
        },
        [](void* context, calls::PieceSurface& surface) {
            auto& f = *static_cast<FlightFixture*>(context);
            const auto* base = reinterpret_cast<const uint8_t*>(&f.block);
            f.event(flight_calls_free, reinterpret_cast<const uint8_t*>(&surface) - base);
            surface.picture = 0;
            surface.resource = 0;
            surface.uploaded_pixels = 0;
        }
    };
};

void check_release() {
    for (const auto& row : release_cases) {
        FlightFixture f;
        f.block.machine.spray_emitter = row.block_emitter.buffer == release_emitter ? 77 : 0;
        calls::release_flying_slot(f.store, row.index, f.hooks);
        OA_CHECK(f.pool.slots[row.index] == 0);
        OA_CHECK(f.count == row.call_count);
        for (size_t i = 0; i < f.count && i < row.call_count; ++i) {
            const auto& call = release_calls[row.first_call + i];
            const bool drop = call.called == release_calls_drop;
            OA_CHECK(f.events[i] == (drop ? flight_calls_drop : flight_calls_free));
            OA_CHECK(f.arguments[i][0] == call.arguments[drop ? 1 : 0].offset);
        }
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = release_changes[row.first_change + i];
            OA_CHECK(reinterpret_cast<const uint8_t*>(&f.pool)[change.offset] == change.value);
        }
    }
}

void check_flight() {
    KingdomsGame game{};
    game.map_tiles_x = 1;
    game.map_tiles_y = 1;
    game.gravity = 21845;
    game.sea_level = 20;
    terrain::MapPlot plots[1]{};
    plots[0].high_height = 31;
    plots[0].low_height = 29;
    for (const auto& row : flight_cases) {
        FlightFixture f;
        auto& b = f.block;
        b.request.spin_rate[0] = 65548;
        b.request.spin_rate[1] = 4;
        b.request.spin_rate[2] = -9;
        b.request.velocity = {-5, row.block_vy, 12};
        b.request.position = {7, row.block_y, 19};
        b.request.lifetime = row.block_life;
        b.request.piece = 548;
        b.request.flags = row.block_flags;
        b.root.pitch = 32766;
        b.root.heading = -32765;
        b.root.bank = -8;
        b.machine.spray_emitter = row.block_emitter.buffer == flight_emitter ? 77 : 0;
        auto expected = b;
        apply_script_changes(expected, flight_block, row, flight_changes);
        --b.request.lifetime;
        --expected.request.lifetime;
        calls::tick_flying_pieces(
            f.store, game, plots, row.options_alternate, row.options_disabled, f.hooks
        );
        OA_CHECK(std::memcmp(&b, &expected, sizeof b) == 0);
        bool released = false;
        size_t at = 0;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = flight_calls[row.first_call + i];
            if (call.called == flight_calls_ground) {
                OA_CHECK(
                    terrain::map_average_cell_bytes(game, plots, {7, row.block_y, 19}) ==
                    call.result.offset
                );
                continue;
            }
            OA_CHECK(at < f.count);
            if (at >= f.count)
                break;
            OA_CHECK(f.events[at] == call.called);
            if (call.called == flight_calls_effect) {
                OA_CHECK(f.arguments[at][0] == call.arguments[2].offset);
                OA_CHECK(f.arguments[at][1] == call.arguments[3].offset);
            } else if (call.called == flight_calls_drop) {
                OA_CHECK(f.arguments[at][0] == call.arguments[1].offset);
            } else if (call.called == flight_calls_free) {
                OA_CHECK(f.arguments[at][0] == call.arguments[0].offset);
                released = true;
            }
            ++at;
        }
        OA_CHECK(at == f.count);
        OA_CHECK(f.pool.slots[99] == (released ? 0u : 8u));
    }
}

struct LaunchFixture {
    calls::FlyingPool pool{};
    alignas(4) std::array<uint8_t, 1024> bytes{};
    calls::FlyingStore store{pool, bytes};
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    calls::PieceMachine machine{};
    TreeFixture tree{};
    calls::FlyingRequest request{};
    const LaunchCase& row;
    uint32_t at{1};

    explicit LaunchFixture(const LaunchCase& input) : row(input) {
        const auto& carve = launch_calls[row.first_call];
        OA_CHECK(carve.called == launch_calls_carve);
        pool.capacity = carve.result.offset ? 1024 : 695;
        pool.slots[0] = 15;
        bytes.fill(0xa5);
        new (bytes.data()) oa::kingdoms::sim::core::cache::CacheBlock{0, pool.capacity};
        request.unit = 31;
        request.piece_index = 1;
        request.spin_rate[0] = 13;
        request.spin_rate[1] = -11;
        request.spin_rate[2] = 7;
        request.velocity = {21, 34, -17};
        request.lifetime = 55;
        request.carried = 519;
        request.flags = row.request_flags;
        unit.def = 37;
        unit.script = 34;
        unit.pos_x = 100;
        unit.pos_y = 200;
        unit.pos_z = 300;
        unit.seat_byte = 215;
        definition.side = 512;
        definition.blood_1 = 42;
        definition.blood_2 = 51;
        definition.blood_3 = 63;
        machine.draw_count = 19;
        tree.pieces[0] = {};
        tree.pieces[0].model = 592;
        tree.pieces[0].flags = 3;
        tree.pieces[0].vertices = 804;
        auto& root = tree.pieces[1];
        root.model = 512;
        root.offset = {27, 35, 19};
        root.pitch = 14;
        root.heading = 26;
        root.bank = 37;
        root.vertices = 1024;
        root.flags = 257;
        root.parent = 4;
        root.sibling = 1280;
        root.child = 1392;
        auto& child = tree.pieces[2];
        child.model = 552;
        child.offset = {-23, 4, 9};
        child.vertices = 792;
        child.flags = 7;
        child.parent = 1336;
        tree.models[0].offset = {-7, 15, 30};
        tree.counts(2, 1, 1);
        tree.vertices[0] = {5, 4, 7};
        tree.vertices[1] = {8, 3, 1};
        tree.vertices[2] = {-17, 22, 19};
        tree.vertices[3] = {12, 47, -31};
        tree.vertices[5] = {6, -12, 11};
    }

    const LaunchCall& next(LaunchCalled name) {
        OA_CHECK(at < row.call_count);
        const auto& call = launch_calls[row.first_call + (at < row.call_count ? at : 0)];
        ++at;
        OA_CHECK(call.called == name);
        OA_CHECK(pool.slots[1] == 8);
        OA_CHECK(machine.draw_count == 19);
        OA_CHECK(tree.pieces[1].flags == 257);
        OA_CHECK(tree.pieces[2].flags == 7);
        return call;
    }

    ScriptCallHooks scripts{
        this,
        nullptr,
        [](void* context,
           oa_ref32 script,
           const char* name,
           int32_t* first,
           int32_t* second,
           int32_t* third,
           int32_t* fourth) {
            auto& f = *static_cast<LaunchFixture*>(context);
            const auto& call = f.next(launch_calls_query);
            OA_CHECK(script == call.arguments[0].offset);
            OA_CHECK(name && std::strcmp(name, "QueryBlood") == 0);
            OA_CHECK(first && *first == -1);
            OA_CHECK(!second && !third && !fourth);
            if (call.result.offset && first)
                *first = -2;
            return static_cast<int32_t>(call.result.offset);
        }
    };
    calls::FlyingHooks hooks{
        this,
        nullptr,
        [](void* context, uint32_t count, const KingdomsUnitDef& def, uint32_t colours)
            -> oa_ref32 {
            auto& f = *static_cast<LaunchFixture*>(context);
            OA_CHECK(f.next(launch_calls_reserve).arguments[0].offset == 44);
            const auto& call = f.next(launch_calls_make);
            OA_CHECK(count == call.arguments[1].offset);
            OA_CHECK(&def == &f.definition);
            OA_CHECK(def.blood_1 == 42 && def.blood_2 == 51 && def.blood_3 == 63);
            OA_CHECK(colours == call.arguments[3].offset);
            return 77;
        },
        [](void* context, oa_ref32 emitter, uint32_t count, const WorldVec& pos) {
            auto& f = *static_cast<LaunchFixture*>(context);
            const auto& call = f.next(launch_calls_place);
            OA_CHECK(emitter == 77);
            OA_CHECK(count == call.arguments[1].offset);
            OA_CHECK(pos.x == 100 && pos.y == 200 && pos.z == 300);
            OA_CHECK(
                reinterpret_cast<const calls::FlyingBlock*>(f.bytes.data() + 8)
                    ->machine.spray_emitter == 77
            );
        }
    };

    void launch() {
        calls::launch_flying_piece(
            store,
            request,
            unit,
            definition,
            machine,
            tree.pieces,
            row.options_blood,
            tree.links,
            scripts,
            hooks
        );
    }
};

enum ReuseBuffer : int8_t {
    reuse_pool,
    reuse_request,
    reuse_unit,
    reuse_definition,
    reuse_machine,
    reuse_models,
    reuse_vertices,
    reuse_config,
    reuse_options,
    reuse_emitter,
    reuse_block
};

struct ReuseCase {
    const char* name{};
    oa::test::Ref owner{};
    oa::test::Ref input{};
    uint32_t request_flags{};
    uint8_t options_blood{};
    oa::test::Ref settings{};
    /// Index into reuse_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& reuse_cases = reference_file.cases<ReuseCase, 2>("reuse");
inline const auto& reuse_changes = reference_file.changes<4>("reuse");

/// Exercise cache eviction with a live owner other than the newly selected slot.
void check_reuse() {
    using oa::kingdoms::sim::core::cache::CacheBlock;
    for (const auto& row : reuse_cases) {
        LaunchFixture f(launch_cases[1]);
        f.request.flags = row.request_flags;
        f.pool.slots[0] = 0;
        f.pool.slots[1] = 8;
        const bool exact = std::string_view(row.name) == "exact";
        f.pool.storage = 11837;
        f.pool.cursor = 11837;
        f.pool.capacity = exact ? 628 : 1024;
        f.store.bytes = f.store.bytes.first(static_cast<size_t>(f.pool.capacity));
        new (f.bytes.data()) CacheBlock{2, f.pool.capacity};
        std::array<uint8_t, 628> expected{};
        std::memcpy(expected.data(), &f.machine, 460);
        std::memcpy(expected.data() + 460, f.tree.pieces, 168);
        apply_script_changes(expected, reuse_machine, row, reuse_changes);
        calls::launch_flying_piece(
            f.store,
            f.request,
            f.unit,
            f.definition,
            f.machine,
            f.tree.pieces,
            row.options_blood,
            f.tree.links,
            {},
            {}
        );
        OA_CHECK(f.pool.slots[0] == 8);
        OA_CHECK(f.pool.slots[1] == 0);
        OA_CHECK(f.pool.cursor - 11837 == (exact ? 0 : 628));
        const auto& header = *reinterpret_cast<const CacheBlock*>(f.bytes.data());
        OA_CHECK(header.owner == 1);
        OA_CHECK(header.bytes == 628);
        if (!exact) {
            const auto& left = *reinterpret_cast<const CacheBlock*>(f.bytes.data() + 628);
            OA_CHECK(left.owner == 0);
            OA_CHECK(left.bytes == 396);
        }
        OA_CHECK(std::memcmp(expected.data(), &f.machine, 460) == 0);
        OA_CHECK(std::memcmp(expected.data() + 460, f.tree.pieces, 168) == 0);
    }
}

void check_launch() {
    for (const auto& row : launch_cases) {
        LaunchFixture f(row);
        std::array<uint8_t, 628> expected{};
        std::memcpy(expected.data(), &f.machine, 460);
        std::memcpy(expected.data() + 460, f.tree.pieces, 168);
        apply_script_changes(expected, launch_machine, row, launch_changes);
        const auto before = f.bytes;
        f.launch();
        OA_CHECK(f.at == row.call_count);
        OA_CHECK(f.pool.slots[0] == 15);
        OA_CHECK(std::memcmp(expected.data(), &f.machine, 460) == 0);
        OA_CHECK(std::memcmp(expected.data() + 460, f.tree.pieces, 168) == 0);
        const auto& carve = launch_calls[row.first_call];
        if (!carve.result.offset) {
            OA_CHECK(f.pool.slots[1] == 0);
            OA_CHECK(f.pool.cursor == 0);
            OA_CHECK(f.bytes == before);
            continue;
        }
        OA_CHECK(f.pool.slots[1] == 8);
        OA_CHECK(f.pool.cursor == carve.arguments[2].offset + 8);
        const auto& prefix =
            *reinterpret_cast<const oa::kingdoms::sim::core::cache::CacheBlock*>(f.bytes.data());
        OA_CHECK(prefix.owner == 2);
        OA_CHECK(prefix.bytes == carve.arguments[2].offset + 8);
        const auto& block = *reinterpret_cast<const calls::FlyingBlock*>(f.bytes.data() + 8);
        const bool tree = std::string_view(row.name) != "single";
        calls::FlyingBlock want{};
        want.request = f.request;
        want.request.lifetime = 55;
        want.request.position = {100, 200, 300};
        want.request.centre = {-2, 17, -6};
        want.request.definition = 37;
        want.request.seat = 215;
        want.request.piece = 548;
        want.machine.piece_count = tree ? 2 : 1;
        want.machine.transform_dirty = 1;
        want.machine.no_shadow = 1;
        want.machine.root_piece = 548;
        want.machine.palette_slot = 680;
        want.machine.spray_emitter = std::string_view(row.name) == "tree" ? 77 : 0;
        want.root.model = 512;
        want.root.offset = {34, 20, -11};
        want.root.pitch = 14;
        want.root.heading = 26;
        want.root.bank = 37;
        want.root.centre = {-2, 17, -6};
        want.root.flags = 257;
        want.root.child = tree ? 604 : 0;
        want.root.vertices = tree ? 660 : 604;
        OA_CHECK(std::memcmp(&block, &want, sizeof want) == 0);
        if (tree) {
            ScriptPiece child{};
            child.model = 552;
            child.offset = {-23, 4, 9};
            child.flags = 7;
            child.parent = 548;
            child.vertices = 684;
            OA_CHECK(std::memcmp(f.bytes.data() + 604, &child, sizeof child) == 0);
        }
        OA_CHECK(
            std::all_of(
                f.bytes.begin() + want.root.vertices,
                f.bytes.begin() + (tree ? 696 : 628),
                [](uint8_t value) { return value == 0xa5; }
            )
        );
    }
    LaunchFixture full(launch_cases[0]);
    std::fill_n(full.pool.slots, 100, 15u);
    const auto before = full.bytes;
    full.launch();
    OA_CHECK(full.bytes == before);
    OA_CHECK(full.machine.draw_count == 19);
    OA_CHECK(full.tree.pieces[1].flags == 257);
    OA_CHECK(full.at == 1);
}

void abort_turn() {
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    definition.turn_rate = 1000;
    TurnStep turn{};
    turn.started_degrees = -3;
    ScriptCallHooks hooks{};
    turn_direction(turn, unit, definition, 0, 364, 0, hooks);
}

void abort_query() {
    KingdomsUnit unit{};
    WorldVec point{};
    WorldVec direction{};
    ScriptCallHooks hooks{};
    (void)query_blood_point(&unit, {}, point, direction, hooks);
}

void abort_refresh() {
    KingdomsUnit unit{};
    const ScriptPiece piece{};
    WorldVec point{};
    WorldVec direction{};
    ScriptCallHooks hooks{};
    hooks.query_script =
        [](void*, oa_ref32, const char*, int32_t* first, int32_t*, int32_t*, int32_t*) {
            *first = 0;
            return int32_t{1};
        };
    (void)query_blood_point(&unit, {&piece, 1}, point, direction, hooks);
}

void abort_vertices() {
    KingdomsUnit unit{};
    unit.script = 0x22;
    ScriptPiece piece{};
    Blood blood{};
    blood.unit = &unit;
    blood.named_piece = &piece;
    WorldVec point{};
    WorldVec direction{};
    ScriptCallHooks hooks{};
    hooks.context = &blood;
    hooks.query_script = record_query;
    hooks.refresh_piece_transforms = record_refresh;
    (void)query_blood_point(&unit, {&piece, 1}, point, direction, hooks);
}

void abort_occupy() {
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    unit.flags = 1;
    unit.pos_y = 21 * 65536;
    unit.sfx_occupy = 0;
    ScriptCallHooks hooks{};
    update_sfx_occupy(unit, definition, 20, hooks);
}

} // namespace

void check_machine();
void check_values();
void check_program();
void exhaust_owner_title();
void check_pieces();
void check_wind();

int main() {
    check_published();
    check_turns();
    check_angles();
    check_piece_positions();
    check_script_queries();
    check_blood();
    check_occupy();
    check_walks();
    check_free_slots();
    check_release();
    check_flight();
    check_launch();
    check_reuse();
    check_machine();
    check_values();
    check_program();
    check_pieces();
    check_wind();
    oa::test::expect_not_implemented("script_machine", [] {
        namespace script = oa::kingdoms::sim::script;
        script::calls::PieceMachine machines[2]{};
        script::values::ValueWorld world{};
        world.machines = {machines, 1};
        KingdomsUnit unit{};
        unit.script_machine = 2;
        script::values::cob_set_unit_value(world, unit, 31, 0);
    });
    oa::test::expect_not_implemented("veteran_level", [] {
        KingdomsUnit unit{};
        (void)oa::kingdoms::sim::script::values::cob_query_unit_value({}, unit, 32, 0, 0);
    });
    oa::test::expect_abort("script owner title storage exhausted\n", exhaust_owner_title);
    oa::test::expect_not_implemented("start_named_script", abort_turn);
    oa::test::expect_not_implemented("query_script", abort_query);
    oa::test::expect_not_implemented("refresh_piece_transforms", abort_refresh);
    oa::test::expect_not_implemented("resolve_vertices", abort_vertices);
    oa::test::expect_not_implemented("start_named_script", abort_occupy);
    oa::test::expect_not_implemented("make_emitter", [] {
        LaunchFixture f(launch_cases[0]);
        f.hooks.make_emitter = nullptr;
        f.launch();
    });
    oa::test::expect_not_implemented("place_emitter", [] {
        LaunchFixture f(launch_cases[0]);
        f.hooks.place_emitter = nullptr;
        f.launch();
    });
    oa::test::expect_not_implemented("drop_emitter", [] {
        FlightFixture f;
        f.block.machine.spray_emitter = 77;
        calls::release_flying_slot(f.store, 99, {});
    });
    oa::test::expect_not_implemented("free_surface", [] {
        FlightFixture f;
        calls::release_flying_slot(f.store, 99, {});
    });
    oa::test::expect_not_implemented("effect", [] {
        FlightFixture f;
        f.block.request.piece = 548;
        f.block.request.lifetime = 2;
        f.block.request.flags = 16;
        calls::tick_flying_pieces(f.store, KingdomsGame{}, {}, 0, 0, {});
    });
    oa::test::expect_not_implemented("step_emitter", [] {
        FlightFixture f;
        f.block.request.piece = 548;
        f.block.request.lifetime = 2;
        f.block.request.position.y = 2031616;
        f.block.machine.spray_emitter = 77;
        calls::tick_flying_pieces(f.store, KingdomsGame{}, {}, 0, 0, {});
    });
    return oa::test::check_exit_status();
}
