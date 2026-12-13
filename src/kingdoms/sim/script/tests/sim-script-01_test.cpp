// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A clamped turn, piece angles packed with the unit, the blood piece, and the
// occupy code at sea. The flying-piece pool is called with this game's
// settings. Expected counts are literals. An unset call ends the program and
// names it.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/sim/debris_pool.hpp"
#include "oa/test/check.hpp"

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

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::script::calls::PackedPieceAngles;
using oa::kingdoms::sim::script::calls::ScriptCallHooks;
using oa::kingdoms::sim::script::calls::ScriptPiece;
using oa::kingdoms::sim::script::calls::ScriptPiecePoints;
using oa::kingdoms::sim::script::calls::TurnStep;
using oa::kingdoms::sim::script::calls::WorldVec;
using oa::kingdoms::sim::script::calls::pack_piece_angles;
using oa::kingdoms::sim::script::calls::query_blood_point;
using oa::kingdoms::sim::script::calls::turn_direction;
using oa::kingdoms::sim::script::calls::update_sfx_occupy;

struct Started {
    TurnStep* turn{};
    int calls{};
    uint32_t script{};
    const char* name{};
    int32_t arg0{};
    int32_t arg1{};
    int32_t arg2{};
    int32_t arg3{};
    int32_t arg4{};
    int32_t arg5{};
    int32_t arg6{};
    int16_t degrees_during{};
};

void record_start(
    void* context,
    uint32_t script,
    const char* name,
    int32_t arg0,
    int32_t arg1,
    int32_t arg2,
    int32_t arg3,
    int32_t arg4,
    int32_t arg5,
    int32_t arg6
) {
    auto* started = static_cast<Started*>(context);
    started->calls += 1;
    started->script = script;
    started->name = name;
    started->arg0 = arg0;
    started->arg1 = arg1;
    started->arg2 = arg2;
    started->arg3 = arg3;
    started->arg4 = arg4;
    started->arg5 = arg5;
    started->arg6 = arg6;
    started->degrees_during = started->turn->started_degrees;
}

struct Blood {
    ScriptPiece* pieces{};
    ScriptPiecePoints* points{};
    int queries{};
    int refreshes{};
    int32_t first_on_entry{};
};

void record_query(
    void* context, uint32_t /*script*/, const char* name, int32_t* first, int32_t, int32_t, int32_t
) {
    auto* blood = static_cast<Blood*>(context);
    blood->queries += 1;
    blood->first_on_entry = *first;
    OA_CHECK(std::strcmp(name, "QueryBlood") == 0);
    *first = 1;
}

void record_refresh(void* context, KingdomsUnit* /*unit*/) {
    auto* blood = static_cast<Blood*>(context);
    blood->refreshes += 1;
    blood->pieces[1].points_slot = 0;
    blood->points[0].origin_x = 4;
    blood->points[0].origin_y = 5;
    blood->points[0].origin_z = 6;
    blood->points[0].second_x = 14;
    blood->points[0].second_y = 25;
    blood->points[0].second_z = 9;
}

void check_published() {
    using oa::kingdoms::sim::script::calls::aim_from_name;
    using oa::kingdoms::sim::script::calls::air_occupy_code;
    using oa::kingdoms::sim::script::calls::query_weapon_name;
    using oa::kingdoms::sim::script::calls::script_piece_array_offset;
    const auto names = oa::kingdoms::sim::script::not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.empty());
    OA_CHECK(oa::kingdoms::sim::script::calls::not_implemented_routines().empty());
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
    if (want_calls != 0) {
        OA_CHECK(recorded.script == 0x11);
        OA_CHECK(std::strcmp(recorded.name, "TurnDirection") == 0);
        OA_CHECK(recorded.arg0 == 0);
        OA_CHECK(recorded.arg1 == 1);
        OA_CHECK(recorded.arg2 == 1);
        OA_CHECK(recorded.arg3 == want_degrees);
        OA_CHECK(recorded.arg4 == 0);
        OA_CHECK(recorded.arg5 == 0);
        OA_CHECK(recorded.arg6 == 0);
        OA_CHECK(recorded.degrees_during == started);
    }
}

void check_turns() {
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

void check_angles() {
    KingdomsUnit unit{};
    unit.bank = 3;
    unit.heading = 1;
    unit.pitch = 0x7fff;
    ScriptPiece pieces[2]{};
    pieces[0].bank = 9;
    pieces[0].heading = 9;
    pieces[0].pitch = 9;
    pieces[1].bank = 0x7fff;
    pieces[1].heading = 10;
    pieces[1].pitch = 1;
    PackedPieceAngles packed{};
    pack_piece_angles(packed, unit, pieces, 1);
    OA_CHECK(packed.bank == -32766);
    OA_CHECK(packed.heading == 11);
    OA_CHECK(packed.pitch == -32768);
}

void check_blood() {
    Blood blood{};
    ScriptPiece pieces[2]{};
    ScriptPiecePoints points[1]{};
    pieces[1].points_slot = 0;
    points[0].origin_x = 1;
    points[0].origin_y = 1;
    points[0].origin_z = 1;
    blood.pieces = pieces;
    blood.points = points;
    ScriptCallHooks hooks{};
    hooks.context = &blood;
    hooks.query_script = record_query;
    hooks.refresh_piece_transforms = record_refresh;

    WorldVec point{};
    WorldVec direction{};
    OA_CHECK(!query_blood_point(nullptr, pieces, points, point, direction, hooks));
    OA_CHECK(blood.queries == 0);

    KingdomsUnit unit{};
    unit.script = 0x22;
    unit.pos_x = 100;
    unit.pos_y = 200;
    unit.pos_z = 300;
    OA_CHECK(query_blood_point(&unit, pieces, points, point, direction, hooks));
    OA_CHECK(blood.queries == 1);
    OA_CHECK(blood.refreshes == 1);
    OA_CHECK(blood.first_on_entry == -1);
    OA_CHECK(point.x == 104);
    OA_CHECK(point.y == 205);
    OA_CHECK(point.z == 294);
    OA_CHECK(direction.x == 10);
    OA_CHECK(direction.y == 20);
    OA_CHECK(direction.z == -3);

    blood.queries = 0;
    blood.refreshes = 0;
    hooks.query_script = [](
                             void*, uint32_t, const char*, int32_t* first, int32_t, int32_t, int32_t
                         ) { *first = -1; };
    point = {};
    OA_CHECK(!query_blood_point(&unit, pieces, points, point, direction, hooks));
    OA_CHECK(blood.refreshes == 0);
    OA_CHECK(point.x == 0);
    OA_CHECK(point.y == 0);
    OA_CHECK(point.z == 0);
    OA_CHECK(direction.x == 10);
    OA_CHECK(direction.y == 20);
    OA_CHECK(direction.z == -3);
}

struct OccupySeen {
    KingdomsUnit* unit{};
    int calls{};
    uint32_t script{};
    const char* name{};
    int32_t arg0{};
    int32_t arg1{};
    int32_t arg2{};
    int32_t arg3{};
    int32_t arg4{};
    int32_t arg5{};
    int32_t arg6{};
    uint32_t stored_during{};
};

void record_occupy(
    void* context,
    uint32_t script,
    const char* name,
    int32_t arg0,
    int32_t arg1,
    int32_t arg2,
    int32_t arg3,
    int32_t arg4,
    int32_t arg5,
    int32_t arg6
) {
    auto* seen = static_cast<OccupySeen*>(context);
    seen->calls += 1;
    seen->script = script;
    seen->name = name;
    seen->arg0 = arg0;
    seen->arg1 = arg1;
    seen->arg2 = arg2;
    seen->arg3 = arg3;
    seen->arg4 = arg4;
    seen->arg5 = arg5;
    seen->arg6 = arg6;
    seen->stored_during = seen->unit->sfx_occupy;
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
    OccupySeen seen{};
    seen.unit = &unit;
    ScriptCallHooks hooks{};
    hooks.context = &seen;
    hooks.start_named_script = record_occupy;
    update_sfx_occupy(unit, definition, sea, hooks);
    if (unit.sfx_occupy != want || seen.calls != want_calls)
        std::printf("%s code %u calls %d\n", label, unit.sfx_occupy, seen.calls);
    OA_CHECK(unit.sfx_occupy == want);
    OA_CHECK(seen.calls == want_calls);
    OA_CHECK(unit.flags == flags);
    if (want_calls == 0)
        return;
    OA_CHECK(seen.script == 0x33);
    OA_CHECK(std::strcmp(seen.name, "setSFXoccupy") == 0);
    OA_CHECK(seen.arg0 == 0);
    OA_CHECK(seen.arg1 == 1);
    OA_CHECK(seen.arg2 == 1);
    OA_CHECK(seen.arg3 == static_cast<int32_t>(want));
    OA_CHECK(seen.arg4 == 0);
    OA_CHECK(seen.arg5 == 0);
    OA_CHECK(seen.arg6 == 0);
    OA_CHECK(seen.stored_during == stored);
}

void check_occupy() {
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

struct FlyVec {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

struct FlyPiece {
    bool live{};
    int32_t lifetime{};
    uint32_t flags{};
    FlyVec velocity{};
    FlyVec position{};
    int32_t spin_rate[3]{};
    int16_t spin[3]{};
    int32_t emitter{};
};

oa::sim::debris_pool::PieceFields<FlyPiece, FlyVec> fly_fields() {
    return {
        &FlyPiece::live,
        &FlyPiece::lifetime,
        &FlyPiece::flags,
        &FlyPiece::velocity,
        &FlyPiece::position,
        &FlyPiece::spin_rate,
        &FlyPiece::spin,
    };
}

void check_debris() {
    namespace pool = oa::sim::debris_pool;
    const auto fields = fly_fields();

    FlyPiece slots[100]{};
    OA_CHECK(pool::find_free_slot(slots, 100, &FlyPiece::live) == 0);
    slots[0].live = true;
    OA_CHECK(pool::find_free_slot(slots, 100, &FlyPiece::live) == 1);
    for (int32_t index = 0; index < 100; ++index)
        slots[index].live = true;
    slots[99].live = false;
    OA_CHECK(pool::find_free_slot(slots, 100, &FlyPiece::live) == 99);
    slots[99].live = true;
    OA_CHECK(pool::find_free_slot(slots, 100, &FlyPiece::live) == -1);

    FlyPiece held[1]{};
    FlyPiece incoming{};
    incoming.flags = 0x44;
    incoming.emitter = 77;
    incoming.lifetime = 4;
    OA_CHECK(pool::claim_slot(held, 1, incoming, fields, 0u));
    OA_CHECK(held[0].live);
    OA_CHECK(held[0].emitter == 77);
    OA_CHECK(held[0].flags == 0x44);
    OA_CHECK(held[0].lifetime == 4);
    FlyPiece refused{};
    OA_CHECK(!pool::claim_slot(held, 1, refused, fields, 0u));

    int lands = 0;
    int waters = 0;
    int moves = 0;
    FlyPiece flying{};
    flying.lifetime = 2;
    flying.flags = 0x08;
    flying.position.x = -1;
    flying.position.y = 0x30000;
    flying.velocity.x = 2;
    flying.velocity.y = 0x20000;
    flying.velocity.z = 0x20;
    flying.spin[0] = 10;
    flying.spin[1] = 20;
    flying.spin[2] = 30;
    flying.spin_rate[0] = 1;
    flying.spin_rate[1] = 2;
    flying.spin_rate[2] = 4;
    const bool stayed = pool::settle_piece(
        flying,
        fields,
        0x10000,
        false,
        0,
        [](const FlyPiece&) { return true; },
        [](const FlyPiece&) { return true; },
        [&](const FlyPiece&) { lands += 1; },
        [&](const FlyPiece&) { waters += 1; },
        [&](const FlyPiece&) { moves += 1; }
    );
    OA_CHECK(stayed);
    OA_CHECK(moves == 1);
    OA_CHECK(lands == 0);
    OA_CHECK(waters == 0);
    OA_CHECK(flying.position.x == 1);
    OA_CHECK(flying.position.y == 0x50000);
    OA_CHECK(flying.position.z == 0x20);
    OA_CHECK(flying.velocity.y == 0x10000);
    OA_CHECK(flying.lifetime == 1);
    OA_CHECK(flying.spin[0] == 12);
    OA_CHECK(flying.spin[1] == 24);
    OA_CHECK(flying.spin[2] == 31);

    FlyPiece coasting{};
    coasting.lifetime = 4;
    coasting.velocity.y = 0x20000;
    const bool coasted = pool::settle_piece(
        coasting,
        fields,
        0x10000,
        false,
        0,
        [](const FlyPiece&) { return true; },
        [](const FlyPiece&) { return true; },
        [](const FlyPiece&) {},
        [](const FlyPiece&) {},
        [](const FlyPiece&) {}
    );
    OA_CHECK(coasted);
    OA_CHECK(coasting.velocity.y == 0x20000);
    OA_CHECK(coasting.position.y == 0x20000);

    FlyPiece grounded{};
    grounded.lifetime = 5;
    grounded.flags = 0x10;
    grounded.position.y = 50;
    grounded.velocity.y = 0x20000;
    lands = 0;
    waters = 0;
    moves = 0;
    const bool on_ground = pool::settle_piece(
        grounded,
        fields,
        0x10000,
        false,
        0,
        [](const FlyPiece&) { return true; },
        [](const FlyPiece&) { return false; },
        [&](const FlyPiece&) { lands += 1; },
        [&](const FlyPiece&) { waters += 1; },
        [&](const FlyPiece&) { moves += 1; }
    );
    OA_CHECK(!on_ground);
    OA_CHECK(lands == 1);
    OA_CHECK(waters == 0);
    OA_CHECK(moves == 0);
    OA_CHECK(grounded.position.y == 50);
    OA_CHECK(grounded.velocity.y == 0x20000);

    FlyPiece quiet_ground{};
    quiet_ground.lifetime = 5;
    quiet_ground.flags = 0;
    quiet_ground.position.y = 50;
    lands = 0;
    const bool quiet_hit = pool::settle_piece(
        quiet_ground,
        fields,
        0,
        false,
        0,
        [](const FlyPiece&) { return true; },
        [](const FlyPiece&) { return false; },
        [&](const FlyPiece&) { lands += 1; },
        [](const FlyPiece&) {},
        [](const FlyPiece&) {}
    );
    OA_CHECK(!quiet_hit);
    OA_CHECK(lands == 0);
    OA_CHECK(quiet_ground.position.y == 50);

    FlyPiece wet{};
    wet.lifetime = 5;
    wet.flags = 0x10;
    wet.position.y = 8;
    waters = 0;
    lands = 0;
    const bool in_sea = pool::settle_piece(
        wet,
        fields,
        0,
        false,
        0,
        [](const FlyPiece&) { return false; },
        [](const FlyPiece&) { return false; },
        [&](const FlyPiece&) { lands += 1; },
        [&](const FlyPiece&) { waters += 1; },
        [](const FlyPiece&) {}
    );
    OA_CHECK(!in_sea);
    OA_CHECK(waters == 1);
    OA_CHECK(lands == 0);
    OA_CHECK(wet.position.y == 8);

    FlyPiece dry_sea{};
    dry_sea.lifetime = 5;
    dry_sea.position.y = 8;
    waters = 0;
    const bool dry = pool::settle_piece(
        dry_sea,
        fields,
        0,
        false,
        0,
        [](const FlyPiece&) { return false; },
        [](const FlyPiece&) { return true; },
        [](const FlyPiece&) {},
        [&](const FlyPiece&) { waters += 1; },
        [](const FlyPiece&) {}
    );
    OA_CHECK(!dry);
    OA_CHECK(waters == 0);
    OA_CHECK(dry_sea.position.y == 8);

    FlyPiece spent{};
    spent.lifetime = 0;
    spent.position.y = 9;
    moves = 0;
    const bool dead = pool::settle_piece(
        spent,
        fields,
        0,
        false,
        0,
        [](const FlyPiece&) { return true; },
        [](const FlyPiece&) { return true; },
        [](const FlyPiece&) {},
        [](const FlyPiece&) {},
        [&](const FlyPiece&) { moves += 1; }
    );
    OA_CHECK(!dead);
    OA_CHECK(moves == 0);
    OA_CHECK(spent.position.y == 9);
    OA_CHECK(spent.lifetime == -1);

    FlyPiece requested{};
    requested.lifetime = 2;
    int steps = 0;
    while (pool::settle_piece(
        requested,
        fields,
        0,
        false,
        0,
        [](const FlyPiece&) { return true; },
        [](const FlyPiece&) { return true; },
        [](const FlyPiece&) {},
        [](const FlyPiece&) {},
        [&](const FlyPiece&) { steps += 1; }
    )) {
    }
    OA_CHECK(steps == 2);

    FlyPiece row[2]{};
    row[0].live = true;
    row[0].lifetime = 3;
    row[0].emitter = 1;
    row[1].live = true;
    row[1].lifetime = 3;
    row[1].emitter = 2;
    row[1].flags = 0x10;
    waters = 0;
    pool::settle_slots(row, 2, fields, [&](FlyPiece& piece) {
        return pool::settle_piece(
            piece,
            fields,
            0,
            false,
            0,
            [](const FlyPiece& item) { return item.emitter == 1; },
            [](const FlyPiece&) { return true; },
            [](const FlyPiece&) {},
            [&](const FlyPiece&) { waters += 1; },
            [](const FlyPiece&) {}
        );
    });
    OA_CHECK(row[0].live);
    OA_CHECK(row[0].lifetime == 2);
    OA_CHECK(!row[1].live);
    OA_CHECK(row[1].lifetime == 2);
    OA_CHECK(waters == 1);

    FlyPiece released{};
    released.live = true;
    released.emitter = 5;
    int dropped = 0;
    bool saw_live = false;
    pool::release_slot(released, &FlyPiece::live, [&](FlyPiece& item) {
        dropped += 1;
        saw_live = item.live;
        item.emitter = 0;
    });
    OA_CHECK(dropped == 1);
    OA_CHECK(saw_live);
    OA_CHECK(!released.live);
    OA_CHECK(released.emitter == 0);
    pool::release_slot(released, &FlyPiece::live, [&](FlyPiece&) { dropped += 1; });
    OA_CHECK(dropped == 1);

    FlyPiece batch[2]{};
    batch[1].live = true;
    batch[1].emitter = 8;
    dropped = 0;
    pool::release_all(batch, 2, &FlyPiece::live, [&](FlyPiece& item) {
        dropped += 1;
        OA_CHECK(item.live);
        OA_CHECK(item.emitter == 8);
    });
    OA_CHECK(dropped == 1);
    OA_CHECK(!batch[0].live);
    OA_CHECK(!batch[1].live);
}

#ifndef _WIN32
void expect_abort(void (*body)(), std::string_view name) {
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
        body();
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
    (void)query_blood_point(&unit, nullptr, nullptr, point, direction, hooks);
}

void abort_refresh() {
    KingdomsUnit unit{};
    WorldVec point{};
    WorldVec direction{};
    ScriptCallHooks hooks{};
    hooks.query_script =
        [](void*, uint32_t, const char*, int32_t* first, int32_t, int32_t, int32_t) { *first = 0; };
    (void)query_blood_point(&unit, nullptr, nullptr, point, direction, hooks);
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
void check_pieces();
void check_wind();

int main() {
    check_published();
    check_turns();
    check_angles();
    check_blood();
    check_occupy();
    check_debris();
    check_machine();
    check_values();
    check_program();
    check_pieces();
    check_wind();
#ifndef _WIN32
    expect_abort(abort_turn, "start_named_script");
    expect_abort(abort_query, "query_script");
    expect_abort(abort_refresh, "refresh_piece_transforms");
    expect_abort(abort_occupy, "start_named_script");
#endif
    return oa::test::check_exit_status();
}
