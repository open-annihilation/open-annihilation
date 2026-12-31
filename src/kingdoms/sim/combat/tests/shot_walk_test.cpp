// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shot order, burst timing, random draws, weapon steps and compaction.
#include "oa/kingdoms/sim/combat.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string_view>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::combat;
using data::defs_units::BehaviorKind;
using data::defs_units::LoadedWeapon;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/combat/tests/cases/shot_walk_test.txt"
};

enum ShotWalkBuffer : int8_t {
    shot_walk_pool,
    shot_walk_weapon,
    shot_walk_unit,
    shot_walk_game,
    shot_walk_behavior,
    shot_walk_child
};

struct ShotWalkCase {
    const char* name{};
    oa::test::Ref pool_weapon{};
    oa::test::Ref pool_owner{};
    oa::test::Ref pool_second_weapon{};
    oa::test::Ref pool_second_owner{};
    uint16_t pool_left{};
    uint32_t pool_time{};
    uint32_t pool_divisor{};
    uint32_t pool_numerator{};
    int16_t pool_angle{};
    int16_t pool_pitch{};
    int16_t pool_piece{};
    int32_t pool_horizontal{};
    int32_t pool_depth{};
    uint32_t pool_mark{};
    uint32_t pool_ready{};
    uint32_t pool_deadline{};
    int32_t pool_vertical{};
    int16_t pool_roll{};
    uint32_t pool_last{};
    oa::test::Ref pool_child{};
    oa::test::Ref weapon_behavior{};
    uint16_t weapon_timer{};
    uint16_t weapon_rate{};
    uint16_t weapon_spray{};
    uint16_t weapon_decay{};
    uint16_t weapon_sound{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    uint16_t weapon_spin{};
    oa::test::Ref unit_first{};
    oa::test::Ref unit_second{};
    oa::test::Ref unit_third{};
    int16_t unit_heading{};
    uint32_t unit_flags{};
    uint32_t game_tick{};
    oa::test::Ref world{};
    oa::test::Ref array{};
    int32_t count{};
    uint32_t seed{};
    bool count_written{};
    int32_t count_after{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into shot_walk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into shot_walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShotWalkCalled : uint8_t {
    shot_walk_calls_guided,
    shot_walk_calls_remote,
    shot_walk_calls_sound,
    shot_walk_calls_release,
    shot_walk_calls_position,
    shot_walk_calls_plot,
    shot_walk_calls_reap
};

using ShotWalkCall = oa::test::Call<ShotWalkCalled, 4>;

inline const auto& shot_walk_cases = reference_file.cases<ShotWalkCase, 34>("shot_walk");
inline const auto& shot_walk_changes = reference_file.changes<676>("shot_walk");
inline const auto& shot_walk_calls = reference_file.calls<ShotWalkCalled, 4, 57>("shot_walk");

/// Selects the behavior used by the case. Bursts use guided rounds.
BehaviorKind behavior(std::string_view name) {
    if (name == "remote")
        return BehaviorKind::remote_other;
    if (name.starts_with("mind"))
        return BehaviorKind::line_mind;
    if (name.starts_with("stone"))
        return BehaviorKind::line_stone;
    if (name.starts_with("frozen"))
        return BehaviorKind::line_frozen;
    if (name == "line")
        return BehaviorKind::line_other;
    if (name == "lightning")
        return BehaviorKind::lightning;
    if (name == "fire")
        return BehaviorKind::fire;
    if (name == "wandering")
        return BehaviorKind::wandering;
    if (name == "hail")
        return BehaviorKind::hail;
    if (name == "ballistic flight")
        return BehaviorKind::ballistic;
    if (name == "melee flight")
        return BehaviorKind::melee;
    return BehaviorKind::guided;
}

/// Checks match calls in order, before compaction can move a shot.
struct Walk {
    ShotPool pool{};
    KingdomsUnit unit{};
    KingdomsGame game{};
    KingdomsFeature feature{};
    KingdomsWeapon weapons[2]{};
    LoadedWeapon loaded{};
    uint32_t seed{};
    std::span<const ShotWalkCall> calls{};

    /// Returns the shot's location in the pool.
    oa::test::Ref at(const KingdomsShot& shot) const {
        return {shot_walk_pool, (&shot - pool.shots.data()) * 220};
    }

    /// Consumes exactly one call and compares both scalar and record arguments.
    void check(ShotWalkCalled kind, std::initializer_list<oa::test::Ref> args) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return;
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        OA_CHECK(call.argument_count == args.size());
        size_t i = 0;
        for (auto arg : args) {
            OA_CHECK(call.arguments[i].buffer == arg.buffer);
            OA_CHECK(call.arguments[i].offset == arg.offset);
            ++i;
        }
    }
};

/// Resolves a unit's pieces. The burst cases use a unit without a script machine.
script::calls::PieceTable
pieces(void* context, const KingdomsUnit& owner, uint32_t slot, int32_t piece) {
    auto& walk = *static_cast<Walk*>(context);
    OA_CHECK(&owner == &walk.unit);
    if (walk.loaded.assets.kind == BehaviorKind::fire) {
        OA_CHECK(slot == 1 && piece == -1);
    } else {
        walk.check(
            shot_walk_calls_position,
            {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, slot}, {-1, piece}}
        );
    }
    return {};
}

/// Checks a shot and all its neighbors against the changed bytes.
void run(const ShotWalkCase& c) {
    Walk walk{};
    walk.calls = std::span{shot_walk_calls}.subspan(c.first_call, c.call_count);
    walk.game.sim_tick = c.game_tick;
    walk.seed = c.seed;
    auto& unit = walk.unit;
    unit.weapons[0].weapon = c.unit_first.buffer == shot_walk_weapon;
    unit.weapons[1].weapon = c.unit_second.buffer == shot_walk_weapon;
    unit.weapons[2].weapon = c.unit_third.buffer == shot_walk_weapon;
    unit.pos_x = 23;
    unit.pos_y = 45;
    unit.pos_z = 67;
    unit.heading = c.unit_heading;
    unit.flags = c.unit_flags;
    const auto before_unit = unit;
    auto& weapon = walk.weapons[1];
    weapon.behavior = c.weapon_behavior.buffer == shot_walk_behavior;
    weapon.weapon_timer = c.weapon_timer;
    weapon.burst_rate = c.weapon_rate;
    weapon.spray_angle = c.weapon_spray;
    weapon.random_decay = c.weapon_decay;
    weapon.sound_start = c.weapon_sound;
    weapon.flags = c.weapon_flags;
    weapon.velocity_step = c.weapon_speed;
    weapon.velocity_divisor = c.weapon_steps;
    weapon.spin_heading = c.weapon_spin;
    walk.loaded.assets.kind = behavior(c.name);
    walk.loaded.weapon = weapon;
    auto& pool = walk.pool;
    pool.count = c.count;
    auto& shot = pool.shots[0];
    shot.weapon = c.pool_weapon.buffer == shot_walk_weapon;
    shot.owner = c.pool_owner.buffer == shot_walk_unit;
    pool.shots[1].weapon = c.pool_second_weapon.buffer == shot_walk_weapon;
    pool.shots[1].owner = c.pool_second_owner.buffer == shot_walk_unit;
    shot.burst_left = c.pool_left;
    shot.tick = c.pool_time;
    shot.step_divisor_src = c.pool_divisor;
    shot.step_numer = c.pool_numerator;
    shot.spray_base = c.pool_angle;
    shot.spray_heading = c.pool_pitch;
    shot.script_arg = c.pool_piece;
    shot.step_component_a = c.pool_horizontal;
    shot.step_component_b = c.pool_depth;
    shot.wander_seed = c.pool_mark;
    shot.ready_tick = c.pool_ready;
    shot.next_tick = c.pool_deadline;
    shot.step_y = c.pool_vertical;
    shot.roll = c.pool_roll;
    shot.flags = c.pool_last;
    shot.object_b = c.pool_child.buffer == shot_walk_child;
    auto expected = pool;
    auto bytes = std::as_writable_bytes(std::span{expected.shots});
    for (const auto& change :
         std::span{shot_walk_changes}.subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == shot_walk_pool);
        bytes[change.offset] = static_cast<std::byte>(change.value);
    }

    ShotEnv env{};
    env.game = &walk.game;
    env.pool = &pool;
    env.units = {&unit, &unit};
    env.weapons = {walk.weapons, 2};
    env.features = &walk.feature;
    env.draw_state = &walk.seed;
    env.calls.context = &walk;
    env.calls.release_shot = [](void* p, KingdomsShot& retiring) {
        auto& w = *static_cast<Walk*>(p);
        w.check(shot_walk_calls_release, {w.at(retiring)});
        retiring.flags |= 2;
    };
    env.calls.plot_at = [](void* p, const int32_t* pos) -> const map::MapPlot* {
        auto& w = *static_cast<Walk*>(p);
        const auto& current = w.pool.shots[0];
        OA_CHECK(pos[0] == current.live_x && pos[1] == current.live_y && pos[2] == current.live_z);
        w.check(shot_walk_calls_plot, {{shot_walk_pool, 4}});
        return nullptr;
    };
    ShotWalkHooks hooks{};
    hooks.context = &walk;
    hooks.pieces = pieces;
    hooks.hail.context = &walk;
    hooks.hail.reap = [](void* p, oa_ref32 child) -> uint8_t {
        auto& w = *static_cast<Walk*>(p);
        OA_CHECK(child == 1);
        w.check(shot_walk_calls_reap, {{shot_walk_child, 0}});
        return 1;
    };
    hooks.guided =
        [](void* p, const KingdomsGuidedBehavior& guide, KingdomsShot& round, ShotEnv& e) {
            auto& w = *static_cast<Walk*>(p);
            OA_CHECK(&guide == &w.loaded.assets.guided && e.pool == &w.pool);
            w.check(shot_walk_calls_guided, {{shot_walk_behavior, 0}, w.at(round)});
        };
    hooks.remote = [](void* p, const LoadedWeapon& remote, KingdomsShot& round, ShotEnv& e) {
        auto& w = *static_cast<Walk*>(p);
        OA_CHECK(&remote == &w.loaded && e.pool == &w.pool);
        w.check(shot_walk_calls_remote, {{shot_walk_behavior, 0}, w.at(round)});
    };
    hooks.sound = [](void* p, uint16_t sound, int32_t priority, map::CellPoint point) {
        auto& w = *static_cast<Walk*>(p);
        const auto& current = w.pool.shots[0];
        OA_CHECK(
            point.x == current.live_x && point.y == current.live_y && point.z == current.live_z
        );
        w.check(shot_walk_calls_sound, {{-1, sound}, {-1, priority}, {shot_walk_pool, 4}});
    };
    sim_step_shot_records(env, {&walk.loaded, 1}, hooks);
    OA_CHECK(walk.calls.empty());
    OA_CHECK(pool.count == (c.count_written ? c.count_after : c.count));
    OA_CHECK(walk.seed == (c.seed_written ? c.seed_after : c.seed));
    OA_CHECK(std::memcmp(&unit, &before_unit, sizeof(unit)) == 0);
    OA_CHECK(std::memcmp(&weapon, &walk.loaded.weapon, sizeof(weapon)) == 0);
    const auto actual = std::as_bytes(std::span{pool.shots});
    for (size_t i = 0; i < actual.size(); ++i) {
        if (actual[i] != bytes[i]) {
            std::fprintf(
                stderr,
                "%s, byte %zu: got %u, expected %u\n",
                c.name,
                i,
                static_cast<unsigned>(actual[i]),
                static_cast<unsigned>(bytes[i])
            );
            OA_CHECK(actual[i] == bytes[i]);
            break;
        }
    }
}

enum FullPoolBuffer : int8_t { full_pool_pool, full_pool_weapon, full_pool_unit, full_pool_game };

struct FullPoolCase {
    const char* name{};
    oa::test::Ref pool_owner{};
    uint16_t pool_left{};
    uint32_t pool_tick{};
    uint16_t weapon_rate{};
    uint16_t weapon_spray{};
    uint16_t weapon_decay{};
    uint32_t weapon_flags{};
    uint32_t game_tick{};
    oa::test::Ref world{};
    oa::test::Ref array{};
    int32_t count{};
    uint32_t seed{};
    bool count_written{};
    int32_t count_after{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into full_pool_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into full_pool_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FullPoolCalled : uint8_t {
    full_pool_calls_sound,
    full_pool_calls_release,
    full_pool_calls_position
};

using FullPoolCall = oa::test::Call<FullPoolCalled, 4>;

inline const auto& full_pool_cases = reference_file.cases<FullPoolCase, 2>("full_pool");
inline const auto& full_pool_changes = reference_file.changes<8>("full_pool");
inline const auto& full_pool_calls = reference_file.calls<FullPoolCalled, 4, 2>("full_pool");

/// Checks a last-slot burst with no room for its round. Earlier bursts are waiting.
void check_full(const FullPoolCase& c) {
    Walk walk{};
    auto& pool = walk.pool;
    pool.count = c.count;
    for (uint16_t i = 0; i < 300; ++i) {
        auto& waiting = pool.shots[i];
        waiting.link_index = i;
        waiting.weapon = 1;
        waiting.tick = 110;
        waiting.burst_left = 2;
    }
    auto& last = pool.shots[299];
    last.owner = c.pool_owner.buffer == full_pool_unit;
    last.burst_left = c.pool_left;
    last.tick = c.pool_tick;
    walk.game.sim_tick = c.game_tick;
    walk.seed = c.seed;
    walk.unit.pos_x = 23;
    walk.unit.pos_y = 45;
    walk.unit.pos_z = 67;
    auto& weapon = walk.weapons[1];
    weapon.burst_rate = c.weapon_rate;
    weapon.random_decay = c.weapon_decay;
    weapon.spray_angle = c.weapon_spray;
    weapon.flags = c.weapon_flags;
    auto expected = pool;
    auto bytes = std::as_writable_bytes(std::span{expected.shots});
    for (const auto& change :
         std::span{full_pool_changes}.subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == full_pool_pool);
        bytes[change.offset] = static_cast<std::byte>(change.value);
    }

    struct Full {
        Walk& walk;
        std::span<const FullPoolCall> calls;
    } log{walk, std::span{full_pool_calls}.subspan(c.first_call, c.call_count)};

    ShotEnv env{};
    env.pool = &pool;
    env.game = &walk.game;
    env.units = {&walk.unit, &walk.unit};
    env.weapons = {walk.weapons, 2};
    env.draw_state = &walk.seed;
    env.calls.context = &log;
    env.calls.release_shot = [](void* ctx, KingdomsShot& shot) {
        auto& state = *static_cast<Full*>(ctx);
        OA_CHECK(!state.calls.empty());
        if (state.calls.empty())
            return;
        const auto& call = state.calls.front();
        state.calls = state.calls.subspan(1);
        OA_CHECK(call.called == full_pool_calls_release);
        OA_CHECK(call.arguments[0].buffer == full_pool_pool);
        OA_CHECK(call.arguments[0].offset == state.walk.at(shot).offset);
        shot.flags |= 2;
    };
    ShotWalkHooks hooks{};
    hooks.context = &log;
    hooks.pieces = [](
                       void* ctx, const KingdomsUnit& owner, uint32_t slot, int32_t piece
                   ) -> script::calls::PieceTable {
        auto& state = *static_cast<Full*>(ctx);
        OA_CHECK(!state.calls.empty());
        if (state.calls.empty())
            return {};
        const auto& call = state.calls.front();
        state.calls = state.calls.subspan(1);
        OA_CHECK(call.called == full_pool_calls_position);
        OA_CHECK(call.arguments[0].buffer == full_pool_unit && &owner == &state.walk.unit);
        OA_CHECK(call.arguments[1].buffer == full_pool_pool && call.arguments[1].offset == 65784);
        OA_CHECK(call.arguments[2].offset == slot && call.arguments[3].offset == piece);
        return {};
    };
    sim_step_shot_records(env, {&walk.loaded, 1}, hooks);
    OA_CHECK(log.calls.empty());
    OA_CHECK(pool.count == (c.count_written ? c.count_after : c.count));
    OA_CHECK(walk.seed == (c.seed_written ? c.seed_after : c.seed));
    OA_CHECK(std::memcmp(pool.shots.data(), expected.shots.data(), sizeof(pool.shots.own)) == 0);
}

// clang-format off
enum RetireOwnedBuffer : int8_t { retire_owned_actor, retire_owned_shots };

struct RetireOwnedCase {
    const char* name{};
    oa::test::Ref unit{};
    int32_t all{};
    oa::test::Ref shots_owner0{};
    int16_t shots_burst0{};
    oa::test::Ref shots_owner1{};
    int16_t shots_burst1{};
    oa::test::Ref shots_owner2{};
    int16_t shots_burst2{};
    oa::test::Ref pool{};
    int32_t count{};
    bool count_written{};
    int32_t count_after{};
    /// Index into retire_owned_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RetireOwnedCalled : uint8_t { retire_owned_calls_release, retire_owned_calls_compact };

inline const auto& retire_owned_cases = reference_file.cases<RetireOwnedCase, 6>("retire_owned");
inline const auto& retire_owned_calls = reference_file.calls<RetireOwnedCalled, 1, 11>("retire_owned");

// clang-format on

void check_retirement(const RetireOwnedCase& row) {
    ShotPool pool{};
    ShotEnv env{};
    env.pool = &pool;
    pool.count = row.count;
    const oa::test::Ref sources[]{row.shots_owner0, row.shots_owner1, row.shots_owner2};
    const int16_t bursts[]{row.shots_burst0, row.shots_burst1, row.shots_burst2};
    for (int i = 0; i < pool.count; ++i) {
        pool.shots[i].owner = sources[i].buffer == row.unit.buffer ? 1u : 0u;
        pool.shots[i].burst_left = bursts[i];
    }

    struct Retirement {
        ShotPool& pool;
        uint32_t index;
        uint32_t end;
    } log{pool, row.first_call, row.first_call + row.call_count};

    env.calls.context = &log;
    env.calls.release_shot = [](void* owner, KingdomsShot& shot) {
        auto& state = *static_cast<Retirement*>(owner);
        OA_CHECK(state.index < state.end);
        if (state.index >= state.end)
            return;
        const auto& call = retire_owned_calls[state.index++];
        OA_CHECK(call.called == retire_owned_calls_release);
        OA_CHECK(call.arguments[0].buffer == retire_owned_shots);
        OA_CHECK(
            call.arguments[0].offset ==
            (&shot - state.pool.shots.data()) * static_cast<int64_t>(sizeof(shot))
        );
        shot.flags |= OA_KINGDOMS_SHOT_DEAD;
    };
    sim_retire_owned_shots(env, 1, row.all);
    OA_CHECK(log.index + 1 == log.end);
    OA_CHECK(retire_owned_calls[log.end - 1].called == retire_owned_calls_compact);
    OA_CHECK(pool.count == row.count - static_cast<int32_t>(row.call_count - 1));
    for (int i = 0; i < pool.count; ++i)
        OA_CHECK(!(pool.shots[i].flags & OA_KINGDOMS_SHOT_DEAD));
}

// clang-format off
enum LostShotsBuffer : int8_t { lost_shots_places, lost_shots_game, lost_shots_shots };

struct LostShotsCase {
    const char* name{};
    uint32_t owner{};
    int32_t all{};
    oa::test::Ref places_first{};
    uint32_t places_first_word{};
    uint32_t shots_owner0{};
    int16_t shots_left0{};
    uint32_t shots_mark0{};
    oa::test::Ref shots_link0{};
    uint32_t shots_flags0{};
    uint32_t shots_owner1{};
    int16_t shots_left1{};
    uint32_t shots_mark1{};
    oa::test::Ref shots_link1{};
    uint32_t shots_flags1{};
    uint32_t shots_owner2{};
    int16_t shots_left2{};
    uint32_t shots_mark2{};
    oa::test::Ref shots_link2{};
    uint32_t shots_flags2{};
    uint32_t shots_owner3{};
    int16_t shots_left3{};
    uint32_t shots_mark3{};
    oa::test::Ref shots_link3{};
    uint32_t shots_flags3{};
    oa::test::Ref match{};
    oa::test::Ref pool{};
    int32_t count{};
    bool count_written{};
    int32_t count_after{};
    /// Index into lost_shots_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& lost_shots_cases = reference_file.cases<LostShotsCase, 3>("lost_shots");
inline const auto& lost_shots_changes = reference_file.changes<38>("lost_shots");

// clang-format on

/// Checks which shots a unit loses, and what is left after the one compaction
/// at the end.
void check_lost_shots(const LostShotsCase& row) {
    ShotPool pool{};
    pool.count = row.count;
    const oa::test::Ref links[]{row.shots_link0, row.shots_link1, row.shots_link2, row.shots_link3};
    const uint32_t owners[]{row.shots_owner0, row.shots_owner1, row.shots_owner2, row.shots_owner3};
    const int16_t lefts[]{row.shots_left0, row.shots_left1, row.shots_left2, row.shots_left3};
    const uint32_t marks[]{row.shots_mark0, row.shots_mark1, row.shots_mark2, row.shots_mark3};
    const uint32_t flags[]{row.shots_flags0, row.shots_flags1, row.shots_flags2, row.shots_flags3};
    constexpr auto stride = static_cast<uint32_t>(sizeof(KingdomsShot));
    const uint32_t first = row.places_first_word;
    for (int i = 0; i < row.count; ++i) {
        auto& shot = pool.shots[i];
        shot.owner = owners[i];
        shot.burst_left = static_cast<uint16_t>(lefts[i]);
        shot.wander_seed = marks[i];
        shot.flags = flags[i];
        if (links[i].buffer == lost_shots_shots)
            shot.slide_link = 1 + static_cast<uint32_t>(links[i].offset) / stride;
    }
    // The recorded bytes hold a link as the other shot's address.
    auto expected = pool;
    for (auto& shot : expected.shots)
        if (shot.slide_link != 0)
            shot.slide_link = first + (shot.slide_link - 1) * stride;
    auto bytes = std::as_writable_bytes(std::span{expected.shots});
    for (const auto& change :
         std::span{lost_shots_changes}.subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == lost_shots_shots);
        bytes[change.offset] = static_cast<std::byte>(change.value);
    }
    for (auto& shot : expected.shots)
        if (shot.slide_link != 0)
            shot.slide_link = 1 + (shot.slide_link - first) / stride;

    KingdomsGame game{};
    ShotEnv env{};
    env.pool = &pool;
    env.game = &game;
    env.calls.context = &env;
    env.calls.release_shot = [](void* context, KingdomsShot& shot) {
        render_release_focus_object(shot, *static_cast<ShotEnv*>(context));
    };
    sim_retire_owned_shots(env, row.owner, row.all);
    OA_CHECK(pool.count == (row.count_written ? row.count_after : row.count));
    OA_CHECK(std::memcmp(pool.shots.data(), expected.shots.data(), sizeof(pool.shots.own)) == 0);
}
} // namespace

int main() {
    for (const auto& row : lost_shots_cases)
        check_lost_shots(row);
    for (const auto& c : retire_owned_cases)
        check_retirement(c);
    for (const auto& row : full_pool_cases)
        check_full(row);
    for (const auto& row : shot_walk_cases)
        run(row);
    return oa::test::check_exit_status();
}
