// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Ground aiming, live targets and motion during a spell's flight.
#include "oa/kingdoms/sim/combat.hpp"
#include "oa/test/check.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"

#include <bit>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::combat;
namespace calls = oa::kingdoms::sim::script::calls;

// clang-format off
// Reference cases, generated: set gmhzxpxhsm, 8 cases. Do not edit by hand.
enum GroundRangeBuffer : int8_t { ground_range_actor, ground_range_point, ground_range_weapon, ground_range_behavior, ground_range_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroundRangeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GroundRangeCase {
    const char* name{};
    GroundRangeRef actor_ref{};
    GroundRangeRef point_ref{};
    uint32_t slot{};
    GroundRangeRef actor_weapon0{};
    GroundRangeRef actor_weapon1{};
    GroundRangeRef actor_weapon2{};
    int32_t point_xyz[3]{};
    GroundRangeRef weapon_behavior{};
    GroundRangeRef behavior_table{};
    uint32_t table_check{};
    int32_t result{};
    /// Index into ground_range_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GroundRangeCase ground_range_cases[] = {
    {"empty", {ground_range_actor, 0}, {ground_range_point, 0}, 0u, {-1, 0}, {ground_range_weapon, 0}, {-1, 0}, {-32768, 761, 65537}, {ground_range_behavior, 0}, {ground_range_table, 0}, 9200656u, 0, 0, 0},
    {"disabled", {ground_range_actor, 0}, {ground_range_point, 0}, 2u, {ground_range_weapon, 0}, {-1, 0}, {-1, 0}, {-32768, 761, 65537}, {ground_range_behavior, 0}, {ground_range_table, 0}, 9200656u, 0, 0, 0},
    {"first", {ground_range_actor, 0}, {ground_range_point, 0}, 0u, {ground_range_weapon, 0}, {-1, 0}, {-1, 0}, {-32768, 761, 65537}, {ground_range_behavior, 0}, {ground_range_table, 0}, 9200656u, 7, 0, 1},
    {"second", {ground_range_actor, 0}, {ground_range_point, 0}, 1u, {-1, 0}, {ground_range_weapon, 0}, {-1, 0}, {-32768, 761, 65537}, {ground_range_behavior, 0}, {ground_range_table, 0}, 9200656u, 0, 1, 1},
    {"third", {ground_range_actor, 0}, {ground_range_point, 0}, 2u, {-1, 0}, {-1, 0}, {ground_range_weapon, 0}, {-32768, 761, 65537}, {ground_range_behavior, 0}, {ground_range_table, 0}, 9200656u, 305419776, 2, 1},
    {"signed", {ground_range_actor, 0}, {ground_range_point, 0}, 65281u, {-1, 0}, {ground_range_weapon, 0}, {-1, 0}, {-32768, 761, 65537}, {ground_range_behavior, 0}, {ground_range_table, 0}, 9200656u, -9, 3, 1},
    {"high bits", {ground_range_actor, 0}, {ground_range_point, 0}, 4294967042u, {-1, 0}, {-1, 0}, {ground_range_weapon, 0}, {-32768, 761, 65537}, {ground_range_behavior, 0}, {ground_range_table, 0}, 9200656u, 2147483647, 4, 1},
    {"empty high", {ground_range_actor, 0}, {ground_range_point, 0}, 256u, {-1, 0}, {-1, 0}, {ground_range_weapon, 0}, {-32768, 761, 65537}, {ground_range_behavior, 0}, {ground_range_table, 0}, 9200656u, 0, 5, 0},
};
enum GroundRangeCalled : uint8_t { ground_range_calls_accepts };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroundRangeCall {
    GroundRangeCalled called{};
    uint8_t argument_count{};
    GroundRangeRef arguments[4]{};
    GroundRangeRef result{};
};
inline constexpr GroundRangeCall ground_range_calls[] = {
    {ground_range_calls_accepts, 4, {{ground_range_behavior, 0}, {ground_range_actor, 0}, {ground_range_point, 0}, {ground_range_weapon, 0}}, {-1, 7}},
    {ground_range_calls_accepts, 4, {{ground_range_behavior, 0}, {ground_range_actor, 0}, {ground_range_point, 0}, {ground_range_weapon, 0}}, {-1, 0}},
    {ground_range_calls_accepts, 4, {{ground_range_behavior, 0}, {ground_range_actor, 0}, {ground_range_point, 0}, {ground_range_weapon, 0}}, {-1, 305419776}},
    {ground_range_calls_accepts, 4, {{ground_range_behavior, 0}, {ground_range_actor, 0}, {ground_range_point, 0}, {ground_range_weapon, 0}}, {-1, 4294967287}},
    {ground_range_calls_accepts, 4, {{ground_range_behavior, 0}, {ground_range_actor, 0}, {ground_range_point, 0}, {ground_range_weapon, 0}}, {-1, 2147483647}},
};
// End of reference cases gmhzxpxhsm.

// Reference cases, generated: set rtypvpymkj, 12 cases. Do not edit by hand.
enum GroundAimBuffer : int8_t { ground_aim_actor, ground_aim_point, ground_aim_definition };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroundAimRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GroundAimCase {
    const char* name{};
    GroundAimRef actor_ref{};
    GroundAimRef point_ref{};
    uint32_t slot{};
    GroundAimRef actor_definition{};
    uint32_t actor_dirty{};
    uint32_t actor_flags{};
    uint32_t actor_target0[4]{};
    uint32_t actor_target1[4]{};
    uint32_t actor_target2[4]{};
    int32_t point_xyz[3]{};
    uint32_t definition_traits{};
    /// Index into ground_aim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr GroundAimCase ground_aim_cases[] = {
    {"first", {ground_aim_actor, 0}, {ground_aim_point, 0}, 0u, {ground_aim_definition, 0}, 4294967295u, 2164260864u, {2147483652u, 100u, 4026531841u, 327682u}, {2147483653u, 101u, 4026531842u, 327683u}, {2147483654u, 102u, 4026531843u, 327684u}, {305463295, -53107, 372479}, 1u, 0, 6},
    {"second", {ground_aim_actor, 0}, {ground_aim_point, 0}, 1u, {ground_aim_definition, 0}, 4262002687u, 1090519040u, {2147483652u, 100u, 4026531841u, 327682u}, {2147483653u, 101u, 4026531842u, 327683u}, {2147483654u, 102u, 4026531843u, 327684u}, {-1, -53107, -32768}, 65537u, 6, 4},
    {"third", {ground_aim_actor, 0}, {ground_aim_point, 0}, 2u, {ground_aim_definition, 0}, 32964608u, 2164260864u, {2147483652u, 100u, 4026531841u, 327682u}, {2147483653u, 101u, 4026531842u, 327683u}, {2147483654u, 102u, 4026531843u, 327684u}, {-65537, -53107, 65535}, 65537u, 10, 5},
    {"all slots", {ground_aim_actor, 0}, {ground_aim_point, 0}, 1u, {ground_aim_definition, 0}, 2863289685u, 3238002688u, {2147483652u, 100u, 4026531841u, 327682u}, {2147483653u, 101u, 4026531842u, 327683u}, {2147483654u, 102u, 4026531843u, 327684u}, {65536, -53107, 0}, 65537u, 15, 3},
    {"other slot", {ground_aim_actor, 0}, {ground_aim_point, 0}, 1u, {ground_aim_definition, 0}, 4294967295u, 2164260864u, {2147483652u, 100u, 4026531841u, 327682u}, {2147483653u, 101u, 4026531842u, 327683u}, {2147483654u, 102u, 4026531843u, 327684u}, {0, -53107, 0}, 65537u, 18, 0},
    {"inactive", {ground_aim_actor, 0}, {ground_aim_point, 0}, 0u, {ground_aim_definition, 0}, 32964608u, 1090519040u, {2147483652u, 100u, 4026531841u, 327682u}, {2147483653u, 101u, 4026531842u, 327683u}, {2147483654u, 102u, 4026531843u, 327684u}, {-1, -53107, -1}, 65537u, 18, 0},
    {"marker", {ground_aim_actor, 0}, {ground_aim_point, 0}, 0u, {ground_aim_definition, 0}, 4294967295u, 16777216u, {2147483652u, 100u, 4026531841u, 327682u}, {2147483653u, 101u, 4026531842u, 327683u}, {2147483654u, 102u, 4026531843u, 327684u}, {(-2147483647 - 1), -53107, (-2147483647 - 1)}, 65537u, 18, 5},
    {"last marker", {ground_aim_actor, 0}, {ground_aim_point, 0}, 2u, {ground_aim_definition, 0}, 16777216u, 3238002688u, {2147483652u, 100u, 4026531841u, 327682u}, {2147483653u, 101u, 4026531842u, 327683u}, {2147483654u, 102u, 4026531843u, 327684u}, {2147483647, -53107, -2147418113}, 65537u, 23, 4},
    {"next height", {ground_aim_actor, 0}, {ground_aim_point, 0}, 1u, {ground_aim_definition, 0}, 65536u, 16777216u, {2147483652u, 100u, 4026531841u, 327682u}, {2147483653u, 101u, 4026531842u, 327683u}, {2147483654u, 102u, 4026531843u, 327684u}, {0, -53107, -2147418112}, 1u, 27, 3},
    {"maximum", {ground_aim_actor, 0}, {ground_aim_point, 0}, 2u, {ground_aim_definition, 0}, 0u, 1090519040u, {2147483652u, 100u, 4026531841u, 327682u}, {2147483653u, 101u, 4026531842u, 327683u}, {2147483654u, 102u, 4026531843u, 327684u}, {2147483647, -53107, 2147483647}, 1u, 30, 4},
    {"zero", {ground_aim_actor, 0}, {ground_aim_point, 0}, 0u, {ground_aim_definition, 0}, 2289526357u, 16777216u, {2147483652u, 100u, 4026531841u, 327682u}, {2147483653u, 101u, 4026531842u, 327683u}, {2147483654u, 102u, 4026531843u, 327684u}, {0, -53107, 0}, 1u, 34, 3},
    {"cannot clear unselected", {ground_aim_actor, 0}, {ground_aim_point, 0}, 2u, {ground_aim_definition, 0}, 4294967295u, 16777216u, {2147483652u, 100u, 4026531841u, 327682u}, {2147483653u, 101u, 4026531842u, 327683u}, {2147483654u, 102u, 4026531843u, 327684u}, {3, -53107, (-2147483647 - 1)}, 65537u, 37, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GroundAimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GroundAimChange ground_aim_changes[] = {
    {ground_aim_actor, 16, 0x34},
    {ground_aim_actor, 17, 0x12},
    {ground_aim_actor, 18, 0x05},
    {ground_aim_actor, 19, 0x00},
    {ground_aim_actor, 210, 0x08},
    {ground_aim_actor, 211, 0xfe},
    {ground_aim_actor, 44, 0xff},
    {ground_aim_actor, 45, 0xff},
    {ground_aim_actor, 46, 0xff},
    {ground_aim_actor, 47, 0xff},
    {ground_aim_actor, 72, 0xfe},
    {ground_aim_actor, 73, 0xff},
    {ground_aim_actor, 75, 0x00},
    {ground_aim_actor, 210, 0x00},
    {ground_aim_actor, 211, 0x00},
    {ground_aim_actor, 44, 0x01},
    {ground_aim_actor, 47, 0x00},
    {ground_aim_actor, 210, 0x08},
    {ground_aim_actor, 16, 0x00},
    {ground_aim_actor, 17, 0x80},
    {ground_aim_actor, 18, 0x01},
    {ground_aim_actor, 210, 0x08},
    {ground_aim_actor, 211, 0xfe},
    {ground_aim_actor, 72, 0xff},
    {ground_aim_actor, 73, 0x7f},
    {ground_aim_actor, 74, 0x01},
    {ground_aim_actor, 211, 0x00},
    {ground_aim_actor, 44, 0x00},
    {ground_aim_actor, 46, 0x01},
    {ground_aim_actor, 210, 0x00},
    {ground_aim_actor, 72, 0xff},
    {ground_aim_actor, 73, 0x7f},
    {ground_aim_actor, 74, 0xff},
    {ground_aim_actor, 75, 0x7f},
    {ground_aim_actor, 16, 0x00},
    {ground_aim_actor, 19, 0x00},
    {ground_aim_actor, 210, 0x00},
};
// End of reference cases rtypvpymkj.
// clang-format on

/// The range dispatch uses the original behavior, caster, point and weapon in that order.
void check_ground_range() {
    for (const auto& row : ground_range_cases) {
        KingdomsUnit caster{};
        const map::CellPoint point{row.point_xyz[0], row.point_xyz[1], row.point_xyz[2]};
        KingdomsWeapon weapons[2]{};
        weapons[1].behavior = 31;
        const GroundRangeRef slots[] = {row.actor_weapon0, row.actor_weapon1, row.actor_weapon2};
        for (size_t i = 0; i < std::size(slots); ++i)
            caster.weapons[i].weapon = slots[i].buffer == ground_range_weapon ? 1 : 0;

        struct Dispatch {
            const KingdomsUnit& unit;
            const map::CellPoint& point;
            const KingdomsWeapon& weapon;
            std::span<const GroundRangeCall> remaining;
        } dispatch{
            caster,
            point,
            weapons[1],
            std::span(ground_range_calls).subspan(row.first_call, row.call_count)
        };

        ShotEnv shots{};
        shots.weapons = {weapons, 2};
        core::units::UnitEnv world{};
        world.shots = &shots;
        Announcements env{world};
        env.calls.context = &dispatch;
        env.calls.point_range = [](void* owner,
                                   oa_ref32 behavior,
                                   const KingdomsUnit& unit,
                                   const map::CellPoint& target,
                                   const KingdomsWeapon& spell) -> int32_t {
            auto& observed = *static_cast<Dispatch*>(owner);
            OA_CHECK(!observed.remaining.empty());
            if (observed.remaining.empty())
                return 0;
            const auto& call = observed.remaining.front();
            observed.remaining = observed.remaining.subspan(1);
            OA_CHECK(call.called == ground_range_calls_accepts && call.argument_count == 4);
            OA_CHECK(call.arguments[0].buffer == ground_range_behavior && behavior == 31);
            OA_CHECK(call.arguments[1].buffer == ground_range_actor && &unit == &observed.unit);
            OA_CHECK(call.arguments[2].buffer == ground_range_point && &target == &observed.point);
            OA_CHECK(call.arguments[3].buffer == ground_range_weapon && &spell == &observed.weapon);
            return static_cast<int32_t>(call.result.offset);
        };
        OA_CHECK(sim_weapon_accepts_point(env, caster, point, row.slot) == row.result);
        OA_CHECK(dispatch.remaining.empty());
    }
}

/// Compares all three targets and the rest of the packed caster after a ground order.
void check_ground_aim() {
    for (const auto& row : ground_aim_cases) {
        KingdomsUnitDef type{};
        type.trait_flags = row.definition_traits;
        ShotEnv env{};
        env.definitions = {&type, 1};
        KingdomsUnit caster{};
        caster.flags = row.actor_flags;
        caster.dirty_bits = row.actor_dirty;
        const uint32_t* targets[] = {row.actor_target0, row.actor_target1, row.actor_target2};
        for (size_t i = 0; i < std::size(targets); ++i)
            std::memcpy(caster.weapons[i].block_after_weapon, targets[i], sizeof(WeaponTarget));
        auto expected = caster;
        for (const auto& change :
             std::span(ground_aim_changes).subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == ground_aim_actor && change.offset < sizeof(expected));
            if (change.offset < sizeof(expected))
                reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        const map::CellPoint point{row.point_xyz[0], row.point_xyz[1], row.point_xyz[2]};
        sim_aim_ground(env, caster, point, row.slot);
        OA_CHECK(std::memcmp(&caster, &expected, sizeof caster) == 0);
    }
}

// clang-format off
// Reference cases, generated: set tzsgrxjrzy, 22 cases. Do not edit by hand.
enum SpellPointBuffer : int8_t { spell_point_unit, spell_point_type, spell_point_game, spell_point_pool, spell_point_tiles, spell_point_spell, spell_point_move, spell_point_point };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpellPointRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SpellPointCase {
    const char* name{};
    SpellPointRef actor{};
    SpellPointRef out{};
    uint32_t slot{};
    SpellPointRef unit_type{};
    uint32_t unit_script{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    SpellPointRef unit_spell{};
    uint32_t unit_pick{};
    uint32_t type_traits{};
    SpellPointRef game_first{};
    SpellPointRef game_last{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint8_t game_sea{};
    SpellPointRef game_tiles{};
    uint32_t pool_flags{};
    SpellPointRef pool_motion{};
    int32_t pool_x{};
    int32_t pool_y{};
    int32_t pool_z{};
    uint8_t tiles_h0{};
    uint8_t tiles_h1{};
    uint8_t tiles_h2{};
    uint8_t tiles_h3{};
    uint32_t spell_flags{};
    uint32_t spell_step{};
    int32_t spell_divisor{};
    int32_t move_x{};
    int32_t move_y{};
    int32_t move_z{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    SpellPointRef match{};
    int32_t result{};
    /// Index into spell_point_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spell_point_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SpellPointCase spell_point_cases[] = {
    {"ground", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 786439u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 0, 6, 0, 0},
    {"water", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 65537u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 240u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 6, 6, 0, 0},
    {"off map", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 4294868992u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 12, 7, 0, 0},
    {"zero", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 0u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 19, 4, 0, 0},
    {"none", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 2147483648u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 0, 23, 0, 0, 0},
    {"stale", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 0u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 0, 23, 1, 0, 1},
    {"retiring", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16781312u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 0, 24, 1, 1, 1},
    {"unselected", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 2147483680u, 4096, -65535, 83, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 0, 25, 0, 2, 0},
    {"stationary", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {-1, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 25, 7, 2, 1},
    {"empty", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {-1, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 32, 7, 3, 1},
    {"no lead", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 524288u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 39, 7, 4, 1},
    {"adjacent", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 524287u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 46, 9, 5, 1},
    {"stopped", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 0u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 55, 7, 6, 1},
    {"product wraps", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 65536u, 65536, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 62, 7, 7, 1},
    {"negative speed", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, -1, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 69, 9, 8, 1},
    {"lead", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 78, 9, 9, 1},
    {"negative delta", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, -65536, 12000, 1234, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 87, 8, 10, 1},
    {"high speed", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 4294967295u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 95, 12, 11, 1},
    {"x wrap", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, (-2147483647 - 1), 0, 0, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 2147483647, 0, 0, 4u, 80u, 160u, 97u, 0u, 1u, 1, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 107, 9, 12, 1},
    {"square root", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 2147483647, (-2147483647 - 1), 12345689, 4u, 80u, 160u, 97u, 0u, 3u, 5, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 116, 11, 13, 1},
    {"close", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 0, 0, 0, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 0, 0, 0, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 123456, -25311, 33, 17, 23, 99, {spell_point_game, 0}, 1, 127, 3, 14, 1},
    {"diagonal", {spell_point_unit, 0}, {spell_point_point, 0}, 0u, {spell_point_type, 0}, 41u, 32u, 0, 0, 0, {spell_point_spell, 0}, 2147483649u, 65536u, {spell_point_pool, 0}, {spell_point_pool, 312}, 2u, 2u, 22u, {spell_point_tiles, 0}, 16777216u, {spell_point_move, 0}, 196608, 262144, 0, 4u, 80u, 160u, 97u, 0u, 65536u, 1, 65536, -65536, 65535, 17, 23, 99, {spell_point_game, 0}, 1, 130, 7, 15, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SpellPointChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SpellPointChange spell_point_changes[] = {
    {spell_point_point, 0, 0x00},
    {spell_point_point, 2, 0x07},
    {spell_point_point, 4, 0x00},
    {spell_point_point, 6, 0x6d},
    {spell_point_point, 8, 0x00},
    {spell_point_point, 10, 0x0c},
    {spell_point_point, 0, 0x00},
    {spell_point_point, 2, 0x01},
    {spell_point_point, 4, 0x00},
    {spell_point_point, 6, 0xf0},
    {spell_point_point, 8, 0x00},
    {spell_point_point, 10, 0x01},
    {spell_point_point, 0, 0x00},
    {spell_point_point, 3, 0x80},
    {spell_point_point, 4, 0x00},
    {spell_point_point, 6, 0x16},
    {spell_point_point, 8, 0x00},
    {spell_point_point, 10, 0xfe},
    {spell_point_point, 11, 0xff},
    {spell_point_point, 0, 0x00},
    {spell_point_point, 4, 0x00},
    {spell_point_point, 6, 0x16},
    {spell_point_point, 8, 0x00},
    {spell_point_unit, 16, 0x00},
    {spell_point_unit, 16, 0x00},
    {spell_point_point, 0, 0xab},
    {spell_point_point, 1, 0xd2},
    {spell_point_point, 2, 0x51},
    {spell_point_point, 4, 0xdb},
    {spell_point_point, 5, 0x02},
    {spell_point_point, 8, 0xc8},
    {spell_point_point, 9, 0xed},
    {spell_point_point, 0, 0xab},
    {spell_point_point, 1, 0xd2},
    {spell_point_point, 2, 0x51},
    {spell_point_point, 4, 0xdb},
    {spell_point_point, 5, 0x02},
    {spell_point_point, 8, 0xc8},
    {spell_point_point, 9, 0xed},
    {spell_point_point, 0, 0xab},
    {spell_point_point, 1, 0xd2},
    {spell_point_point, 2, 0x51},
    {spell_point_point, 4, 0xdb},
    {spell_point_point, 5, 0x02},
    {spell_point_point, 8, 0xc8},
    {spell_point_point, 9, 0xed},
    {spell_point_point, 0, 0xa9},
    {spell_point_point, 1, 0xd1},
    {spell_point_point, 2, 0x96},
    {spell_point_point, 4, 0x94},
    {spell_point_point, 5, 0xdd},
    {spell_point_point, 6, 0xf1},
    {spell_point_point, 7, 0xff},
    {spell_point_point, 8, 0x80},
    {spell_point_point, 9, 0xf2},
    {spell_point_point, 0, 0xab},
    {spell_point_point, 1, 0xd2},
    {spell_point_point, 2, 0x51},
    {spell_point_point, 4, 0xdb},
    {spell_point_point, 5, 0x02},
    {spell_point_point, 8, 0xc8},
    {spell_point_point, 9, 0xed},
    {spell_point_point, 0, 0xab},
    {spell_point_point, 1, 0xd2},
    {spell_point_point, 2, 0x51},
    {spell_point_point, 4, 0xdb},
    {spell_point_point, 5, 0x02},
    {spell_point_point, 8, 0xc8},
    {spell_point_point, 9, 0xed},
    {spell_point_point, 0, 0xa5},
    {spell_point_point, 1, 0xd5},
    {spell_point_point, 2, 0x82},
    {spell_point_point, 3, 0xff},
    {spell_point_point, 4, 0xaf},
    {spell_point_point, 5, 0x72},
    {spell_point_point, 6, 0x2a},
    {spell_point_point, 8, 0x9e},
    {spell_point_point, 9, 0xdf},
    {spell_point_point, 0, 0xa9},
    {spell_point_point, 1, 0xd1},
    {spell_point_point, 2, 0x96},
    {spell_point_point, 4, 0x94},
    {spell_point_point, 5, 0xdd},
    {spell_point_point, 6, 0xf1},
    {spell_point_point, 7, 0xff},
    {spell_point_point, 8, 0x80},
    {spell_point_point, 9, 0xf2},
    {spell_point_point, 0, 0x7f},
    {spell_point_point, 1, 0x57},
    {spell_point_point, 4, 0x73},
    {spell_point_point, 5, 0xe8},
    {spell_point_point, 6, 0xff},
    {spell_point_point, 7, 0xff},
    {spell_point_point, 8, 0xe9},
    {spell_point_point, 9, 0x04},
    {spell_point_point, 0, 0x89},
    {spell_point_point, 1, 0x24},
    {spell_point_point, 2, 0x0d},
    {spell_point_point, 3, 0x9d},
    {spell_point_point, 4, 0x1b},
    {spell_point_point, 5, 0x21},
    {spell_point_point, 6, 0x5a},
    {spell_point_point, 7, 0x14},
    {spell_point_point, 8, 0xcf},
    {spell_point_point, 9, 0x22},
    {spell_point_point, 10, 0xfa},
    {spell_point_point, 11, 0xff},
    {spell_point_point, 0, 0xca},
    {spell_point_point, 1, 0x81},
    {spell_point_point, 2, 0x01},
    {spell_point_point, 3, 0x80},
    {spell_point_point, 4, 0xe7},
    {spell_point_point, 5, 0xb0},
    {spell_point_point, 6, 0xff},
    {spell_point_point, 7, 0xff},
    {spell_point_point, 8, 0x1a},
    {spell_point_point, 0, 0x5b},
    {spell_point_point, 1, 0x49},
    {spell_point_point, 2, 0xd6},
    {spell_point_point, 3, 0xf5},
    {spell_point_point, 4, 0xa5},
    {spell_point_point, 5, 0x4b},
    {spell_point_point, 6, 0xd7},
    {spell_point_point, 7, 0x67},
    {spell_point_point, 8, 0x9a},
    {spell_point_point, 9, 0x71},
    {spell_point_point, 10, 0xc4},
    {spell_point_point, 0, 0x00},
    {spell_point_point, 4, 0x00},
    {spell_point_point, 8, 0x00},
    {spell_point_point, 0, 0xfc},
    {spell_point_point, 1, 0xff},
    {spell_point_point, 2, 0x06},
    {spell_point_point, 4, 0x04},
    {spell_point_point, 8, 0xf8},
    {spell_point_point, 9, 0xff},
    {spell_point_point, 10, 0x03},
};
enum SpellPointCalled : uint8_t { spell_point_calls_script, spell_point_calls_sweet };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SpellPointCall {
    SpellPointCalled called{};
    uint8_t argument_count{};
    SpellPointRef arguments[9]{};
    SpellPointRef result{};
};
inline constexpr SpellPointCall spell_point_calls[] = {
    {spell_point_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_point_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_point_calls_sweet, 2, {{spell_point_pool, 312}, {spell_point_point, 0}}, {-1, 0}},
    {spell_point_calls_sweet, 2, {{spell_point_pool, 312}, {spell_point_point, 0}}, {-1, 0}},
    {spell_point_calls_sweet, 2, {{spell_point_pool, 312}, {spell_point_point, 0}}, {-1, 0}},
    {spell_point_calls_sweet, 2, {{spell_point_pool, 312}, {spell_point_point, 0}}, {-1, 0}},
    {spell_point_calls_sweet, 2, {{spell_point_pool, 312}, {spell_point_point, 0}}, {-1, 0}},
    {spell_point_calls_sweet, 2, {{spell_point_pool, 312}, {spell_point_point, 0}}, {-1, 0}},
    {spell_point_calls_sweet, 2, {{spell_point_pool, 312}, {spell_point_point, 0}}, {-1, 0}},
    {spell_point_calls_sweet, 2, {{spell_point_pool, 312}, {spell_point_point, 0}}, {-1, 0}},
    {spell_point_calls_sweet, 2, {{spell_point_pool, 312}, {spell_point_point, 0}}, {-1, 0}},
    {spell_point_calls_sweet, 2, {{spell_point_pool, 312}, {spell_point_point, 0}}, {-1, 0}},
    {spell_point_calls_sweet, 2, {{spell_point_pool, 312}, {spell_point_point, 0}}, {-1, 0}},
    {spell_point_calls_sweet, 2, {{spell_point_pool, 312}, {spell_point_point, 0}}, {-1, 0}},
    {spell_point_calls_sweet, 2, {{spell_point_pool, 312}, {spell_point_point, 0}}, {-1, 0}},
    {spell_point_calls_sweet, 2, {{spell_point_pool, 312}, {spell_point_point, 0}}, {-1, 0}},
};
// End of reference cases tzsgrxjrzy.
// clang-format on

// clang-format off
// Reference cases, generated: set syjkxpgmvh, 10 cases. Do not edit by hand.
enum RefreshAimBuffer : int8_t { refresh_aim_unit, refresh_aim_type, refresh_aim_game, refresh_aim_pool, refresh_aim_tiles, refresh_aim_spell, refresh_aim_move, refresh_aim_behavior, refresh_aim_methods, refresh_aim_motion, refresh_aim_answer };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RefreshAimRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RefreshAimCase {
    const char* name{};
    RefreshAimRef self{};
    RefreshAimRef actor{};
    RefreshAimRef equipped{};
    RefreshAimRef unit_type{};
    uint32_t unit_script{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    RefreshAimRef unit_spell{};
    uint32_t unit_pick{};
    RefreshAimRef unit_motion{};
    uint16_t unit_yaw{};
    uint32_t unit_mana{};
    uint16_t unit_timer{};
    uint16_t unit_a{};
    uint16_t unit_b{};
    uint16_t unit_state{};
    int32_t unit_prior{};
    uint32_t type_traits{};
    uint16_t type_turn{};
    uint32_t type_special{};
    RefreshAimRef game_first{};
    RefreshAimRef game_last{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint8_t game_sea{};
    RefreshAimRef game_tiles{};
    uint32_t pool_flags{};
    RefreshAimRef pool_motion{};
    int32_t pool_x{};
    int32_t pool_y{};
    int32_t pool_z{};
    uint8_t tiles_h0{};
    uint8_t tiles_h1{};
    uint8_t tiles_h2{};
    uint8_t tiles_h3{};
    uint32_t spell_flags{};
    uint32_t spell_step{};
    int32_t spell_divisor{};
    uint32_t spell_price{};
    uint16_t spell_tolerance{};
    int32_t move_x{};
    int32_t move_y{};
    int32_t move_z{};
    RefreshAimRef behavior_methods{};
    uint32_t methods_direct{};
    uint32_t methods_calculate{};
    uint16_t motion_rest{};
    uint16_t answer_a{};
    uint16_t answer_b{};
    RefreshAimRef match{};
    /// Index into refresh_aim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into refresh_aim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RefreshAimCase refresh_aim_cases[] = {
    {"direct", {refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {refresh_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {refresh_aim_spell, 0}, 2147483649u, {refresh_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {refresh_aim_pool, 0}, {refresh_aim_pool, 312}, 2u, 2u, 22u, {refresh_aim_tiles, 0}, 16777216u, {refresh_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {refresh_aim_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {refresh_aim_game, 0}, 0, 9, 0, 3},
    {"third index", {refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {refresh_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {refresh_aim_spell, 0}, 2147483649u, {refresh_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 234u, 97, 0u, 1u, 16u, {refresh_aim_pool, 0}, {refresh_aim_pool, 312}, 2u, 2u, 22u, {refresh_aim_tiles, 0}, 16777216u, {refresh_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {refresh_aim_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {refresh_aim_game, 0}, 9, 4, 3, 3},
    {"second index", {refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {refresh_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {refresh_aim_spell, 0}, 2147483649u, {refresh_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 233u, 97, 0u, 1u, 16u, {refresh_aim_pool, 0}, {refresh_aim_pool, 312}, 2u, 2u, 22u, {refresh_aim_tiles, 0}, 16777216u, {refresh_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {refresh_aim_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {refresh_aim_game, 0}, 13, 4, 6, 3},
    {"motion", {refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {refresh_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {refresh_aim_spell, 0}, 2147483649u, {refresh_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {refresh_aim_pool, 0}, {refresh_aim_pool, 312}, 2u, 2u, 22u, {refresh_aim_tiles, 0}, 16777216u, {refresh_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {refresh_aim_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {refresh_aim_game, 0}, 17, 11, 9, 4},
    {"low byte", {refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {refresh_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {refresh_aim_spell, 0}, 2147483649u, {refresh_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {refresh_aim_pool, 0}, {refresh_aim_pool, 312}, 2u, 2u, 22u, {refresh_aim_tiles, 0}, 16777216u, {refresh_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {refresh_aim_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {refresh_aim_game, 0}, 28, 11, 13, 4},
    {"ground", {refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {refresh_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {refresh_aim_spell, 0}, 786439u, {refresh_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {refresh_aim_pool, 0}, {refresh_aim_pool, 312}, 2u, 2u, 22u, {refresh_aim_tiles, 0}, 16777216u, {refresh_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {refresh_aim_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {refresh_aim_game, 0}, 39, 6, 17, 3},
    {"water", {refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {refresh_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {refresh_aim_spell, 0}, 65535u, {refresh_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {refresh_aim_pool, 0}, {refresh_aim_pool, 312}, 2u, 2u, 84u, {refresh_aim_tiles, 0}, 16777216u, {refresh_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {refresh_aim_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {refresh_aim_game, 0}, 45, 6, 20, 3},
    {"empty", {refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {refresh_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {refresh_aim_spell, 0}, 2147483648u, {refresh_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {refresh_aim_pool, 0}, {refresh_aim_pool, 312}, 2u, 2u, 22u, {refresh_aim_tiles, 0}, 16777216u, {refresh_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {refresh_aim_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {refresh_aim_game, 0}, 51, 2, 23, 3},
    {"stale", {refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {refresh_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {refresh_aim_spell, 0}, 2147483649u, {refresh_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {refresh_aim_pool, 0}, {refresh_aim_pool, 312}, 2u, 2u, 22u, {refresh_aim_tiles, 0}, 0u, {refresh_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {refresh_aim_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {refresh_aim_game, 0}, 53, 3, 26, 4},
    {"wrapped", {refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {refresh_aim_type, 0}, 41u, 32u, (-2147483647 - 1), (-2147483647 - 1), 2147483647, {refresh_aim_spell, 0}, 2147483649u, {refresh_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {refresh_aim_pool, 0}, {refresh_aim_pool, 312}, 2u, 2u, 22u, {refresh_aim_tiles, 0}, 16777216u, {refresh_aim_move, 0}, 17, 2341, -3, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {refresh_aim_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {refresh_aim_game, 0}, 56, 9, 30, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RefreshAimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RefreshAimChange refresh_aim_changes[] = {
    {refresh_aim_unit, 20, 0xab},
    {refresh_aim_unit, 21, 0xd2},
    {refresh_aim_unit, 22, 0x51},
    {refresh_aim_unit, 24, 0xdb},
    {refresh_aim_unit, 25, 0x02},
    {refresh_aim_unit, 28, 0xc8},
    {refresh_aim_unit, 29, 0xed},
    {refresh_aim_unit, 34, 0x0f},
    {refresh_aim_unit, 36, 0x0e},
    {refresh_aim_unit, 20, 0x00},
    {refresh_aim_unit, 26, 0x16},
    {refresh_aim_unit, 34, 0x0f},
    {refresh_aim_unit, 36, 0x0e},
    {refresh_aim_unit, 20, 0x00},
    {refresh_aim_unit, 26, 0x16},
    {refresh_aim_unit, 34, 0x0f},
    {refresh_aim_unit, 36, 0x0e},
    {refresh_aim_unit, 20, 0xa9},
    {refresh_aim_unit, 21, 0xd1},
    {refresh_aim_unit, 22, 0x96},
    {refresh_aim_unit, 24, 0x94},
    {refresh_aim_unit, 25, 0xdd},
    {refresh_aim_unit, 26, 0xf1},
    {refresh_aim_unit, 27, 0xff},
    {refresh_aim_unit, 28, 0x80},
    {refresh_aim_unit, 29, 0xf2},
    {refresh_aim_unit, 34, 0x0f},
    {refresh_aim_unit, 36, 0x0e},
    {refresh_aim_unit, 20, 0xa9},
    {refresh_aim_unit, 21, 0xd1},
    {refresh_aim_unit, 22, 0x96},
    {refresh_aim_unit, 24, 0x94},
    {refresh_aim_unit, 25, 0xdd},
    {refresh_aim_unit, 26, 0xf1},
    {refresh_aim_unit, 27, 0xff},
    {refresh_aim_unit, 28, 0x80},
    {refresh_aim_unit, 29, 0xf2},
    {refresh_aim_unit, 34, 0x0f},
    {refresh_aim_unit, 36, 0x0e},
    {refresh_aim_unit, 20, 0x00},
    {refresh_aim_unit, 22, 0x07},
    {refresh_aim_unit, 26, 0x6d},
    {refresh_aim_unit, 30, 0x0c},
    {refresh_aim_unit, 34, 0x0f},
    {refresh_aim_unit, 36, 0x0e},
    {refresh_aim_unit, 20, 0x00},
    {refresh_aim_unit, 22, 0xff},
    {refresh_aim_unit, 23, 0xff},
    {refresh_aim_unit, 26, 0x54},
    {refresh_aim_unit, 34, 0x0f},
    {refresh_aim_unit, 36, 0x0e},
    {refresh_aim_unit, 34, 0x0f},
    {refresh_aim_unit, 36, 0x0e},
    {refresh_aim_unit, 16, 0x00},
    {refresh_aim_unit, 34, 0x0f},
    {refresh_aim_unit, 36, 0x0e},
    {refresh_aim_unit, 20, 0x11},
    {refresh_aim_unit, 24, 0x25},
    {refresh_aim_unit, 25, 0x09},
    {refresh_aim_unit, 28, 0xfd},
    {refresh_aim_unit, 29, 0xff},
    {refresh_aim_unit, 30, 0xff},
    {refresh_aim_unit, 31, 0xff},
    {refresh_aim_unit, 34, 0x0f},
    {refresh_aim_unit, 36, 0x0e},
};
enum RefreshAimCalled : uint8_t { refresh_aim_calls_script, refresh_aim_calls_sweet, refresh_aim_calls_origin, refresh_aim_calls_direct, refresh_aim_calls_solve };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RefreshAimCall {
    RefreshAimCalled called{};
    uint8_t argument_count{};
    RefreshAimRef arguments[9]{};
    RefreshAimRef result{};
};
inline constexpr RefreshAimCall refresh_aim_calls[] = {
    {refresh_aim_calls_origin, 4, {{refresh_aim_unit, 0}, {-2, 0}, {-1, 2863267840}, {-1, 4294967295}}, {-1, 0}},
    {refresh_aim_calls_direct, 1, {{refresh_aim_behavior, 0}}, {-1, 1}},
    {refresh_aim_calls_solve, 4, {{refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {refresh_aim_calls_origin, 4, {{refresh_aim_unit, 0}, {-2, 0}, {-1, 2863267842}, {-1, 4294967295}}, {-1, 0}},
    {refresh_aim_calls_direct, 1, {{refresh_aim_behavior, 0}}, {-1, 1}},
    {refresh_aim_calls_solve, 4, {{refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {refresh_aim_calls_origin, 4, {{refresh_aim_unit, 0}, {-2, 0}, {-1, 2863267841}, {-1, 4294967295}}, {-1, 0}},
    {refresh_aim_calls_direct, 1, {{refresh_aim_behavior, 0}}, {-1, 1}},
    {refresh_aim_calls_solve, 4, {{refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {refresh_aim_calls_origin, 4, {{refresh_aim_unit, 0}, {-2, 0}, {-1, 2863267840}, {-1, 4294967295}}, {-1, 0}},
    {refresh_aim_calls_direct, 1, {{refresh_aim_behavior, 0}}, {-1, 0}},
    {refresh_aim_calls_sweet, 2, {{refresh_aim_pool, 312}, {refresh_aim_unit, 20}}, {-1, 0}},
    {refresh_aim_calls_solve, 4, {{refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {refresh_aim_calls_origin, 4, {{refresh_aim_unit, 0}, {-2, 0}, {-1, 2863267840}, {-1, 4294967295}}, {-1, 0}},
    {refresh_aim_calls_direct, 1, {{refresh_aim_behavior, 0}}, {-1, 256}},
    {refresh_aim_calls_sweet, 2, {{refresh_aim_pool, 312}, {refresh_aim_unit, 20}}, {-1, 0}},
    {refresh_aim_calls_solve, 4, {{refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {refresh_aim_calls_origin, 4, {{refresh_aim_unit, 0}, {-2, 0}, {-1, 2863267840}, {-1, 4294967295}}, {-1, 0}},
    {refresh_aim_calls_direct, 1, {{refresh_aim_behavior, 0}}, {-1, 1}},
    {refresh_aim_calls_solve, 4, {{refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {refresh_aim_calls_origin, 4, {{refresh_aim_unit, 0}, {-2, 0}, {-1, 2863267840}, {-1, 4294967295}}, {-1, 0}},
    {refresh_aim_calls_direct, 1, {{refresh_aim_behavior, 0}}, {-1, 1}},
    {refresh_aim_calls_solve, 4, {{refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {refresh_aim_calls_origin, 4, {{refresh_aim_unit, 0}, {-2, 0}, {-1, 2863267840}, {-1, 4294967295}}, {-1, 0}},
    {refresh_aim_calls_direct, 1, {{refresh_aim_behavior, 0}}, {-1, 1}},
    {refresh_aim_calls_solve, 4, {{refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {refresh_aim_calls_origin, 4, {{refresh_aim_unit, 0}, {-2, 0}, {-1, 2863267840}, {-1, 4294967295}}, {-1, 0}},
    {refresh_aim_calls_direct, 1, {{refresh_aim_behavior, 0}}, {-1, 1}},
    {refresh_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {refresh_aim_calls_solve, 4, {{refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {refresh_aim_calls_origin, 4, {{refresh_aim_unit, 0}, {-2, 0}, {-1, 2863267840}, {-1, 4294967295}}, {-1, 0}},
    {refresh_aim_calls_direct, 1, {{refresh_aim_behavior, 0}}, {-1, 1}},
    {refresh_aim_calls_solve, 4, {{refresh_aim_behavior, 0}, {refresh_aim_unit, 0}, {refresh_aim_unit, 12}, {-2, 0}}, {-1, 0}},
};
// End of reference cases syjkxpgmvh.
// clang-format on

// Displacements supplied to the behavior, in case order.
constexpr map::CellPoint refresh_deltas[] = {
    {5358251, 66266, 60789},
    {-4096, 1507327, -83},
    {-4096, 1507327, -83},
    {9879977, -860781, 61997},
    {9879977, -860781, 61997},
    {454656, 7208959, 786349},
    {-69632, 5570559, -83},
    {-3999, 65535, -83},
    {-3999, 65535, -83},
    {-2147483631, -2147481307, 2147483646},
};

// clang-format off
// Reference cases, generated: set yhxmsxnzkk, 35 cases. Do not edit by hand.
enum SpellReadyBuffer : int8_t { spell_ready_unit, spell_ready_type, spell_ready_game, spell_ready_pool, spell_ready_tiles, spell_ready_spell, spell_ready_move, spell_ready_behavior, spell_ready_methods, spell_ready_motion, spell_ready_answer };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpellReadyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SpellReadyCase {
    const char* name{};
    SpellReadyRef self{};
    SpellReadyRef actor{};
    SpellReadyRef equipped{};
    SpellReadyRef unit_type{};
    uint32_t unit_script{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    SpellReadyRef unit_spell{};
    uint32_t unit_pick{};
    SpellReadyRef unit_motion{};
    uint16_t unit_yaw{};
    uint32_t unit_mana{};
    uint16_t unit_timer{};
    uint16_t unit_a{};
    uint16_t unit_b{};
    uint16_t unit_state{};
    int32_t unit_prior{};
    uint32_t type_traits{};
    uint16_t type_turn{};
    uint32_t type_special{};
    SpellReadyRef game_first{};
    SpellReadyRef game_last{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint8_t game_sea{};
    SpellReadyRef game_tiles{};
    uint32_t pool_flags{};
    SpellReadyRef pool_motion{};
    int32_t pool_x{};
    int32_t pool_y{};
    int32_t pool_z{};
    uint8_t tiles_h0{};
    uint8_t tiles_h1{};
    uint8_t tiles_h2{};
    uint8_t tiles_h3{};
    uint32_t spell_flags{};
    uint32_t spell_step{};
    int32_t spell_divisor{};
    uint32_t spell_price{};
    uint16_t spell_tolerance{};
    int32_t move_x{};
    int32_t move_y{};
    int32_t move_z{};
    SpellReadyRef behavior_methods{};
    uint32_t methods_direct{};
    uint32_t methods_calculate{};
    uint16_t motion_rest{};
    uint16_t answer_a{};
    uint16_t answer_b{};
    SpellReadyRef match{};
    int32_t result{};
    /// Index into spell_ready_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spell_ready_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SpellReadyCase spell_ready_cases[] = {
    {"ready", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {spell_ready_game, 0}, 1, 0, 9, 0, 3},
    {"mana", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1093664768u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {spell_ready_game, 0}, 0, 9, 0, 3, 0},
    {"excess", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1093664768u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {spell_ready_game, 0}, 1, 9, 9, 3, 3},
    {"unordered", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 2143289344u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {spell_ready_game, 0}, 1, 18, 9, 6, 3},
    {"timer", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 1u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {spell_ready_game, 0}, 0, 27, 0, 9, 0},
    {"high timer", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 65535u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {spell_ready_game, 0}, 0, 27, 0, 9, 0},
    {"stale angles", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 22u, 14u, {spell_ready_game, 0}, 0, 27, 8, 9, 3},
    {"no aim", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 224u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {spell_ready_game, 0}, 0, 35, 7, 12, 3},
    {"unmarked", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 0u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {spell_ready_game, 0}, 0, 42, 7, 15, 3},
    {"last retry", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 33576u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 22u, 14u, {spell_ready_game, 0}, 0, 49, 8, 18, 3},
    {"no retry", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 40712u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 23u, {spell_ready_game, 0}, 0, 57, 7, 21, 3},
    {"yaw edge", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 1u, 14u, {spell_ready_game, 0}, 1, 64, 9, 24, 3},
    {"pitch edge", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 22u, {spell_ready_game, 0}, 1, 73, 9, 27, 3},
    {"pitch over", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 11u, {spell_ready_game, 0}, 0, 82, 8, 30, 3},
    {"odd", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 11u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 23u, {spell_ready_game, 0}, 0, 90, 8, 33, 3},
    {"wrapped positive", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 65535u, 0u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 3u, 65533u, {spell_ready_game, 0}, 1, 98, 11, 36, 3},
    {"wrapped negative", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 0u, 65535u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 65532u, 1u, {spell_ready_game, 0}, 1, 109, 11, 39, 3},
    {"half turn", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 32767u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 32779u, 14u, {spell_ready_game, 0}, 0, 120, 8, 42, 3},
    {"full tolerance", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 65535u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 32779u, 14u, {spell_ready_game, 0}, 1, 128, 9, 45, 3},
    {"half pitch", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 65535u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 32785u, {spell_ready_game, 0}, 0, 137, 8, 48, 3},
    {"exact", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 0u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 11u, 17u, {spell_ready_game, 0}, 1, 145, 7, 51, 3},
    {"zero", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 0u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {spell_ready_game, 0}, 0, 152, 8, 54, 3},
    {"no motion", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {-1, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 960u, 15u, 14u, {spell_ready_game, 0}, 1, 160, 9, 57, 3},
    {"no turn", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 0u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 960u, 15u, 14u, {spell_ready_game, 0}, 1, 169, 9, 60, 3},
    {"rest edge", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 512u, 15u, 14u, {spell_ready_game, 0}, 1, 178, 9, 63, 3},
    {"rest over", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 513u, 15u, 14u, {spell_ready_game, 0}, 0, 187, 7, 66, 3},
    {"wrap rest", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 511u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 65535u, 15u, 14u, {spell_ready_game, 0}, 1, 194, 9, 69, 3},
    {"large tolerance", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 800u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 800u, 15u, 14u, {spell_ready_game, 0}, 1, 203, 9, 72, 3},
    {"above large", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 800u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 801u, 15u, 14u, {spell_ready_game, 0}, 0, 212, 7, 75, 3},
    {"flying", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 67584u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 520u, 15u, 14u, {spell_ready_game, 0}, 1, 219, 9, 78, 3},
    {"hovering", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 134285312u, 0u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 520u, 15u, 14u, {spell_ready_game, 0}, 0, 228, 7, 81, 3},
    {"low byte off", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {spell_ready_game, 0}, 1, 235, 11, 84, 4},
    {"ground", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 786439u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {spell_ready_game, 0}, 1, 246, 6, 88, 3},
    {"decay no completion", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 13728u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 16777216u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 0u, 14u, {spell_ready_game, 0}, 0, 252, 8, 91, 3},
    {"stale", {spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {spell_ready_type, 0}, 41u, 32u, 4096, -65535, 83, {spell_ready_spell, 0}, 2147483649u, {spell_ready_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 232u, 97, 65536u, 1u, 16u, {spell_ready_pool, 0}, {spell_ready_pool, 312}, 2u, 2u, 22u, {spell_ready_tiles, 0}, 0u, {spell_ready_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 123456, -25311, 33, {spell_ready_methods, 0}, 11428880u, 13168144u, 0u, 15u, 14u, {spell_ready_game, 0}, 1, 260, 3, 94, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SpellReadyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SpellReadyChange spell_ready_changes[] = {
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 34, 0x0f},
    {spell_ready_unit, 36, 0x0e},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 34, 0x0f},
    {spell_ready_unit, 36, 0x0e},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 34, 0x0f},
    {spell_ready_unit, 36, 0x0e},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 38, 0xc8},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 38, 0x08},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 34, 0x01},
    {spell_ready_unit, 36, 0x0e},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 34, 0x0f},
    {spell_ready_unit, 36, 0x16},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 38, 0xc8},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 38, 0xc8},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 34, 0x03},
    {spell_ready_unit, 35, 0x00},
    {spell_ready_unit, 36, 0xfd},
    {spell_ready_unit, 37, 0xff},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 34, 0xfc},
    {spell_ready_unit, 35, 0xff},
    {spell_ready_unit, 36, 0x01},
    {spell_ready_unit, 37, 0x00},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 38, 0xc8},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 35, 0x80},
    {spell_ready_unit, 36, 0x0e},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 38, 0xc8},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 38, 0xc8},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 34, 0x0f},
    {spell_ready_unit, 36, 0x0e},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 34, 0x0f},
    {spell_ready_unit, 36, 0x0e},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 34, 0x0f},
    {spell_ready_unit, 36, 0x0e},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 34, 0x0f},
    {spell_ready_unit, 36, 0x0e},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 34, 0x0f},
    {spell_ready_unit, 36, 0x0e},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 34, 0x0f},
    {spell_ready_unit, 36, 0x0e},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 20, 0xa9},
    {spell_ready_unit, 21, 0xd1},
    {spell_ready_unit, 22, 0x96},
    {spell_ready_unit, 24, 0x94},
    {spell_ready_unit, 25, 0xdd},
    {spell_ready_unit, 26, 0xf1},
    {spell_ready_unit, 27, 0xff},
    {spell_ready_unit, 28, 0x80},
    {spell_ready_unit, 29, 0xf2},
    {spell_ready_unit, 34, 0x0f},
    {spell_ready_unit, 36, 0x0e},
    {spell_ready_unit, 20, 0x00},
    {spell_ready_unit, 22, 0x07},
    {spell_ready_unit, 26, 0x6d},
    {spell_ready_unit, 30, 0x0c},
    {spell_ready_unit, 34, 0x0f},
    {spell_ready_unit, 36, 0x0e},
    {spell_ready_unit, 20, 0xab},
    {spell_ready_unit, 21, 0xd2},
    {spell_ready_unit, 22, 0x51},
    {spell_ready_unit, 24, 0xdb},
    {spell_ready_unit, 25, 0x02},
    {spell_ready_unit, 28, 0xc8},
    {spell_ready_unit, 29, 0xed},
    {spell_ready_unit, 38, 0x80},
    {spell_ready_unit, 16, 0x00},
    {spell_ready_unit, 34, 0x0f},
    {spell_ready_unit, 36, 0x0e},
};
enum SpellReadyCalled : uint8_t { spell_ready_calls_script, spell_ready_calls_sweet, spell_ready_calls_origin, spell_ready_calls_direct, spell_ready_calls_solve };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SpellReadyCall {
    SpellReadyCalled called{};
    uint8_t argument_count{};
    SpellReadyRef arguments[9]{};
    SpellReadyRef result{};
};
inline constexpr SpellReadyCall spell_ready_calls[] = {
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 256}},
    {spell_ready_calls_sweet, 2, {{spell_ready_pool, 312}, {spell_ready_unit, 20}}, {-1, 0}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
    {spell_ready_calls_origin, 4, {{spell_ready_unit, 0}, {-2, 0}, {spell_ready_unit, 0}, {-1, 4294967295}}, {-1, 0}},
    {spell_ready_calls_direct, 1, {{spell_ready_behavior, 0}}, {-1, 1}},
    {spell_ready_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_ready_calls_solve, 4, {{spell_ready_behavior, 0}, {spell_ready_unit, 0}, {spell_ready_unit, 12}, {-2, 0}}, {-1, 0}},
};
// End of reference cases yhxmsxnzkk.
// clang-format on

// Displacements supplied to the behavior, in case order.
constexpr map::CellPoint ready_deltas[] = {
    {5358251, 66266, 60789},
    {},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {},
    {},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {9879977, -860781, 61997},
    {454656, 7208959, 786349},
    {5358251, 66266, 60789},
    {-3999, 65535, -83},
};

// clang-format off
// Reference cases, generated: set jnxkwystkp, 33 cases. Do not edit by hand.
enum BeginAimBuffer : int8_t { begin_aim_unit, begin_aim_type, begin_aim_game, begin_aim_pool, begin_aim_tiles, begin_aim_spell, begin_aim_move, begin_aim_behavior, begin_aim_methods, begin_aim_motion, begin_aim_answer, begin_aim_nav, begin_aim_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BeginAimRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BeginAimCase {
    const char* name{};
    BeginAimRef self{};
    BeginAimRef actor{};
    BeginAimRef equipped{};
    BeginAimRef unit_type{};
    uint32_t unit_script{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    BeginAimRef unit_spell{};
    uint32_t unit_pick{};
    BeginAimRef unit_motion{};
    uint16_t unit_yaw{};
    uint32_t unit_mana{};
    uint16_t unit_timer{};
    uint16_t unit_a{};
    uint16_t unit_b{};
    uint16_t unit_state{};
    int32_t unit_prior{};
    uint32_t unit_dirty{};
    uint32_t type_traits{};
    uint16_t type_turn{};
    uint32_t type_special{};
    BeginAimRef game_first{};
    BeginAimRef game_last{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint8_t game_sea{};
    BeginAimRef game_tiles{};
    uint32_t pool_flags{};
    BeginAimRef pool_motion{};
    int32_t pool_x{};
    int32_t pool_y{};
    int32_t pool_z{};
    uint8_t tiles_h0{};
    uint8_t tiles_h1{};
    uint8_t tiles_h2{};
    uint8_t tiles_h3{};
    uint32_t spell_flags{};
    uint32_t spell_step{};
    int32_t spell_divisor{};
    uint32_t spell_price{};
    uint16_t spell_tolerance{};
    int32_t spell_minimum{};
    int32_t move_x{};
    int32_t move_y{};
    int32_t move_z{};
    BeginAimRef behavior_methods{};
    uint32_t methods_direct{};
    uint32_t methods_calculate{};
    uint32_t methods_unit{};
    uint32_t methods_point{};
    BeginAimRef motion_path{};
    int16_t motion_heading{};
    uint16_t motion_flags{};
    uint16_t answer_a{};
    uint16_t answer_b{};
    BeginAimRef nav_methods{};
    uint8_t nav_flags{};
    uint32_t table_refresh{};
    BeginAimRef match{};
    int32_t result{};
    /// Index into begin_aim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into begin_aim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BeginAimCase begin_aim_cases[] = {
    {"clear", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 0, 13, 0, 7},
    {"busy", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 40u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 13, 3, 7, 2},
    {"all retry bits", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 224u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 16, 3, 9, 2},
    {"waiting on script", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 128u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 19, 3, 11, 2},
    {"new aim", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 65304u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 65524u, 65266u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 22, 15, 13, 7},
    {"indirect", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 37, 15, 20, 9},
    {"no aim", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483648u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 0, 52, 2, 29, 0},
    {"no motion", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483648u, {-1, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 0, 54, 0, 29, 0},
    {"not selected", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 2147483680u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 0, 54, 2, 29, 0},
    {"stale", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 0u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 0, 56, 3, 29, 1},
    {"not marked", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483648u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 0u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 0, 59, 0, 30, 0},
    {"unit out of range", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 0, 59, 1, 30, 1},
    {"unit allowed", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 60, 13, 31, 7},
    {"ground out of range", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 9u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 0, 73, 1, 38, 1},
    {"ground allowed", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 9u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 74, 9, 39, 6},
    {"on land", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 786439u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 83, 10, 45, 6},
    {"under water", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 65537u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 93, 10, 51, 6},
    {"on land led", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 786439u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 103, 10, 57, 6},
    {"no turn", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 0u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 113, 10, 63, 7},
    {"fixed", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {-1, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 123, 10, 70, 7},
    {"in flight", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 67584u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 133, 10, 77, 7},
    {"hover", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 134285312u, 0u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 143, 13, 84, 7},
    {"other trait", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 134283264u, 0u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 156, 10, 91, 7},
    {"below minimum", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 0, 0, 0, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 196608, -210, 196608, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 5, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 0, 166, 1, 98, 0},
    {"at minimum", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 0, 0, 0, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 196608, 20000, 262144, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 5, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 167, 11, 98, 7},
    {"below ground minimum", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 0, 0, 0, {begin_aim_spell, 0}, 262147u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 6, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 0, 178, 1, 105, 0},
    {"at ground minimum", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 0, 0, 0, {begin_aim_spell, 0}, 262147u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 5, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 179, 10, 105, 6},
    {"dirty bit already set", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 1048608u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 99, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 0, 189, 0, 111, 0},
    {"third slot", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 10u, 97, 21u, 0u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 189, 8, 111, 6},
    {"second slot", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483649u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 9u, 97, 21u, 0u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {begin_aim_nav, 0}, 938, 16u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 1, 197, 8, 117, 6},
    {"no heading to clear, no navigator, flags 0", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483648u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {-1, 0}, 938, 0u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 0, 205, 0, 123, 0},
    {"no heading to clear, no navigator, flags 65519", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483648u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {-1, 0}, 938, 65519u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 0, 205, 0, 123, 0},
    {"no heading to clear, no navigator, flags 1", {begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {begin_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {begin_aim_spell, 0}, 2147483648u, {begin_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {begin_aim_pool, 0}, {begin_aim_pool, 312}, 2u, 2u, 22u, {begin_aim_tiles, 0}, 16777216u, {begin_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {begin_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {-1, 0}, 938, 1u, 15u, 14u, {begin_aim_table, 0}, 2u, 10251536u, {begin_aim_game, 0}, 0, 205, 0, 123, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BeginAimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BeginAimChange begin_aim_changes[] = {
    {begin_aim_unit, 20, 0xab},
    {begin_aim_unit, 21, 0xd2},
    {begin_aim_unit, 22, 0x51},
    {begin_aim_unit, 24, 0xdb},
    {begin_aim_unit, 25, 0x02},
    {begin_aim_unit, 28, 0xc8},
    {begin_aim_unit, 29, 0xed},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe0},
    {begin_aim_motion, 52, 0x8a},
    {begin_aim_motion, 53, 0xbf},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_motion, 52, 0x8a},
    {begin_aim_motion, 53, 0xbf},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_motion, 52, 0x8a},
    {begin_aim_motion, 53, 0xbf},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_motion, 52, 0x8a},
    {begin_aim_motion, 53, 0xbf},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_unit, 20, 0xab},
    {begin_aim_unit, 21, 0xd2},
    {begin_aim_unit, 22, 0x51},
    {begin_aim_unit, 24, 0xdb},
    {begin_aim_unit, 25, 0x02},
    {begin_aim_unit, 28, 0xc8},
    {begin_aim_unit, 29, 0xed},
    {begin_aim_unit, 34, 0xf4},
    {begin_aim_unit, 35, 0xff},
    {begin_aim_unit, 36, 0xf2},
    {begin_aim_unit, 37, 0xfe},
    {begin_aim_unit, 38, 0xf0},
    {begin_aim_motion, 52, 0x8a},
    {begin_aim_motion, 53, 0xbf},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_unit, 20, 0xa9},
    {begin_aim_unit, 21, 0xd1},
    {begin_aim_unit, 22, 0x96},
    {begin_aim_unit, 24, 0x94},
    {begin_aim_unit, 25, 0xdd},
    {begin_aim_unit, 26, 0xf1},
    {begin_aim_unit, 27, 0xff},
    {begin_aim_unit, 28, 0x80},
    {begin_aim_unit, 29, 0xf2},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe0},
    {begin_aim_motion, 52, 0xbf},
    {begin_aim_motion, 53, 0xbf},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_motion, 54, 0x00},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_motion, 54, 0x00},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_unit, 16, 0x00},
    {begin_aim_motion, 54, 0x00},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_unit, 210, 0x10},
    {begin_aim_unit, 20, 0xab},
    {begin_aim_unit, 21, 0xd2},
    {begin_aim_unit, 22, 0x51},
    {begin_aim_unit, 24, 0xdb},
    {begin_aim_unit, 25, 0x02},
    {begin_aim_unit, 28, 0xc8},
    {begin_aim_unit, 29, 0xed},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe0},
    {begin_aim_motion, 52, 0x8a},
    {begin_aim_motion, 53, 0xbf},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_unit, 210, 0x10},
    {begin_aim_unit, 20, 0x00},
    {begin_aim_unit, 22, 0x09},
    {begin_aim_unit, 26, 0x2e},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe0},
    {begin_aim_motion, 52, 0x01},
    {begin_aim_motion, 53, 0xc0},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_unit, 20, 0x00},
    {begin_aim_unit, 22, 0x07},
    {begin_aim_unit, 26, 0x6d},
    {begin_aim_unit, 30, 0x0c},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe0},
    {begin_aim_motion, 52, 0x5c},
    {begin_aim_motion, 53, 0x95},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_unit, 20, 0x00},
    {begin_aim_unit, 22, 0x01},
    {begin_aim_unit, 26, 0x16},
    {begin_aim_unit, 30, 0x01},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe0},
    {begin_aim_motion, 52, 0xb6},
    {begin_aim_motion, 53, 0x9e},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_unit, 20, 0x00},
    {begin_aim_unit, 22, 0x07},
    {begin_aim_unit, 26, 0x6d},
    {begin_aim_unit, 30, 0x0c},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe0},
    {begin_aim_motion, 52, 0x5c},
    {begin_aim_motion, 53, 0x95},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_unit, 20, 0xab},
    {begin_aim_unit, 21, 0xd2},
    {begin_aim_unit, 22, 0x51},
    {begin_aim_unit, 24, 0xdb},
    {begin_aim_unit, 25, 0x02},
    {begin_aim_unit, 28, 0xc8},
    {begin_aim_unit, 29, 0xed},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe0},
    {begin_aim_unit, 20, 0xab},
    {begin_aim_unit, 21, 0xd2},
    {begin_aim_unit, 22, 0x51},
    {begin_aim_unit, 24, 0xdb},
    {begin_aim_unit, 25, 0x02},
    {begin_aim_unit, 28, 0xc8},
    {begin_aim_unit, 29, 0xed},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe0},
    {begin_aim_unit, 20, 0xab},
    {begin_aim_unit, 21, 0xd2},
    {begin_aim_unit, 22, 0x51},
    {begin_aim_unit, 24, 0xdb},
    {begin_aim_unit, 25, 0x02},
    {begin_aim_unit, 28, 0xc8},
    {begin_aim_unit, 29, 0xed},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe0},
    {begin_aim_unit, 20, 0xab},
    {begin_aim_unit, 21, 0xd2},
    {begin_aim_unit, 22, 0x51},
    {begin_aim_unit, 24, 0xdb},
    {begin_aim_unit, 25, 0x02},
    {begin_aim_unit, 28, 0xc8},
    {begin_aim_unit, 29, 0xed},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe0},
    {begin_aim_motion, 52, 0x8a},
    {begin_aim_motion, 53, 0xbf},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_unit, 20, 0xab},
    {begin_aim_unit, 21, 0xd2},
    {begin_aim_unit, 22, 0x51},
    {begin_aim_unit, 24, 0xdb},
    {begin_aim_unit, 25, 0x02},
    {begin_aim_unit, 28, 0xc8},
    {begin_aim_unit, 29, 0xed},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe0},
    {begin_aim_unit, 210, 0x10},
    {begin_aim_unit, 20, 0x00},
    {begin_aim_unit, 22, 0x03},
    {begin_aim_unit, 24, 0x20},
    {begin_aim_unit, 25, 0x4e},
    {begin_aim_unit, 30, 0x04},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe0},
    {begin_aim_motion, 52, 0x38},
    {begin_aim_motion, 53, 0x9a},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_unit, 210, 0x10},
    {begin_aim_unit, 20, 0x00},
    {begin_aim_unit, 22, 0x03},
    {begin_aim_unit, 26, 0x32},
    {begin_aim_unit, 30, 0x04},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe0},
    {begin_aim_motion, 52, 0x38},
    {begin_aim_motion, 53, 0x9a},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_unit, 20, 0x00},
    {begin_aim_unit, 26, 0x16},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe2},
    {begin_aim_motion, 52, 0x2d},
    {begin_aim_motion, 53, 0x3f},
    {begin_aim_nav, 276, 0x0a},
    {begin_aim_unit, 20, 0x00},
    {begin_aim_unit, 26, 0x16},
    {begin_aim_unit, 34, 0x0f},
    {begin_aim_unit, 36, 0x0e},
    {begin_aim_unit, 38, 0xe1},
    {begin_aim_motion, 52, 0x2d},
    {begin_aim_motion, 53, 0x3f},
    {begin_aim_nav, 276, 0x0a},
};
enum BeginAimCalled : uint8_t { begin_aim_calls_script, begin_aim_calls_sweet, begin_aim_calls_origin, begin_aim_calls_direct, begin_aim_calls_solve, begin_aim_calls_unit_range, begin_aim_calls_ground_range, begin_aim_calls_send };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BeginAimCall {
    BeginAimCalled called{};
    uint8_t argument_count{};
    BeginAimRef arguments[9]{};
    BeginAimRef result{};
};
inline constexpr BeginAimCall begin_aim_calls[] = {
    {begin_aim_calls_unit_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_pool, 312}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {begin_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_unit_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_pool, 312}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_unit_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_pool, 312}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_unit_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_pool, 312}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_unit_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_pool, 312}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {begin_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 65524}, {-1, 65266}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 65524}, {-1, 65266}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_unit_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_pool, 312}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 0}},
    {begin_aim_calls_sweet, 2, {{begin_aim_pool, 312}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {begin_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 0}},
    {begin_aim_calls_sweet, 2, {{begin_aim_pool, 312}, {begin_aim_unit, 20}}, {-1, 0}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_unit_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_pool, 312}, {begin_aim_spell, 0}}, {-1, 0}},
    {begin_aim_calls_unit_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_pool, 312}, {begin_aim_spell, 0}}, {-1, 256}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {begin_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_ground_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {-2, 0}, {begin_aim_spell, 0}}, {-1, 0}},
    {begin_aim_calls_ground_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {-2, 0}, {begin_aim_spell, 0}}, {-1, 256}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {begin_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_ground_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {-2, 0}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {begin_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_ground_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {-2, 0}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {begin_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_ground_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {-2, 0}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {begin_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 0}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_unit_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_pool, 312}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {-1, 65536}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_unit_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_pool, 312}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {-1, 65536}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_unit_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_pool, 312}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {-1, 67584}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_unit_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_pool, 312}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {begin_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_unit_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_pool, 312}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {-1, 134283264}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_unit_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_pool, 312}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {begin_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_ground_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {-2, 0}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {begin_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_ground_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {-2, 0}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {begin_aim_table, 2}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 2}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 2}}, {-1, 0}},
    {begin_aim_calls_ground_range, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {-2, 0}, {begin_aim_spell, 0}}, {-1, 1}},
    {begin_aim_calls_origin, 4, {{begin_aim_unit, 0}, {-2, 0}, {begin_aim_table, 1}, {-1, 4294967295}}, {-1, 0}},
    {begin_aim_calls_direct, 1, {{begin_aim_behavior, 0}}, {-1, 1}},
    {begin_aim_calls_solve, 4, {{begin_aim_behavior, 0}, {begin_aim_unit, 0}, {begin_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {begin_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {begin_aim_calls_send, 4, {{begin_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 1}}, {-1, 0}},
};
// End of reference cases jnxkwystkp.
// Reference cases, generated: set xjkwmrqhhr, 12 cases. Do not edit by hand.
enum PointMinBuffer : int8_t { point_min_unit, point_min_target, point_min_spell };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PointMinRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PointMinCase {
    PointMinRef actor{};
    PointMinRef to{};
    PointMinRef weapon{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int32_t target_x{};
    int32_t target_y{};
    int32_t target_z{};
    int32_t spell_minimum{};
    int32_t result{};
};
inline constexpr PointMinCase point_min_cases[] = {
    {{point_min_unit, 0}, {point_min_target, 0}, {point_min_spell, 0}, 0, 71, 0, 0, -500000000, 0, 0, 0},
    {{point_min_unit, 0}, {point_min_target, 0}, {point_min_spell, 0}, 0, 71, 0, 196608, -500000000, 262144, 5, 0},
    {{point_min_unit, 0}, {point_min_target, 0}, {point_min_spell, 0}, 0, 71, 0, 196608, -500000000, 262143, 5, 1},
    {{point_min_unit, 0}, {point_min_target, 0}, {point_min_spell, 0}, 0, 71, 0, 196608, -500000000, 262145, 5, 0},
    {{point_min_unit, 0}, {point_min_target, 0}, {point_min_spell, 0}, 0, 71, 0, 65535, -500000000, 65535, 1, 1},
    {{point_min_unit, 0}, {point_min_target, 0}, {point_min_spell, 0}, 0, 71, 0, 65536, -500000000, 0, 1, 0},
    {{point_min_unit, 0}, {point_min_target, 0}, {point_min_spell, 0}, 0, 71, 0, -65536, -500000000, 0, -2, 1},
    {{point_min_unit, 0}, {point_min_target, 0}, {point_min_spell, 0}, 0, 71, 0, 20, -500000000, 12, 65535, 0},
    {{point_min_unit, 0}, {point_min_target, 0}, {point_min_spell, 0}, 0, 71, 0, (-2147483647 - 1), -500000000, (-2147483647 - 1), 1, 1},
    {{point_min_unit, 0}, {point_min_target, 0}, {point_min_spell, 0}, (-2147483647 - 1), 71, 0, 2147483647, -500000000, 0, 1, 1},
    {{point_min_unit, 0}, {point_min_target, 0}, {point_min_spell, 0}, 0, 71, 0, 0, -500000000, 0, 5, 1},
    {{point_min_unit, 0}, {point_min_target, 0}, {point_min_spell, 0}, 0, 71, 0, (-2147483647 - 1), -500000000, 0, 46340, 1},
};
// End of reference cases xjkwmrqhhr.
// Reference cases, generated: set smxsqrmrvs, 12 cases. Do not edit by hand.
enum UnitMinBuffer : int8_t { unit_min_unit, unit_min_target, unit_min_spell };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitMinRef {
    int8_t buffer{};
    int64_t offset{};
};
struct UnitMinCase {
    UnitMinRef actor{};
    UnitMinRef to{};
    UnitMinRef weapon{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int32_t target_x{};
    int32_t target_y{};
    int32_t target_z{};
    int32_t spell_minimum{};
    int32_t result{};
};
inline constexpr UnitMinCase unit_min_cases[] = {
    {{unit_min_unit, 0}, {unit_min_target, 0}, {unit_min_spell, 0}, 0, 71, 0, 0, -500000000, 0, 0, 0},
    {{unit_min_unit, 0}, {unit_min_target, 0}, {unit_min_spell, 0}, 0, 71, 0, 196608, -500000000, 262144, 5, 0},
    {{unit_min_unit, 0}, {unit_min_target, 0}, {unit_min_spell, 0}, 0, 71, 0, 196608, -500000000, 262143, 5, 1},
    {{unit_min_unit, 0}, {unit_min_target, 0}, {unit_min_spell, 0}, 0, 71, 0, 196608, -500000000, 262145, 5, 0},
    {{unit_min_unit, 0}, {unit_min_target, 0}, {unit_min_spell, 0}, 0, 71, 0, 65535, -500000000, 65535, 1, 1},
    {{unit_min_unit, 0}, {unit_min_target, 0}, {unit_min_spell, 0}, 0, 71, 0, 65536, -500000000, 0, 1, 0},
    {{unit_min_unit, 0}, {unit_min_target, 0}, {unit_min_spell, 0}, 0, 71, 0, -65536, -500000000, 0, -2, 1},
    {{unit_min_unit, 0}, {unit_min_target, 0}, {unit_min_spell, 0}, 0, 71, 0, 20, -500000000, 12, 65535, 0},
    {{unit_min_unit, 0}, {unit_min_target, 0}, {unit_min_spell, 0}, 0, 71, 0, (-2147483647 - 1), -500000000, (-2147483647 - 1), 1, 1},
    {{unit_min_unit, 0}, {unit_min_target, 0}, {unit_min_spell, 0}, (-2147483647 - 1), 71, 0, 2147483647, -500000000, 0, 1, 1},
    {{unit_min_unit, 0}, {unit_min_target, 0}, {unit_min_spell, 0}, 0, 71, 0, 0, -500000000, 0, 5, 1},
    {{unit_min_unit, 0}, {unit_min_target, 0}, {unit_min_spell, 0}, 0, 71, 0, (-2147483647 - 1), -500000000, 0, 46340, 1},
};
// End of reference cases smxsqrmrvs.
// Reference cases, generated: set qwhqqjhjwy, 33 cases. Do not edit by hand.
enum FlyAimBuffer : int8_t { fly_aim_unit, fly_aim_type, fly_aim_game, fly_aim_pool, fly_aim_tiles, fly_aim_spell, fly_aim_move, fly_aim_behavior, fly_aim_methods, fly_aim_motion, fly_aim_answer, fly_aim_nav, fly_aim_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlyAimRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FlyAimCase {
    const char* name{};
    FlyAimRef self{};
    FlyAimRef actor{};
    FlyAimRef equipped{};
    FlyAimRef unit_type{};
    uint32_t unit_script{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    FlyAimRef unit_spell{};
    uint32_t unit_pick{};
    FlyAimRef unit_motion{};
    uint16_t unit_yaw{};
    uint32_t unit_mana{};
    uint16_t unit_timer{};
    uint16_t unit_a{};
    uint16_t unit_b{};
    uint16_t unit_state{};
    int32_t unit_prior{};
    uint32_t unit_dirty{};
    uint32_t type_traits{};
    uint16_t type_turn{};
    uint32_t type_special{};
    FlyAimRef game_first{};
    FlyAimRef game_last{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint8_t game_sea{};
    FlyAimRef game_tiles{};
    uint32_t pool_flags{};
    FlyAimRef pool_motion{};
    int32_t pool_x{};
    int32_t pool_y{};
    int32_t pool_z{};
    uint8_t tiles_h0{};
    uint8_t tiles_h1{};
    uint8_t tiles_h2{};
    uint8_t tiles_h3{};
    uint32_t spell_flags{};
    uint32_t spell_step{};
    int32_t spell_divisor{};
    uint32_t spell_price{};
    uint16_t spell_tolerance{};
    int32_t spell_minimum{};
    int32_t move_x{};
    int32_t move_y{};
    int32_t move_z{};
    FlyAimRef behavior_methods{};
    uint32_t methods_direct{};
    uint32_t methods_calculate{};
    uint32_t methods_unit{};
    uint32_t methods_point{};
    FlyAimRef motion_path{};
    int16_t motion_heading{};
    uint16_t motion_flags{};
    uint16_t answer_a{};
    uint16_t answer_b{};
    FlyAimRef nav_methods{};
    uint8_t nav_flags{};
    FlyAimRef match{};
    int32_t result{};
    /// Index into fly_aim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fly_aim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FlyAimCase fly_aim_cases[] = {
    {"clear", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 0, 12, 0, 7},
    {"busy", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 40u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 12, 2, 7, 2},
    {"all retry bits", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 224u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 14, 2, 9, 2},
    {"waiting on script", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 128u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 16, 2, 11, 2},
    {"new aim", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 65304u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 65524u, 65266u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 18, 14, 13, 7},
    {"indirect", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 32, 14, 20, 9},
    {"no aim", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483648u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 0, 46, 1, 29, 0},
    {"no motion", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483648u, {-1, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 0, 47, 0, 29, 0},
    {"not selected", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 2147483680u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 0, 47, 1, 29, 0},
    {"stale", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 0u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 0, 48, 2, 29, 1},
    {"not marked", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483648u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 0u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 0, 50, 0, 30, 0},
    {"unit out of range", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 0, 50, 1, 30, 1},
    {"unit allowed", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 51, 12, 31, 7},
    {"ground out of range", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 9u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 0, 63, 1, 38, 1},
    {"ground allowed", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 9u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 64, 8, 39, 6},
    {"on land", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 786439u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 72, 9, 45, 6},
    {"under water", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 65537u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 81, 9, 51, 6},
    {"on land led", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 786439u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 90, 9, 57, 6},
    {"no turn", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 0u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 99, 10, 63, 7},
    {"fixed", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {-1, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 109, 10, 70, 7},
    {"in flight", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 67584u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 119, 10, 77, 7},
    {"hover", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 134285312u, 0u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 129, 12, 84, 7},
    {"other trait", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 134283264u, 0u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 141, 10, 91, 7},
    {"below minimum", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 0, 0, 0, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 196608, -210, 196608, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 5, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 0, 151, 1, 98, 0},
    {"at minimum", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 0, 0, 0, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 196608, 20000, 262144, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 5, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 152, 10, 98, 7},
    {"below ground minimum", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 0, 0, 0, {fly_aim_spell, 0}, 262147u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 6, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 0, 162, 1, 105, 0},
    {"at ground minimum", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 0, 0, 0, {fly_aim_spell, 0}, 262147u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 5, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 163, 9, 105, 6},
    {"dirty bit already set", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 1048608u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 99, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 0, 172, 0, 111, 0},
    {"third slot", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 10u, 97, 21u, 0u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 172, 7, 111, 6},
    {"second slot", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483649u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 9u, 97, 21u, 0u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {fly_aim_nav, 0}, 938, 16u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 1, 179, 7, 117, 6},
    {"no heading to clear, no navigator, flags 0", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483648u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {-1, 0}, 938, 0u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 0, 186, 0, 123, 0},
    {"no heading to clear, no navigator, flags 65519", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483648u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {-1, 0}, 938, 65519u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 0, 186, 0, 123, 0},
    {"no heading to clear, no navigator, flags 1", {fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {fly_aim_type, 0}, 41u, 32u, 4096, -65535, 83, {fly_aim_spell, 0}, 2147483648u, {fly_aim_motion, 0}, 0u, 1092616192u, 0u, 11u, 17u, 8u, 97, 21u, 65536u, 1u, 16u, {fly_aim_pool, 0}, {fly_aim_pool, 312}, 2u, 2u, 22u, {fly_aim_tiles, 0}, 16777216u, {fly_aim_move, 0}, 5362347, 731, 60872, 4u, 80u, 160u, 97u, 0u, 39017u, 3, 1092616192u, 10u, 0, 123456, -25311, 33, {fly_aim_methods, 0}, 11428880u, 13168144u, 12144656u, 12812816u, {-1, 0}, 938, 1u, 15u, 14u, {fly_aim_table, 0}, 2u, {fly_aim_game, 0}, 0, 186, 0, 123, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlyAimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FlyAimChange fly_aim_changes[] = {
    {fly_aim_unit, 20, 0xab},
    {fly_aim_unit, 21, 0xd2},
    {fly_aim_unit, 22, 0x51},
    {fly_aim_unit, 24, 0xdb},
    {fly_aim_unit, 25, 0x02},
    {fly_aim_unit, 28, 0xc8},
    {fly_aim_unit, 29, 0xed},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe0},
    {fly_aim_motion, 52, 0x8a},
    {fly_aim_motion, 53, 0xbf},
    {fly_aim_motion, 52, 0x8a},
    {fly_aim_motion, 53, 0xbf},
    {fly_aim_motion, 52, 0x8a},
    {fly_aim_motion, 53, 0xbf},
    {fly_aim_motion, 52, 0x8a},
    {fly_aim_motion, 53, 0xbf},
    {fly_aim_unit, 20, 0xab},
    {fly_aim_unit, 21, 0xd2},
    {fly_aim_unit, 22, 0x51},
    {fly_aim_unit, 24, 0xdb},
    {fly_aim_unit, 25, 0x02},
    {fly_aim_unit, 28, 0xc8},
    {fly_aim_unit, 29, 0xed},
    {fly_aim_unit, 34, 0xf4},
    {fly_aim_unit, 35, 0xff},
    {fly_aim_unit, 36, 0xf2},
    {fly_aim_unit, 37, 0xfe},
    {fly_aim_unit, 38, 0xf0},
    {fly_aim_motion, 52, 0x8a},
    {fly_aim_motion, 53, 0xbf},
    {fly_aim_unit, 20, 0xa9},
    {fly_aim_unit, 21, 0xd1},
    {fly_aim_unit, 22, 0x96},
    {fly_aim_unit, 24, 0x94},
    {fly_aim_unit, 25, 0xdd},
    {fly_aim_unit, 26, 0xf1},
    {fly_aim_unit, 27, 0xff},
    {fly_aim_unit, 28, 0x80},
    {fly_aim_unit, 29, 0xf2},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe0},
    {fly_aim_motion, 52, 0xbf},
    {fly_aim_motion, 53, 0xbf},
    {fly_aim_motion, 54, 0x00},
    {fly_aim_motion, 54, 0x00},
    {fly_aim_unit, 16, 0x00},
    {fly_aim_motion, 54, 0x00},
    {fly_aim_unit, 210, 0x10},
    {fly_aim_unit, 20, 0xab},
    {fly_aim_unit, 21, 0xd2},
    {fly_aim_unit, 22, 0x51},
    {fly_aim_unit, 24, 0xdb},
    {fly_aim_unit, 25, 0x02},
    {fly_aim_unit, 28, 0xc8},
    {fly_aim_unit, 29, 0xed},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe0},
    {fly_aim_motion, 52, 0x8a},
    {fly_aim_motion, 53, 0xbf},
    {fly_aim_unit, 210, 0x10},
    {fly_aim_unit, 20, 0x00},
    {fly_aim_unit, 22, 0x09},
    {fly_aim_unit, 26, 0x2e},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe0},
    {fly_aim_motion, 52, 0x01},
    {fly_aim_motion, 53, 0xc0},
    {fly_aim_unit, 20, 0x00},
    {fly_aim_unit, 22, 0x07},
    {fly_aim_unit, 26, 0x6d},
    {fly_aim_unit, 30, 0x0c},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe0},
    {fly_aim_motion, 52, 0x5c},
    {fly_aim_motion, 53, 0x95},
    {fly_aim_unit, 20, 0x00},
    {fly_aim_unit, 22, 0x01},
    {fly_aim_unit, 26, 0x16},
    {fly_aim_unit, 30, 0x01},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe0},
    {fly_aim_motion, 52, 0xb6},
    {fly_aim_motion, 53, 0x9e},
    {fly_aim_unit, 20, 0x00},
    {fly_aim_unit, 22, 0x07},
    {fly_aim_unit, 26, 0x6d},
    {fly_aim_unit, 30, 0x0c},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe0},
    {fly_aim_motion, 52, 0x5c},
    {fly_aim_motion, 53, 0x95},
    {fly_aim_unit, 20, 0xab},
    {fly_aim_unit, 21, 0xd2},
    {fly_aim_unit, 22, 0x51},
    {fly_aim_unit, 24, 0xdb},
    {fly_aim_unit, 25, 0x02},
    {fly_aim_unit, 28, 0xc8},
    {fly_aim_unit, 29, 0xed},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe0},
    {fly_aim_unit, 20, 0xab},
    {fly_aim_unit, 21, 0xd2},
    {fly_aim_unit, 22, 0x51},
    {fly_aim_unit, 24, 0xdb},
    {fly_aim_unit, 25, 0x02},
    {fly_aim_unit, 28, 0xc8},
    {fly_aim_unit, 29, 0xed},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe0},
    {fly_aim_unit, 20, 0xab},
    {fly_aim_unit, 21, 0xd2},
    {fly_aim_unit, 22, 0x51},
    {fly_aim_unit, 24, 0xdb},
    {fly_aim_unit, 25, 0x02},
    {fly_aim_unit, 28, 0xc8},
    {fly_aim_unit, 29, 0xed},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe0},
    {fly_aim_unit, 20, 0xab},
    {fly_aim_unit, 21, 0xd2},
    {fly_aim_unit, 22, 0x51},
    {fly_aim_unit, 24, 0xdb},
    {fly_aim_unit, 25, 0x02},
    {fly_aim_unit, 28, 0xc8},
    {fly_aim_unit, 29, 0xed},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe0},
    {fly_aim_motion, 52, 0x8a},
    {fly_aim_motion, 53, 0xbf},
    {fly_aim_unit, 20, 0xab},
    {fly_aim_unit, 21, 0xd2},
    {fly_aim_unit, 22, 0x51},
    {fly_aim_unit, 24, 0xdb},
    {fly_aim_unit, 25, 0x02},
    {fly_aim_unit, 28, 0xc8},
    {fly_aim_unit, 29, 0xed},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe0},
    {fly_aim_unit, 210, 0x10},
    {fly_aim_unit, 20, 0x00},
    {fly_aim_unit, 22, 0x03},
    {fly_aim_unit, 24, 0x20},
    {fly_aim_unit, 25, 0x4e},
    {fly_aim_unit, 30, 0x04},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe0},
    {fly_aim_motion, 52, 0x38},
    {fly_aim_motion, 53, 0x9a},
    {fly_aim_unit, 210, 0x10},
    {fly_aim_unit, 20, 0x00},
    {fly_aim_unit, 22, 0x03},
    {fly_aim_unit, 26, 0x32},
    {fly_aim_unit, 30, 0x04},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe0},
    {fly_aim_motion, 52, 0x38},
    {fly_aim_motion, 53, 0x9a},
    {fly_aim_unit, 20, 0x00},
    {fly_aim_unit, 26, 0x16},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe2},
    {fly_aim_motion, 52, 0x2d},
    {fly_aim_motion, 53, 0x3f},
    {fly_aim_unit, 20, 0x00},
    {fly_aim_unit, 26, 0x16},
    {fly_aim_unit, 34, 0x0f},
    {fly_aim_unit, 36, 0x0e},
    {fly_aim_unit, 38, 0xe1},
    {fly_aim_motion, 52, 0x2d},
    {fly_aim_motion, 53, 0x3f},
};
enum FlyAimCalled : uint8_t { fly_aim_calls_script, fly_aim_calls_sweet, fly_aim_calls_origin, fly_aim_calls_direct, fly_aim_calls_solve, fly_aim_calls_unit_range, fly_aim_calls_ground_range, fly_aim_calls_send };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlyAimCall {
    FlyAimCalled called{};
    uint8_t argument_count{};
    FlyAimRef arguments[9]{};
    FlyAimRef result{};
};
inline constexpr FlyAimCall fly_aim_calls[] = {
    {fly_aim_calls_unit_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_pool, 312}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {fly_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_unit_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_pool, 312}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_unit_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_pool, 312}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_unit_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_pool, 312}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_unit_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_pool, 312}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {fly_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 65524}, {-1, 65266}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 65524}, {-1, 65266}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_unit_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_pool, 312}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 0}},
    {fly_aim_calls_sweet, 2, {{fly_aim_pool, 312}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {fly_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 0}},
    {fly_aim_calls_sweet, 2, {{fly_aim_pool, 312}, {fly_aim_unit, 20}}, {-1, 0}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_unit_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_pool, 312}, {fly_aim_spell, 0}}, {-1, 0}},
    {fly_aim_calls_unit_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_pool, 312}, {fly_aim_spell, 0}}, {-1, 256}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {fly_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_ground_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {-2, 0}, {fly_aim_spell, 0}}, {-1, 0}},
    {fly_aim_calls_ground_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {-2, 0}, {fly_aim_spell, 0}}, {-1, 256}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {fly_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_ground_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {-2, 0}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {fly_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_ground_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {-2, 0}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {fly_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_ground_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {-2, 0}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {fly_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 0}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_unit_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_pool, 312}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {-1, 65536}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_unit_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_pool, 312}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {-1, 65536}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_unit_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_pool, 312}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {-1, 67584}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_unit_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_pool, 312}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {fly_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_unit_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_pool, 312}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {-1, 134283264}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_unit_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_pool, 312}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {fly_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_ground_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {-2, 0}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {fly_aim_table, 0}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_ground_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {-2, 0}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {fly_aim_table, 2}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 2}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 2}}, {-1, 0}},
    {fly_aim_calls_ground_range, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {-2, 0}, {fly_aim_spell, 0}}, {-1, 1}},
    {fly_aim_calls_origin, 4, {{fly_aim_unit, 0}, {-2, 0}, {fly_aim_table, 1}, {-1, 4294967295}}, {-1, 0}},
    {fly_aim_calls_direct, 1, {{fly_aim_behavior, 0}}, {-1, 1}},
    {fly_aim_calls_solve, 4, {{fly_aim_behavior, 0}, {fly_aim_unit, 0}, {fly_aim_unit, 12}, {-2, 0}}, {-1, 0}},
    {fly_aim_calls_script, 9, {{-1, 41}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 3}, {-1, 15}, {-1, 14}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {fly_aim_calls_send, 4, {{fly_aim_unit, 0}, {-1, 15}, {-1, 14}, {-1, 1}}, {-1, 0}},
};
// End of reference cases qwhqqjhjwy.

// clang-format on

// World vectors recorded at the behavior call, in case order.
constexpr map::CellPoint solve_points[] = {
    {5358251, 66266, 60789},
    {},
    {},
    {},
    {5358251, 66266, 60789},
    {9879977, -860781, 61997},
    {},
    {},
    {},
    {},
    {},
    {},
    {5358251, 66266, 60789},
    {},
    {585728, 3080191, -83},
    {454656, 7208959, 786349},
    {61440, 1507327, 65453},
    {454656, 7208959, 786349},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {5358251, 66266, 60789},
    {},
    {196608, 20000, 262144},
    {},
    {196608, 3276800, 262144},
    {},
    {-4096, 1507327, -83},
    {-4096, 1507327, -83},
    {},
    {},
    {},
};

// World vectors recorded at the behavior call, in case order.
constexpr map::CellPoint ground_range_points[] = {
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {589824, 3014656, 0},
    {589824, 3014656, 0},
    {458752, 7143424, 786432},
    {65536, 1441792, 65536},
    {458752, 7143424, 786432},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {196608, 3276800, 262144},
    {},
    {0, 1441792, 0},
    {0, 1441792, 0},
    {},
    {},
    {},
};

struct Scene {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    map::MapPlot plots[4]{};
    KingdomsUnit pool[2]{};
    KingdomsUnit caster{};
    KingdomsUnitDef types[2]{};
    KingdomsWeapon spells[2]{};
    movement::Motion motions[2]{};
    calls::ScriptPiece piece{};
    calls::PieceModel model{};
    core::units::UnitEnv world{};
    ShotEnv shots{};
    Announcements env{world};
    std::span<const SpellPointCall> remaining{};

    static Scene& scene(void* data) { return *static_cast<Scene*>(data); }

    static calls::PieceTable pieces(void* data, const KingdomsUnit& target) {
        auto& s = scene(data);
        OA_CHECK(&target == &s.pool[1] || &target == &s.caster);
        return {
            {&s.piece, 1},
            {.context = data, .model = [](void* owner, oa_ref32) -> const calls::PieceModel* {
                 return &scene(owner).model;
             }}
        };
    }

    static int32_t query(
        void* data,
        oa_ref32 script,
        const char* name,
        int32_t* first,
        int32_t* second,
        int32_t* third,
        int32_t* fourth
    ) {
        auto& s = scene(data);
        OA_CHECK(script == s.pool[1].script);
        OA_CHECK(std::string_view(name) == "SweetSpot");
        OA_CHECK(first && *first == 0 && !second && !third && !fourth);
        OA_CHECK(!s.remaining.empty());
        if (!s.remaining.empty()) {
            const auto call = s.remaining.front();
            OA_CHECK(call.called == spell_point_calls_sweet && call.argument_count == 2);
            OA_CHECK(
                call.arguments[0].buffer == spell_point_pool && call.arguments[0].offset == 312
            );
            OA_CHECK(
                call.arguments[1].buffer == spell_point_point && call.arguments[1].offset == 0
            );
            s.remaining = s.remaining.subspan(1);
        }
        return 1;
    }

    static void
    run(void* data,
        oa_ref32 script,
        const char* name,
        int32_t a,
        int32_t b,
        int32_t c,
        int32_t d,
        int32_t e,
        int32_t f,
        int32_t g) {
        auto& s = scene(data);
        OA_CHECK(!s.remaining.empty());
        if (s.remaining.empty())
            return;
        const auto call = s.remaining.front();
        s.remaining = s.remaining.subspan(1);
        OA_CHECK(call.called == spell_point_calls_script && call.argument_count == 9);
        OA_CHECK(call.arguments[0].offset == script);
        OA_CHECK(std::string_view(name) == "TargetCleared");
        const int32_t args[] = {a, b, c, d, e, f, g};
        for (size_t i = 0; i < std::size(args); ++i)
            OA_CHECK(call.arguments[i + 2].offset == args[i]);
    }

    template <class Row>
    void load(const Row& row, uint32_t index = 0) {
        game->map_tiles_x = static_cast<int32_t>(row.game_width);
        game->map_tiles_y = static_cast<int32_t>(row.game_height);
        game->sea_level = row.game_sea;
        plots[0].height = row.tiles_h0;
        plots[1].height = row.tiles_h1;
        plots[2].height = row.tiles_h2;
        plots[3].height = row.tiles_h3;
        caster.pos_x = row.unit_x;
        caster.pos_y = row.unit_y;
        caster.pos_z = row.unit_z;
        caster.script = row.unit_script;
        caster.def = 1;
        caster.flags = row.unit_flags;
        types[1].trait_flags = row.type_traits;
        auto& slot = caster.weapons[index];
        slot.weapon = row.unit_spell.buffer < 0 ? 0 : 1;
        const WeaponTarget target{
            static_cast<int16_t>(row.unit_pick), static_cast<uint16_t>(row.unit_pick >> 16)
        };
        std::memcpy(slot.block_after_weapon, &target, sizeof target);
        pool[1].pos_x = row.pool_x;
        pool[1].pos_y = row.pool_y;
        pool[1].pos_z = row.pool_z;
        pool[1].flags = row.pool_flags;
        pool[1].motion = row.pool_motion.buffer < 0 ? 0 : 1;
        motions[0].along = row.move_x;
        motions[0].cross = row.move_y;
        motions[0].lateral = row.move_z;
        spells[1].flags = row.spell_flags;
        spells[1].velocity_step = row.spell_step;
        spells[1].velocity_divisor = row.spell_divisor;
        shots.units = {pool, pool + 1};
        shots.game = game.get();
        shots.plots = plots;
        shots.definitions = {types, 2};
        shots.weapons = {spells, 2};
        shots.calls.context = this;
        shots.calls.run_script = run;
        world.shots = &shots;
        world.defs = types;
        world.def_count = 2;
        world.motion.blocks = motions;
        world.motion.capacity = 2;
        env.calls.context = env.scripts.context = this;
        env.calls.pieces = pieces;
        env.scripts.query_script = query;
    }
};

void check_points() {
    for (const auto& row : spell_point_cases) {
        Scene s;
        s.load(row, row.slot);
        s.remaining = std::span{spell_point_calls}.subspan(row.first_call, row.call_count);
        map::CellPoint point{row.point_x, row.point_y, row.point_z};
        auto expected = s.caster;
        auto result = point;
        for (const auto& change :
             std::span{spell_point_changes}.subspan(row.first_change, row.change_count)) {
            if (change.buffer == spell_point_point)
                reinterpret_cast<uint8_t*>(&result)[change.offset] = change.value;
            else {
                OA_CHECK(change.buffer == spell_point_unit);
                reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
            }
        }
        const bool resolved = sim_weapon_point(s.env, s.caster, point, row.slot);
        OA_CHECK(static_cast<int32_t>(resolved) == row.result);
        OA_CHECK(std::memcmp(&point, &result, sizeof point) == 0);
        OA_CHECK(std::memcmp(&s.caster, &expected, sizeof expected) == 0);
        OA_CHECK(s.remaining.empty());
    }
}

template <class Call, class Path = movement::Navigator>
struct AimScene : Scene {
    oa::kingdoms::sim::core::walk::WalkHooks walk{};
    std::span<const Call> remaining_calls;
    map::CellPoint delta{}, ground{};
    Path path{};
    bool queried_origin{};

    uint16_t new_a{}, new_b{};

    static AimScene& of(void* p) { return *static_cast<AimScene*>(p); }

    Call take(int kind, int count) {
        OA_CHECK(!remaining_calls.empty());
        if (remaining_calls.empty())
            return {};
        const auto call = remaining_calls.front();
        remaining_calls = remaining_calls.subspan(1);
        OA_CHECK(static_cast<int>(call.called) == kind && call.argument_count == count);
        return call;
    }

    static int32_t
    ask(void* data,
        oa_ref32 script,
        const char* name,
        int32_t* first,
        int32_t* second,
        int32_t* third,
        int32_t* fourth) {
        auto& s = of(data);
        OA_CHECK(first && *first == 0 && !third && !fourth);
        if (std::string_view(name) == "QueryWeapon") {
            s.queried_origin = true;
            const auto call = s.take(refresh_aim_calls_origin, 4);
            OA_CHECK(script == s.caster.script && second);
            OA_CHECK(call.arguments[0].buffer == refresh_aim_unit && call.arguments[0].offset == 0);
            OA_CHECK(call.arguments[1].buffer == -2);
            OA_CHECK(second && *second == static_cast<uint8_t>(call.arguments[2].offset));
            OA_CHECK(call.arguments[3].offset == 4294967295);
        } else {
            const auto call = s.take(refresh_aim_calls_sweet, 2);
            OA_CHECK(
                std::string_view(name) == "SweetSpot" && script == s.pool[1].script && !second
            );
            OA_CHECK(
                call.arguments[0].buffer == refresh_aim_pool && call.arguments[0].offset == 312
            );
            OA_CHECK(
                s.queried_origin ? (call.arguments[1].buffer == refresh_aim_unit &&
                                    call.arguments[1].offset == 20)
                                 : call.arguments[1].buffer == -2
            );
        }
        return 1;
    }

    static void start(
        void* p,
        oa_ref32 script,
        const char* name,
        int32_t a,
        int32_t b,
        int32_t c,
        int32_t d,
        int32_t e,
        int32_t f,
        int32_t g
    ) {
        const auto call = of(p).take(refresh_aim_calls_script, 9);
        OA_CHECK(
            std::string_view(name) ==
            (call.arguments[4].offset == 3 ? "AimWeapon" : "TargetCleared")
        );
        OA_CHECK(call.arguments[0].offset == script);
        const int32_t args[] = {a, b, c, d, e, f, g};
        for (size_t i = 0; i < std::size(args); ++i)
            OA_CHECK(call.arguments[i + 2].offset == args[i]);
    }

    static int32_t direct(void* p, oa_ref32 behavior) {
        const auto call = of(p).take(refresh_aim_calls_direct, 1);
        OA_CHECK(behavior == 7 && call.arguments[0].buffer == refresh_aim_behavior);
        return static_cast<int32_t>(call.result.offset);
    }

    static void solve(
        void* p,
        oa_ref32 behavior,
        KingdomsUnit& unit,
        KingdomsWeaponSlot& slot,
        const map::CellPoint& offset
    ) {
        auto& s = of(p);
        const auto call = s.take(refresh_aim_calls_solve, 4);
        OA_CHECK(behavior == 7 && call.arguments[0].buffer == refresh_aim_behavior);
        OA_CHECK(&unit == &s.caster && call.arguments[1].buffer == refresh_aim_unit);
        OA_CHECK(&slot == &s.caster.weapons[0] && call.arguments[2].offset == 12);
        OA_CHECK(call.arguments[3].buffer == -2);
        OA_CHECK(std::memcmp(&s.delta, &offset, sizeof offset) == 0);
        slot.aim_a = s.new_a;
        slot.aim_b = s.new_b;
    }

    static int32_t unit_range(
        void* p,
        oa_ref32 behavior,
        const KingdomsUnit& unit,
        const KingdomsUnit& other,
        const KingdomsWeapon& spell
    ) {
        auto& s = of(p);
        const auto call = s.take(begin_aim_calls_unit_range, 4);
        OA_CHECK(behavior == 7 && call.arguments[0].buffer == begin_aim_behavior);
        OA_CHECK(&unit == &s.caster && call.arguments[1].buffer == begin_aim_unit);
        OA_CHECK(
            &other == &s.pool[1] && call.arguments[2].buffer == begin_aim_pool &&
            call.arguments[2].offset == 312
        );
        OA_CHECK(&spell == &s.spells[1] && call.arguments[3].buffer == begin_aim_spell);
        return static_cast<int32_t>(call.result.offset);
    }

    static int32_t ground_range(
        void* p,
        oa_ref32 behavior,
        const KingdomsUnit& unit,
        const map::CellPoint& point,
        const KingdomsWeapon& spell
    ) {
        auto& s = of(p);
        const auto call = s.take(begin_aim_calls_ground_range, 4);
        OA_CHECK(behavior == 7 && call.arguments[0].buffer == begin_aim_behavior);
        OA_CHECK(&unit == &s.caster && call.arguments[1].buffer == begin_aim_unit);
        OA_CHECK(
            call.arguments[2].buffer == -2 && std::memcmp(&point, &s.ground, sizeof point) == 0
        );
        OA_CHECK(&spell == &s.spells[1] && call.arguments[3].buffer == begin_aim_spell);
        return static_cast<int32_t>(call.result.offset);
    }

    static void send(void* p, const KingdomsUnit& unit, uint16_t a, uint16_t b, uint8_t index) {
        auto& s = of(p);
        const auto call = s.take(begin_aim_calls_send, 4);
        OA_CHECK(&unit == &s.caster && call.arguments[0].buffer == begin_aim_unit);
        OA_CHECK(static_cast<uint16_t>(call.arguments[1].offset) == a);
        OA_CHECK(static_cast<uint16_t>(call.arguments[2].offset) == b);
        OA_CHECK(static_cast<uint8_t>(call.arguments[3].offset) == index);
    }

    template <class Row, class Change>
    void check(
        const Row& row, const Change* changes, const Call* log, const map::CellPoint& displacement
    ) {
        load(row);
        remaining_calls = {log + row.first_call, row.call_count};
        delta = displacement;
        new_a = row.answer_a;
        new_b = row.answer_b;
        caster.motion = row.unit_motion.buffer < 0 ? 0 : 2;
        caster.heading = row.unit_yaw;
        caster.mana_current = std::bit_cast<float>(row.unit_mana);
        auto& slot = caster.weapons[0];
        slot.switch_reload = row.unit_timer;
        slot.aim_a = row.unit_a;
        slot.aim_b = row.unit_b;
        slot.flags = row.unit_state;
        auto target = read_target(slot);
        target.position.x = row.unit_prior;
        std::memcpy(slot.block_after_weapon, &target, sizeof target);
        types[1].turn_in_place_rate = row.type_turn;
        types[1].special_flags = row.type_special;
        spells[1].mana_per_shot = std::bit_cast<float>(row.spell_price);
        spells[1].aim_tolerance = row.spell_tolerance;
        if constexpr (requires { row.motion_rest; }) {
            motions[1].rest_heading = static_cast<int16_t>(row.motion_rest);
        } else {
            caster.dirty_bits = row.unit_dirty;
            spells[1].min_range = row.spell_minimum;
            motions[1].rest_heading = row.motion_heading;
            motions[1].flags = row.motion_flags;
            motions[1].navigator = row.motion_path.buffer < 0 ? 0 : 1;
            if constexpr (requires { path.flags; }) {
                path.flags = row.nav_flags;
                if (motions[1].navigator)
                    world.motion.paths = {&path, 1};
            } else {
                path.flag = row.nav_flags;
                if (motions[1].navigator)
                    world.motion.local_flyers = {&path, 1};
            }
            env.calls.unit_range = unit_range;
            env.calls.point_range = ground_range;
            env.calls.send_aim = send;
        }
        walk.context = &types[1];
        walk.record_at =
            [](void* context, oa::kingdoms::sim::core::walk::RecordKind kind, oa_ref32 ref) {
                OA_CHECK(kind == oa::kingdoms::sim::core::walk::RecordKind::definition && ref == 1);
                return context;
            };
        shots.walk = &walk;
        // The readiness check only queries the script. Its recorded calls
        // have no room for the nine arguments of a script start.
        if constexpr (std::size(Call{}.arguments) >= 9)
            shots.calls.run_script = start;
        env.scripts.query_script = ask;
        env.calls.direct_aim = direct;
        env.calls.solve_aim = solve;
        auto expected_motion = motions[1];
        auto expected_path = path;
        auto expected = caster;
        for (const auto& change : std::span{changes + row.first_change, row.change_count}) {
            if (change.buffer == begin_aim_motion)
                reinterpret_cast<uint8_t*>(&expected_motion)[change.offset] = change.value;
            else if (change.buffer == begin_aim_nav)
                reinterpret_cast<uint8_t*>(&expected_path)[change.offset] = change.value;
            else {
                OA_CHECK(change.buffer == refresh_aim_unit);
                reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
            }
        }
        if constexpr (requires { row.motion_heading; }) {
            OA_CHECK(static_cast<int32_t>(sim_aim_weapon(env, 7, caster, slot)) == row.result);
            OA_CHECK(std::memcmp(&expected_motion, &motions[1], sizeof expected_motion) == 0);
            OA_CHECK(std::memcmp(&expected_path, &path, sizeof path) == 0);
        } else if constexpr (requires { row.result; })
            OA_CHECK(static_cast<int32_t>(sim_weapon_ready(env, 7, caster, slot)) == row.result);
        else
            sim_refresh_weapon_aim(env, 7, caster, slot);
        OA_CHECK(std::memcmp(&expected, &caster, sizeof caster) == 0);
        OA_CHECK(remaining_calls.empty());
    }
};

// clang-format off
// Reference cases, generated: set nwnnkkvsyy, 8 cases. Do not edit by hand.
enum SlotNearBuffer : int8_t { slot_near_unit, slot_near_target, slot_near_spell };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SlotNearRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SlotNearCase {
    const char* name{};
    SlotNearRef actor{};
    SlotNearRef other{};
    uint32_t slot{};
    SlotNearRef unit_first{};
    SlotNearRef unit_second{};
    SlotNearRef unit_third{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int32_t target_x{};
    int32_t target_y{};
    int32_t target_z{};
    int32_t spell_minimum{};
    int32_t result{};
};
inline constexpr SlotNearCase slot_near_cases[] = {
    {"empty", {slot_near_unit, 0}, {slot_near_target, 0}, 2u, {-1, 0}, {-1, 0}, {-1, 0}, 1376256, -715233, -720896, 1703936, 21085000, 0, 0, 1},
    {"disabled", {slot_near_unit, 0}, {slot_near_target, 0}, 1u, {-1, 0}, {slot_near_spell, 0}, {-1, 0}, 1376256, -715233, -720896, 1376256, 21085000, -720896, 0, 0},
    {"at limit", {slot_near_unit, 0}, {slot_near_target, 0}, 0u, {slot_near_spell, 0}, {-1, 0}, {-1, 0}, 1376256, -715233, -720896, 1572864, 21085000, -458752, 5, 0},
    {"inside", {slot_near_unit, 0}, {slot_near_target, 0}, 2u, {-1, 0}, {-1, 0}, {slot_near_spell, 0}, 1376256, -715233, -720896, 1572864, 21085000, -458752, 6, 1},
    {"outside", {slot_near_unit, 0}, {slot_near_target, 0}, 1u, {-1, 0}, {slot_near_spell, 0}, {-1, 0}, 1376256, -715233, -720896, 1179648, 21085000, -458752, 4, 0},
    {"high bytes", {slot_near_unit, 0}, {slot_near_target, 0}, 4278255618u, {-1, 0}, {-1, 0}, {slot_near_spell, 0}, 1376256, -715233, -720896, 1376256, 21085000, -458752, 1, 0},
    {"offset", {slot_near_unit, 0}, {slot_near_target, 0}, 256u, {slot_near_spell, 0}, {-1, 0}, {-1, 0}, 1376256, -715233, -720896, 1245184, 21085000, -983040, 5, 1},
    {"wrap", {slot_near_unit, 0}, {slot_near_target, 0}, 0u, {slot_near_spell, 0}, {-1, 0}, {-1, 0}, 1376256, -715233, -720896, 1376256, 21085000, -720896, 65536, 0},
};
// End of reference cases nwnnkkvsyy.
// Reference cases, generated: set grygvrhnzj, 8 cases. Do not edit by hand.
enum SlotPointNearBuffer : int8_t { slot_point_near_unit, slot_point_near_point, slot_point_near_spell };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SlotPointNearRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SlotPointNearCase {
    const char* name{};
    SlotPointNearRef actor{};
    SlotPointNearRef where{};
    uint32_t slot{};
    SlotPointNearRef unit_first{};
    SlotPointNearRef unit_second{};
    SlotPointNearRef unit_third{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    int32_t spell_minimum{};
    int32_t result{};
};
inline constexpr SlotPointNearCase slot_point_near_cases[] = {
    {"empty", {slot_point_near_unit, 0}, {slot_point_near_point, 0}, 2u, {-1, 0}, {-1, 0}, {-1, 0}, 1376256, -715233, -720896, 1703936, 21085000, 0, 0, 1},
    {"disabled", {slot_point_near_unit, 0}, {slot_point_near_point, 0}, 1u, {-1, 0}, {slot_point_near_spell, 0}, {-1, 0}, 1376256, -715233, -720896, 1376256, 21085000, -720896, 0, 0},
    {"at limit", {slot_point_near_unit, 0}, {slot_point_near_point, 0}, 0u, {slot_point_near_spell, 0}, {-1, 0}, {-1, 0}, 1376256, -715233, -720896, 1572864, 21085000, -458752, 5, 0},
    {"inside", {slot_point_near_unit, 0}, {slot_point_near_point, 0}, 2u, {-1, 0}, {-1, 0}, {slot_point_near_spell, 0}, 1376256, -715233, -720896, 1572864, 21085000, -458752, 6, 1},
    {"outside", {slot_point_near_unit, 0}, {slot_point_near_point, 0}, 1u, {-1, 0}, {slot_point_near_spell, 0}, {-1, 0}, 1376256, -715233, -720896, 1179648, 21085000, -458752, 4, 0},
    {"high bytes", {slot_point_near_unit, 0}, {slot_point_near_point, 0}, 4278255618u, {-1, 0}, {-1, 0}, {slot_point_near_spell, 0}, 1376256, -715233, -720896, 1376256, 21085000, -458752, 1, 0},
    {"offset", {slot_point_near_unit, 0}, {slot_point_near_point, 0}, 256u, {slot_point_near_spell, 0}, {-1, 0}, {-1, 0}, 1376256, -715233, -720896, 1245184, 21085000, -983040, 5, 1},
    {"wrap", {slot_point_near_unit, 0}, {slot_point_near_point, 0}, 0u, {slot_point_near_spell, 0}, {-1, 0}, {-1, 0}, 1376256, -715233, -720896, 1376256, 21085000, -720896, 65536, 0},
};
// End of reference cases grygvrhnzj.

// Reference cases, generated: set jqrnzwvmyp, 8 cases. Do not edit by hand.
enum SlotReachBuffer : int8_t { slot_reach_unit, slot_reach_target, slot_reach_spell, slot_reach_behavior, slot_reach_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SlotReachRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SlotReachCase {
    const char* name{};
    SlotReachRef actor{};
    SlotReachRef other{};
    uint32_t slot{};
    SlotReachRef unit_first{};
    SlotReachRef unit_second{};
    SlotReachRef unit_third{};
    SlotReachRef spell_behavior{};
    SlotReachRef behavior_methods{};
    int32_t result{};
    /// Index into slot_reach_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SlotReachCase slot_reach_cases[] = {
    {"empty", {slot_reach_unit, 0}, {slot_reach_target, 0}, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {slot_reach_behavior, 0}, {slot_reach_table, 0}, 0, 0, 0},
    {"immune", {slot_reach_unit, 0}, {slot_reach_target, 0}, 2u, {-1, 0}, {-1, 0}, {slot_reach_spell, 0}, {slot_reach_behavior, 0}, {slot_reach_table, 0}, 0, 0, 1},
    {"healing", {slot_reach_unit, 0}, {slot_reach_target, 0}, 0u, {slot_reach_spell, 0}, {-1, 0}, {-1, 0}, {slot_reach_behavior, 0}, {slot_reach_table, 0}, 0, 1, 1},
    {"large negative", {slot_reach_unit, 0}, {slot_reach_target, 0}, 1u, {-1, 0}, {slot_reach_spell, 0}, {-1, 0}, {slot_reach_behavior, 0}, {slot_reach_table, 0}, 0, 2, 1},
    {"denied", {slot_reach_unit, 0}, {slot_reach_target, 0}, 1u, {-1, 0}, {slot_reach_spell, 0}, {-1, 0}, {slot_reach_behavior, 0}, {slot_reach_table, 0}, 0, 3, 2},
    {"selected", {slot_reach_unit, 0}, {slot_reach_target, 0}, 0u, {slot_reach_spell, 0}, {-1, 0}, {-1, 0}, {slot_reach_behavior, 0}, {slot_reach_table, 0}, 1, 5, 2},
    {"high bytes", {slot_reach_unit, 0}, {slot_reach_target, 0}, 4278255618u, {-1, 0}, {-1, 0}, {slot_reach_spell, 0}, {slot_reach_behavior, 0}, {slot_reach_table, 0}, 86784, 7, 2},
    {"signed result", {slot_reach_unit, 0}, {slot_reach_target, 0}, 65537u, {-1, 0}, {slot_reach_spell, 0}, {-1, 0}, {slot_reach_behavior, 0}, {slot_reach_table, 0}, -247, 9, 2},
};
enum SlotReachCalled : uint8_t { slot_reach_calls_damage, slot_reach_calls_range };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SlotReachCall {
    SlotReachCalled called{};
    uint8_t argument_count{};
    SlotReachRef arguments[4]{};
    SlotReachRef result{};
};
inline constexpr SlotReachCall slot_reach_calls[] = {
    {slot_reach_calls_damage, 2, {{slot_reach_spell, 0}, {slot_reach_target, 0}}, {-1, 0}},
    {slot_reach_calls_damage, 2, {{slot_reach_spell, 0}, {slot_reach_target, 0}}, {-1, 4294967295}},
    {slot_reach_calls_damage, 2, {{slot_reach_spell, 0}, {slot_reach_target, 0}}, {-1, 2147483648}},
    {slot_reach_calls_damage, 2, {{slot_reach_spell, 0}, {slot_reach_target, 0}}, {-1, 42}},
    {slot_reach_calls_range, 4, {{slot_reach_behavior, 0}, {slot_reach_unit, 0}, {slot_reach_target, 0}, {slot_reach_spell, 0}}, {-1, 0}},
    {slot_reach_calls_damage, 2, {{slot_reach_spell, 0}, {slot_reach_target, 0}}, {-1, 9}},
    {slot_reach_calls_range, 4, {{slot_reach_behavior, 0}, {slot_reach_unit, 0}, {slot_reach_target, 0}, {slot_reach_spell, 0}}, {-1, 1}},
    {slot_reach_calls_damage, 2, {{slot_reach_spell, 0}, {slot_reach_target, 0}}, {-1, 256}},
    {slot_reach_calls_range, 4, {{slot_reach_behavior, 0}, {slot_reach_unit, 0}, {slot_reach_target, 0}, {slot_reach_spell, 0}}, {-1, 86784}},
    {slot_reach_calls_damage, 2, {{slot_reach_spell, 0}, {slot_reach_target, 0}}, {-1, 1}},
    {slot_reach_calls_range, 4, {{slot_reach_behavior, 0}, {slot_reach_unit, 0}, {slot_reach_target, 0}, {slot_reach_spell, 0}}, {-1, 4294967049}},
};
// End of reference cases jqrnzwvmyp.
// clang-format on

template <class Row>
void equip_slots(Scene& scene, const Row& row) {
    scene.caster.weapons[0].weapon = row.unit_first.buffer < 0 ? 0 : 1;
    scene.caster.weapons[1].weapon = row.unit_second.buffer < 0 ? 0 : 1;
    scene.caster.weapons[2].weapon = row.unit_third.buffer < 0 ? 0 : 1;
    scene.shots.weapons = {scene.spells, 2};
    scene.world.shots = &scene.shots;
}

void check_slot_queries() {
    for (const auto& row : slot_near_cases) {
        Scene scene;
        equip_slots(scene, row);
        auto& unit = scene.caster;
        auto& target = scene.pool[1];
        unit.pos_x = row.unit_x;
        unit.pos_y = row.unit_y;
        unit.pos_z = row.unit_z;
        target.pos_x = row.target_x;
        target.pos_y = row.target_y;
        target.pos_z = row.target_z;
        scene.spells[1].min_range = row.spell_minimum;
        OA_CHECK(
            static_cast<int32_t>(
                sim_slot_inside_minimum_range(scene.shots.weapons, unit, target, row.slot)
            ) == row.result
        );
    }

    for (const auto& row : slot_point_near_cases) {
        Scene scene;
        equip_slots(scene, row);
        auto& unit = scene.caster;
        unit.pos_x = row.unit_x;
        unit.pos_y = row.unit_y;
        unit.pos_z = row.unit_z;
        const map::CellPoint point{row.point_x, row.point_y, row.point_z};
        scene.spells[1].min_range = row.spell_minimum;
        OA_CHECK(
            static_cast<int32_t>(
                sim_slot_point_inside_minimum_range(scene.shots.weapons, unit, point, row.slot)
            ) == row.result
        );
    }

    for (const auto& row : slot_reach_cases) {
        using Reach = AimScene<SlotReachCall>;
        Reach scene;
        equip_slots(scene, row);
        scene.remaining_calls = std::span{slot_reach_calls}.subspan(row.first_call, row.call_count);
        scene.spells[1].behavior = 7;
        scene.shots.calls.context = &scene;
        scene.shots.calls.weapon_damage =
            [](void* data, const KingdomsWeapon& spell, const KingdomsUnit& target) {
                auto& s = Reach::of(data);
                const auto call = s.take(slot_reach_calls_damage, 2);
                OA_CHECK(&spell == &s.spells[1] && call.arguments[0].buffer == slot_reach_spell);
                OA_CHECK(&target == &s.pool[1] && call.arguments[1].buffer == slot_reach_target);
                return static_cast<int32_t>(call.result.offset);
            };
        scene.env.calls.context = &scene;
        scene.env.calls.unit_range = [](void* data,
                                        oa_ref32 behavior,
                                        const KingdomsUnit& unit,
                                        const KingdomsUnit& target,
                                        const KingdomsWeapon& spell) {
            auto& s = Reach::of(data);
            const auto call = s.take(slot_reach_calls_range, 4);
            OA_CHECK(behavior == 7 && call.arguments[0].buffer == slot_reach_behavior);
            OA_CHECK(&unit == &s.caster && call.arguments[1].buffer == slot_reach_unit);
            OA_CHECK(&target == &s.pool[1] && call.arguments[2].buffer == slot_reach_target);
            OA_CHECK(&spell == &s.spells[1] && call.arguments[3].buffer == slot_reach_spell);
            return static_cast<int32_t>(call.result.offset);
        };
        const auto result = sim_slot_target_range(scene.env, scene.caster, scene.pool[1], row.slot);
        OA_CHECK(result == row.result);
        OA_CHECK(scene.remaining_calls.empty());
    }
}

template <class Row>
void check_minimum(const Row& row) {
    KingdomsUnit unit{};
    unit.pos_x = row.unit_x;
    unit.pos_y = row.unit_y;
    unit.pos_z = row.unit_z;
    KingdomsWeapon spell{};
    spell.min_range = row.spell_minimum;
    const map::CellPoint target{row.target_x, row.target_y, row.target_z};
    OA_CHECK(static_cast<int32_t>(inside_minimum_range(unit, target, spell)) == row.result);
}

void check_aim() {
    for (const auto& row : point_min_cases)
        check_minimum(row);
    for (const auto& row : unit_min_cases)
        check_minimum(row);
    static_assert(std::size(fly_aim_cases) == std::size(solve_points));
    static_assert(std::size(begin_aim_cases) == std::size(solve_points));
    static_assert(std::size(begin_aim_cases) == std::size(ground_range_points));
    for (size_t i = 0; i < std::size(begin_aim_cases); ++i) {
        AimScene<BeginAimCall> scene;
        scene.ground = ground_range_points[i];
        scene.check(begin_aim_cases[i], begin_aim_changes, begin_aim_calls, solve_points[i]);
        AimScene<FlyAimCall, movement::LocalFlyer> flight;
        flight.ground = ground_range_points[i];
        flight.check(fly_aim_cases[i], fly_aim_changes, fly_aim_calls, solve_points[i]);
    }
    static_assert(std::size(refresh_aim_cases) == std::size(refresh_deltas));
    static_assert(std::size(spell_ready_cases) == std::size(ready_deltas));
    for (size_t i = 0; i < std::size(refresh_aim_cases); ++i)
        AimScene<RefreshAimCall>{}.check(
            refresh_aim_cases[i], refresh_aim_changes, refresh_aim_calls, refresh_deltas[i]
        );
    for (size_t i = 0; i < std::size(spell_ready_cases); ++i)
        AimScene<SpellReadyCall>{}.check(
            spell_ready_cases[i], spell_ready_changes, spell_ready_calls, ready_deltas[i]
        );
}
} // namespace

int main() {
    check_ground_range();
    check_ground_aim();
    check_points();
    check_slot_queries();
    check_aim();
    return oa::test::check_exit_status();
}
