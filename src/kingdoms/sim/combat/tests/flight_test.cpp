// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shot dispatch, footprint edges, aim, launch and flight through contact and expiry.
#include "oa/base/game_math/extended.hpp"
#include "oa/kingdoms/sim/combat.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::combat;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/combat/tests/cases/flight_test.txt"
};

enum AimBuffer : int8_t { aim_unit, aim_slot, aim_vec, aim_weapon };

struct AimCase {
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_slot{};
    oa::test::Ref arg_vec{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint16_t unit_heading{};
    int16_t unit_width{};
    int16_t unit_depth{};
    oa::test::Ref slot_weapon{};
    uint16_t slot_yaw{};
    uint16_t slot_pitch{};
    uint8_t slot_flags{};
    int32_t vec_x{};
    int32_t vec_y{};
    int32_t vec_z{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    /// Index into aim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& aim_cases = reference_file.cases<AimCase, 10>("aim");
inline const auto& aim_changes = reference_file.changes<40>("aim");

enum ArcAimBuffer : int8_t {
    arc_aim_arc,
    arc_aim_unit,
    arc_aim_slot,
    arc_aim_vec,
    arc_aim_weapon,
    arc_aim_game
};

struct ArcAimCase {
    oa::test::Ref arg_arc{};
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_slot{};
    oa::test::Ref arg_vec{};
    int32_t arc_lob{};
    /// Bit pattern.
    uint32_t arc_factor{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint16_t unit_heading{};
    int16_t unit_width{};
    int16_t unit_depth{};
    oa::test::Ref slot_weapon{};
    uint16_t slot_yaw{};
    uint16_t slot_pitch{};
    uint8_t slot_flags{};
    int32_t vec_x{};
    int32_t vec_y{};
    int32_t vec_z{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    oa::test::Ref world{};
    /// Index into arc_aim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& arc_aim_cases = reference_file.cases<ArcAimCase, 10>("arc_aim");
inline const auto& arc_aim_changes = reference_file.changes<40>("arc_aim");

enum DropBuffer : int8_t {
    drop_side,
    drop_defn,
    drop_machine,
    drop_unit,
    drop_slot,
    drop_weapon,
    drop_shot,
    drop_game
};

struct DropCase {
    oa::test::Ref arg_shot{};
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_slot{};
    uint32_t side_nimbus{};
    oa::test::Ref defn_side{};
    uint16_t unit_heading{};
    oa::test::Ref unit_defn{};
    oa::test::Ref unit_machine{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    oa::test::Ref slot_weapon{};
    uint16_t slot_yaw{};
    uint16_t slot_pitch{};
    uint8_t slot_flags{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    int32_t weapon_delay{};
    uint32_t weapon_model{};
    uint32_t weapon_veteran{};
    int32_t weapon_threshold{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    oa::test::Ref shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    uint32_t shot_model{};
    int16_t shot_angles[3]{};
    oa::test::Ref shot_palette{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    oa::test::Ref world{};
    /// Index into drop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into drop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DropCalled : uint8_t { drop_calls_query, drop_calls_level, drop_calls_art };

inline const auto& drop_cases = reference_file.cases<DropCase, 6>("drop");
inline const auto& drop_changes = reference_file.changes<130>("drop");
inline const auto& drop_calls = reference_file.calls<DropCalled, 4, 16>("drop");

enum ElevationBuffer : int8_t { elevation_arc, elevation_vec, elevation_game };

struct ElevationCase {
    oa::test::Ref arg_arc{};
    oa::test::Ref arg_vec{};
    /// Bit pattern.
    uint32_t speed{};
    int32_t arc_lob{};
    /// Bit pattern.
    uint32_t arc_factor{};
    /// Bit pattern.
    uint32_t vec_x{};
    /// Bit pattern.
    uint32_t vec_y{};
    /// Bit pattern.
    uint32_t vec_z{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    oa::test::Ref world{};
    uint16_t result{};
};

inline const auto& elevation_cases = reference_file.cases<ElevationCase, 54>("elevation");

enum FlightBuffer : int8_t {
    flight_shot,
    flight_weapon,
    flight_unit,
    flight_arc,
    flight_game,
    flight_thread,
    flight_mission
};

struct FlightCase {
    oa::test::Ref arg_arc{};
    oa::test::Ref arg_shot{};
    oa::test::Ref shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_vx{};
    int32_t shot_vy{};
    int32_t shot_vz{};
    int16_t shot_roll{};
    int16_t shot_yaw{};
    int16_t shot_pitch{};
    uint32_t shot_ready{};
    uint32_t shot_end{};
    oa::test::Ref shot_owner{};
    uint8_t shot_done{};
    uint32_t shot_effect{};
    uint8_t shot_seat{};
    uint32_t weapon_flags{};
    int32_t weapon_delay{};
    int32_t weapon_steps{};
    uint16_t weapon_roll{};
    uint16_t weapon_yaw{};
    uint16_t weapon_pitch{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    uint16_t weapon_hit_sound{};
    int32_t weapon_light{};
    uint32_t weapon_sound{};
    int32_t weapon_explosion{};
    uint16_t unit_heading{};
    uint32_t unit_flags{};
    int32_t arc_lob{};
    /// Bit pattern.
    uint32_t arc_factor{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    oa::test::Ref game_mission{};
    oa::test::Ref world{};
    /// Index into flight_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlightCalled : uint8_t {
    flight_calls_probe,
    flight_calls_release,
    flight_calls_art,
    flight_calls_advance,
    flight_calls_grid,
    flight_calls_smoke,
    flight_calls_plot,
    flight_calls_sound,
    flight_calls_flash,
    flight_calls_damage,
    flight_calls_thread_data
};

inline const auto& flight_cases = reference_file.cases<FlightCase, 12>("flight");
inline const auto& flight_changes = reference_file.changes<86>("flight");
inline const auto& flight_calls = reference_file.calls<FlightCalled, 3, 46>("flight");

enum FootprintBuffer : int8_t { footprint_unit, footprint_vec };

struct FootprintCase {
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_vec{};
    uint32_t unused{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint16_t unit_heading{};
    int16_t unit_width{};
    int16_t unit_depth{};
    int32_t vec_x{};
    int32_t vec_y{};
    int32_t vec_z{};
    int32_t result{};
};

inline const auto& footprint_cases = reference_file.cases<FootprintCase, 50>("footprint");

enum IdleBuffer : int8_t { idle_pool, idle_weapon, idle_behavior, idle_ops };

struct IdleCase {
    oa::test::Ref pool_a{};
    oa::test::Ref pool_b{};
    oa::test::Ref pool_c{};
    oa::test::Ref pool_d{};
    uint16_t pool_wait_a{};
    uint16_t pool_wait_b{};
    uint16_t pool_wait_c{};
    uint16_t pool_wait_d{};
    oa::test::Ref weapon_behavior{};
    oa::test::Ref behavior_table{};
    int32_t count{};
    oa::test::Ref pool_base{};
    bool count_written{};
    int32_t count_after{};
    /// Index into idle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum IdleCalled : uint8_t { idle_calls_step };

inline const auto& idle_cases = reference_file.cases<IdleCase, 6>("idle");
inline const auto& idle_calls = reference_file.calls<IdleCalled, 2, 5>("idle");

enum LaunchBuffer : int8_t {
    launch_side,
    launch_defn,
    launch_machine,
    launch_unit,
    launch_slot,
    launch_weapon,
    launch_shot,
    launch_game
};

struct LaunchCase {
    oa::test::Ref arg_shot{};
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_slot{};
    uint32_t side_nimbus{};
    oa::test::Ref defn_side{};
    uint16_t unit_heading{};
    oa::test::Ref unit_defn{};
    oa::test::Ref unit_machine{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    oa::test::Ref slot_weapon{};
    uint16_t slot_yaw{};
    uint16_t slot_pitch{};
    uint8_t slot_flags{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    int32_t weapon_delay{};
    uint32_t weapon_model{};
    uint32_t weapon_veteran{};
    int32_t weapon_threshold{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    oa::test::Ref shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    uint32_t shot_model{};
    int16_t shot_angles[3]{};
    oa::test::Ref shot_palette{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    oa::test::Ref world{};
    /// Index into launch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into launch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LaunchCalled : uint8_t { launch_calls_query, launch_calls_level, launch_calls_art };

inline const auto& launch_cases = reference_file.cases<LaunchCase, 6>("launch");
inline const auto& launch_changes = reference_file.changes<127>("launch");
inline const auto& launch_calls = reference_file.calls<LaunchCalled, 4, 16>("launch");

enum PointRangeBuffer : int8_t {
    point_range_arc,
    point_range_unit,
    point_range_vec,
    point_range_weapon,
    point_range_game
};

struct PointRangeCase {
    oa::test::Ref arg_arc{};
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_vec{};
    oa::test::Ref arg_weapon{};
    int32_t arc_lob{};
    /// Bit pattern.
    uint32_t arc_factor{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint16_t unit_heading{};
    int16_t unit_width{};
    int16_t unit_depth{};
    int32_t vec_x{};
    int32_t vec_y{};
    int32_t vec_z{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    oa::test::Ref world{};
    int32_t result{};
};

inline const auto& point_range_cases = reference_file.cases<PointRangeCase, 13>("point_range");

enum StrikeBuffer : int8_t { strike_shot, strike_weapon, strike_game, strike_mission };

struct StrikeCase {
    oa::test::Ref arg_shot{};
    oa::test::Ref shot_weapon{};
    uint8_t shot_seat{};
    uint16_t weapon_hit_sound{};
    int32_t weapon_light{};
    uint32_t weapon_sound{};
    int32_t weapon_explosion{};
    oa::test::Ref game_mission{};
    oa::test::Ref world{};
    /// Index into strike_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StrikeCalled : uint8_t {
    strike_calls_probe,
    strike_calls_release,
    strike_calls_plot,
    strike_calls_sound,
    strike_calls_flash,
    strike_calls_damage
};

inline const auto& strike_cases = reference_file.cases<StrikeCase, 3>("strike");
inline const auto& strike_calls = reference_file.calls<StrikeCalled, 3, 10>("strike");

enum TimedBuffer : int8_t {
    timed_side,
    timed_defn,
    timed_machine,
    timed_unit,
    timed_slot,
    timed_weapon,
    timed_shot,
    timed_game
};

struct TimedCase {
    oa::test::Ref arg_shot{};
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_slot{};
    uint32_t side_nimbus{};
    oa::test::Ref defn_side{};
    uint16_t unit_heading{};
    oa::test::Ref unit_defn{};
    oa::test::Ref unit_machine{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    oa::test::Ref slot_weapon{};
    uint16_t slot_yaw{};
    uint16_t slot_pitch{};
    uint8_t slot_flags{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    int32_t weapon_delay{};
    uint32_t weapon_model{};
    uint32_t weapon_veteran{};
    int32_t weapon_threshold{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    oa::test::Ref shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    uint32_t shot_model{};
    int16_t shot_angles[3]{};
    oa::test::Ref shot_palette{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    oa::test::Ref world{};
    /// Index into timed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into timed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TimedCalled : uint8_t { timed_calls_query, timed_calls_level, timed_calls_art };

inline const auto& timed_cases = reference_file.cases<TimedCase, 6>("timed");
inline const auto& timed_changes = reference_file.changes<147>("timed");
inline const auto& timed_calls = reference_file.calls<TimedCalled, 4, 13>("timed");

enum TurnBuffer : int8_t { turn_shot, turn_weapon, turn_unit, turn_arc, turn_game, turn_mission };

struct TurnCase {
    oa::test::Ref arg_arc{};
    oa::test::Ref arg_shot{};
    oa::test::Ref shot_weapon{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_vx{};
    int32_t shot_vy{};
    int32_t shot_vz{};
    int16_t shot_roll{};
    int16_t shot_yaw{};
    int16_t shot_pitch{};
    uint32_t shot_ready{};
    uint32_t shot_end{};
    oa::test::Ref shot_owner{};
    uint8_t shot_done{};
    uint32_t shot_effect{};
    uint8_t shot_seat{};
    uint32_t weapon_flags{};
    int32_t weapon_delay{};
    int32_t weapon_steps{};
    uint16_t weapon_roll{};
    uint16_t weapon_yaw{};
    uint16_t weapon_pitch{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    uint16_t weapon_hit_sound{};
    int32_t weapon_light{};
    uint32_t weapon_sound{};
    int32_t weapon_explosion{};
    uint16_t unit_heading{};
    uint32_t unit_flags{};
    int32_t arc_lob{};
    /// Bit pattern.
    uint32_t arc_factor{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    oa::test::Ref game_mission{};
    oa::test::Ref world{};
    /// Index into turn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into turn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TurnCalled : uint8_t {
    turn_calls_probe,
    turn_calls_release,
    turn_calls_art,
    turn_calls_advance,
    turn_calls_grid,
    turn_calls_smoke,
    turn_calls_plot,
    turn_calls_sound,
    turn_calls_flash,
    turn_calls_damage
};

inline const auto& turn_cases = reference_file.cases<TurnCase, 26>("turn");
inline const auto& turn_changes = reference_file.changes<52>("turn");
inline const auto& turn_calls = reference_file.calls<TurnCalled, 3, 64>("turn");

enum UnitRangeBuffer : int8_t {
    unit_range_arc,
    unit_range_unit,
    unit_range_target,
    unit_range_weapon,
    unit_range_game
};

struct UnitRangeCase {
    oa::test::Ref arg_arc{};
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_target{};
    oa::test::Ref arg_weapon{};
    int32_t arc_lob{};
    /// Bit pattern.
    uint32_t arc_factor{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint16_t unit_heading{};
    int16_t unit_width{};
    int16_t unit_depth{};
    int32_t target_x{};
    int32_t target_y{};
    int32_t target_z{};
    uint32_t target_flags{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    oa::test::Ref world{};
    int32_t result{};
};

inline const auto& unit_range_cases = reference_file.cases<UnitRangeCase, 13>("unit_range");

template <class Record, class Sample, class Change>
void check_bytes(
    Record before, const Record& actual, const Sample& row, const Change* changes, int buffer
) {
    auto bytes = std::as_writable_bytes(std::span{&before, 1});
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        // A stationary shot also sets a math error in thread storage.
        // Only the pitch belongs to the match.
        if constexpr (std::is_same_v<Sample, FlightCase>) {
            if (change.buffer == flight_thread)
                continue;
        }
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < bytes.size());
        bytes[change.offset] = std::byte{change.value};
    }
    const auto after = std::as_bytes(std::span{&actual, 1});
    for (size_t i = 0; i < bytes.size(); ++i) {
        if (bytes[i] != after[i])
            std::fprintf(
                stderr,
                "case at change %u, byte %zu expected %u got %u\n",
                row.first_change,
                i,
                std::to_integer<unsigned>(bytes[i]),
                std::to_integer<unsigned>(after[i])
            );
        OA_CHECK(bytes[i] == after[i]);
    }
}

struct Fixture {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    ShotPool pool{};
    KingdomsWeapon weapons[2]{};
    KingdomsUnitDef definitions[2]{};
    KingdomsUnit unit{};
    KingdomsFeature feature{};
    KingdomsSide sides[2]{};
    LaunchSide bindings[2]{{&sides[0], 37}, {&sides[1], 91}};
    ShotEnv env{};
    FlightHooks hooks{};
    LaunchSite site{};
    KingdomsShot& shot = pool.shots[0];
    KingdomsWeapon& weapon = weapons[1];

    Fixture() {
        env.game = game.get();
        env.pool = &pool;
        env.weapons = {weapons, 2};
        env.definitions = {definitions, 2};
        env.units = {&unit, &unit};
        env.features = &feature;
        unit.def = 1;
        shot.weapon = 1;
        definitions[1].side = 1;
        site.sides = bindings;
    }

    template <class Case>
    void set_unit(const Case& row) {
        unit.pos_x = row.unit_x;
        unit.pos_y = row.unit_y;
        unit.pos_z = row.unit_z;
        unit.heading = row.unit_heading;
    }

    template <class Case>
    void set_weapon(const Case& row) {
        weapon.velocity_step = row.weapon_speed;
        weapon.velocity_divisor = row.weapon_steps;
        weapon.flags = row.weapon_flags;
        weapon.range = row.weapon_reach;
        game->gravity = row.game_gravity;
    }
};

KingdomsBallisticBehavior arc_of(const auto& row) {
    return {0, row.arc_lob, std::bit_cast<float>(row.arc_factor)};
}

map::CellPoint point_of(const auto& row) {
    return {row.vec_x, row.vec_y, row.vec_z};
}

void check_ranges() {
    Fixture f;
    for (const auto& row : footprint_cases) {
        f.set_unit(row);
        f.unit.footprint_x = row.unit_width;
        f.unit.footprint_z = row.unit_depth;
        OA_CHECK(sim_point_in_footprint(f.unit, point_of(row)) == row.result);
    }
    for (const auto& row : elevation_cases) {
        f.game->gravity = row.game_gravity;
        const oa::base::geometry::Vec3f delta{
            std::bit_cast<float>(row.vec_x),
            std::bit_cast<float>(row.vec_y),
            std::bit_cast<float>(row.vec_z)
        };
        OA_CHECK(
            sim_ballistic_elevation(arc_of(row), delta, std::bit_cast<float>(row.speed), *f.game) ==
            row.result
        );
    }
    for (const auto& row : point_range_cases) {
        f.set_unit(row);
        f.set_weapon(row);
        OA_CHECK(
            sim_ballistic_point_in_range(arc_of(row), f.unit, point_of(row), f.weapon, *f.game) ==
            row.result
        );
    }
    for (const auto& row : unit_range_cases) {
        f.set_unit(row);
        f.set_weapon(row);
        KingdomsUnit target{};
        target.pos_x = row.target_x;
        target.pos_y = row.target_y;
        target.pos_z = row.target_z;
        target.flags = row.target_flags;
        OA_CHECK(
            sim_ballistic_target_in_range(arc_of(row), f.unit, target, f.weapon, *f.game) ==
            row.result
        );
    }
}

KingdomsWeaponSlot slot_of(const auto& row) {
    KingdomsWeaponSlot slot{};
    slot.weapon = 1;
    slot.aim_a = row.slot_yaw;
    slot.aim_b = row.slot_pitch;
    slot.flags = row.slot_flags;
    return slot;
}

void check_aim() {
    Fixture f;
    for (const auto& row : arc_aim_cases) {
        f.set_unit(row);
        f.set_weapon(row);
        auto slot = slot_of(row);
        sim_store_ballistic_aim(arc_of(row), f.unit, slot, point_of(row), f.env);
        check_bytes(slot_of(row), slot, row, arc_aim_changes, arc_aim_slot);
    }
    for (const auto& row : aim_cases) {
        f.set_unit(row);
        auto slot = slot_of(row);
        sim_store_aim_angles(f.unit, slot, point_of(row));
        check_bytes(slot_of(row), slot, row, aim_changes, aim_slot);
    }
}

void check_idle() {
    struct Walk {
        Fixture f{};
        uint32_t next{};
    };

    for (const auto& row : idle_cases) {
        Walk w;
        auto& pool = w.f.pool;
        pool.count = row.count;
        pool.shots[0].burst_left = row.pool_wait_a;
        pool.shots[1].burst_left = row.pool_wait_b;
        pool.shots[2].burst_left = row.pool_wait_c;
        pool.shots[3].burst_left = row.pool_wait_d;
        for (auto& shot : pool.shots)
            shot.weapon = 1;
        w.f.weapon.behavior = idle_behavior;
        w.next = row.first_call;
        w.f.hooks.context = &w;
        w.f.hooks.step = [](void* context, oa_ref32 behavior, KingdomsShot& shot) {
            auto& walk = *static_cast<Walk*>(context);
            OA_CHECK(walk.next < std::size(idle_calls));
            if (walk.next >= std::size(idle_calls))
                return;
            const auto& call = idle_calls[walk.next++];
            OA_CHECK(behavior == static_cast<oa_ref32>(call.arguments[0].buffer));
            OA_CHECK(((&shot - walk.f.pool.shots.data()) * 220) == call.arguments[1].offset);
        };
        sim_step_idle_shots(w.f.env, w.f.hooks);
        OA_CHECK(w.next == row.first_call + row.call_count);
        OA_CHECK(pool.count == row.count);
    }
}

enum class Action {
    query,
    level,
    art,
    nimbus,
    probe,
    release,
    sound,
    explosion,
    advance,
    grid,
    smoke
};

struct Event {
    Action action{};
    int64_t first{};
    int64_t second{};
    bool operator==(const Event&) const = default;
};

struct Scene {
    Fixture f{};
    std::vector<Event> seen{};
    std::vector<Event> expected{};
    int64_t level{};
    int64_t result{};
    int64_t grid{};
    map::MapPlot plot{};

    int64_t picture(uint8_t* state) const {
        if (state == f.shot.weapon_art_state)
            return 60;
        OA_CHECK(state == f.shot.weapon_shadow_state);
        return 72;
    }

    Scene() {
        f.env.calls.context = this;
        f.hooks.context = this;
        f.site.script_calls.context = this;
        f.site.script_calls.query_script = [](void* context,
                                              oa_ref32 script,
                                              const char* name,
                                              int32_t* first,
                                              int32_t* second,
                                              int32_t* third,
                                              int32_t* fourth) -> int32_t {
            auto& scene = *static_cast<Scene*>(context);
            OA_CHECK(script == scene.f.unit.script);
            OA_CHECK(std::string_view(name) == "QueryWeapon");
            OA_CHECK(*first == 0 && !third && !fourth);
            scene.seen.push_back({Action::query, *second});
            *first = -1;
            return 1;
        };
        f.env.calls.veteran_level = [](void* context, const KingdomsUnit& unit) {
            auto& scene = *static_cast<Scene*>(context);
            OA_CHECK(&unit == &scene.f.unit);
            scene.seen.push_back({Action::level});
            return static_cast<int32_t>(scene.level);
        };
        f.env.calls.start_art = [](void* context, uint8_t* state, oa_ref32 art, int32_t frame) {
            auto& scene = *static_cast<Scene*>(context);
            OA_CHECK(frame == 0);
            scene.seen.push_back({Action::art, scene.picture(state), art});
        };
        f.hooks.start_nimbus = [](void* context, oa_ref32 machine, oa_ref32 art, int32_t frame) {
            auto& scene = *static_cast<Scene*>(context);
            OA_CHECK(frame == 0);
            scene.seen.push_back({Action::nimbus, machine, art});
        };
        f.env.calls.emit_smoke = [](void* context, int32_t* point, int32_t kind) {
            auto& scene = *static_cast<Scene*>(context);
            OA_CHECK(
                point[0] == scene.f.shot.live_x && point[1] == scene.f.shot.live_y &&
                point[2] == scene.f.shot.live_z
            );
            scene.seen.push_back({Action::smoke, kind});
        };
        f.env.calls.step_art = [](void* context, uint8_t* state) {
            auto& scene = *static_cast<Scene*>(context);
            scene.seen.push_back({Action::advance, scene.picture(state)});
        };
        f.hooks.step_grid = [](void* context, oa_ref32 effect, int32_t active) {
            auto& scene = *static_cast<Scene*>(context);
            scene.seen.push_back({Action::grid, effect, active});
            return static_cast<uint8_t>(scene.grid);
        };
        f.env.calls.plot_at = [](void* context, const int32_t* point) -> const map::MapPlot* {
            auto& scene = *static_cast<Scene*>(context);
            scene.seen.push_back({Action::probe});
            OA_CHECK(
                point[0] == scene.f.shot.live_x && point[1] == scene.f.shot.live_y &&
                point[2] == scene.f.shot.live_z
            );
            if (scene.result == 1)
                return nullptr;
            return &scene.plot;
        };
        f.env.calls.release_shot = [](void* context, KingdomsShot& shot) {
            auto& scene = *static_cast<Scene*>(context);
            OA_CHECK(&shot == &scene.f.shot);
            scene.seen.push_back({Action::release});
        };
        f.env.effects.play_sound =
            [](void* context, uint16_t sound, int32_t channel, const map::CellPoint& point) {
                auto& scene = *static_cast<Scene*>(static_cast<ShotEnv*>(context)->calls.context);
                scene.check_point(point);
                scene.seen.push_back({Action::sound, sound, channel});
            };
        f.env.effects.spawn_effect =
            [](void* context, const map::CellPoint& point, int32_t effect, int32_t light) {
                auto& scene = *static_cast<Scene*>(static_cast<ShotEnv*>(context)->calls.context);
                scene.check_point(point);
                scene.seen.push_back({Action::explosion, effect, light});
            };
    }

    void check_point(const map::CellPoint& point) const {
        OA_CHECK(point.x == f.shot.live_x && point.y == f.shot.live_y && point.z == f.shot.live_z);
    }

    void set_impact(const auto& row) {
        f.shot.owner_byte = row.shot_seat;
        f.weapon.sound_hit_class = row.weapon_sound;
        f.weapon.explosion_class = row.weapon_explosion;
        f.weapon.sound_hit = row.weapon_hit_sound;
        f.weapon.lightmap = row.weapon_light;
    }

    void expect_probe(const auto& call, int buffer) {
        OA_CHECK(call.arguments[0].buffer == buffer && call.arguments[0].offset == 0);
        const auto answer = call.result.offset;
        result = answer;
        expected.push_back({Action::probe});
        // Use an empty cell. A sea above the live point stops a ground shot.
        f.game->sea_level = result == 2 ? 100 : 0;
        f.weapon.flags |= result == 0 ? 2048u : 0u;
    }

    void expect_release(const auto& call, int buffer) {
        OA_CHECK(call.arguments[0].buffer == buffer && call.arguments[0].offset == 0);
        expected.push_back({Action::release});
    }

    void expect_plot(const auto& call, int buffer) {
        // The map looks up the live point directly in the empty plot span.
        OA_CHECK(call.arguments[0].buffer == buffer && call.arguments[0].offset == 4);
        OA_CHECK(call.result.offset == 0 && f.env.plots.empty());
    }

    void expect_sound(const auto& call, int buffer) {
        const auto* args = call.arguments;
        OA_CHECK(args[2].buffer == buffer && args[2].offset == 4);
        expected.push_back({Action::sound, args[0].offset, args[1].offset});
    }

    void expect_flash(const auto& call, int buffer) {
        const auto* args = call.arguments;
        OA_CHECK(args[0].buffer == buffer && args[0].offset == 4);
        expected.push_back({Action::explosion, args[1].offset, args[2].offset});
    }
};

template <class Case, class Change, class Call, class Launch>
void check_launch(const Case& row, const Change* changes, const Call* calls, Launch launch) {
    for (oa_ref32 side_id : {1u, 2u}) {
        Scene scene;
        auto& f = scene.f;
        f.set_unit(row);
        f.set_weapon(row);
        f.game->sim_tick = row.game_tick;
        f.unit.script = 93;
        f.unit.script_machine = static_cast<uint32_t>(row.unit_machine.buffer);
        OA_CHECK(row.defn_side.buffer == row.shot_palette.buffer);
        OA_CHECK(row.defn_side.offset == 0 && row.shot_palette.offset == 0);
        f.definitions[1].side = side_id;
        f.sides[side_id - 1].nimbus = row.side_nimbus;
        f.weapon.model = row.weapon_model;
        f.weapon.veteran_model = row.weapon_veteran;
        f.weapon.veteran_level = row.weapon_threshold;
        f.weapon.nimbus_time = row.weapon_delay;
        f.weapon.weapon_art = row.weapon_art;
        f.weapon.shadow = row.weapon_shadow;
        f.shot.pos_a = row.shot_x;
        f.shot.pos_b = row.shot_y;
        f.shot.pos_c = row.shot_z;
        f.shot.roll = row.shot_angles[0];
        f.shot.spray_base = row.shot_angles[1];
        f.shot.spray_heading = row.shot_angles[2];
        f.shot.model = row.shot_model;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = calls[row.first_call + i];
            const auto* args = call.arguments;
            switch (static_cast<int>(call.called)) {
            case launch_calls_query:
                OA_CHECK(
                    args[0].buffer == row.arg_unit.buffer && args[1].buffer == row.arg_shot.buffer
                );
                OA_CHECK(args[1].offset == 4 && args[3].offset == 4294967295);
                scene.expected.push_back({Action::query, static_cast<uint8_t>(args[2].offset)});
                break;
            case launch_calls_level:
                OA_CHECK(args[0].buffer == row.arg_unit.buffer);
                scene.expected.push_back({Action::level});
                scene.level = call.result.offset;
                break;
            case launch_calls_art:
                OA_CHECK(args[2].offset == 0);
                if (args[0].buffer == row.unit_machine.buffer) {
                    OA_CHECK(args[0].offset == 420);
                    scene.expected.push_back({Action::nimbus, args[0].buffer, args[1].offset});
                } else {
                    OA_CHECK(args[0].buffer == row.arg_shot.buffer);
                    scene.expected.push_back({Action::art, args[0].offset, args[1].offset});
                }
                break;
            default:
                OA_CHECK(false);
            }
        }
        const auto before = f.shot;
        launch(f, slot_of(row));
        OA_CHECK(scene.seen == scene.expected);
        // Both references start at the same side. Compare the changed bytes
        // relative to that side after resolving the returned palette slot.
        OA_CHECK(f.shot.palette == (side_id == 1 ? 37u : 91u));
        auto normalized = f.shot;
        for (const auto& binding : f.bindings) {
            if (binding.palette == f.shot.palette) {
                OA_CHECK(binding.side == &f.sides[side_id - 1]);
                normalized.palette = offsetof(KingdomsSide, palette);
            }
        }
        check_bytes(before, normalized, row, changes, row.arg_shot.buffer);
    }
}

// clang-format off
enum ShotStampBuffer : int8_t { shot_stamp_behavior, shot_stamp_shot, shot_stamp_unit, shot_stamp_slot, shot_stamp_game };

struct ShotStampCase {
    oa::test::Ref behavior_ref{};
    oa::test::Ref arg_shot{};
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_slot{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_due{};
    uint32_t game_tick{};
    oa::test::Ref match{};
    /// Index into shot_stamp_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& shot_stamp_cases = reference_file.cases<ShotStampCase, 4>("shot_stamp");
inline const auto& shot_stamp_changes = reference_file.changes<15>("shot_stamp");

enum MeleeLaunchBuffer : int8_t { melee_launch_behavior, melee_launch_shot, melee_launch_unit, melee_launch_slot, melee_launch_game, melee_launch_pool, melee_launch_type, melee_launch_tiles };

struct MeleeLaunchCase {
    const char* name{};
    oa::test::Ref behavior_ref{};
    oa::test::Ref arg_shot{};
    oa::test::Ref arg_unit{};
    oa::test::Ref arg_slot{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_due{};
    oa::test::Ref unit_type{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint32_t unit_first{};
    uint32_t unit_second{};
    uint32_t unit_third{};
    uint16_t slot_flags{};
    uint32_t game_tick{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint8_t game_sea{};
    oa::test::Ref game_tiles{};
    uint32_t pool_flags{};
    int32_t pool_x{};
    int32_t pool_y{};
    int32_t pool_z{};
    uint32_t type_traits{};
    uint8_t tiles_h0{};
    uint8_t tiles_h1{};
    uint8_t tiles_h2{};
    uint8_t tiles_h3{};
    oa::test::Ref match{};
    /// Index into melee_launch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& melee_launch_cases = reference_file.cases<MeleeLaunchCase, 8>("melee_launch");
inline const auto& melee_launch_changes = reference_file.changes<111>("melee_launch");

// clang-format on

void check_launch_clock() {
    Fixture f;
    const auto start = [&](const auto& row) {
        f.game->sim_tick = row.game_tick;
        f.shot.live_x = row.shot_x;
        f.shot.live_y = row.shot_y;
        f.shot.live_z = row.shot_z;
        f.shot.smoke_due = row.shot_due;
        return f.shot;
    };
    for (const auto& row : shot_stamp_cases) {
        const auto before = start(row);
        sim_stamp_shot(f.shot, f.env);
        check_bytes(before, f.shot, row, shot_stamp_changes, shot_stamp_shot);
    }

    KingdomsUnit pool[2]{};
    map::MapPlot plots[4]{};
    f.env.units = {pool, pool + 1};
    f.env.plots = plots;
    sim::core::units::UnitEnv world{};
    world.shots = &f.env;
    Announcements match{world};
    for (const auto& row : melee_launch_cases) {
        const auto before = start(row);
        f.game->map_tiles_x = static_cast<int32_t>(row.game_width);
        f.game->map_tiles_y = static_cast<int32_t>(row.game_height);
        f.game->sea_level = row.game_sea;
        plots[0].height = row.tiles_h0;
        plots[1].height = row.tiles_h1;
        plots[2].height = row.tiles_h2;
        plots[3].height = row.tiles_h3;
        f.definitions[1].trait_flags = row.type_traits;
        f.unit.flags = row.unit_flags;
        f.unit.pos_x = row.unit_x;
        f.unit.pos_y = row.unit_y;
        f.unit.pos_z = row.unit_z;
        pool[1].flags = row.pool_flags;
        pool[1].pos_x = row.pool_x;
        pool[1].pos_y = row.pool_y;
        pool[1].pos_z = row.pool_z;
        const uint32_t picks[] = {row.unit_first, row.unit_second, row.unit_third};
        for (size_t i = 0; i < std::size(picks); ++i) {
            const WeaponTarget target{
                static_cast<int16_t>(picks[i]), static_cast<uint16_t>(picks[i] >> 16)
            };
            std::memcpy(f.unit.weapons[i].block_after_weapon, &target, sizeof target);
        }
        KingdomsWeaponSlot slot{};
        slot.flags = row.slot_flags;
        const auto caster = f.unit;
        sim_launch_melee_shot(f.shot, f.unit, slot, match);
        check_bytes(before, f.shot, row, melee_launch_changes, melee_launch_shot);
        OA_CHECK(std::memcmp(&caster, &f.unit, sizeof caster) == 0);
    }
}

void check_launches() {
    for (const auto& row : launch_cases)
        check_launch(
            row, launch_changes, launch_calls, [](Fixture& f, const KingdomsWeaponSlot& slot) {
                sim_init_ballistic_velocity(f.shot, f.unit, slot, f.site, f.env);
            }
        );
    for (const auto& row : drop_cases)
        check_launch(row, drop_changes, drop_calls, [](Fixture& f, const KingdomsWeaponSlot& slot) {
            sim_init_interpolated_shot(f.shot, f.unit, slot, f.site, f.env);
        });
    for (const auto& row : timed_cases)
        check_launch(
            row, timed_changes, timed_calls, [](Fixture& f, const KingdomsWeaponSlot& slot) {
                sim_init_timed_shot(f.shot, f.unit, slot, f.site, f.env, f.hooks);
            }
        );
}

enum DirectBuffer : int8_t {
    direct_shot,
    direct_owner,
    direct_target,
    direct_weapon,
    direct_game,
    direct_mission
};

struct DirectCase {
    oa::test::Ref arg_shot{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_owner{};
    oa::test::Ref shot_hit{};
    uint8_t shot_seat{};
    uint32_t shot_flags{};
    uint32_t owner_marks{};
    oa::test::Ref owner_player{};
    uint8_t owner_seat{};
    uint8_t target_seat{};
    uint32_t weapon_sound{};
    int32_t weapon_explosion{};
    oa::test::Ref game_mission{};
    oa::test::Ref world{};
    /// Index into direct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into direct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DirectCalled : uint8_t {
    direct_calls_probe,
    direct_calls_plot,
    direct_calls_release,
    direct_calls_sound,
    direct_calls_flash,
    direct_calls_damage
};

inline const auto& direct_cases = reference_file.cases<DirectCase, 4>("direct");
inline const auto& direct_changes = reference_file.changes<4>("direct");
inline const auto& direct_calls = reference_file.calls<DirectCalled, 3, 28>("direct");

void check_direct() {
    for (const auto& row : direct_cases) {
        Scene scene;
        auto& f = scene.f;
        KingdomsUnit units[2]{};
        f.env.units = {units, units + 1};
        auto& owner = units[0];
        auto& target = units[1];
        owner.dirty_bits = row.owner_marks;
        owner.seat = row.owner_seat + 1u;
        owner.seat_byte = row.owner_seat;
        target.flags = 0x01000000;
        target.seat_byte = row.target_seat;
        target.def = 1;
        f.shot.owner = 1;
        f.shot.flags = row.shot_flags;
        f.shot.hit_unit = 2;
        scene.plot.ground_unit = 1;
        f.env.calls.hits_unit = [](void*, oa_ref32) -> int32_t { return 1; };
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = direct_calls[row.first_call + i];
            switch (call.called) {
            case direct_calls_probe:
                scene.expect_probe(call, direct_shot);
                break;
            case direct_calls_plot:
                scene.expect_plot(call, direct_shot);
                break;
            case direct_calls_release:
                scene.expect_release(call, direct_shot);
                break;
            case direct_calls_sound:
                scene.expect_sound(call, direct_shot);
                break;
            case direct_calls_flash:
                scene.expect_flash(call, direct_shot);
                break;
            case direct_calls_damage:
                OA_CHECK(call.arguments[1].buffer == direct_target);
                OA_CHECK(call.result.offset == 0);
                break;
            }
        }
        f.shot.owner_byte = row.shot_seat;
        f.weapon.sound_hit_class = row.weapon_sound;
        f.weapon.explosion_class = row.weapon_explosion;
        const auto before = owner;
        const auto initial = f.shot;
        sim_strike_and_release(f.shot, f.env);
        OA_CHECK(scene.seen == scene.expected);
        check_bytes(before, owner, row, direct_changes, direct_owner);
        OA_CHECK(std::memcmp(&initial, &f.shot, sizeof(initial)) == 0);
    }
}

void check_strikes() {
    for (const auto& row : strike_cases) {
        Scene scene;
        scene.set_impact(row);
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = strike_calls[row.first_call + i];
            switch (call.called) {
            case strike_calls_probe:
                scene.expect_probe(call, strike_shot);
                break;
            case strike_calls_plot:
                scene.expect_plot(call, strike_shot);
                break;
            case strike_calls_release:
                scene.expect_release(call, strike_shot);
                break;
            case strike_calls_sound:
                scene.expect_sound(call, strike_shot);
                break;
            case strike_calls_flash:
                scene.expect_flash(call, strike_shot);
                break;
            case strike_calls_damage:
                OA_CHECK(false);
                break;
            }
        }
        const auto before = scene.f.shot;
        sim_strike_and_release(scene.f.shot, scene.f.env);
        OA_CHECK(scene.seen == scene.expected);
        OA_CHECK(std::memcmp(&before, &scene.f.shot, sizeof(before)) == 0);
    }
}

void start_step(Scene& scene, const auto& row) {
    scene.set_impact(row);
    auto& f = scene.f;
    f.game->sim_tick = row.game_tick;
    f.game->gravity = row.game_gravity;
    f.unit.heading = row.unit_heading;
    f.unit.flags = row.unit_flags;
    f.weapon.velocity_divisor = row.weapon_steps;
    f.weapon.flags = row.weapon_flags;
    f.weapon.smoke_delay = row.weapon_delay;
    f.weapon.spin_roll = row.weapon_roll;
    f.weapon.spin_heading = row.weapon_yaw;
    f.weapon.spin_pitch = row.weapon_pitch;
    f.weapon.weapon_art = row.weapon_art;
    f.weapon.shadow = row.weapon_shadow;
    auto& shot = f.shot;
    shot.owner = 1;
    shot.live_x = row.shot_x;
    shot.live_y = row.shot_y;
    shot.live_z = row.shot_z;
    shot.step_component_a = row.shot_vx;
    shot.step_y = row.shot_vy;
    shot.step_component_b = row.shot_vz;
    shot.roll = row.shot_roll;
    shot.spray_base = row.shot_yaw;
    shot.spray_heading = row.shot_pitch;
    shot.ready_tick = row.shot_ready;
    shot.next_tick = row.shot_end;
    shot.effect = row.shot_effect;
    shot.stopped = row.shot_done;
}

// Both flight paths use the same calls, apart from the math library.
static_assert(
    static_cast<int>(turn_calls_probe) == static_cast<int>(flight_calls_probe) &&
    static_cast<int>(turn_calls_release) == static_cast<int>(flight_calls_release) &&
    static_cast<int>(turn_calls_art) == static_cast<int>(flight_calls_art) &&
    static_cast<int>(turn_calls_advance) == static_cast<int>(flight_calls_advance) &&
    static_cast<int>(turn_calls_grid) == static_cast<int>(flight_calls_grid) &&
    static_cast<int>(turn_calls_smoke) == static_cast<int>(flight_calls_smoke) &&
    static_cast<int>(turn_calls_plot) == static_cast<int>(flight_calls_plot) &&
    static_cast<int>(turn_calls_sound) == static_cast<int>(flight_calls_sound) &&
    static_cast<int>(turn_calls_flash) == static_cast<int>(flight_calls_flash) &&
    static_cast<int>(turn_calls_damage) == static_cast<int>(flight_calls_damage)
);

template <class Case, class Change, class Call, class Step>
void check_step(
    Scene& scene, const Case& row, const Change* changes, const Call* calls, Step step
) {
    auto& f = scene.f;
    auto& shot = f.shot;
    scene.seen.clear();
    scene.expected.clear();
    f.game->sim_tick = row.game_tick;
    for (uint32_t i = 0; i < row.call_count; ++i) {
        const auto& call = calls[row.first_call + i];
        const auto* args = call.arguments;
        switch (static_cast<int>(call.called)) {
        case flight_calls_thread_data:
            // The math library requests thread storage for zero length.
            OA_CHECK(row.shot_vx == 0 && row.shot_vy == 0 && row.shot_vz == 0);
            break;
        case flight_calls_probe:
            scene.expect_probe(call, row.arg_shot.buffer);
            break;
        case flight_calls_plot:
            scene.expect_plot(call, row.arg_shot.buffer);
            break;
        case flight_calls_release:
            scene.expect_release(call, row.arg_shot.buffer);
            break;
        case flight_calls_sound:
            scene.expect_sound(call, row.arg_shot.buffer);
            break;
        case flight_calls_flash:
            scene.expect_flash(call, row.arg_shot.buffer);
            break;
        case flight_calls_art:
            OA_CHECK(args[2].offset == 0);
            scene.expected.push_back({Action::art, args[0].offset, args[1].offset});
            break;
        case flight_calls_advance:
            scene.expected.push_back({Action::advance, args[0].offset});
            break;
        case flight_calls_smoke:
            OA_CHECK(args[0].offset == 4);
            scene.expected.push_back({Action::smoke, args[1].offset});
            break;
        case flight_calls_grid:
            scene.grid = call.result.offset;
            scene.expected.push_back({Action::grid, args[0].offset, args[1].offset});
            break;
        default:
            OA_CHECK(false);
        }
    }
    const auto before = shot;
    step(f);
    OA_CHECK(scene.seen == scene.expected);
    check_bytes(before, shot, row, changes, row.arg_shot.buffer);
}

void check_steps() {
    for (const auto& row : flight_cases) {
        Scene scene;
        start_step(scene, row);
        check_step(scene, row, flight_changes, flight_calls, [&](Fixture& f) {
            sim_step_ballistic_shot(arc_of(row), f.shot, f.env);
        });
    }
    const auto turn = [](Fixture& f) { sim_step_turned_shot(f.shot, f.env, f.hooks); };
    for (const auto& row : turn_cases) {
        Scene scene;
        start_step(scene, row);
        check_step(scene, row, turn_changes, turn_calls, turn);
        if (&row == &turn_cases[21]) {
            // The very next tick drains this same shot without another probe.
            const auto& next = turn_cases[25];
            const auto& shot = scene.f.shot;
            OA_CHECK(shot.stopped == next.shot_done);
            OA_CHECK(
                shot.live_x == next.shot_x && shot.live_y == next.shot_y &&
                shot.live_z == next.shot_z
            );
            check_step(scene, next, turn_changes, turn_calls, turn);
        }
    }
}

void check_requirements() {
    Scene scene;
    auto& f = scene.f;
    f.pool.count = 1;
    oa::test::expect_abort([&] { sim_step_idle_shots(f.env, f.hooks); });
    f.hooks.step = [](void*, oa_ref32, KingdomsShot&) {};
    f.env.weapons.count = 1;
    oa::test::expect_abort([&] { sim_step_idle_shots(f.env, f.hooks); });
    f.env.weapons.count = 2;
    f.shot.weapon = 0;
    oa::test::expect_abort([&] { sim_step_idle_shots(f.env, f.hooks); });
    f.shot.weapon = 1;
    f.env.definitions.count = 1;
    oa::test::expect_abort([&] {
        sim_init_ballistic_velocity(f.shot, f.unit, slot_of(launch_cases[0]), f.site, f.env);
    });
    f.env.definitions.count = 2;
    // Even a populated first entry cannot make a null definition valid.
    f.definitions[0].side = 1;
    f.unit.def = 0;
    oa::test::expect_abort([&] {
        sim_init_ballistic_velocity(f.shot, f.unit, slot_of(launch_cases[0]), f.site, f.env);
    });
    f.unit.def = 1;
    const auto launch = [&] {
        sim_init_ballistic_velocity(f.shot, f.unit, slot_of(launch_cases[0]), f.site, f.env);
    };
    f.definitions[1].side = 0;
    oa::test::expect_abort(launch);
    f.definitions[1].side = 3;
    oa::test::expect_abort(launch);
    f.definitions[1].side = 1;
    f.bindings[0].side = nullptr;
    oa::test::expect_abort(launch);
    f.bindings[0].side = &f.sides[0];
    f.bindings[0].palette = 0;
    oa::test::expect_abort(launch);
    f.bindings[0].palette = 37;
    oa::test::expect_abort([&] {
        sim_init_timed_shot(f.shot, f.unit, slot_of(timed_cases[0]), f.site, f.env, f.hooks);
    });
    KingdomsUnit units[2]{};
    f.env.units = {units, units + 1};
    units[1].flags = 0x01000000;
    units[1].seat_byte = 1;
    units[1].def = 1;
    scene.plot.ground_unit = 1;
    f.env.calls.hits_unit = [](void*, oa_ref32) -> int32_t { return 1; };
    f.shot.owner = 1;
    f.weapon.sound_hit_class = 0xffffffffu;
    units[0].seat = 12;
    oa::test::expect_abort([&] { sim_strike_and_release(f.shot, f.env); });
}

enum TurnAngleBuffer : int8_t { turn_angle_step, turn_angle_target };

struct TurnAngleCase {
    const char* name{};
    oa::test::Ref step_arg{};
    oa::test::Ref target_arg{};
    /// Bit pattern.
    uint32_t step_xyz[3]{};
    /// Bit pattern.
    uint32_t target_xyz[3]{};
    /// The 80-bit result's low 64 bits.
    uint64_t result_low{};
    /// Its sign and exponent.
    uint16_t result_high{};
};

inline const auto& turn_angle_cases = reference_file.cases<TurnAngleCase, 12>("turn_angle");

/// Checks the turn itself, before either a zero turn or a limited one can hide a difference.
void check_turn_angles() {
    const auto vector = [](const uint32_t (&words)[3]) {
        return oa::base::geometry::Vec3f{
            std::bit_cast<float>(words[0]),
            std::bit_cast<float>(words[1]),
            std::bit_cast<float>(words[2])
        };
    };
    for (const auto& row : turn_angle_cases) {
        const oa::base::game_math::Extended result{
            row.result_low, (row.result_high & 0x7fff) - 16383, (row.result_high & 0x8000) != 0
        };
        const double expected = oa::base::game_math::to_double(result);
        const double actual =
            defs_angle_between_vectors(vector(row.step_xyz), vector(row.target_xyz));
        if (actual != expected)
            std::fprintf(stderr, "%s: angle %.17g, expected %.17g\n", row.name, actual, expected);
        OA_CHECK(actual == expected);
    }
}

enum SteeringBuffer : int8_t {
    steering_guide,
    steering_shot,
    steering_weapon,
    steering_target,
    steering_owner,
    steering_game
};

struct SteeringCase {
    const char* name{};
    oa::test::Ref guide_arg{};
    oa::test::Ref shot_arg{};
    /// Bit pattern.
    uint32_t guide_turn{};
    oa::test::Ref shot_weapon{};
    int32_t shot_position[3]{};
    int32_t shot_velocity[3]{};
    int16_t shot_angles[3]{};
    uint32_t shot_ready{};
    oa::test::Ref shot_target{};
    oa::test::Ref shot_owner{};
    uint32_t shot_model{};
    uint8_t shot_stopped{};
    uint32_t weapon_step{};
    int32_t weapon_divisor{};
    int32_t target_point[3]{};
    uint32_t target_flags{};
    uint16_t owner_heading{};
    uint32_t owner_flags{};
    uint32_t game_tick{};
    oa::test::Ref world{};
    /// Index into steering_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into steering_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SteeringCalled : uint8_t { steering_calls_sweet };

using SteeringCall = oa::test::Call<SteeringCalled, 2>;

inline const auto& steering_cases = reference_file.cases<SteeringCase, 36>("steering");
inline const auto& steering_changes = reference_file.changes<311>("steering");
inline const auto& steering_calls = reference_file.calls<SteeringCalled, 2, 30>("steering");

/// Provides the target's zero-offset SweetSpot and verifies the query sequence.
struct SteeringModel {
    const KingdomsUnit& target;
    script::calls::ScriptPiece piece{};
    script::calls::PieceModel model{};
    std::span<const SteeringCall> calls{};
    unsigned queries{};
};

void check_steering() {
    for (const auto& row : steering_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->sim_tick = row.game_tick;
        KingdomsUnit actors[2]{};
        auto& target = actors[0];
        target.pos_x = row.target_point[0];
        target.pos_y = row.target_point[1];
        target.pos_z = row.target_point[2];
        target.flags = row.target_flags;
        target.script = 17;
        actors[1].flags = row.owner_flags;
        actors[1].heading = row.owner_heading;
        KingdomsWeapon spells[2]{};
        spells[1].velocity_step = row.weapon_step;
        spells[1].velocity_divisor = row.weapon_divisor;
        ShotEnv env{};
        env.game = game.get();
        env.units = {actors, actors + 1};
        env.weapons = {spells, 2};
        KingdomsGuidedBehavior guide{};
        guide.guided_turn = std::bit_cast<float>(row.guide_turn);
        KingdomsShot shot{};
        shot.weapon = 1;
        shot.target = row.shot_target.buffer == steering_target ? 1 : 0;
        shot.owner = 2;
        shot.model = row.shot_model;
        shot.live_x = row.shot_position[0];
        shot.live_y = row.shot_position[1];
        shot.live_z = row.shot_position[2];
        shot.step_component_a = row.shot_velocity[0];
        shot.step_y = row.shot_velocity[1];
        shot.step_component_b = row.shot_velocity[2];
        shot.roll = row.shot_angles[0];
        shot.spray_base = row.shot_angles[1];
        shot.spray_heading = row.shot_angles[2];
        shot.ready_tick = row.shot_ready;
        shot.stopped = row.shot_stopped;
        auto want = shot;
        for (const auto& change :
             std::span(steering_changes).subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == steering_shot && change.offset < sizeof(want));
            if (change.offset < sizeof(want))
                reinterpret_cast<uint8_t*>(&want)[change.offset] = change.value;
        }
        SteeringModel model{target};
        model.piece.model = 1;
        model.calls = std::span(steering_calls).subspan(row.first_call, row.call_count);
        core::units::UnitEnv world{};
        Announcements calls{world};
        calls.calls.context = &model;
        calls.calls.pieces = [](void* ctx, const KingdomsUnit& actor) {
            auto& live = *static_cast<SteeringModel*>(ctx);
            OA_CHECK(&live.target == &actor);
            script::calls::PieceTable table{{&live.piece, 1}, {}};
            table.links.context = ctx;
            table.links.model = [](void* owner, oa_ref32 ref) -> const script::calls::PieceModel* {
                OA_CHECK(ref == 1);
                return &static_cast<SteeringModel*>(owner)->model;
            };
            return table;
        };
        calls.scripts.context = &model;
        calls.scripts.query_script = [](void* ctx,
                                        oa_ref32 ref,
                                        const char* name,
                                        int32_t* piece,
                                        int32_t* b,
                                        int32_t* c,
                                        int32_t* d) -> int32_t {
            auto& live = *static_cast<SteeringModel*>(ctx);
            OA_CHECK(ref == 17 && std::strcmp(name, "SweetSpot") == 0);
            OA_CHECK(piece && *piece == 0 && !b && !c && !d);
            OA_CHECK(live.queries < live.calls.size());
            if (live.queries < live.calls.size()) {
                const auto& call = live.calls[live.queries++];
                OA_CHECK(call.called == steering_calls_sweet && call.argument_count == 2);
                OA_CHECK(
                    call.arguments[0].buffer == steering_target && call.arguments[0].offset == 0
                );
                OA_CHECK(call.arguments[1].buffer == -2);
            }
            *piece = 0;
            return 1;
        };
        sim_step_guided_shot(guide, shot, env, calls, {});
        OA_CHECK(model.queries == row.call_count);
        if (std::memcmp(&shot, &want, sizeof shot) != 0)
            std::fprintf(
                stderr,
                "%s: step %d %d %d, angles %d %d, expected %d %d %d, %d %d\n",
                row.name,
                shot.step_component_a,
                shot.step_y,
                shot.step_component_b,
                shot.spray_base,
                shot.spray_heading,
                want.step_component_a,
                want.step_y,
                want.step_component_b,
                want.spray_base,
                want.spray_heading
            );
        OA_CHECK(std::memcmp(&shot, &want, sizeof shot) == 0);
    }
}
} // namespace

int main() {
    check_ranges();
    check_aim();
    check_idle();
    check_launch_clock();
    check_launches();
    check_strikes();
    check_direct();
    check_steps();
    check_turn_angles();
    check_steering();
    check_requirements();
    return oa::test::check_exit_status();
}
