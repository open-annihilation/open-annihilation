// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks turns, piece queries, sea occupancy, flying pieces and required calls.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/kingdoms/sim/core/cache.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/test/check.hpp"
#include "expected_stop.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <new>
#include <span>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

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
    using oa::kingdoms::sim::script::calls::aim_from_name;
    using oa::kingdoms::sim::script::calls::air_occupy_code;
    using oa::kingdoms::sim::script::calls::query_weapon_name;
    using oa::kingdoms::sim::script::calls::script_piece_array_offset;
    namespace script = oa::kingdoms::sim::script;
    const auto names = script::not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(script::calls::not_implemented_routines().empty());
    OA_CHECK(std::ranges::equal(names, script::pieces::not_implemented_routines()));
    OA_CHECK(std::strcmp(query_weapon_name, "QueryWeapon") == 0);
    OA_CHECK(std::strcmp(aim_from_name, "AimFrom") == 0);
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

// Reference cases, generated: set hgvhpkyskv, 5 cases. Do not edit by hand.
enum TurnBuffer : int8_t { turn_step, turn_unit, turn_motion, turn_def };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TurnRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TurnCase {
    const char* name{};
    TurnRef p_step{};
    TurnRef p_unit{};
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

inline constexpr TurnCase turn_cases[] = {
    {"other steering bits",
     {turn_step, 0},
     {turn_unit, 0},
     30,
     0,
     59391u,
     20u,
     8u,
     32768,
     32768,
     0,
     3,
     0,
     0},
    {"negative selector", {turn_step, 0}, {turn_unit, 0}, 50, -1, 0u, 100u, 8u, 0, 0, 3, 3, 0, 0},
    {"high selector byte", {turn_step, 0}, {turn_unit, 0}, 50, 256, 0u, 100u, 8u, 0, 0, 6, 3, 0, 0},
    {"negative scale",
     {turn_step, 0},
     {turn_unit, 0},
     5,
     0,
     2048u,
     32768u,
     8u,
     -131071,
     0,
     9,
     3,
     0,
     0},
    {"unsigned rate",
     {turn_step, 0},
     {turn_unit, 0},
     30000,
     0,
     2048u,
     40000u,
     8u,
     32768,
     0,
     12,
     6,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TurnChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TurnChange turn_changes[] = {
    {turn_step, 36, 0x14},
    {turn_unit, 126, 0x14},
    {turn_unit, 305, 0x40},
    {turn_step, 36, 0x08},
    {turn_unit, 126, 0x08},
    {turn_unit, 305, 0x40},
    {turn_step, 36, 0x08},
    {turn_unit, 126, 0x08},
    {turn_unit, 305, 0x40},
    {turn_step, 36, 0x01},
    {turn_unit, 126, 0x01},
    {turn_unit, 305, 0x40},
    {turn_step, 36, 0x20},
    {turn_step, 37, 0x4e},
    {turn_step, 38, 0xa4},
    {turn_unit, 126, 0x20},
    {turn_unit, 127, 0x4e},
    {turn_unit, 305, 0x40},
};

enum TurnCalled : uint8_t { turn_calls_start };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TurnCall {
    TurnCalled called{};
    uint8_t argument_count{};
    TurnRef arguments[9]{};
    TurnRef result{};
};

inline constexpr TurnCall turn_calls[] = {
    {turn_calls_start,
     9,
     {{-1, 17}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 164}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 1}},
};
// End of reference cases hgvhpkyskv.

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

// Reference cases, generated: set rqngzgtjww, 1 case. Do not edit by hand.
enum AnglesBuffer : int8_t { angles_angles, angles_unit, angles_machine };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AnglesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AnglesCase {
    AnglesRef p_angles{};
    AnglesRef p_unit{};
    int32_t piece_index{};
    uint16_t unit_bank{};
    uint16_t unit_heading{};
    uint16_t unit_pitch{};
    int16_t machine_bank{};
    int16_t machine_heading{};
    int16_t machine_pitch{};
    AnglesRef result{};
    /// Index into angles_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr AnglesCase angles_cases[] = {
    {{angles_angles, 0},
     {angles_unit, 0},
     1,
     3u,
     1u,
     32767u,
     32767,
     10,
     1,
     {angles_angles, 0},
     0,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AnglesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AnglesChange angles_changes[] = {
    {angles_angles, 0, 0x02},
    {angles_angles, 1, 0x80},
    {angles_angles, 2, 0x0b},
    {angles_angles, 5, 0x80},
};
// End of reference cases rqngzgtjww.

// clang-format off
// Reference cases, generated: set nphvxsmgqv, 4 cases. Do not edit by hand.
enum PassengerAnglesBuffer : int8_t { passenger_angles_angles, passenger_angles_unit, passenger_angles_machine };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PassengerAnglesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PassengerAnglesCase {
    PassengerAnglesRef p_angles{};
    PassengerAnglesRef p_unit{};
    int32_t piece_index{};
    uint16_t unit_bank{};
    uint16_t unit_heading{};
    uint16_t unit_pitch{};
    int16_t machine_bank{};
    int16_t machine_heading{};
    int16_t machine_pitch{};
    PassengerAnglesRef result{};
    /// Index into passenger_angles_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr PassengerAnglesCase passenger_angles_cases[] = {
    {{passenger_angles_angles, 0}, {passenger_angles_unit, 0}, -1, 3u, 1u, 32767u, 32767, 10, 1, {passenger_angles_angles, 0}, 0, 4},
    {{passenger_angles_angles, 0}, {passenger_angles_unit, 0}, -1, 65530u, 300u, 4096u, 0, 0, 0, {passenger_angles_angles, 0}, 4, 5},
    {{passenger_angles_angles, 0}, {passenger_angles_unit, 0}, -1, 65530u, 300u, 4096u, 1, 0, 0, {passenger_angles_angles, 0}, 9, 5},
    {{passenger_angles_angles, 0}, {passenger_angles_unit, 0}, -1, 65530u, 300u, 4096u, 0, 17, -16, {passenger_angles_angles, 0}, 14, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PassengerAnglesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PassengerAnglesChange passenger_angles_changes[] = {
    {passenger_angles_angles, 0, 0x02},
    {passenger_angles_angles, 1, 0x80},
    {passenger_angles_angles, 2, 0x0b},
    {passenger_angles_angles, 5, 0x80},
    {passenger_angles_angles, 0, 0xfa},
    {passenger_angles_angles, 1, 0xff},
    {passenger_angles_angles, 2, 0x2c},
    {passenger_angles_angles, 3, 0x01},
    {passenger_angles_angles, 5, 0x10},
    {passenger_angles_angles, 0, 0xfb},
    {passenger_angles_angles, 1, 0xff},
    {passenger_angles_angles, 2, 0x2c},
    {passenger_angles_angles, 3, 0x01},
    {passenger_angles_angles, 5, 0x10},
    {passenger_angles_angles, 0, 0xfa},
    {passenger_angles_angles, 1, 0xff},
    {passenger_angles_angles, 2, 0x3d},
    {passenger_angles_angles, 3, 0x01},
    {passenger_angles_angles, 4, 0xf0},
    {passenger_angles_angles, 5, 0x0f},
};
// End of reference cases nphvxsmgqv.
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
        OA_CHECK(pack_piece_angles(packed, unit, model, nullptr, row.piece_index) == &packed);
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
    }
}

// Reference cases, generated: set vypkyqkgwq, 1 case. Do not edit by hand.
enum BloodBuffer : int8_t {
    blood_unit,
    blood_machine,
    blood_vertices,
    blood_point,
    blood_direction
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BloodRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BloodCase {
    BloodRef p_unit{};
    BloodRef p_point{};
    BloodRef p_direction{};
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

inline constexpr BloodCase blood_cases[] = {
    {{blood_unit, 0},
     {blood_point, 0},
     {blood_direction, 0},
     {100, 200, 300},
     {4, 5, 6},
     {14, 25, 9},
     1u,
     0,
     10,
     0,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BloodChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BloodChange blood_changes[] = {
    {blood_point, 0, 0x68},
    {blood_point, 4, 0xcd},
    {blood_point, 8, 0x26},
    {blood_point, 9, 0x01},
    {blood_direction, 0, 0x0a},
    {blood_direction, 4, 0x14},
    {blood_direction, 8, 0xfd},
    {blood_direction, 9, 0xff},
    {blood_direction, 10, 0xff},
    {blood_direction, 11, 0xff},
};

enum BloodCalled : uint8_t { blood_calls_query, blood_calls_refresh };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BloodCall {
    BloodCalled called{};
    uint8_t argument_count{};
    BloodRef arguments[6]{};
    BloodRef result{};
};

inline constexpr BloodCall blood_calls[] = {
    {blood_calls_query, 6, {{-1, 34}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {blood_calls_refresh, 1, {{blood_unit, 0}}, {-1, 0}},
};
// End of reference cases vypkyqkgwq.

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
        for (int32_t index : {1, -2}) {
            blood.index = index;
            ScriptPiece* base = index == -2 ? pieces + 2 : pieces;
            blood.named_piece = base + index;
            blood.queries = 0;
            blood.refreshes = 0;
            blood.resolutions = 0;
            point = {};
            direction = {};
            OA_CHECK(query_blood_point(&unit, base, point, direction, hooks) == (row.result != 0));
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

// Reference cases, generated: set rkwrszzzzq, 1 case. Do not edit by hand.
enum OccupyBuffer : int8_t { occupy_unit, occupy_def, occupy_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OccupyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OccupyCase {
    const char* name{};
    OccupyRef p_unit{};
    uint32_t unit_flags{};
    int32_t unit_pos_y{};
    uint32_t unit_stored{};
    uint8_t def_waterline{};
    int32_t def_model{};
    uint8_t game_sea{};
    OccupyRef world{};
    /// Index into occupy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into occupy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OccupyCase occupy_cases[] = {
    {"high bits of stored code",
     {occupy_unit, 0},
     1u,
     1376256,
     260u,
     0u,
     0,
     20u,
     {occupy_game, 0},
     0,
     1,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OccupyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OccupyChange occupy_changes[] = {
    {occupy_unit, 257, 0x00},
};

enum OccupyCalled : uint8_t { occupy_calls_start };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OccupyCall {
    OccupyCalled called{};
    uint8_t argument_count{};
    OccupyRef arguments[9]{};
    OccupyRef result{};
};

inline constexpr OccupyCall occupy_calls[] = {
    {occupy_calls_start,
     9,
     {{-1, 51}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 4}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 1}},
};
// End of reference cases rkwrszzzzq.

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

// Reference cases, generated: set xvktzpvgrx, 1 case. Do not edit by hand.
enum CountTreeBuffer : int8_t { count_tree_arena, count_tree_sums };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CountTreeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CountTreeCase {
    CountTreeRef owner{};
    CountTreeRef root{};
    CountTreeRef pieces{};
    CountTreeRef vertices{};
    int32_t arena_count0{};
    int32_t arena_count1{};
    int32_t arena_count2{};
    int32_t sums_pieces{};
    int32_t sums_vertices{};
    /// Index into count_tree_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CountTreeCase count_tree_cases[] = {
    {{count_tree_arena, 0},
     {count_tree_arena, 1280},
     {count_tree_sums, 0},
     {count_tree_sums, 4},
     2,
     1,
     2,
     7,
     19,
     0,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CountTreeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CountTreeChange count_tree_changes[] = {
    {count_tree_sums, 0, 0x0a},
    {count_tree_sums, 4, 0x18},
};
// End of reference cases xvktzpvgrx.

// Reference cases, generated: set vpjspkhnhz, 1 case. Do not edit by hand.
enum CopyTreeBuffer : int8_t { copy_tree_arena };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyTreeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CopyTreeCase {
    CopyTreeRef owner{};
    CopyTreeRef root{};
    CopyTreeRef pieces{};
    CopyTreeRef vertices{};
    /// Index into copy_tree_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CopyTreeCase copy_tree_cases[] = {
    {{copy_tree_arena, 0},
     {copy_tree_arena, 1280},
     {copy_tree_arena, 0},
     {copy_tree_arena, 4},
     0,
     15},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyTreeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CopyTreeChange copy_tree_changes[] = {
    {copy_tree_arena, 0, 0xb8},
    {copy_tree_arena, 4, 0xf4},
    {copy_tree_arena, 52, 0xb8},
    {copy_tree_arena, 58, 0x03},
    {copy_tree_arena, 59, 0x80},
    {copy_tree_arena, 60, 0x80},
    {copy_tree_arena, 64, 0x48},
    {copy_tree_arena, 108, 0xd0},
    {copy_tree_arena, 114, 0xff},
    {copy_tree_arena, 115, 0xff},
    {copy_tree_arena, 124, 0x10},
    {copy_tree_arena, 164, 0xe8},
    {copy_tree_arena, 170, 0x35},
    {copy_tree_arena, 171, 0x12},
    {copy_tree_arena, 180, 0x10},
};
// End of reference cases vpjspkhnhz.

// Reference cases, generated: set qnrrrqtwhx, 4 cases. Do not edit by hand.
enum BoxTreeBuffer : int8_t { box_tree_arena, box_tree_bounds };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoxTreeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BoxTreeCase {
    BoxTreeRef owner{};
    BoxTreeRef root{};
    BoxTreeRef low{};
    BoxTreeRef high{};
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

inline constexpr BoxTreeCase box_tree_cases[] = {
    {{box_tree_arena, 0},
     {box_tree_arena, 1280},
     {box_tree_bounds, 0},
     {box_tree_bounds, 12},
     2,
     1,
     2,
     {20, 1, -9, 15, 3, 3, -4, 5, 9, 9, 7, 7, 7, -3, -10},
     {100, 100, 100},
     {-100, -100, -100},
     0,
     20},
    {{box_tree_arena, 0},
     {box_tree_arena, 1280},
     {box_tree_bounds, 0},
     {box_tree_bounds, 12},
     2,
     1,
     2,
     {20, 1, -9, 15, 3, 3, -4, 5, 9, 9, 7, 7, 7, -3, -10},
     {0, 0, 0},
     {0, 0, 0},
     20,
     15},
    {{box_tree_arena, 0},
     {box_tree_arena, 1280},
     {box_tree_bounds, 0},
     {box_tree_bounds, 12},
     2,
     1,
     2,
     {20, 22, 24, 15, 17, 19, -4, -2, 0, 9, 11, 13, 7, 8, 9},
     {20, 22, 24},
     {0, 0, 0},
     35,
     12},
    {{box_tree_arena, 0},
     {box_tree_arena, 1280},
     {box_tree_bounds, 0},
     {box_tree_bounds, 12},
     0,
     1,
     2,
     {20, 1, -9, 15, 3, 3, -4, 5, 9, 9, 7, 7, 7, -3, -10},
     {-4, -3, -10},
     {0, 0, 0},
     47,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BoxTreeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BoxTreeChange box_tree_changes[] = {
    {box_tree_bounds, 0, 0xfc},  {box_tree_bounds, 1, 0xff},  {box_tree_bounds, 2, 0xff},
    {box_tree_bounds, 3, 0xff},  {box_tree_bounds, 4, 0xfd},  {box_tree_bounds, 5, 0xff},
    {box_tree_bounds, 6, 0xff},  {box_tree_bounds, 7, 0xff},  {box_tree_bounds, 8, 0xf6},
    {box_tree_bounds, 9, 0xff},  {box_tree_bounds, 10, 0xff}, {box_tree_bounds, 11, 0xff},
    {box_tree_bounds, 16, 0x07}, {box_tree_bounds, 17, 0x00}, {box_tree_bounds, 18, 0x00},
    {box_tree_bounds, 19, 0x00}, {box_tree_bounds, 20, 0x09}, {box_tree_bounds, 21, 0x00},
    {box_tree_bounds, 22, 0x00}, {box_tree_bounds, 23, 0x00}, {box_tree_bounds, 0, 0xfc},
    {box_tree_bounds, 1, 0xff},  {box_tree_bounds, 2, 0xff},  {box_tree_bounds, 3, 0xff},
    {box_tree_bounds, 4, 0xfd},  {box_tree_bounds, 5, 0xff},  {box_tree_bounds, 6, 0xff},
    {box_tree_bounds, 7, 0xff},  {box_tree_bounds, 8, 0xf6},  {box_tree_bounds, 9, 0xff},
    {box_tree_bounds, 10, 0xff}, {box_tree_bounds, 11, 0xff}, {box_tree_bounds, 12, 0x14},
    {box_tree_bounds, 16, 0x07}, {box_tree_bounds, 20, 0x09}, {box_tree_bounds, 0, 0xfc},
    {box_tree_bounds, 1, 0xff},  {box_tree_bounds, 2, 0xff},  {box_tree_bounds, 3, 0xff},
    {box_tree_bounds, 4, 0xfe},  {box_tree_bounds, 5, 0xff},  {box_tree_bounds, 6, 0xff},
    {box_tree_bounds, 7, 0xff},  {box_tree_bounds, 8, 0x00},  {box_tree_bounds, 12, 0x14},
    {box_tree_bounds, 16, 0x16}, {box_tree_bounds, 20, 0x18}, {box_tree_bounds, 12, 0x09},
    {box_tree_bounds, 16, 0x07}, {box_tree_bounds, 20, 0x09},
};
// End of reference cases qnrrrqtwhx.

// Reference cases, generated: set nqmgqznhhp, 1 case. Do not edit by hand.
enum HideTreeBuffer : int8_t { hide_tree_arena };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HideTreeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HideTreeCase {
    HideTreeRef owner{};
    HideTreeRef root{};
    uint16_t arena_shown0{};
    uint16_t arena_shown1{};
    uint16_t arena_shown2{};
    /// Index into hide_tree_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr HideTreeCase hide_tree_cases[] = {
    {{hide_tree_arena, 0}, {hide_tree_arena, 1280}, 32771u, 4661u, 65535u, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HideTreeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HideTreeChange hide_tree_changes[] = {
    {hide_tree_arena, 1322, 0x02},
    {hide_tree_arena, 1378, 0x34},
    {hide_tree_arena, 1434, 0xfe},
};
// End of reference cases nqmgqznhhp.

// Reference cases, generated: set qrgvnwjzjn, 4 cases. Do not edit by hand.
enum FreeSlotBuffer : int8_t { free_slot_pool };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FreeSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FreeSlotCase {
    FreeSlotRef owner{};
    uint32_t pool_first{};
    uint32_t pool_second{};
    uint32_t pool_last{};
    uint32_t pool_past{};
    int32_t result{};
};

inline constexpr FreeSlotCase free_slot_cases[] = {
    {{free_slot_pool, 0}, 0u, 16843009u, 16843009u, 16843009u, 0},
    {{free_slot_pool, 0}, 16843009u, 0u, 0u, 16843009u, 1},
    {{free_slot_pool, 0}, 16843009u, 16843009u, 0u, 16843009u, 99},
    {{free_slot_pool, 0}, 16843009u, 16843009u, 16843009u, 0u, -1},
};
// End of reference cases qrgvnwjzjn.

// Reference cases, generated: set ntjtgtkxxw, 2 cases. Do not edit by hand.
enum ReleaseBuffer : int8_t { release_pool, release_block, release_emitter };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseCase {
    ReleaseRef owner{};
    int32_t index{};
    ReleaseRef block_emitter{};
    /// Index into release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseCase release_cases[] = {
    {{release_pool, 0}, 99, {release_emitter, 0}, 0, 2, 0, 3},
    {{release_pool, 0}, 99, {-1, 0}, 2, 2, 3, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleaseChange release_changes[] = {
    {release_pool, 11521, 0x00},
    {release_pool, 11523, 0x00},
    {release_pool, 11521, 0x00},
    {release_pool, 11523, 0x00},
};

enum ReleaseCalled : uint8_t { release_calls_drop, release_calls_free };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseCall {
    ReleaseCalled called{};
    uint8_t argument_count{};
    ReleaseRef arguments[2]{};
    ReleaseRef result{};
};

inline constexpr ReleaseCall release_calls[] = {
    {release_calls_drop, 2, {{release_emitter, 0}, {-1, 1}}, {release_emitter, 0}},
    {release_calls_free, 1, {{release_block, 116}}, {-1, 0}},
    {release_calls_free, 1, {{release_block, 200}}, {-1, 0}},
    {release_calls_free, 1, {{release_block, 116}}, {-1, 0}},
    {release_calls_free, 1, {{release_block, 200}}, {-1, 0}},
};
// End of reference cases ntjtgtkxxw.

// Reference cases, generated: set kjwghqhxtm, 9 cases. Do not edit by hand.
enum FlightBuffer : int8_t {
    flight_pool,
    flight_block,
    flight_emitter,
    flight_match,
    flight_options
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FlightCase {
    const char* name{};
    FlightRef owner{};
    int32_t block_vy{};
    int32_t block_life{};
    uint32_t block_flags{};
    int32_t block_y{};
    FlightRef block_emitter{};
    int32_t options_alternate{};
    int32_t options_disabled{};
    FlightRef world{};
    /// Index into flight_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FlightCase flight_cases[] = {
    {"expires",
     {flight_pool, 0},
     -1,
     1,
     24u,
     1310720,
     {flight_emitter, 0},
     0,
     0,
     {flight_match, 0},
     0,
     3,
     0,
     3},
    {"surface",
     {flight_pool, 0},
     1,
     3,
     16u,
     1376255,
     {flight_emitter, 0},
     0,
     0,
     {flight_match, 0},
     3,
     3,
     3,
     4},
    {"below", {flight_pool, 0}, 0, 3, 16u, -1, {-1, 0}, 256, 0, {flight_match, 0}, 6, 3, 7, 3},
    {"silent",
     {flight_pool, 0},
     2,
     3,
     16u,
     1245184,
     {-1, 0},
     1,
     256,
     {flight_match, 0},
     9,
     3,
     10,
     2},
    {"no splash",
     {flight_pool, 0},
     0,
     3,
     8u,
     1245184,
     {-1, 0},
     0,
     0,
     {flight_match, 0},
     12,
     3,
     12,
     2},
    {"lands",
     {flight_pool, 0},
     -327679,
     3,
     24u,
     2359295,
     {flight_emitter, 0},
     0,
     0,
     {flight_match, 0},
     15,
     3,
     14,
     5},
    {"no effect",
     {flight_pool, 0},
     -393216,
     4,
     8u,
     2228224,
     {-1, 0},
     0,
     0,
     {flight_match, 0},
     18,
     3,
     19,
     3},
    {"moves",
     {flight_pool, 0},
     -327680,
     3,
     24u,
     2359296,
     {flight_emitter, 0},
     0,
     0,
     {flight_match, 0},
     21,
     13,
     22,
     2},
    {"zero", {flight_pool, 0}, 1, 0, 0u, 2031616, {-1, 0}, 0, 0, {flight_match, 0}, 34, 13, 24, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlightChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FlightChange flight_changes[] = {
    {flight_pool, 11521, 0x00}, {flight_pool, 11523, 0x00}, {flight_block, 32, 0x00},
    {flight_pool, 11521, 0x00}, {flight_pool, 11523, 0x00}, {flight_block, 32, 0x02},
    {flight_pool, 11521, 0x00}, {flight_pool, 11523, 0x00}, {flight_block, 32, 0x02},
    {flight_pool, 11521, 0x00}, {flight_pool, 11523, 0x00}, {flight_block, 32, 0x02},
    {flight_pool, 11521, 0x00}, {flight_pool, 11523, 0x00}, {flight_block, 32, 0x02},
    {flight_pool, 11521, 0x00}, {flight_pool, 11523, 0x00}, {flight_block, 32, 0x02},
    {flight_pool, 11521, 0x00}, {flight_pool, 11523, 0x00}, {flight_block, 32, 0x03},
    {flight_block, 24, 0xab},   {flight_block, 25, 0xaa},   {flight_block, 26, 0xfa},
    {flight_block, 32, 0x02},   {flight_block, 44, 0x02},   {flight_block, 50, 0x1f},
    {flight_block, 52, 0x1f},   {flight_block, 556, 0x02},  {flight_block, 557, 0x80},
    {flight_block, 558, 0xfa},  {flight_block, 559, 0x7f},  {flight_block, 560, 0x04},
    {flight_block, 561, 0x00},  {flight_block, 32, 0xff},   {flight_block, 33, 0xff},
    {flight_block, 34, 0xff},   {flight_block, 35, 0xff},   {flight_block, 44, 0x02},
    {flight_block, 48, 0x01},   {flight_block, 52, 0x1f},   {flight_block, 556, 0x02},
    {flight_block, 557, 0x80},  {flight_block, 558, 0xfa},  {flight_block, 559, 0x7f},
    {flight_block, 560, 0x04},  {flight_block, 561, 0x00},
};

enum FlightCalled : uint8_t {
    flight_calls_ground,
    flight_calls_effect,
    flight_calls_step,
    flight_calls_drop,
    flight_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlightCall {
    FlightCalled called{};
    uint8_t argument_count{};
    FlightRef arguments[4]{};
    FlightRef result{};
};

inline constexpr FlightCall flight_calls[] = {
    {flight_calls_drop, 2, {{flight_emitter, 0}, {-1, 1}}, {flight_emitter, 0}},
    {flight_calls_free, 1, {{flight_block, 116}}, {-1, 0}},
    {flight_calls_free, 1, {{flight_block, 200}}, {-1, 0}},
    {flight_calls_effect,
     4,
     {{flight_pool, 0}, {flight_block, 44}, {-1, 9}, {-1, 4294967295}},
     {-1, 0}},
    {flight_calls_drop, 2, {{flight_emitter, 0}, {-1, 1}}, {flight_emitter, 0}},
    {flight_calls_free, 1, {{flight_block, 116}}, {-1, 0}},
    {flight_calls_free, 1, {{flight_block, 200}}, {-1, 0}},
    {flight_calls_effect,
     4,
     {{flight_pool, 0}, {flight_block, 44}, {-1, 10}, {-1, 4294967295}},
     {-1, 0}},
    {flight_calls_free, 1, {{flight_block, 116}}, {-1, 0}},
    {flight_calls_free, 1, {{flight_block, 200}}, {-1, 0}},
    {flight_calls_free, 1, {{flight_block, 116}}, {-1, 0}},
    {flight_calls_free, 1, {{flight_block, 200}}, {-1, 0}},
    {flight_calls_free, 1, {{flight_block, 116}}, {-1, 0}},
    {flight_calls_free, 1, {{flight_block, 200}}, {-1, 0}},
    {flight_calls_ground, 1, {{flight_block, 44}}, {-1, 30}},
    {flight_calls_effect, 4, {{flight_pool, 0}, {flight_block, 44}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flight_calls_drop, 2, {{flight_emitter, 0}, {-1, 1}}, {flight_emitter, 0}},
    {flight_calls_free, 1, {{flight_block, 116}}, {-1, 0}},
    {flight_calls_free, 1, {{flight_block, 200}}, {-1, 0}},
    {flight_calls_ground, 1, {{flight_block, 44}}, {-1, 30}},
    {flight_calls_free, 1, {{flight_block, 116}}, {-1, 0}},
    {flight_calls_free, 1, {{flight_block, 200}}, {-1, 0}},
    {flight_calls_ground, 1, {{flight_block, 44}}, {-1, 30}},
    {flight_calls_step, 1, {{flight_emitter, 0}}, {-1, 1}},
    {flight_calls_ground, 1, {{flight_block, 44}}, {-1, 30}},
};
// End of reference cases kjwghqhxtm.

// Reference cases, generated: set rrnvtnrpps, 4 cases. Do not edit by hand.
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

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LaunchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LaunchCase {
    const char* name{};
    LaunchRef owner{};
    LaunchRef input{};
    uint32_t request_flags{};
    uint8_t options_blood{};
    LaunchRef settings{};
    /// Index into launch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into launch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LaunchCase launch_cases[] = {
    {"tree", {launch_pool, 0}, {launch_request, 0}, 92u, 2u, {launch_config, 0}, 0, 3, 0, 5},
    {"single", {launch_pool, 0}, {launch_request, 0}, 191u, 0u, {launch_config, 0}, 3, 2, 5, 1},
    {"absent", {launch_pool, 0}, {launch_request, 0}, 64u, 1u, {launch_config, 0}, 5, 3, 6, 2},
    {"short", {launch_pool, 0}, {launch_request, 0}, 64u, 1u, {launch_config, 0}, 8, 0, 8, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LaunchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LaunchChange launch_changes[] = {
    {launch_machine, 4, 0x00},
    {launch_machine, 558, 0x00},
    {launch_machine, 614, 0x06},
    {launch_machine, 4, 0x00},
    {launch_machine, 558, 0x00},
    {launch_machine, 4, 0x00},
    {launch_machine, 558, 0x00},
    {launch_machine, 614, 0x06},
};

enum LaunchCalled : uint8_t {
    launch_calls_carve,
    launch_calls_query,
    launch_calls_reserve,
    launch_calls_make,
    launch_calls_place
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LaunchCall {
    LaunchCalled called{};
    uint8_t argument_count{};
    LaunchRef arguments[6]{};
    LaunchRef result{};
};

inline constexpr LaunchCall launch_calls[] = {
    {launch_calls_carve, 3, {{launch_pool, 11108}, {launch_pool, 11128}, {-1, 688}}, {-1, 1}},
    {launch_calls_query, 6, {{-1, 34}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {launch_calls_reserve, 1, {{-1, 44}}, {launch_emitter, 0}},
    {launch_calls_make,
     4,
     {{launch_emitter, 0}, {-1, 100}, {launch_definition, 620}, {-1, 3}},
     {launch_emitter, 0}},
    {launch_calls_place, 3, {{launch_emitter, 0}, {-1, 100}, {launch_unit, 104}}, {-1, 0}},
    {launch_calls_carve, 3, {{launch_pool, 11108}, {launch_pool, 11128}, {-1, 620}}, {-1, 1}},
    {launch_calls_carve, 3, {{launch_pool, 11108}, {launch_pool, 11128}, {-1, 688}}, {-1, 1}},
    {launch_calls_query, 6, {{-1, 34}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {launch_calls_carve, 3, {{launch_pool, 11108}, {launch_pool, 11128}, {-1, 688}}, {-1, 0}},
};
// End of reference cases rrnvtnrpps.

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

// Reference cases, generated: set zpqmssxxps, 10 cases. Do not edit by hand.
enum ModelPositionBuffer : int8_t { model_position_result, model_position_arena };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ModelPositionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ModelPositionCase {
    ModelPositionRef out{};
    ModelPositionRef unit{};
    int32_t index{};
    ModelPositionRef arena_machine{};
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
    ModelPositionRef result{};
    /// Index into model_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ModelPositionCase model_position_cases[] = {
    {{model_position_result, 0},
     {model_position_arena, 0},
     1,
     {model_position_arena, 820},
     3,
     {1183u, 17345u, 3u},
     {100, -95, -302},
     {-200, 824, 2},
     {8, 2468, -769},
     {10, -25, 31},
     {-16, 4, 8},
     {365, -2701, -341},
     {-5000, 2400, 832},
     {32, 5, -134},
     {-3207, 2708, 856},
     {model_position_result, 0},
     0,
     12},
    {{model_position_result, 0},
     {model_position_arena, 0},
     0,
     {model_position_arena, 820},
     3,
     {1183u, 17345u, 3u},
     {100, -95, -302},
     {-200, 824, 2},
     {8, 2468, -769},
     {10, -25, 31},
     {-16, 4, 8},
     {365, -2701, -341},
     {-5000, 2400, 832},
     {32, 5, -134},
     {-3207, 2708, 856},
     {model_position_result, 0},
     12,
     4},
    {{model_position_result, 0},
     {model_position_arena, 0},
     2,
     {model_position_arena, 820},
     3,
     {1183u, 17345u, 3u},
     {100, -95, -302},
     {-200, 824, 2},
     {8, 2468, -769},
     {10, -25, 31},
     {-16, 4, 8},
     {365, -2701, -341},
     {-5000, 2400, 832},
     {32, 5, -134},
     {-3207, 2708, 856},
     {model_position_result, 0},
     16,
     8},
    {{model_position_result, 0},
     {model_position_arena, 0},
     2,
     {model_position_arena, 820},
     3,
     {65530u, 48486u, 32884u},
     {100, -95, -302},
     {-200, 824, 2},
     {(-32767 - 1), 10250, 5},
     {10, -25, 31},
     {-16, 4, 8},
     {32760, -32762, 27918},
     {-5000, 2400, 832},
     {32, 5, -134},
     {-3207, 2708, 856},
     {model_position_result, 0},
     24,
     8},
    {{model_position_result, 0},
     {model_position_arena, 0},
     1,
     {model_position_arena, 820},
     3,
     {1183u, 17345u, 3u},
     {100, -95, -302},
     {-200, 824, 2},
     {8, 2468, -769},
     {(-2147483647 - 1), 2147483647, 2147483640},
     {-16, 4, 8},
     {365, -2701, -341},
     {-5000, 2400, 832},
     {32, 5, -134},
     {-3207, 2708, 856},
     {model_position_result, 0},
     32,
     7},
    {{model_position_result, 0},
     {model_position_arena, 0},
     -1,
     {model_position_arena, 820},
     3,
     {1183u, 17345u, 3u},
     {100, -95, -302},
     {-200, 824, 2},
     {8, 2468, -769},
     {10, -25, 31},
     {-16, 4, 8},
     {365, -2701, -341},
     {-5000, 2400, 832},
     {32, 5, -134},
     {-3207, 2708, 856},
     {model_position_result, 0},
     39,
     0},
    {{model_position_result, 0},
     {model_position_arena, 0},
     3,
     {model_position_arena, 820},
     3,
     {1183u, 17345u, 3u},
     {100, -95, -302},
     {-200, 824, 2},
     {8, 2468, -769},
     {10, -25, 31},
     {-16, 4, 8},
     {365, -2701, -341},
     {-5000, 2400, 832},
     {32, 5, -134},
     {-3207, 2708, 856},
     {model_position_result, 0},
     39,
     0},
    {{model_position_result, 0},
     {model_position_arena, 0},
     2,
     {model_position_arena, 820},
     2,
     {1183u, 17345u, 3u},
     {100, -95, -302},
     {-200, 824, 2},
     {8, 2468, -769},
     {10, -25, 31},
     {-16, 4, 8},
     {365, -2701, -341},
     {-5000, 2400, 832},
     {32, 5, -134},
     {-3207, 2708, 856},
     {model_position_result, 0},
     39,
     0},
    {{model_position_result, 0},
     {model_position_arena, 0},
     2,
     {-1, 0},
     3,
     {1183u, 17345u, 3u},
     {100, -95, -302},
     {-200, 824, 2},
     {8, 2468, -769},
     {10, -25, 31},
     {-16, 4, 8},
     {365, -2701, -341},
     {-5000, 2400, 832},
     {32, 5, -134},
     {-3207, 2708, 856},
     {model_position_result, 0},
     39,
     0},
    {{model_position_result, 0},
     {-1, 0},
     2,
     {model_position_arena, 820},
     3,
     {1183u, 17345u, 3u},
     {100, -95, -302},
     {-200, 824, 2},
     {8, 2468, -769},
     {10, -25, 31},
     {-16, 4, 8},
     {365, -2701, -341},
     {-5000, 2400, 832},
     {32, 5, -134},
     {-3207, 2708, 856},
     {model_position_result, 0},
     39,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ModelPositionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ModelPositionChange model_position_changes[] = {
    {model_position_result, 0, 0xfa},  {model_position_result, 1, 0xff},
    {model_position_result, 2, 0xff},  {model_position_result, 3, 0xff},
    {model_position_result, 4, 0xeb},  {model_position_result, 5, 0xff},
    {model_position_result, 6, 0xff},  {model_position_result, 7, 0xff},
    {model_position_result, 8, 0xd9},  {model_position_result, 9, 0xff},
    {model_position_result, 10, 0xff}, {model_position_result, 11, 0xff},
    {model_position_result, 0, 0xee},  {model_position_result, 4, 0xc4},
    {model_position_result, 5, 0x02},  {model_position_result, 8, 0xa2},
    {model_position_result, 0, 0x0c},  {model_position_result, 1, 0xff},
    {model_position_result, 2, 0xff},  {model_position_result, 3, 0xff},
    {model_position_result, 4, 0x10},  {model_position_result, 5, 0x0c},
    {model_position_result, 8, 0x30},  {model_position_result, 9, 0x14},
    {model_position_result, 0, 0x70},  {model_position_result, 1, 0x13},
    {model_position_result, 4, 0xf7},  {model_position_result, 5, 0x01},
    {model_position_result, 8, 0x2e},  {model_position_result, 9, 0xf6},
    {model_position_result, 10, 0xff}, {model_position_result, 11, 0xff},
    {model_position_result, 0, 0xf0},  {model_position_result, 1, 0xff},
    {model_position_result, 2, 0xff},  {model_position_result, 3, 0x7f},
    {model_position_result, 4, 0x03},  {model_position_result, 7, 0x80},
    {model_position_result, 11, 0x80},
};

// End of reference cases zpqmssxxps.
// Reference cases, generated: set pxgwwmqjrm, 1 case. Do not edit by hand.
enum LevelPositionBuffer : int8_t { level_position_result, level_position_arena };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LevelPositionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LevelPositionCase {
    LevelPositionRef out{};
    LevelPositionRef unit{};
    int32_t index{};
    LevelPositionRef arena_machine{};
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
    LevelPositionRef result{};
    /// Index into level_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into level_position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LevelPositionCase level_position_cases[] = {
    {{level_position_result, 0},
     {level_position_arena, 0},
     2,
     {level_position_arena, 820},
     3,
     {341u, 2701u, 65171u},
     {100, -95, -302},
     {-200, 824, 2},
     {0, 0, 0},
     {10, -25, 31},
     {-16, 4, 8},
     {365, -2701, -341},
     {-5000, 2400, 832},
     {32, 5, -134},
     {-3207, 2708, 856},
     {level_position_result, 0},
     0,
     10,
     0,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LevelPositionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LevelPositionChange level_position_changes[] = {
    {level_position_result, 0, 0x2e},
    {level_position_result, 1, 0xec},
    {level_position_result, 2, 0xff},
    {level_position_result, 3, 0xff},
    {level_position_result, 4, 0x29},
    {level_position_result, 5, 0x0c},
    {level_position_result, 8, 0x4b},
    {level_position_result, 9, 0xfe},
    {level_position_result, 10, 0xff},
    {level_position_result, 11, 0xff},
};

enum LevelPositionCalled : uint8_t { level_position_calls_turn };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LevelPositionCall {
    LevelPositionCalled called{};
    uint8_t argument_count{};
    LevelPositionRef arguments[3]{};
    LevelPositionRef result{};
};

inline constexpr LevelPositionCall level_position_calls[] = {
    {level_position_calls_turn, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {level_position_calls_turn, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
};

// End of reference cases pxgwwmqjrm.
// Reference cases, generated: set qksjmytysj, 3 cases. Do not edit by hand.
enum WorldPositionBuffer : int8_t { world_position_result, world_position_arena };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WorldPositionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WorldPositionCase {
    WorldPositionRef out{};
    WorldPositionRef unit{};
    int32_t index{};
    int32_t arena_origin[3]{};
    int32_t arena_point[3]{};
    WorldPositionRef result{};
    /// Index into world_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into world_position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WorldPositionCase world_position_cases[] = {
    {{world_position_result, 0},
     {world_position_arena, 0},
     1,
     {-2147483647, (-2147483647 - 1), -2147483646},
     {-6, -21, -39},
     {world_position_result, 0},
     0,
     12,
     0,
     1},
    {{world_position_result, 0},
     {world_position_arena, 0},
     2,
     {5000, 700, 302},
     {-244, 3088, 5168},
     {world_position_result, 0},
     12,
     6,
     1,
     1},
    {{world_position_result, 0},
     {world_position_arena, 0},
     -1,
     {6, -4, 101},
     {0, 0, 0},
     {world_position_result, 0},
     18,
     6,
     2,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WorldPositionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WorldPositionChange world_position_changes[] = {
    {world_position_result, 0, 0xfb},  {world_position_result, 1, 0xff},
    {world_position_result, 2, 0xff},  {world_position_result, 3, 0x7f},
    {world_position_result, 4, 0xeb},  {world_position_result, 5, 0xff},
    {world_position_result, 6, 0xff},  {world_position_result, 7, 0x7f},
    {world_position_result, 8, 0xdb},  {world_position_result, 9, 0xff},
    {world_position_result, 10, 0xff}, {world_position_result, 11, 0x7f},
    {world_position_result, 0, 0x94},  {world_position_result, 1, 0x12},
    {world_position_result, 4, 0xcc},  {world_position_result, 5, 0x0e},
    {world_position_result, 8, 0x5e},  {world_position_result, 9, 0x15},
    {world_position_result, 0, 0x06},  {world_position_result, 4, 0xfc},
    {world_position_result, 5, 0xff},  {world_position_result, 6, 0xff},
    {world_position_result, 7, 0xff},  {world_position_result, 8, 0x65},
};

enum WorldPositionCalled : uint8_t { world_position_calls_model };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WorldPositionCall {
    WorldPositionCalled called{};
    uint8_t argument_count{};
    WorldPositionRef arguments[3]{};
    WorldPositionRef result{};
};

inline constexpr WorldPositionCall world_position_calls[] = {
    {world_position_calls_model,
     3,
     {{-2, 0}, {world_position_arena, 0}, {-1, 1}},
     {world_position_arena, 280}},
    {world_position_calls_model,
     3,
     {{-2, 0}, {world_position_arena, 0}, {-1, 2}},
     {world_position_arena, 280}},
    {world_position_calls_model,
     3,
     {{-2, 0}, {world_position_arena, 0}, {-1, 4294967295}},
     {world_position_arena, 280}},
};

// End of reference cases qksjmytysj.
// Reference cases, generated: set njvpnmtnkn, 5 cases. Do not edit by hand.
enum PieceCenterBuffer : int8_t { piece_center_result, piece_center_arena };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PieceCenterRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PieceCenterCase {
    PieceCenterRef unit{};
    PieceCenterRef out{};
    int32_t index{};
    int32_t arena_origin[3]{};
    int32_t arena_count{};
    int32_t arena_vertices[12]{};
    /// Index into piece_center_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PieceCenterCase piece_center_cases[] = {
    {{piece_center_arena, 0},
     {piece_center_result, 0},
     1,
     {201, -53, -130},
     3,
     {7, -4, -9, -2, -5, 3, 31, -1, -12, 1000, 1000, 1000},
     0,
     9},
    {{piece_center_arena, 0},
     {piece_center_result, 0},
     1,
     {201, -53, -130},
     1,
     {17, -29, 35, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000},
     9,
     9},
    {{piece_center_arena, 0},
     {piece_center_result, 0},
     1,
     {201, -53, -130},
     0,
     {1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000},
     18,
     9},
    {{piece_center_arena, 0},
     {piece_center_result, 0},
     1,
     {201, -53, -130},
     -1,
     {1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000},
     27,
     9},
    {{piece_center_arena, 0},
     {piece_center_result, 0},
     1,
     {-2147483647, (-2147483647 - 1), -2147483646},
     3,
     {2, 7, 4, 6, -11, 1, -13, 3, -45, 1000, 1000, 1000},
     36,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PieceCenterChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PieceCenterChange piece_center_changes[] = {
    {piece_center_result, 0, 0xd7},  {piece_center_result, 4, 0xc9},
    {piece_center_result, 5, 0xff},  {piece_center_result, 6, 0xff},
    {piece_center_result, 7, 0xff},  {piece_center_result, 8, 0x7a},
    {piece_center_result, 9, 0xff},  {piece_center_result, 10, 0xff},
    {piece_center_result, 11, 0xff}, {piece_center_result, 0, 0xd1},
    {piece_center_result, 4, 0xbd},  {piece_center_result, 5, 0xff},
    {piece_center_result, 6, 0xff},  {piece_center_result, 7, 0xff},
    {piece_center_result, 8, 0x8f},  {piece_center_result, 9, 0xff},
    {piece_center_result, 10, 0xff}, {piece_center_result, 11, 0xff},
    {piece_center_result, 0, 0xc9},  {piece_center_result, 4, 0xcb},
    {piece_center_result, 5, 0xff},  {piece_center_result, 6, 0xff},
    {piece_center_result, 7, 0xff},  {piece_center_result, 8, 0x7e},
    {piece_center_result, 9, 0xff},  {piece_center_result, 10, 0xff},
    {piece_center_result, 11, 0xff}, {piece_center_result, 0, 0xc9},
    {piece_center_result, 4, 0xcb},  {piece_center_result, 5, 0xff},
    {piece_center_result, 6, 0xff},  {piece_center_result, 7, 0xff},
    {piece_center_result, 8, 0x7e},  {piece_center_result, 9, 0xff},
    {piece_center_result, 10, 0xff}, {piece_center_result, 11, 0xff},
    {piece_center_result, 0, 0xfe},  {piece_center_result, 1, 0xff},
    {piece_center_result, 2, 0xff},  {piece_center_result, 3, 0x7f},
    {piece_center_result, 4, 0xfe},  {piece_center_result, 5, 0xff},
    {piece_center_result, 6, 0xff},  {piece_center_result, 7, 0x7f},
    {piece_center_result, 8, 0xee},  {piece_center_result, 9, 0xff},
    {piece_center_result, 10, 0xff}, {piece_center_result, 11, 0x7f},
};
// End of reference cases njvpnmtnkn.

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
    }
}

// Reference cases, generated: set ymkhtyskjw, 4 cases. Do not edit by hand.
enum WeaponSelectionBuffer : int8_t { weapon_selection_unit, weapon_selection_answer };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WeaponSelectionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WeaponSelectionCase {
    WeaponSelectionRef p_unit{};
    uint32_t slot{};
    uint32_t unit_script{};
    int32_t answer_piece{};
    int32_t result{};
    /// Index into weapon_selection_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WeaponSelectionCase weapon_selection_cases[] = {
    {{weapon_selection_unit, 0}, 42495u, 34u, 305419896, 305419896, 0, 1},
    {{weapon_selection_unit, 0}, 256u, 34u, 0, 0, 1, 1},
    {{weapon_selection_unit, 0}, 4294967168u, 34u, -2, -2, 2, 1},
    {{weapon_selection_unit, 0}, 0u, 34u, 1, 1, 3, 1},
};

enum WeaponSelectionCalled : uint8_t { weapon_selection_calls_query };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WeaponSelectionCall {
    WeaponSelectionCalled called{};
    uint8_t argument_count{};
    WeaponSelectionRef arguments[6]{};
    WeaponSelectionRef result{};
};

inline constexpr WeaponSelectionCall weapon_selection_calls[] = {
    {weapon_selection_calls_query,
     6,
     {{-1, 34}, {-3, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}},
     {-1, 1}},
    {weapon_selection_calls_query,
     6,
     {{-1, 34}, {-3, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {weapon_selection_calls_query,
     6,
     {{-1, 34}, {-3, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}},
     {-1, 1}},
    {weapon_selection_calls_query,
     6,
     {{-1, 34}, {-3, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}},
     {-1, 1}},
};
// End of reference cases ymkhtyskjw.

// Reference cases, generated: set mhwtyrqtvx, 5 cases. Do not edit by hand.
enum WeaponPositionBuffer : int8_t {
    weapon_position_unit,
    weapon_position_answer,
    weapon_position_point,
    weapon_position_machine,
    weapon_position_model,
    weapon_position_first,
    weapon_position_second
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WeaponPositionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WeaponPositionCase {
    WeaponPositionRef p_unit{};
    WeaponPositionRef p_point{};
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

inline constexpr WeaponPositionCase weapon_position_cases[] = {
    {{weapon_position_unit, 0}, {weapon_position_point, 0}, 42495u, -2, 34u, 1, 0, 4, 0, 1},
    {{weapon_position_unit, 0}, {weapon_position_point, 0}, 511u, -1, 34u, 0, 4, 4, 1, 1},
    {{weapon_position_unit, 0}, {weapon_position_point, 0}, 1u, 0, 34u, 1, 8, 4, 2, 0},
    {{weapon_position_unit, 0}, {weapon_position_point, 0}, 1u, 1, 34u, 0, 12, 4, 2, 0},
    {{weapon_position_unit, 0}, {weapon_position_point, 0}, 0u, -1, 34u, -1, 16, 4, 2, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WeaponPositionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WeaponPositionChange weapon_position_changes[] = {
    {weapon_position_point, 0, 0x72}, {weapon_position_point, 4, 0xe1},
    {weapon_position_point, 8, 0x08}, {weapon_position_point, 9, 0x01},
    {weapon_position_point, 0, 0x6f}, {weapon_position_point, 4, 0xde},
    {weapon_position_point, 8, 0x0b}, {weapon_position_point, 9, 0x01},
    {weapon_position_point, 0, 0x6f}, {weapon_position_point, 4, 0xde},
    {weapon_position_point, 8, 0x0b}, {weapon_position_point, 9, 0x01},
    {weapon_position_point, 0, 0x72}, {weapon_position_point, 4, 0xe1},
    {weapon_position_point, 8, 0x08}, {weapon_position_point, 9, 0x01},
    {weapon_position_point, 0, 0x64}, {weapon_position_point, 4, 0xc8},
    {weapon_position_point, 8, 0x2c}, {weapon_position_point, 9, 0x01},
};

enum WeaponPositionCalled : uint8_t { weapon_position_calls_query };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WeaponPositionCall {
    WeaponPositionCalled called{};
    uint8_t argument_count{};
    WeaponPositionRef arguments[6]{};
    WeaponPositionRef result{};
};

inline constexpr WeaponPositionCall weapon_position_calls[] = {
    {weapon_position_calls_query,
     6,
     {{-1, 34}, {-3, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}},
     {-1, 1}},
    {weapon_position_calls_query,
     6,
     {{-1, 34}, {-3, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {weapon_position_calls_query,
     6,
     {{-1, 34}, {-3, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}},
     {-1, 1}},
};
// End of reference cases mhwtyrqtvx.

// Reference cases, generated: set pyxhxhnyyn, 5 cases. Do not edit by hand.
enum AimPositionBuffer : int8_t {
    aim_position_unit,
    aim_position_answer,
    aim_position_point,
    aim_position_machine,
    aim_position_model,
    aim_position_first,
    aim_position_second
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AimPositionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AimPositionCase {
    AimPositionRef p_unit{};
    AimPositionRef p_point{};
    uint32_t slot{};
    uint32_t unit_script{};
    int32_t answer_piece{};
    /// Index into aim_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into aim_position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AimPositionCase aim_position_cases[] = {
    {{aim_position_unit, 0}, {aim_position_point, 0}, 2815u, 34u, 1, 0, 4, 0, 1},
    {{aim_position_unit, 0}, {aim_position_point, 0}, 384u, 34u, 0, 4, 4, 1, 2},
    {{aim_position_unit, 0}, {aim_position_point, 0}, 511u, 34u, -2, 8, 4, 3, 1},
    {{aim_position_unit, 0}, {aim_position_point, 0}, 510u, 34u, -1, 12, 4, 4, 2},
    {{aim_position_unit, 0}, {aim_position_point, 0}, 0u, 34u, 0, 16, 4, 6, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AimPositionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AimPositionChange aim_position_changes[] = {
    {aim_position_point, 0, 0x72}, {aim_position_point, 4, 0xe1}, {aim_position_point, 8, 0x08},
    {aim_position_point, 9, 0x01}, {aim_position_point, 0, 0x6f}, {aim_position_point, 4, 0xde},
    {aim_position_point, 8, 0x0b}, {aim_position_point, 9, 0x01}, {aim_position_point, 0, 0x64},
    {aim_position_point, 4, 0xc8}, {aim_position_point, 8, 0x2c}, {aim_position_point, 9, 0x01},
    {aim_position_point, 0, 0x64}, {aim_position_point, 4, 0xc8}, {aim_position_point, 8, 0x2c},
    {aim_position_point, 9, 0x01}, {aim_position_point, 0, 0x6f}, {aim_position_point, 4, 0xde},
    {aim_position_point, 8, 0x0b}, {aim_position_point, 9, 0x01},
};

enum AimPositionCalled : uint8_t { aim_position_calls_query };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AimPositionCall {
    AimPositionCalled called{};
    uint8_t argument_count{};
    AimPositionRef arguments[6]{};
    AimPositionRef result{};
};

inline constexpr AimPositionCall aim_position_calls[] = {
    {aim_position_calls_query, 6, {{-1, 34}, {-3, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {aim_position_calls_query, 6, {{-1, 34}, {-3, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {aim_position_calls_query, 6, {{-1, 34}, {-3, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {aim_position_calls_query, 6, {{-1, 34}, {-3, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {aim_position_calls_query, 6, {{-1, 34}, {-3, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {aim_position_calls_query, 6, {{-1, 34}, {-3, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {aim_position_calls_query, 6, {{-1, 34}, {-3, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
};
// End of reference cases pyxhxhnyyn.

// Reference cases, generated: set mrmtwgmxgt, 2 cases. Do not edit by hand.
enum SweetPositionBuffer : int8_t {
    sweet_position_unit,
    sweet_position_answer,
    sweet_position_point,
    sweet_position_machine,
    sweet_position_model,
    sweet_position_first,
    sweet_position_second
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SweetPositionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SweetPositionCase {
    SweetPositionRef p_unit{};
    SweetPositionRef p_point{};
    uint32_t unit_script{};
    int32_t answer_piece{};
    /// Index into sweet_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sweet_position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SweetPositionCase sweet_position_cases[] = {
    {{sweet_position_unit, 0}, {sweet_position_point, 0}, 34u, 1, 0, 4, 0, 1},
    {{sweet_position_unit, 0}, {sweet_position_point, 0}, 34u, 0, 4, 4, 1, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SweetPositionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SweetPositionChange sweet_position_changes[] = {
    {sweet_position_point, 0, 0x7b},
    {sweet_position_point, 4, 0xe5},
    {sweet_position_point, 8, 0x0b},
    {sweet_position_point, 9, 0x01},
    {sweet_position_point, 0, 0x5a},
    {sweet_position_point, 4, 0xd8},
    {sweet_position_point, 8, 0x42},
    {sweet_position_point, 9, 0x01},
};

enum SweetPositionCalled : uint8_t { sweet_position_calls_query };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SweetPositionCall {
    SweetPositionCalled called{};
    uint8_t argument_count{};
    SweetPositionRef arguments[6]{};
    SweetPositionRef result{};
};

inline constexpr SweetPositionCall sweet_position_calls[] = {
    {sweet_position_calls_query,
     6,
     {{-1, 34}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 1}},
    {sweet_position_calls_query,
     6,
     {{-1, 34}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases mrmtwgmxgt.

// Reference cases, generated: set sqwzwkkzgx, 3 cases. Do not edit by hand.
enum NanoPositionBuffer : int8_t {
    nano_position_unit,
    nano_position_answer,
    nano_position_point,
    nano_position_machine,
    nano_position_model,
    nano_position_first,
    nano_position_second
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NanoPositionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NanoPositionCase {
    NanoPositionRef p_unit{};
    NanoPositionRef p_point{};
    uint32_t unit_script{};
    int32_t answer_piece{};
    /// Index into nano_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into nano_position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NanoPositionCase nano_position_cases[] = {
    {{nano_position_unit, 0}, {nano_position_point, 0}, 34u, 1, 0, 4, 0, 1},
    {{nano_position_unit, 0}, {nano_position_point, 0}, 34u, 0, 4, 4, 1, 1},
    {{nano_position_unit, 0}, {nano_position_point, 0}, 34u, -1, 8, 4, 2, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NanoPositionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr NanoPositionChange nano_position_changes[] = {
    {nano_position_point, 0, 0x72},
    {nano_position_point, 4, 0xe1},
    {nano_position_point, 8, 0x08},
    {nano_position_point, 9, 0x01},
    {nano_position_point, 0, 0x6f},
    {nano_position_point, 4, 0xde},
    {nano_position_point, 8, 0x0b},
    {nano_position_point, 9, 0x01},
    {nano_position_point, 0, 0x64},
    {nano_position_point, 4, 0xc8},
    {nano_position_point, 8, 0x2c},
    {nano_position_point, 9, 0x01},
};

enum NanoPositionCalled : uint8_t { nano_position_calls_query };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NanoPositionCall {
    NanoPositionCalled called{};
    uint8_t argument_count{};
    NanoPositionRef arguments[6]{};
    NanoPositionRef result{};
};

inline constexpr NanoPositionCall nano_position_calls[] = {
    {nano_position_calls_query,
     6,
     {{-1, 34}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 1}},
    {nano_position_calls_query,
     6,
     {{-1, 34}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {nano_position_calls_query,
     6,
     {{-1, 34}, {-3, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 1}},
};
// End of reference cases sqwzwkkzgx.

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
    for (const auto& row : weapon_selection_cases) {
        const auto piece = run_piece_query(
            row,
            weapon_selection_calls,
            "QueryWeapon",
            row.slot,
            [&](QueryModel& model, const ScriptCallHooks& hooks) {
                return calls::sim_query_weapon(model.unit, row.slot, hooks);
            }
        );
        OA_CHECK(piece == row.result);
    }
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
    for (const auto& row : aim_position_cases) {
        const auto point = run_piece_query(
            row,
            aim_position_calls,
            "AimFrom",
            row.slot,
            [&](QueryModel& model, const ScriptCallHooks& hooks) {
                return calls::sim_query_aim_from(model.unit, model.table(), row.slot, hooks);
            }
        );
        check_query_point(point, row, aim_position_changes);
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

// Reference cases, generated: set jpgmvqgphr, 2 cases. Do not edit by hand.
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

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReuseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReuseCase {
    const char* name{};
    ReuseRef owner{};
    ReuseRef input{};
    uint32_t request_flags{};
    uint8_t options_blood{};
    ReuseRef settings{};
    /// Index into reuse_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ReuseCase reuse_cases[] = {
    {"replace", {reuse_pool, 0}, {reuse_request, 0}, 191u, 0u, {reuse_config, 0}, 0, 2},
    {"exact", {reuse_pool, 0}, {reuse_request, 0}, 191u, 0u, {reuse_config, 0}, 2, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReuseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReuseChange reuse_changes[] = {
    {reuse_machine, 4, 0x00},
    {reuse_machine, 558, 0x00},
    {reuse_machine, 4, 0x00},
    {reuse_machine, 558, 0x00},
};
// End of reference cases jpgmvqgphr.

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

#ifndef _WIN32
using oa::kingdoms::sim::script::test::expect_abort;
using oa::kingdoms::sim::script::test::expect_abort_message;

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
    (void)query_blood_point(&unit, nullptr, point, direction, hooks);
}

void abort_refresh() {
    KingdomsUnit unit{};
    WorldVec point{};
    WorldVec direction{};
    ScriptCallHooks hooks{};
    hooks.query_script =
        [](void*, oa_ref32, const char*, int32_t* first, int32_t*, int32_t*, int32_t*) {
            *first = 0;
            return int32_t{1};
        };
    (void)query_blood_point(&unit, nullptr, point, direction, hooks);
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
    (void)query_blood_point(&unit, &piece, point, direction, hooks);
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
#endif

} // namespace

void check_machine();
void check_values();
void check_program();
#ifndef _WIN32
void exhaust_owner_title();
#endif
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
#ifndef _WIN32
    expect_abort(
        [] {
            namespace script = oa::kingdoms::sim::script;
            script::calls::PieceMachine machines[2]{};
            script::values::ValueWorld world{};
            world.machines = {machines, 1};
            KingdomsUnit unit{};
            unit.script_machine = 2;
            script::values::cob_set_unit_value(world, unit, 31, 0);
        },
        "script_machine"
    );
    expect_abort(
        [] {
            KingdomsUnit unit{};
            (void)oa::kingdoms::sim::script::values::cob_query_unit_value({}, unit, 32, 0, 0);
        },
        "veteran_level"
    );
    expect_abort_message(exhaust_owner_title, "script owner title storage exhausted\n");
    expect_abort(abort_turn, "start_named_script");
    expect_abort(abort_query, "query_script");
    expect_abort(abort_refresh, "refresh_piece_transforms");
    expect_abort(abort_vertices, "resolve_vertices");
    expect_abort(abort_occupy, "start_named_script");
    expect_abort(
        [] {
            LaunchFixture f(launch_cases[0]);
            f.hooks.make_emitter = nullptr;
            f.launch();
        },
        "make_emitter"
    );
    expect_abort(
        [] {
            LaunchFixture f(launch_cases[0]);
            f.hooks.place_emitter = nullptr;
            f.launch();
        },
        "place_emitter"
    );
    expect_abort(
        [] {
            FlightFixture f;
            f.block.machine.spray_emitter = 77;
            calls::release_flying_slot(f.store, 99, {});
        },
        "drop_emitter"
    );
    expect_abort(
        [] {
            FlightFixture f;
            calls::release_flying_slot(f.store, 99, {});
        },
        "free_surface"
    );
    expect_abort(
        [] {
            FlightFixture f;
            f.block.request.piece = 548;
            f.block.request.lifetime = 2;
            f.block.request.flags = 16;
            calls::tick_flying_pieces(f.store, KingdomsGame{}, {}, 0, 0, {});
        },
        "effect"
    );
    expect_abort(
        [] {
            FlightFixture f;
            f.block.request.piece = 548;
            f.block.request.lifetime = 2;
            f.block.request.position.y = 2031616;
            f.block.machine.spray_emitter = 77;
            calls::tick_flying_pieces(f.store, KingdomsGame{}, {}, 0, 0, {});
        },
        "step_emitter"
    );
#endif
    return oa::test::check_exit_status();
}
