// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Hover commands, selected weapons, flying pieces, lightning and flame trails.
#include "oa/kingdoms/sim/combat.hpp"

#include "oa/kingdoms/sim/core/cache.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstring>
#include <cstdlib>
#include <iterator>
#include <memory>

namespace {
using namespace oa::kingdoms;
namespace combat = oa::kingdoms::sim::combat;
namespace calls = oa::kingdoms::sim::script::calls;
using oa::kingdoms::sim::map::CellPoint;
using oa::kingdoms::sim::map::MapPlot;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/combat/tests/cases/trails_test.txt"
};

enum BindBuffer : int8_t {
    bind_behavior,
    bind_shot,
    bind_unit,
    bind_slot,
    bind_game,
    bind_list,
    bind_first,
    bind_last,
    bind_one,
    bind_two,
    bind_copy,
    bind_weapon,
    bind_definition,
    bind_side,
    bind_machine
};

struct BindCase {
    oa::test::Ref behavior_ptr{};
    oa::test::Ref shot_ptr{};
    oa::test::Ref unit_ptr{};
    oa::test::Ref slot_ptr{};
    uint8_t behavior_label[6]{};
    oa::test::Ref shot_palette{};
    uint32_t shot_effect{};
    uint32_t shot_model{};
    int16_t shot_roll{};
    int32_t unit_origin[3]{};
    uint16_t unit_heading{};
    oa::test::Ref unit_machine{};
    uint16_t slot_yaw{};
    uint16_t slot_pitch{};
    uint8_t slot_flags{};
    oa::test::Ref game_end{};
    uint32_t game_tick{};
    uint8_t one_label[6]{};
    uint8_t two_label[6]{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    int32_t weapon_delay{};
    oa::test::Ref definition_side{};
    uint32_t side_nimbus{};
    oa::test::Ref game_global{};
    /// Index into bind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BindCalled : uint8_t {
    bind_calls_query,
    bind_calls_nimbus,
    bind_calls_reserve,
    bind_calls_copy
};

using BindCall = oa::test::Call<BindCalled, 4>;

inline const auto& bind_cases = reference_file.cases<BindCase, 9>("bind");
inline const auto& bind_changes = reference_file.changes<212>("bind");
inline const auto& bind_calls = reference_file.calls<BindCalled, 4, 21>("bind");

enum BloodBuffer : int8_t {
    blood_pool,
    blood_request,
    blood_unit,
    blood_machine,
    blood_definition,
    blood_model,
    blood_vertices,
    blood_settings,
    blood_options,
    blood_block
};

struct BloodCase {
    oa::test::Ref request_ptr{};
    int32_t request_index{};
    int32_t request_lifetime{};
    uint32_t request_flags{};
    uint32_t machine_valid{};
    uint16_t machine_shown0{};
    uint16_t machine_shown1{};
    int32_t model_count{};
    int32_t vertices_point[3]{};
    oa::test::Ref pool_global{};
    oa::test::Ref settings_global{};
    /// Index into blood_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into blood_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BloodCalled : uint8_t { blood_calls_carve };

inline const auto& blood_cases = reference_file.cases<BloodCase, 2>("blood");
inline const auto& blood_changes = reference_file.changes<4>("blood");
inline const auto& blood_calls = reference_file.calls<BloodCalled, 3, 2>("blood");

enum CreditBuffer : int8_t {
    credit_behavior,
    credit_shot,
    credit_owner,
    credit_weapon,
    credit_game,
    credit_particles,
    credit_thread,
    credit_config,
    credit_options,
    credit_mission,
    credit_victim,
    credit_definition
};

struct CreditCase {
    const char* name{};
    oa::test::Ref behavior_ptr{};
    oa::test::Ref shot_ptr{};
    int32_t shot_live[3]{};
    int32_t shot_step[3]{};
    uint32_t shot_ready{};
    uint32_t shot_end{};
    uint8_t shot_stopped{};
    int32_t shot_goal[3]{};
    uint32_t shot_emitter{};
    int32_t shot_ticks{};
    uint32_t shot_flags{};
    uint32_t owner_flags{};
    int32_t owner_origin[3]{};
    uint32_t owner_dirty{};
    /// Bit pattern.
    uint32_t owner_attack{};
    uint32_t weapon_art{};
    uint32_t weapon_span{};
    uint32_t weapon_speed{};
    uint32_t weapon_steps{};
    uint32_t weapon_flags{};
    uint32_t game_now{};
    uint32_t thread_seed{};
    uint8_t victim_seat{};
    oa::test::Ref game_global{};
    oa::test::Ref config_global{};
    uint8_t enabled{};
    bool enabled_written{};
    uint8_t enabled_after{};
    /// Index into credit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into credit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CreditCalled : uint8_t {
    credit_calls_step,
    credit_calls_probe,
    credit_calls_frame,
    credit_calls_position,
    credit_calls_thread,
    credit_calls_emit,
    credit_calls_terrain,
    credit_calls_sound,
    credit_calls_explosion,
    credit_calls_damage,
    credit_calls_submit
};

using CreditCall = oa::test::Call<CreditCalled, 5>;

inline const auto& credit_cases = reference_file.cases<CreditCase, 1>("credit");
inline const auto& credit_changes = reference_file.changes<15>("credit");
inline const auto& credit_calls = reference_file.calls<CreditCalled, 5, 14>("credit");

enum FlagBuffer : int8_t { flag_root, flag_console, flag_unit };

struct FlagCase {
    uint32_t unused{};
    uint8_t console_enabled{};
    uint8_t console_active{};
    uint32_t unit_flags{};
    uint32_t unit_credit{};
    uint8_t unit_seat{};
    oa::test::Ref root_global{};
    /// Index into flag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlagCalled : uint8_t { flag_calls_hover };

using FlagCall = oa::test::Call<FlagCalled, 1>;

inline const auto& flag_cases = reference_file.cases<FlagCase, 7>("flag");
inline const auto& flag_changes = reference_file.changes<12>("flag");
inline const auto& flag_calls = reference_file.calls<FlagCalled, 1, 5>("flag");

enum OwnedBuffer : int8_t { owned_behavior, owned_shot, owned_owner, owned_game, owned_weapon };

struct OwnedCase {
    oa::test::Ref behavior_ptr{};
    oa::test::Ref shot_ptr{};
    int32_t shot_live[3]{};
    int32_t shot_step[3]{};
    int16_t shot_angles[3]{};
    uint32_t shot_ready{};
    uint32_t shot_end{};
    uint8_t shot_stopped{};
    uint32_t shot_effect{};
    uint32_t shot_flags{};
    uint32_t owner_flags{};
    uint16_t owner_heading{};
    uint32_t game_tick{};
    int16_t weapon_spin[3]{};
    int32_t weapon_steps{};
    oa::test::Ref game_global{};
    /// Index into owned_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into owned_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OwnedCalled : uint8_t { owned_calls_release, owned_calls_probe, owned_calls_grid };

using OwnedCall = oa::test::Call<OwnedCalled, 2>;

inline const auto& owned_cases = reference_file.cases<OwnedCase, 9>("owned");
inline const auto& owned_changes = reference_file.changes<25>("owned");
inline const auto& owned_calls = reference_file.calls<OwnedCalled, 2, 12>("owned");

enum ReadyBuffer : int8_t { ready_unit, ready_definition };

struct ReadyCase {
    oa::test::Ref unit_ptr{};
    uint32_t unit_flags{};
    uint32_t definition_traits{};
    uint32_t result{};
};

inline const auto& ready_cases = reference_file.cases<ReadyCase, 7>("ready");

enum WobbleBuffer : int8_t {
    wobble_behavior,
    wobble_shot,
    wobble_owner,
    wobble_weapon,
    wobble_game,
    wobble_particles,
    wobble_thread
};

struct WobbleCase {
    const char* name{};
    oa::test::Ref behavior_ptr{};
    oa::test::Ref shot_ptr{};
    int32_t shot_live[3]{};
    int32_t shot_step[3]{};
    uint32_t shot_ready{};
    uint32_t shot_end{};
    uint8_t shot_stopped{};
    int32_t shot_goal[3]{};
    uint32_t shot_emitter{};
    int32_t shot_ticks{};
    uint32_t shot_flags{};
    uint32_t owner_flags{};
    int32_t owner_origin[3]{};
    uint32_t weapon_art{};
    uint32_t weapon_span{};
    uint32_t weapon_speed{};
    uint32_t weapon_steps{};
    uint32_t weapon_flags{};
    uint32_t game_now{};
    uint32_t thread_seed{};
    oa::test::Ref game_global{};
    /// Index into wobble_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wobble_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WobbleCalled : uint8_t {
    wobble_calls_step,
    wobble_calls_release,
    wobble_calls_start,
    wobble_calls_probe,
    wobble_calls_frame,
    wobble_calls_smoke,
    wobble_calls_position,
    wobble_calls_impact,
    wobble_calls_thread,
    wobble_calls_emit
};

using WobbleCall = oa::test::Call<WobbleCalled, 5>;

inline const auto& wobble_cases = reference_file.cases<WobbleCase, 23>("wobble");
inline const auto& wobble_changes = reference_file.changes<202>("wobble");
inline const auto& wobble_calls = reference_file.calls<WobbleCalled, 5, 111>("wobble");

// Positions at each probe and velocities passed to each particle, in call order.
constexpr CellPoint probe_points[] = {
    {20, -12351, 1006},
    {29, -12357, 1013},
    {38, -12363, 1020},
    {47, -12369, 1027},
    {56, -12375, 1034},
    {65, -12381, 1041},
    {74, -12387, 1048},
    {83, -12393, 1055},
    {-2147483640, 2147483642, 1006},
    {-2147483631, 2147483636, 1013},
    {-2147483622, 2147483630, 1020},
    {-2147483613, 2147483624, 1027},
    {-2147483604, 2147483618, 1034},
    {-2147483595, 2147483612, 1041},
    {20, -12351, 1006},
    {20, -12351, 1006},
    {29, -12357, 1013},
    {38, -12363, 1020},
    {47, -12369, 1027},
    {56, -12375, 1034},
    {20, -12351, 1006},
    {29, -12357, 1013},
    {38, -12363, 1020},
    {47, -12369, 1027},
    {56, -12375, 1034},
    {65, -12381, 1041},
    {20, -12351, 1006},
    {29, -12357, 1013},
    {20, -12351, 1006},
    {29, -12357, 1013},
    {20, -12351, 1006},
    {-2147483643, 2147483645, -2147483642},
    {-2147483634, 2147483639, -2147483635},
    {20, -12351, 1006},
    {20, -12351, 1006},
    {29, -12357, 1013},
    {20, -12351, 1006},
    {29, -12357, 1013},
};
constexpr CellPoint velocities[] = {
    {78131, -18958, -4864},
    {78138, -18250, -5045},
    {78138, -18250, -5045},
    {78129, -19605, -4819},
    {2040109413, -2040109370, 918356781},
    {-18, 20, -11},
    {78312, -18000, -5106},
    {78182, -18327, -5038},
};

/// Applies just the changed bytes so that every other byte must stay as it was.
template <typename Record, typename Case, typename Change>
Record
expected(Record before, const Case& row, const Change* changes, int buffer, size_t base = 0) {
    auto* bytes = reinterpret_cast<uint8_t*>(&before);
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        if (change.buffer != buffer)
            continue;
        const auto index = change.offset - base;
        OA_CHECK(index < sizeof before);
        if (index < sizeof before)
            bytes[index] = change.value;
    }
    return before;
}

template <typename Call>
struct Sequence {
    const Call* calls{};
    uint32_t count{};
    uint32_t used{};

    const Call& take(int kind) {
        OA_CHECK(used < count);
        if (used >= count)
            std::abort();
        const Call& call = calls[used++];
        OA_CHECK(call.called == kind);
        return call;
    }
};

void check_queries() {
    for (const auto& row : ready_cases) {
        KingdomsUnit unit{};
        KingdomsUnitDef definition{};
        unit.flags = row.unit_flags;
        definition.trait_flags = row.definition_traits;
        OA_CHECK(combat::sim_weapon_slot_ready(unit, definition) == row.result);
    }
    for (const auto& row : flag_cases) {
        struct Command {
            Sequence<FlagCall> log;
            KingdomsUnit unit{};
            uint8_t enabled{};
            uint8_t active{};
        } cmd{
            {flag_calls + row.first_call, row.call_count},
            {},
            row.console_enabled,
            row.console_active
        };

        cmd.unit.flags = row.unit_flags;
        cmd.unit.credit_seat = row.unit_seat;
        cmd.unit.credit_unit = row.unit_credit;
        const auto want = expected(cmd.unit, row, flag_changes, flag_unit);
        const combat::HoverHooks hooks{
            &cmd,
            [](void* ctx) -> uint8_t {
                auto& c = *static_cast<Command*>(ctx);
                return c.enabled && c.active;
            },
            [](void* ctx) -> KingdomsUnit* {
                auto& c = *static_cast<Command*>(ctx);
                const auto& call = c.log.take(flag_calls_hover);
                return call.result.buffer == flag_unit ? &c.unit : nullptr;
            }
        };
        combat::sim_flag_queried_unit(hooks);
        OA_CHECK(cmd.log.used == row.call_count);
        OA_CHECK(cmd.unit.credit_seat == want.credit_seat);
        OA_CHECK(cmd.unit.credit_unit == want.credit_unit);
        OA_CHECK(cmd.unit.flags == want.flags);
        OA_CHECK(std::memcmp(&want, &cmd.unit, sizeof want) == 0);
    }
}

void check_flying_pieces() {
    for (const auto& row : blood_cases) {
        const auto& launch = blood_calls[row.first_call];
        OA_CHECK(row.call_count == 1 && launch.called == blood_calls_carve);
        OA_CHECK(launch.arguments[0].buffer == blood_pool);
        OA_CHECK(launch.arguments[0].offset == offsetof(calls::FlyingPool, capacity));
        OA_CHECK(
            launch.arguments[1].buffer == blood_pool &&
            launch.arguments[1].offset == offsetof(calls::FlyingPool, slots)
        );
        calls::FlyingPool pool{};
        pool.capacity = 1024;
        std::array<uint8_t, 1024> storage{};
        const sim::core::cache::CacheBlock empty{0, 1024};
        std::memcpy(storage.data(), &empty, sizeof empty);
        calls::FlyingRequest request{};
        request.piece_index = row.request_index;
        request.lifetime = row.request_lifetime;
        request.flags = row.request_flags;
        calls::PieceMachine machine{};
        machine.draw_count = row.machine_valid;
        calls::ScriptPiece pieces[2]{};
        pieces[0].flags = row.machine_shown0;
        pieces[1].flags = row.machine_shown1;
        auto& piece = pieces[request.piece_index];
        const auto& validity = blood_changes[row.first_change];
        const auto& visibility = blood_changes[row.first_change + 1];
        OA_CHECK(
            row.change_count == 2 && validity.buffer == blood_machine &&
            visibility.buffer == blood_machine
        );
        OA_CHECK(validity.offset == offsetof(calls::PieceMachine, draw_count));
        OA_CHECK(
            visibility.offset == sizeof(machine) +
                                     sizeof(piece) * static_cast<size_t>(request.piece_index) +
                                     offsetof(calls::ScriptPiece, flags)
        );
        piece.model = 1;
        piece.vertices = 2;
        calls::PieceLinks links{};
        links.model = [](void*, oa_ref32 ref) {
            OA_CHECK(ref == 1);
            static const auto model = [] {
                calls::PieceModel node{};
                node.vertex_count = 1;
                node.vertices = 2;
                return node;
            }();
            return &model;
        };
        links.vertices = [](void*, oa_ref32 ref) {
            OA_CHECK(ref == 2);
            static const CellPoint vertex{5, 7, 8};
            return &vertex;
        };
        combat::sim_forward_unit_blood(
            {pool, storage}, request, {}, {}, machine, pieces, 0, links, {}, {}
        );
        OA_CHECK(pool.slots[0] == 8);
        calls::FlyingRequest stored{};
        std::memcpy(&stored, storage.data() + 8, sizeof stored);
        OA_CHECK(stored.lifetime == row.request_lifetime);
        OA_CHECK(stored.flags == row.request_flags);
        OA_CHECK(stored.piece_index == row.request_index);
        OA_CHECK(piece.flags == visibility.value);
        OA_CHECK(machine.draw_count == validity.value);
        OA_CHECK(pool.cursor - static_cast<int32_t>(pool.slots[0]) == launch.arguments[2].offset);
    }
}

struct Lightning {
    KingdomsLightningWeapon behavior{};
    KingdomsGame game{};
    KingdomsShot shot{};
    KingdomsUnit unit{};
    KingdomsWeaponSlot slot{};
    KingdomsWeapon weapons[2]{};
    KingdomsUnitDef definitions[2]{};
    KingdomsSide side{};
    combat::ShotPool pool{};
    KingdomsFeature feature{};
    combat::ShotEnv env{};
    combat::FlightHooks flight{};
    data::defs_effects::EffectRecord effects[2]{};
    KingdomsEffect destination{};
    Sequence<BindCall> bind{};
    Sequence<OwnedCall> owned{};

    Lightning() {
        env.game = &game;
        env.units = {&unit, &unit};
        env.weapons = {weapons, 2};
        env.definitions = {definitions, 2};
        env.pool = &pool;
        env.features = &feature;
        env.calls.context = this;
        flight.context = this;
        shot.weapon = 1;
        shot.owner = 1;
        slot.weapon = 1;
        unit.def = 1;
    }
};

void check_binding() {
    for (const auto& row : bind_cases) {
        auto scene = std::make_unique<Lightning>();
        auto& f = *scene;
        f.bind = {bind_calls + row.first_call, row.call_count};
        f.game.sim_tick = row.game_tick;
        f.unit.heading = row.unit_heading;
        f.unit.pos_x = row.unit_origin[0];
        f.unit.pos_y = row.unit_origin[1];
        f.unit.pos_z = row.unit_origin[2];
        f.unit.script = 47;
        f.unit.script_machine = 53;
        f.slot.aim_a = row.slot_yaw;
        f.slot.aim_b = row.slot_pitch;
        f.slot.flags = row.slot_flags;
        auto& weapon = f.weapons[1];
        weapon.velocity_step = row.weapon_speed;
        weapon.velocity_divisor = row.weapon_steps;
        weapon.range = row.weapon_reach;
        weapon.flags = row.weapon_flags;
        weapon.nimbus_time = row.weapon_delay;
        f.shot.roll = row.shot_roll;
        f.shot.model = row.shot_model;
        f.shot.effect = row.shot_effect;
        f.definitions[1].side = 1;
        f.side.nimbus = row.side_nimbus;
        const combat::LaunchSide sides[] = {{&f.side, 37}};
        combat::LaunchSite site{};
        site.sides = sides;
        site.script_calls.context = &f;
        site.script_calls.query_script = [](void* ctx,
                                            oa_ref32 script,
                                            const char* name,
                                            int32_t* piece,
                                            int32_t* slot,
                                            int32_t* a,
                                            int32_t* b) -> int32_t {
            auto& l = *static_cast<Lightning*>(ctx);
            const auto& call = l.bind.take(bind_calls_query);
            OA_CHECK(call.arguments[0].buffer == bind_unit && script == 47);
            OA_CHECK(call.arguments[1].buffer == bind_shot && call.arguments[1].offset == 4);
            OA_CHECK(std::strcmp(name, "QueryWeapon") == 0);
            OA_CHECK(piece && *piece == 0 && slot && *slot == (call.arguments[2].offset & 255));
            OA_CHECK(!a && !b && call.arguments[3].offset == 4294967295);
            *piece = -1;
            return 1;
        };
        f.flight.start_nimbus = [](void* ctx, oa_ref32 machine, oa_ref32 art, int32_t frame) {
            auto& l = *static_cast<Lightning*>(ctx);
            const auto& call = l.bind.take(bind_calls_nimbus);
            OA_CHECK(machine == 53 && call.arguments[0].buffer == bind_machine);
            OA_CHECK(call.arguments[0].offset == 420);
            OA_CHECK(art == call.arguments[1].offset && frame == call.arguments[2].offset);
        };
        std::memcpy(f.behavior.hardware_effect, row.behavior_label, sizeof row.behavior_label);
        char first[6]{};
        char second[6]{};
        std::memcpy(first, row.one_label, sizeof first);
        std::memcpy(second, row.two_label, sizeof second);
        f.effects[0].name = first;
        f.effects[1].name = second;
        const auto count = static_cast<int32_t>(row.game_end.offset / 4);
        const auto want = expected(f.shot, row, bind_changes, bind_shot);
        const auto& last = f.bind.calls[row.call_count - 1];
        const bool room = last.called != bind_calls_reserve || last.result.offset != 0;
        combat::TrailHooks hooks{};
        hooks.context = &f;
        hooks.copy_effect =
            [](void* ctx, KingdomsEffect& dest, const KingdomsEffect& source) -> oa_ref32 {
            auto& l = *static_cast<Lightning*>(ctx);
            const auto& reserve = l.bind.take(bind_calls_reserve);
            OA_CHECK(reserve.arguments[0].offset == 1626 && reserve.result.offset == 1);
            const auto& copy = l.bind.take(bind_calls_copy);
            OA_CHECK(copy.arguments[0].offset == 1 && &dest == &l.destination);
            OA_CHECK(&source == &l.effects[copy.arguments[1].buffer == bind_first ? 0 : 1].fields);
            OA_CHECK(copy.result.offset == 1);
            dest = source;
            return 1;
        };
        combat::sim_bind_named_weapon(
            f.behavior,
            f.shot,
            f.unit,
            f.slot,
            site,
            f.env,
            f.flight,
            {f.effects, count},
            room ? &f.destination : nullptr,
            hooks
        );
        if (!room) {
            const auto& reserve = f.bind.take(bind_calls_reserve);
            OA_CHECK(reserve.arguments[0].offset == 1626 && reserve.result.offset == 0);
        }
        OA_CHECK(f.bind.used == row.call_count);
        OA_CHECK(f.shot.ready_tick == want.ready_tick && f.shot.next_tick == want.next_tick);
        OA_CHECK(f.shot.effect == want.effect);
        // The initial palette reference and the definition refer to the same side.
        // Compare the selected palette member relative to that side.
        OA_CHECK(row.shot_palette.buffer == bind_side && row.definition_side.buffer == bind_side);
        OA_CHECK(row.shot_palette.offset == 0 && row.definition_side.offset == 0);
        OA_CHECK(f.shot.palette == 37);
        auto normalized = f.shot;
        normalized.palette = offsetof(KingdomsSide, palette);
        OA_CHECK(std::memcmp(&want, &normalized, sizeof want) == 0);
    }
}

void check_ownership() {
    for (const auto& row : owned_cases) {
        auto scene = std::make_unique<Lightning>();
        auto& f = *scene;
        f.owned = {owned_calls + row.first_call, row.call_count};
        f.game.sim_tick = row.game_tick;
        f.unit.flags = row.owner_flags;
        f.unit.heading = row.owner_heading;
        f.shot.flags = row.shot_flags;
        f.shot.live_x = row.shot_live[0];
        f.shot.live_y = row.shot_live[1];
        f.shot.live_z = row.shot_live[2];
        f.shot.step_component_a = row.shot_step[0];
        f.shot.step_y = row.shot_step[1];
        f.shot.step_component_b = row.shot_step[2];
        f.shot.roll = row.shot_angles[0];
        f.shot.spray_base = row.shot_angles[1];
        f.shot.spray_heading = row.shot_angles[2];
        f.shot.ready_tick = row.shot_ready;
        f.shot.next_tick = row.shot_end;
        f.shot.stopped = row.shot_stopped;
        f.shot.effect = row.shot_effect;
        f.weapons[1].spin_roll = row.weapon_spin[0];
        f.weapons[1].spin_heading = row.weapon_spin[1];
        f.weapons[1].spin_pitch = row.weapon_spin[2];
        f.weapons[1].velocity_divisor = row.weapon_steps;
        const auto want = expected(f.shot, row, owned_changes, owned_shot);
        f.env.calls.release_shot = [](void* ctx, KingdomsShot& shot) {
            auto& l = *static_cast<Lightning*>(ctx);
            const auto& call = l.owned.take(owned_calls_release);
            OA_CHECK(call.arguments[0].buffer == owned_shot && &shot == &l.shot);
            shot.flags |= 2;
        };
        f.flight.step_grid = [](void* ctx, oa_ref32 effect, int32_t active) -> uint8_t {
            auto& l = *static_cast<Lightning*>(ctx);
            const auto& call = l.owned.take(owned_calls_grid);
            OA_CHECK(effect == call.arguments[0].offset && active == call.arguments[1].offset);
            return 1;
        };
        f.env.calls.plot_at = [](void* ctx, const int32_t*) -> const MapPlot* {
            auto& l = *static_cast<Lightning*>(ctx);
            const auto& call = l.owned.take(owned_calls_probe);
            OA_CHECK(call.arguments[0].buffer == owned_shot && call.result.offset == 1);
            return nullptr;
        };
        combat::sim_step_owned_shot(f.shot, f.env, f.flight);
        OA_CHECK(f.owned.used == row.call_count);
        OA_CHECK(f.shot.spray_base == want.spray_base && f.shot.live_x == want.live_x);
        OA_CHECK(f.shot.stopped == want.stopped && f.shot.flags == want.flags);
        OA_CHECK(std::memcmp(&want, &f.shot, sizeof want) == 0);
    }
}

struct Counters {
    size_t probe{};
    size_t emit{};
};

struct Flame {
    Sequence<WobbleCall> log;
    Sequence<CreditCall> credit{};
    Counters& at;
    KingdomsGame game{};
    KingdomsUnit units[2]{};
    KingdomsUnitDef definitions[2]{};
    KingdomsWeapon weapons[2]{};
    KingdomsShot shot{};
    combat::ShotPool pool{};
    KingdomsFeature feature{};
    MapPlot ground{};
    combat::ShotEnv env{};
    combat::ShotWalkHooks walk{};
    uint32_t lookups{};
    uint32_t seed{};
    uint32_t final_seed{};
    oa_ref32 emitter{};
    bool spawned{};

    static Flame& match(void* context) {
        return *static_cast<Flame*>(static_cast<combat::ShotEnv*>(context)->calls.context);
    }

    Flame(const WobbleCase& row, Counters& counters)
        : log{wobble_calls + row.first_call, row.call_count}, at(counters) {
        env.game = &game;
        env.pool = &pool;
        env.features = &feature;
        env.units = {units, units + 1};
        env.weapons = {weapons, 2};
        env.definitions = {definitions, 2};
        env.random_state = &seed;
        env.calls.context = this;
        game.sim_tick = row.game_now;
        units[0].flags = row.owner_flags;
        units[0].pos_x = row.owner_origin[0];
        units[0].pos_y = row.owner_origin[1];
        units[0].pos_z = row.owner_origin[2];
        units[0].script = 47;
        units[1].seat_byte = 1;
        units[1].flags = 16777216;
        units[1].def = 1;
        seed = row.thread_seed;
        final_seed = expected(seed, row, wobble_changes, wobble_thread, 20);
        weapons[1].weapon_art = row.weapon_art;
        weapons[1].range = static_cast<int32_t>(row.weapon_span);
        weapons[1].velocity_step = row.weapon_speed;
        weapons[1].velocity_divisor = static_cast<int32_t>(row.weapon_steps);
        weapons[1].flags = row.weapon_flags;
        shot.owner = 1;
        shot.weapon = 1;
        shot.flags = row.shot_flags;
        shot.live_x = row.shot_live[0];
        shot.live_y = row.shot_live[1];
        shot.live_z = row.shot_live[2];
        shot.step_component_a = row.shot_step[0];
        shot.step_y = row.shot_step[1];
        shot.step_component_b = row.shot_step[2];
        shot.ready_tick = row.shot_ready;
        shot.next_tick = row.shot_end;
        emitter = row.shot_emitter;
        shot.object_a = emitter;
        const combat::FlameImpact impact{
            row.shot_stopped, {row.shot_goal[0], row.shot_goal[1], row.shot_goal[2]}
        };
        std::memcpy(shot.block_after_cleared, &impact, sizeof impact);
        std::memcpy(shot.block_after_objects, &row.shot_ticks, sizeof row.shot_ticks);
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = log.calls[i];
            if (call.called == wobble_calls_impact && call.arguments[1].offset == 2)
                ground.ground_unit = 1;
        }
        env.calls.start_art = [](void* ctx, uint8_t* state, oa_ref32 art, int32_t frame) {
            auto& f = *static_cast<Flame*>(ctx);
            const auto& call = f.log.take(wobble_calls_start);
            OA_CHECK(state == f.shot.weapon_art_state);
            OA_CHECK(art == call.arguments[1].offset && frame == call.arguments[2].offset);
        };
        env.calls.step_art = [](void* ctx, uint8_t* state) {
            auto& f = *static_cast<Flame*>(ctx);
            const auto& call = f.log.take(wobble_calls_frame);
            OA_CHECK(call.arguments[0].buffer == wobble_shot && state == f.shot.weapon_art_state);
        };
        env.calls.emit_smoke = [](void* ctx, int32_t* position, int32_t kind) {
            auto& f = *static_cast<Flame*>(ctx);
            const auto& call = f.log.take(wobble_calls_smoke);
            OA_CHECK(kind == call.arguments[1].offset);
            OA_CHECK(
                position[0] == f.shot.live_x && position[1] == f.shot.live_y &&
                position[2] == f.shot.live_z
            );
        };
        env.calls.release_shot = [](void* ctx, KingdomsShot& current) {
            auto& f = *static_cast<Flame*>(ctx);
            const auto& call = f.log.take(wobble_calls_release);
            OA_CHECK(call.arguments[0].buffer == wobble_shot && &current == &f.shot);
            current.flags |= 2;
            current.object_a = 0;
        };
        walk.context = this;
        walk.pieces = [](void* ctx, const KingdomsUnit& unit, uint32_t, int32_t piece) {
            auto& f = *static_cast<Flame*>(ctx);
            OA_CHECK(&unit == &f.units[0]);
            OA_CHECK(piece == -1);
            ++f.lookups;
            return calls::PieceTable{};
        };
        walk.scripts.context = this;
        walk.scripts.query_script = [](void* ctx,
                                       oa_ref32 script,
                                       const char* name,
                                       int32_t* piece,
                                       int32_t* slot,
                                       int32_t* a,
                                       int32_t* b) -> int32_t {
            auto& f = *static_cast<Flame*>(ctx);
            const auto& call = f.log.take(wobble_calls_position);
            OA_CHECK(call.arguments[0].buffer == wobble_owner && script == 47);
            OA_CHECK(std::strcmp(name, "QueryWeapon") == 0);
            OA_CHECK(piece && *piece == 0 && slot && *slot == (call.arguments[2].offset & 255));
            OA_CHECK(!a && !b);
            return 1;
        };
        env.calls.plot_at = [](void* ctx, const int32_t* live) -> const MapPlot* {
            auto& f = *static_cast<Flame*>(ctx);
            const auto& call = f.log.take(wobble_calls_probe);
            OA_CHECK(call.arguments[0].buffer == wobble_shot);
            OA_CHECK(f.at.probe < std::size(probe_points));
            if (f.at.probe < std::size(probe_points)) {
                const auto& point = probe_points[f.at.probe++];
                OA_CHECK(live[0] == point.x && live[1] == point.y && live[2] == point.z);
            }
            return call.result.offset == 2 ? &f.ground : nullptr;
        };
        env.calls.hits_unit = [](void*, oa_ref32) -> int32_t { return 1; };
        env.effects.play_class =
            [](void* ctx, int32_t, const char* body, int32_t, const CellPoint& point) {
                auto& f = match(ctx);
                const auto& call = f.log.take(wobble_calls_impact);
                OA_CHECK(call.arguments[0].buffer == wobble_shot);
                OA_CHECK(f.shot.hit_unit == call.arguments[1].offset);
                OA_CHECK(body == (f.shot.hit_unit ? f.definitions[1].body_type : nullptr));
                OA_CHECK(
                    point.x == f.shot.live_x && point.y == f.shot.live_y && point.z == f.shot.live_z
                );
            };
        env.effects.spawn_effect = [](void* ctx, const CellPoint&, int32_t, int32_t) {
            match(ctx).spawned = true;
        };
        env.effects.scatter_wide = [](const sim::map::ImpactHooks& impact_hooks,
                                      KingdomsShot& current,
                                      sim::map::ImpactScore score) {
            auto& f = match(impact_hooks.context);
            OA_CHECK(f.spawned && &current == &f.shot && !score && !current.hit_unit);
        };
        walk.trails.context = this;
        walk.trails.step = [](void* ctx, oa_ref32 particles) -> uint8_t {
            auto& f = *static_cast<Flame*>(ctx);
            OA_CHECK(f.seed == f.final_seed);
            while (f.log.used < f.log.count &&
                   f.log.calls[f.log.used].called == wobble_calls_thread)
                f.log.take(wobble_calls_thread);
            const auto& call = f.log.take(wobble_calls_step);
            OA_CHECK(call.arguments[0].buffer == wobble_particles && particles == f.emitter);
            return static_cast<uint8_t>(call.result.offset);
        };
        walk.trails.emit = [](void* ctx,
                              oa_ref32 particles,
                              uint32_t count,
                              const CellPoint& origin,
                              const CellPoint& velocity,
                              int32_t ticks) {
            auto& f = *static_cast<Flame*>(ctx);
            const auto& call = f.log.take(wobble_calls_emit);
            OA_CHECK(call.arguments[0].buffer == wobble_particles && particles == f.emitter);
            OA_CHECK(count == call.arguments[1].offset && ticks == call.arguments[4].offset);
            OA_CHECK(
                origin.x == f.units[0].pos_x && origin.y == f.units[0].pos_y &&
                origin.z == f.units[0].pos_z
            );
            OA_CHECK(f.at.emit < std::size(velocities));
            if (f.at.emit < std::size(velocities)) {
                const auto& v = velocities[f.at.emit++];
                OA_CHECK(v.x == velocity.x && v.y == velocity.y && v.z == velocity.z);
            }
        };
    }
};

void check_bad_match() {
    oa::test::expect_not_implemented("console_test_two_flags", [] {
        combat::sim_flag_queried_unit({});
    });
    Counters counters{};
    auto f = std::make_unique<Flame>(wobble_cases[5], counters);
    auto run = [&] { combat::sim_step_wobble_shot(f->shot, f->env, f->walk); };
    f->shot.weapon = 0;
    oa::test::expect_not_implemented("shot weapon", run);
    f->shot.weapon = 2;
    oa::test::expect_not_implemented("shot weapon", run);
    f->shot.weapon = 1;
    f->weapons[1].velocity_step = 0;
    oa::test::expect_not_implemented("flame speed", run);
    f = std::make_unique<Flame>(wobble_cases[19], counters);
    f->units[1].def = 2;
    oa::test::expect_not_implemented("definition", run);
    f = std::make_unique<Flame>(wobble_cases[16], counters);
    const int32_t zero{};
    std::memcpy(f->shot.block_after_objects, &zero, sizeof zero);
    oa::test::expect_not_implemented("flame lifetime", run);
}

/// Run the unit contact through damage, credit and the subsequent three particle draws.
void check_credit() {
    for (const auto& row : credit_cases) {
        Counters counters{};
        auto f = std::make_unique<Flame>(wobble_cases[19], counters);
        f->credit = {credit_calls + row.first_call, row.call_count};
        f->units[0].dirty_bits = row.owner_dirty;
        f->units[0].attack_work = std::bit_cast<float>(row.owner_attack);
        f->units[1].seat_byte = row.victim_seat;
        f->shot.hit_unit = 2;
        f->env.damage_scatter = row.enabled;
        combat::DamageScale scale{};
        f->env.damage_scale = &scale;
        const auto want_owner = expected(f->units[0], row, credit_changes, credit_owner);
        const auto want_shot = expected(f->shot, row, credit_changes, credit_shot);
        f->final_seed = expected(row.thread_seed, row, credit_changes, credit_thread, 20);
        f->env.calls.step_art = [](void* ctx, uint8_t* state) {
            auto& world = *static_cast<Flame*>(ctx);
            world.credit.take(credit_calls_frame);
            OA_CHECK(state == world.shot.weapon_art_state);
        };
        f->walk.scripts.query_script =
            [](
                void* ctx, oa_ref32, const char* name, int32_t*, int32_t* slot, int32_t*, int32_t*
            ) -> int32_t {
            const auto& call = static_cast<Flame*>(ctx)->credit.take(credit_calls_position);
            OA_CHECK(
                std::strcmp(name, "QueryWeapon") == 0 && slot && *slot == call.arguments[2].offset
            );
            return 1;
        };
        f->env.calls.plot_at = [](void* ctx, const int32_t* live) -> const MapPlot* {
            auto& world = *static_cast<Flame*>(ctx);
            const auto& call = world.credit.take(credit_calls_probe);
            OA_CHECK(
                call.result.offset == 2 && live[0] == 20 && live[1] == -12351 && live[2] == 1006
            );
            return &world.ground;
        };
        f->env.effects.play_class =
            [](void* ctx, int32_t kind, const char* body, int32_t channel, const CellPoint&) {
                auto& world = Flame::match(ctx);
                // The empty map has no terrain cell at the contact.
                OA_CHECK(world.credit.take(credit_calls_terrain).result.offset == 0);
                const auto& call = world.credit.take(credit_calls_sound);
                OA_CHECK(kind == call.arguments[0].offset && channel == call.arguments[2].offset);
                OA_CHECK(body == world.definitions[1].body_type);
            };
        f->env.effects.spawn_effect = [](void* ctx, const CellPoint&, int32_t kind, int32_t light) {
            const auto& call = Flame::match(ctx).credit.take(credit_calls_explosion);
            OA_CHECK(kind == call.arguments[1].offset && light == call.arguments[2].offset);
        };
        f->env.calls.weapon_damage =
            [](void* ctx, const KingdomsWeapon& weapon, const KingdomsUnit& victim) -> int32_t {
            auto& world = *static_cast<Flame*>(ctx);
            const auto& call = world.credit.take(credit_calls_damage);
            OA_CHECK(&weapon == &world.weapons[1] && &victim == &world.units[1]);
            return static_cast<int32_t>(call.result.offset);
        };
        f->env.calls.submit_hit = [](void* ctx,
                                     KingdomsUnit* owner,
                                     KingdomsUnit& victim,
                                     int32_t damage,
                                     int32_t kind,
                                     int32_t heading) {
            auto& world = *static_cast<Flame*>(ctx);
            world.credit.take(credit_calls_thread);
            const auto& call = world.credit.take(credit_calls_submit);
            OA_CHECK(owner == world.units && &victim == &world.units[1]);
            OA_CHECK(damage == call.arguments[2].offset && kind == call.arguments[3].offset);
            OA_CHECK(heading == call.arguments[4].offset);
        };
        f->walk.trails.step = [](void* ctx, oa_ref32 emitter) -> uint8_t {
            auto& world = *static_cast<Flame*>(ctx);
            OA_CHECK(world.seed == world.final_seed && emitter == world.emitter);
            for (int i = 0; i < 3; ++i)
                world.credit.take(credit_calls_thread);
            return static_cast<uint8_t>(world.credit.take(credit_calls_step).result.offset);
        };
        f->walk.trails.emit = [](void* ctx,
                                 oa_ref32 emitter,
                                 uint32_t count,
                                 const CellPoint& origin,
                                 const CellPoint& velocity,
                                 int32_t ticks) {
            auto& world = *static_cast<Flame*>(ctx);
            const auto& call = world.credit.take(credit_calls_emit);
            OA_CHECK(
                emitter == world.emitter && count == call.arguments[1].offset &&
                ticks == call.arguments[4].offset
            );
            OA_CHECK(origin.x == 91 && origin.y == 85 && origin.z == -45);
            OA_CHECK(velocity.x == 78572 && velocity.y == -19170 && velocity.z == -4818);
        };
        combat::sim_step_wobble_shot(f->shot, f->env, f->walk);
        OA_CHECK(f->credit.used == row.call_count);
        OA_CHECK(std::memcmp(&want_shot, &f->shot, sizeof want_shot) == 0);
        OA_CHECK(std::memcmp(&want_owner, &f->units[0], sizeof want_owner) == 0);
        OA_CHECK(f->seed == f->final_seed);
    }
}

void check_flames() {
    Counters counters{};
    for (const auto& row : wobble_cases) {
        auto f = std::make_unique<Flame>(row, counters);
        const auto want = expected(f->shot, row, wobble_changes, wobble_shot);
        combat::sim_step_wobble_shot(f->shot, f->env, f->walk);
        uint32_t queries = 0;
        for (uint32_t i = 0; i < row.call_count; ++i)
            if (f->log.calls[i].called == wobble_calls_position)
                ++queries;
        OA_CHECK(f->lookups == queries);
        OA_CHECK(f->log.used == row.call_count);
        OA_CHECK(std::memcmp(&want, &f->shot, sizeof want) == 0);
        OA_CHECK(f->seed == f->final_seed);
        if (want.hit_unit)
            OA_CHECK(f->spawned);
    }
    OA_CHECK(counters.probe == std::size(probe_points));
    OA_CHECK(counters.emit == std::size(velocities));
}

enum SelectedSpellBuffer : int8_t { selected_spell_unit, selected_spell_defn };

struct SelectedSpellCase {
    oa::test::Ref self{};
    oa::test::Ref unit_definition{};
    uint32_t unit_flags{};
    uint32_t unit_first{};
    uint32_t unit_second{};
    uint32_t unit_third{};
    uint32_t defn_traits{};
    uint32_t result{};
};

inline const auto& selected_spell_cases =
    reference_file.cases<SelectedSpellCase, 48>("selected_spell");

enum DetonateBuffer : int8_t { detonate_actor, detonate_kind };

struct DetonateCase {
    const char* name{};
    oa::test::Ref source{};
    int32_t mode{};
    oa::test::Ref actor_definition{};
    int32_t actor_x{};
    int32_t actor_y{};
    int32_t actor_z{};
    uint8_t actor_seat{};
    uint32_t kind_normal{};
    uint32_t kind_other{};
    /// Index into detonate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DetonateCalled : uint8_t { detonate_calls_impact };

inline const auto& detonate_cases = reference_file.cases<DetonateCase, 6>("detonate");
inline const auto& detonate_calls = reference_file.calls<DetonateCalled, 5, 4>("detonate");

void check_detonation() {
    // Fields recorded through the shot pointer at each area hit.
    struct Expected {
        uint32_t weapon;
        int32_t x, y, z;
        int32_t start_x, start_y, start_z;
        uint32_t target, owner;
        uint8_t seat;
    };

    constexpr Expected impacts[] = {
        {41, 1234569, -23243, 1879048174, 1234569, -23243, 1879048174, 0, 0, 3},
        {46, 1234570, -23242, 1879048173, 1234570, -23242, 1879048173, 0, 0, 4},
        {4, 1234571, -23241, 1879048172, 1234571, -23241, 1879048172, 0, 0, 5},
        {8, 1234572, -23240, 1879048171, 1234572, -23240, 1879048171, 0, 0, 6}
    };

    struct Trace {
        uint32_t sounds{}, effects{}, hits{};
        KingdomsShot shot{};
    };

    auto game = std::make_unique<KingdomsGame>();
    std::array<KingdomsWeapon, 48> weapons{};
    for (const auto& c : detonate_cases) {
        KingdomsUnit u{};
        u.pos_x = c.actor_x;
        u.pos_y = c.actor_y;
        u.pos_z = c.actor_z;
        u.seat_byte = c.actor_seat;
        KingdomsUnitDef def{};
        def.explode_as = c.kind_normal;
        def.self_destruct_as = c.kind_other;
        Trace seen{};
        combat::ShotEnv env{};
        env.game = game.get();
        env.weapons = {weapons.data(), 48};
        env.calls.context = &seen;
        env.effects.play_class =
            [](void* ctx, int32_t, const char* body, int32_t, const CellPoint&) {
                OA_CHECK(!body);
                ++static_cast<Trace*>(static_cast<combat::ShotEnv*>(ctx)->calls.context)->sounds;
            };
        env.effects.spawn_effect = [](void* ctx, const CellPoint&, int32_t, int32_t) {
            ++static_cast<Trace*>(static_cast<combat::ShotEnv*>(ctx)->calls.context)->effects;
        };
        env.effects.scatter_wide = [](const sim::map::ImpactHooks& hooks,
                                      KingdomsShot& shot,
                                      sim::map::ImpactScore score) {
            auto& trace =
                *static_cast<Trace*>(static_cast<combat::ShotEnv*>(hooks.context)->calls.context);
            OA_CHECK(!score && !shot.hit_unit);
            trace.shot = shot;
            ++trace.hits;
        };
        combat::sim_detonate_unit(u, def, c.mode, env);
        OA_CHECK(seen.hits == c.call_count && seen.sounds == c.call_count);
        OA_CHECK(seen.effects == c.call_count);
        if (!c.call_count)
            continue;
        const auto& call = detonate_calls[c.first_call];
        OA_CHECK(call.called == detonate_calls_impact && call.argument_count == 5);
        OA_CHECK(seen.effects == call.arguments[3].offset);
        const auto& want = impacts[c.first_call];
        const auto& shot = seen.shot;
        OA_CHECK(shot.weapon == want.weapon && shot.owner_byte == want.seat);
        OA_CHECK(shot.live_x == want.x && shot.live_y == want.y && shot.live_z == want.z);
        OA_CHECK(shot.target == want.target && shot.owner == want.owner);
        CellPoint start{};
        std::memcpy(&start, shot.block_after_live, sizeof start);
        OA_CHECK(start.x == want.start_x && start.y == want.start_y && start.z == want.start_z);
    }
}

void check_selected_spell() {
    for (const auto& c : selected_spell_cases) {
        KingdomsUnit unit{};
        KingdomsUnitDef definition{};
        definition.trait_flags = c.defn_traits;
        unit.flags = c.unit_flags;
        unit.weapons[0].weapon = c.unit_first;
        unit.weapons[1].weapon = c.unit_second;
        unit.weapons[2].weapon = c.unit_third;
        OA_CHECK(combat::sim_selected_spell(unit, definition) == c.result);
    }
}

} // namespace

int main() {
    check_detonation();
    check_selected_spell();
    check_queries();
    check_flying_pieces();
    check_binding();
    check_ownership();
    check_flames();
    check_credit();
    check_bad_match();
    return oa::test::check_exit_status();
}
