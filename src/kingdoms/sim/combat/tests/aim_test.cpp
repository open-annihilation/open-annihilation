// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Ground aiming, live targets and motion during a spell's flight.
#include "oa/kingdoms/sim/combat.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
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
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/combat/tests/cases/aim_test.txt"};

enum GroundRangeBuffer : int8_t { ground_range_actor, ground_range_point, ground_range_weapon, ground_range_behavior, ground_range_table };

struct GroundRangeCase {
    const char* name{};
    oa::test::Ref actor_ref{};
    oa::test::Ref point_ref{};
    uint32_t slot{};
    oa::test::Ref actor_weapon0{};
    oa::test::Ref actor_weapon1{};
    oa::test::Ref actor_weapon2{};
    int32_t point_xyz[3]{};
    oa::test::Ref weapon_behavior{};
    oa::test::Ref behavior_table{};
    uint32_t table_check{};
    int32_t result{};
    /// Index into ground_range_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GroundRangeCalled : uint8_t { ground_range_calls_accepts };
using GroundRangeCall = oa::test::Call<GroundRangeCalled, 4>;

inline const auto& ground_range_cases = reference_file.cases<GroundRangeCase, 8>("ground_range");
inline const auto& ground_range_calls = reference_file.calls<GroundRangeCalled, 4, 5>("ground_range");


enum GroundAimBuffer : int8_t { ground_aim_actor, ground_aim_point, ground_aim_definition };

struct GroundAimCase {
    const char* name{};
    oa::test::Ref actor_ref{};
    oa::test::Ref point_ref{};
    uint32_t slot{};
    oa::test::Ref actor_definition{};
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

inline const auto& ground_aim_cases = reference_file.cases<GroundAimCase, 12>("ground_aim");
inline const auto& ground_aim_changes = reference_file.changes<37>("ground_aim");

// clang-format on

/// The range dispatch uses the original behavior, caster, point and weapon in that order.
void check_ground_range() {
    for (const auto& row : ground_range_cases) {
        KingdomsUnit caster{};
        const map::CellPoint point{row.point_xyz[0], row.point_xyz[1], row.point_xyz[2]};
        KingdomsWeapon weapons[2]{};
        weapons[1].behavior = 31;
        const oa::test::Ref slots[] = {row.actor_weapon0, row.actor_weapon1, row.actor_weapon2};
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
enum SpellPointBuffer : int8_t { spell_point_unit, spell_point_type, spell_point_game, spell_point_pool, spell_point_tiles, spell_point_spell, spell_point_move, spell_point_point };

struct SpellPointCase {
    const char* name{};
    oa::test::Ref actor{};
    oa::test::Ref out{};
    uint32_t slot{};
    oa::test::Ref unit_type{};
    uint32_t unit_script{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    oa::test::Ref unit_spell{};
    uint32_t unit_pick{};
    uint32_t type_traits{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint8_t game_sea{};
    oa::test::Ref game_tiles{};
    uint32_t pool_flags{};
    oa::test::Ref pool_motion{};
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
    oa::test::Ref match{};
    int32_t result{};
    /// Index into spell_point_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spell_point_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SpellPointCalled : uint8_t { spell_point_calls_script, spell_point_calls_sweet };
using SpellPointCall = oa::test::Call<SpellPointCalled, 9>;

inline const auto& spell_point_cases = reference_file.cases<SpellPointCase, 22>("spell_point");
inline const auto& spell_point_changes = reference_file.changes<137>("spell_point");
inline const auto& spell_point_calls = reference_file.calls<SpellPointCalled, 9, 16>("spell_point");

// clang-format on

// clang-format off
enum RefreshAimBuffer : int8_t { refresh_aim_unit, refresh_aim_type, refresh_aim_game, refresh_aim_pool, refresh_aim_tiles, refresh_aim_spell, refresh_aim_move, refresh_aim_behavior, refresh_aim_methods, refresh_aim_motion, refresh_aim_answer };

struct RefreshAimCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref actor{};
    oa::test::Ref equipped{};
    oa::test::Ref unit_type{};
    uint32_t unit_script{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    oa::test::Ref unit_spell{};
    uint32_t unit_pick{};
    oa::test::Ref unit_motion{};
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
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint8_t game_sea{};
    oa::test::Ref game_tiles{};
    uint32_t pool_flags{};
    oa::test::Ref pool_motion{};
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
    oa::test::Ref behavior_methods{};
    uint32_t methods_direct{};
    uint32_t methods_calculate{};
    uint16_t motion_rest{};
    uint16_t answer_a{};
    uint16_t answer_b{};
    oa::test::Ref match{};
    /// Index into refresh_aim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into refresh_aim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RefreshAimCalled : uint8_t { refresh_aim_calls_script, refresh_aim_calls_sweet, refresh_aim_calls_origin, refresh_aim_calls_direct, refresh_aim_calls_solve };
using RefreshAimCall = oa::test::Call<RefreshAimCalled, 9>;

inline const auto& refresh_aim_cases = reference_file.cases<RefreshAimCase, 10>("refresh_aim");
inline const auto& refresh_aim_changes = reference_file.changes<65>("refresh_aim");
inline const auto& refresh_aim_calls = reference_file.calls<RefreshAimCalled, 9, 33>("refresh_aim");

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
enum SpellReadyBuffer : int8_t { spell_ready_unit, spell_ready_type, spell_ready_game, spell_ready_pool, spell_ready_tiles, spell_ready_spell, spell_ready_move, spell_ready_behavior, spell_ready_methods, spell_ready_motion, spell_ready_answer };

struct SpellReadyCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref actor{};
    oa::test::Ref equipped{};
    oa::test::Ref unit_type{};
    uint32_t unit_script{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    oa::test::Ref unit_spell{};
    uint32_t unit_pick{};
    oa::test::Ref unit_motion{};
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
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint8_t game_sea{};
    oa::test::Ref game_tiles{};
    uint32_t pool_flags{};
    oa::test::Ref pool_motion{};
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
    oa::test::Ref behavior_methods{};
    uint32_t methods_direct{};
    uint32_t methods_calculate{};
    uint16_t motion_rest{};
    uint16_t answer_a{};
    uint16_t answer_b{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into spell_ready_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spell_ready_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SpellReadyCalled : uint8_t { spell_ready_calls_script, spell_ready_calls_sweet, spell_ready_calls_origin, spell_ready_calls_direct, spell_ready_calls_solve };
using SpellReadyCall = oa::test::Call<SpellReadyCalled, 9>;

inline const auto& spell_ready_cases = reference_file.cases<SpellReadyCase, 35>("spell_ready");
inline const auto& spell_ready_changes = reference_file.changes<263>("spell_ready");
inline const auto& spell_ready_calls = reference_file.calls<SpellReadyCalled, 9, 98>("spell_ready");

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
enum BeginAimBuffer : int8_t { begin_aim_unit, begin_aim_type, begin_aim_game, begin_aim_pool, begin_aim_tiles, begin_aim_spell, begin_aim_move, begin_aim_behavior, begin_aim_methods, begin_aim_motion, begin_aim_answer, begin_aim_nav, begin_aim_table };

struct BeginAimCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref actor{};
    oa::test::Ref equipped{};
    oa::test::Ref unit_type{};
    uint32_t unit_script{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    oa::test::Ref unit_spell{};
    uint32_t unit_pick{};
    oa::test::Ref unit_motion{};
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
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint8_t game_sea{};
    oa::test::Ref game_tiles{};
    uint32_t pool_flags{};
    oa::test::Ref pool_motion{};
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
    oa::test::Ref behavior_methods{};
    uint32_t methods_direct{};
    uint32_t methods_calculate{};
    uint32_t methods_unit{};
    uint32_t methods_point{};
    oa::test::Ref motion_path{};
    int16_t motion_heading{};
    uint16_t motion_flags{};
    uint16_t answer_a{};
    uint16_t answer_b{};
    oa::test::Ref nav_methods{};
    uint8_t nav_flags{};
    uint32_t table_refresh{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into begin_aim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into begin_aim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BeginAimCalled : uint8_t { begin_aim_calls_script, begin_aim_calls_sweet, begin_aim_calls_origin, begin_aim_calls_direct, begin_aim_calls_solve, begin_aim_calls_unit_range, begin_aim_calls_ground_range, begin_aim_calls_send };
using BeginAimCall = oa::test::Call<BeginAimCalled, 9>;

inline const auto& begin_aim_cases = reference_file.cases<BeginAimCase, 33>("begin_aim");
inline const auto& begin_aim_changes = reference_file.changes<205>("begin_aim");
inline const auto& begin_aim_calls = reference_file.calls<BeginAimCalled, 9, 123>("begin_aim");

enum PointMinBuffer : int8_t { point_min_unit, point_min_target, point_min_spell };

struct PointMinCase {
    oa::test::Ref actor{};
    oa::test::Ref to{};
    oa::test::Ref weapon{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int32_t target_x{};
    int32_t target_y{};
    int32_t target_z{};
    int32_t spell_minimum{};
    int32_t result{};
};

inline const auto& point_min_cases = reference_file.cases<PointMinCase, 12>("point_min");

enum UnitMinBuffer : int8_t { unit_min_unit, unit_min_target, unit_min_spell };

struct UnitMinCase {
    oa::test::Ref actor{};
    oa::test::Ref to{};
    oa::test::Ref weapon{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int32_t target_x{};
    int32_t target_y{};
    int32_t target_z{};
    int32_t spell_minimum{};
    int32_t result{};
};

inline const auto& unit_min_cases = reference_file.cases<UnitMinCase, 12>("unit_min");

enum FlyAimBuffer : int8_t { fly_aim_unit, fly_aim_type, fly_aim_game, fly_aim_pool, fly_aim_tiles, fly_aim_spell, fly_aim_move, fly_aim_behavior, fly_aim_methods, fly_aim_motion, fly_aim_answer, fly_aim_nav, fly_aim_table };

struct FlyAimCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref actor{};
    oa::test::Ref equipped{};
    oa::test::Ref unit_type{};
    uint32_t unit_script{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    oa::test::Ref unit_spell{};
    uint32_t unit_pick{};
    oa::test::Ref unit_motion{};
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
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint8_t game_sea{};
    oa::test::Ref game_tiles{};
    uint32_t pool_flags{};
    oa::test::Ref pool_motion{};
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
    oa::test::Ref behavior_methods{};
    uint32_t methods_direct{};
    uint32_t methods_calculate{};
    uint32_t methods_unit{};
    uint32_t methods_point{};
    oa::test::Ref motion_path{};
    int16_t motion_heading{};
    uint16_t motion_flags{};
    uint16_t answer_a{};
    uint16_t answer_b{};
    oa::test::Ref nav_methods{};
    uint8_t nav_flags{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into fly_aim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fly_aim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlyAimCalled : uint8_t { fly_aim_calls_script, fly_aim_calls_sweet, fly_aim_calls_origin, fly_aim_calls_direct, fly_aim_calls_solve, fly_aim_calls_unit_range, fly_aim_calls_ground_range, fly_aim_calls_send };
using FlyAimCall = oa::test::Call<FlyAimCalled, 9>;

inline const auto& fly_aim_cases = reference_file.cases<FlyAimCase, 33>("fly_aim");
inline const auto& fly_aim_changes = reference_file.changes<186>("fly_aim");
inline const auto& fly_aim_calls = reference_file.calls<FlyAimCalled, 9, 123>("fly_aim");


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
enum SlotNearBuffer : int8_t { slot_near_unit, slot_near_target, slot_near_spell };

struct SlotNearCase {
    const char* name{};
    oa::test::Ref actor{};
    oa::test::Ref other{};
    uint32_t slot{};
    oa::test::Ref unit_first{};
    oa::test::Ref unit_second{};
    oa::test::Ref unit_third{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int32_t target_x{};
    int32_t target_y{};
    int32_t target_z{};
    int32_t spell_minimum{};
    int32_t result{};
};

inline const auto& slot_near_cases = reference_file.cases<SlotNearCase, 8>("slot_near");

enum SlotPointNearBuffer : int8_t { slot_point_near_unit, slot_point_near_point, slot_point_near_spell };

struct SlotPointNearCase {
    const char* name{};
    oa::test::Ref actor{};
    oa::test::Ref where{};
    uint32_t slot{};
    oa::test::Ref unit_first{};
    oa::test::Ref unit_second{};
    oa::test::Ref unit_third{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    int32_t spell_minimum{};
    int32_t result{};
};

inline const auto& slot_point_near_cases = reference_file.cases<SlotPointNearCase, 8>("slot_point_near");


enum SlotReachBuffer : int8_t { slot_reach_unit, slot_reach_target, slot_reach_spell, slot_reach_behavior, slot_reach_table };

struct SlotReachCase {
    const char* name{};
    oa::test::Ref actor{};
    oa::test::Ref other{};
    uint32_t slot{};
    oa::test::Ref unit_first{};
    oa::test::Ref unit_second{};
    oa::test::Ref unit_third{};
    oa::test::Ref spell_behavior{};
    oa::test::Ref behavior_methods{};
    int32_t result{};
    /// Index into slot_reach_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SlotReachCalled : uint8_t { slot_reach_calls_damage, slot_reach_calls_range };
using SlotReachCall = oa::test::Call<SlotReachCalled, 4>;

inline const auto& slot_reach_cases = reference_file.cases<SlotReachCase, 8>("slot_reach");
inline const auto& slot_reach_calls = reference_file.calls<SlotReachCalled, 4, 11>("slot_reach");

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
    static_assert(oa::test::row_count<decltype(fly_aim_cases)> == std::size(solve_points));
    static_assert(oa::test::row_count<decltype(begin_aim_cases)> == std::size(solve_points));
    static_assert(oa::test::row_count<decltype(begin_aim_cases)> == std::size(ground_range_points));
    for (size_t i = 0; i < std::size(begin_aim_cases); ++i) {
        AimScene<BeginAimCall> scene;
        scene.ground = ground_range_points[i];
        scene.check(begin_aim_cases[i], begin_aim_changes, begin_aim_calls, solve_points[i]);
        AimScene<FlyAimCall, movement::LocalFlyer> flight;
        flight.ground = ground_range_points[i];
        flight.check(fly_aim_cases[i], fly_aim_changes, fly_aim_calls, solve_points[i]);
    }
    static_assert(oa::test::row_count<decltype(refresh_aim_cases)> == std::size(refresh_deltas));
    static_assert(oa::test::row_count<decltype(spell_ready_cases)> == std::size(ready_deltas));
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
