// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Deaths, hits, the monarch sweep, shot creation and unit-table cleanup.

#include "oa/kingdoms/sim/combat.hpp"

#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/health/experience.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <span>
#include <vector>
#include <cstring>

namespace {
void check_hit_values() {
    using namespace oa::kingdoms::sim::combat;
    std::printf(
        "hit type=%u healing=%u kept=%u\n", hit_record_type, hit_healing_kind, hit_kept_kind
    );
    OA_CHECK(hit_record_type == 8);
    OA_CHECK(hit_healing_kind == 12);
    OA_CHECK(hit_kept_kind == 13);
}

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/combat/tests/cases/announcements_test.txt"};

struct CleanupCase {
    uint32_t flag{};
    bool flag_written{};
    uint32_t flag_after{};
};

inline const auto& cleanup_cases = reference_file.cases<CleanupCase, 3>("cleanup");

enum DeathBuffer : int8_t { death_unit, death_defn, death_owner, death_other, death_second, death_root, death_settings, death_game, death_mission, death_tail, death_third };

struct DeathCase {
    const char* name{};
    oa::test::Ref subject{};
    int32_t reason{};
    oa::test::Ref unit_chain{};
    oa::test::Ref unit_killer{};
    uint8_t unit_player{};
    /// Bit pattern.
    uint32_t unit_build{};
    int16_t unit_health{};
    uint8_t unit_previous{};
    uint32_t unit_flags{};
    uint32_t defn_maximum{};
    uint32_t defn_caps{};
    uint32_t owner_present{};
    uint32_t owner_route{};
    uint8_t owner_status{};
    oa::test::Ref other_next{};
    uint32_t other_flags{};
    uint32_t second_caps{};
    int32_t settings_rule{};
    int32_t mission_kind{};
    uint32_t third_caps{};
    oa::test::Ref world{};
    oa::test::Ref match{};
    /// Index into death_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DeathCalled : uint8_t { death_calls_query, death_calls_credit, death_calls_send, death_calls_apply, death_calls_sweep };
using DeathCall = oa::test::Call<DeathCalled, 6>;

inline const auto& death_cases = reference_file.cases<DeathCase, 36>("death");
inline const auto& death_calls = reference_file.calls<DeathCalled, 6, 117>("death");

enum SweepBuffer : int8_t { sweep_game, sweep_units, sweep_owner };

struct SweepCase {
    uint32_t index{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint16_t game_count{};
    uint32_t units_state1{};
    uint32_t units_state2{};
    uint32_t units_state3{};
    uint16_t units_slot2{};
    uint32_t owner_present{};
    uint32_t owner_route{};
    uint8_t owner_status{};
    oa::test::Ref world{};
    /// Index into sweep_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sweep_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SweepCalled : uint8_t { sweep_calls_explode, sweep_calls_death, sweep_calls_remove };
using SweepCall = oa::test::Call<SweepCalled, 2>;

inline const auto& sweep_cases = reference_file.cases<SweepCase, 11>("sweep");
inline const auto& sweep_changes = reference_file.changes<7>("sweep");
inline const auto& sweep_calls = reference_file.calls<SweepCalled, 2, 15>("sweep");

enum HitBuffer : int8_t { hit_victim, hit_defn, hit_owner, hit_source, hit_sender };

struct HitCase {
    oa::test::Ref attacker{};
    oa::test::Ref target{};
    int32_t amount{};
    uint32_t kind{};
    uint32_t angle{};
    uint32_t victim_flags{};
    uint8_t victim_activity{};
    oa::test::Ref victim_definition{};
    int32_t defn_scale{};
    uint32_t owner_present{};
    uint32_t owner_route{};
    uint8_t owner_status{};
    uint32_t source_flags{};
    uint32_t sender_present{};
    uint32_t sender_route{};
    uint8_t sender_status{};
    /// Index into hit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HitCalled : uint8_t { hit_calls_apply, hit_calls_fallback, hit_calls_send };
using HitCall = oa::test::Call<HitCalled, 3>;

inline const auto& hit_cases = reference_file.cases<HitCase, 23>("hit");
inline const auto& hit_calls = reference_file.calls<HitCalled, 3, 39>("hit");

enum HealingBuffer : int8_t { healing_units, healing_game, healing_defn, healing_seat };

struct HealingCase {
    oa::test::Ref source{};
    oa::test::Ref target{};
    int32_t amount{};
    uint32_t kind{};
    uint32_t angle{};
    uint16_t units_slot{};
    int16_t units_health{};
    int32_t defn_scale{};
    uint32_t defn_maximum{};
    oa::test::Ref world{};
    /// Index into healing_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& healing_cases = reference_file.cases<HealingCase, 6>("healing");
inline const auto& healing_changes = reference_file.changes<4>("healing");

enum LaunchBuffer : int8_t { launch_behavior, launch_methods, launch_game, launch_unit, launch_slot, launch_shot, launch_victim, launch_seat, launch_weapon, launch_defn };

struct LaunchCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref shooter{};
    oa::test::Ref barrel{};
    uint32_t game_tick{};
    uint8_t game_enable{};
    uint16_t unit_heading{};
    /// Bit pattern.
    uint32_t unit_mana{};
    /// Bit pattern.
    uint32_t unit_level{};
    uint32_t unit_flags{};
    int32_t slot_x{};
    int32_t slot_y{};
    int32_t slot_z{};
    uint16_t slot_a{};
    uint16_t slot_b{};
    uint16_t slot_flags{};
    uint32_t shot_flags{};
    uint32_t victim_flags{};
    uint32_t seat_route{};
    uint16_t weapon_burst{};
    uint16_t weapon_rock{};
    /// Bit pattern.
    uint32_t weapon_cost{};
    oa::test::Ref world{};
    int32_t used{};
    oa::test::Ref pool{};
    bool used_written{};
    int32_t used_after{};
    /// Index into launch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into launch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LaunchCalled : uint8_t { launch_calls_spawn, launch_calls_keep, launch_calls_target, launch_calls_send, launch_calls_rock };
using LaunchCall = oa::test::Call<LaunchCalled, 9>;

inline const auto& launch_cases = reference_file.cases<LaunchCase, 9>("launch");
inline const auto& launch_changes = reference_file.changes<234>("launch");
inline const auto& launch_calls = reference_file.calls<LaunchCalled, 9, 36>("launch");

// Contents of the record arguments, in the same order as the cases above.
constexpr uint8_t death_bytes[][11] = {
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x01, 0x50},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x60},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x70},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x80},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x91},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0xa0},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0xb0},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0xe0},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0xf0},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x26, 0x40},
    {},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x00, 0x00, 0x01, 0x20},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x64, 0x10},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x2a, 0x2d},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x90},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x91},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x91},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x90},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x26, 0x40},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x01, 0x50},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x00, 0x00, 0x01, 0x50},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x01, 0x50},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x01, 0x50},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x01, 0x50},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x01, 0x50},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x22, 0x90},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x28, 0xc0},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x26, 0x10},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x26, 0x40},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x91},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x2a, 0x20},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x26, 0x10},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x01, 0x20},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x26, 0x40},
};
constexpr int32_t query_inputs[][3] = {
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
    {38, 0, 4},
    {},
    {},
    {1, 0, 2},
    {100, 0, 1},
    {38, 0, 4},
    {},
    {},
    {},
    {},
    {38, 0, 4},
    {},
    {},
    {},
    {},
    {},
    {},
    {34, 0, 265},
    {40, 0, 12},
    {38, 0, 1},
    {38, 0, 4},
    {},
    {38, 0, 4},
    {38, 0, 1},
    {1, 0, 2},
    {38, 0, 4},
};
constexpr uint8_t hit_bytes[][9] = {
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x4c, 0x00, 0x56, 0x01},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0xb0, 0xff, 0x56, 0x02},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0xc6, 0xaf, 0x56, 0x02},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x30, 0x75, 0x56, 0x02},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x31, 0x75, 0x56, 0x02},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x33, 0x00, 0x56, 0x0c},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x4c, 0x00, 0x56, 0x0d},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x4c, 0x00, 0x56, 0x0c},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x4c, 0x00, 0x56, 0x0d},
    {},
    {},
    {0x08, 0x01, 0x00, 0x00, 0x00, 0x4c, 0x00, 0x56, 0x01},
    {0x08, 0x01, 0x00, 0x00, 0x00, 0x4c, 0x00, 0x56, 0x01},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x4c, 0x00, 0x56, 0x04},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x4c, 0x00, 0x56, 0x04},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x33, 0x00, 0x56, 0x04},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x00, 0x80, 0x56, 0x04},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x9c, 0xff, 0x56, 0x04},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x33, 0x00, 0x56, 0x03},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x00, 0x00, 0x56, 0x04},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x4c, 0x00, 0x56, 0x03},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x33, 0x00, 0x56, 0x01},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x30, 0x75, 0x56, 0x01},
};
constexpr uint8_t launch_bytes[][14] = {
    {0x0b, 0xed, 0xff, 0x03, 0x00, 0xff, 0x7e, 0x32, 0xef, 0x01, 0x00, 0x02, 0x00, 0x02},
    {},
    {},
    {},
    {0x0b, 0xed, 0xff, 0x03, 0x00, 0xff, 0x7e, 0x32, 0xef, 0x00, 0x00, 0x00, 0x00, 0x01},
    {0x0b, 0x76, 0x98, 0x03, 0x00, 0xff, 0x7e, 0x32, 0xef, 0x01, 0x00, 0x02, 0x00, 0x01},
    {0x0b, 0xed, 0xff, 0x03, 0x00, 0xff, 0x7e, 0x00, 0xef, 0x01, 0x00, 0x02, 0x00, 0x02},
    {0x0b, 0xed, 0xff, 0x03, 0x00, 0xff, 0x7e, 0x83, 0xef, 0x01, 0x00, 0x00, 0x00, 0x01},
    {0x0b, 0xed, 0xff, 0x03, 0x00, 0xff, 0x7e, 0x80, 0xef, 0x01, 0x00, 0x02, 0x00, 0x03},
};
// clang-format on

using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::combat;
namespace pool = oa::kingdoms::sim::core::pool;
namespace units = oa::kingdoms::sim::core::units;

template <class Call>
struct ExpectedCalls {
    std::span<const Call> remaining{};

    const Call& take(decltype(Call::called) which) {
        if (remaining.empty()) {
            OA_CHECK(!remaining.empty());
            std::exit(oa::test::check_exit_status());
        }
        const auto& next = remaining.front();
        OA_CHECK(next.called == which);
        remaining = remaining.subspan(1);
        return next;
    }
};

void check_cleanup() {
    for (const auto& c : cleanup_cases) {
        auto value = c.flag;
        sim_enable_meteors(value);
        OA_CHECK(value == (c.flag_written ? c.flag_after : c.flag));
    }
}

/// Applies recorded changes to a copy to check all the bytes, including untouched fields.
template <class T, class Change>
void check_changes(
    const T& actual,
    const T& before,
    std::span<const Change> changes,
    int8_t buffer,
    uint32_t start = 0
) {
    auto expected = std::bit_cast<std::array<uint8_t, sizeof(T)>>(before);
    for (const auto& change : changes) {
        if (change.buffer != buffer)
            continue;
        const auto at = change.offset - start;
        OA_CHECK(at < expected.size());
        if (at < expected.size())
            expected[at] = change.value;
    }
    OA_CHECK(std::memcmp(&actual, expected.data(), sizeof(T)) == 0);
}

struct Match {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsUnit unit[5]{};
    KingdomsUnitDef defs[5]{};
    KingdomsMatchSettings settings{};
    units::MissionHeader mission{};
    KingdomsPlayerPool resources{};
    units::UnitEnv world{};
    Announcements env{world};
    uint32_t grid_link{};
    uint8_t los{};
    uint16_t sight{};
    sim::map::UnitGridCell grid{};
    const DeathCase* death{};
    ExpectedCalls<DeathCall> deaths{};
    ExpectedCalls<SweepCall> sweep{};
    bool sweeping{};
    uint32_t removals{};
    uint32_t announced{};
    uint32_t applied{};

    static Match& of(void* p) { return *static_cast<Match*>(p); }

    void observe(SweepCalled which, const KingdomsUnit& u, int32_t value) {
        const auto& call = sweep.take(which);
        OA_CHECK(call.arguments[0].buffer == sweep_units);
        OA_CHECK(call.arguments[0].offset == (&u - unit) * 312);
        if (call.argument_count == 2)
            OA_CHECK(call.arguments[1].offset == value);
    }

    Match() {
        world.game = game.get();
        world.units = unit;
        world.unit_count = 5;
        world.defs = defs;
        world.def_count = 5;
        world.settings = &settings;
        world.mission = &mission;
        world.pools = &resources;
        world.pool_count = 1;
        world.los_bytes = &los;
        world.sight_words = &sight;
        world.map.unit_grid = &grid;
        world.footprint.context = this;
        world.footprint.grid_link = [](void* p, KingdomsUnit&) { return &of(p).grid_link; };
        world.footprint.stamp_class_grids = [](void*, KingdomsUnit&) {};
        game->players[1].index = 1;
        game->players[1].unit_limit = 5;
        game->players[2].float_object = 1;
        for (uint16_t i = 1; i < 5; ++i) {
            unit[i].slot_index = i;
            unit[i].def = i;
            unit[i].seat = 2;
            unit[i].seat_byte = 1;
            unit[i].credit_seat = 2;
        }
        world.calls.context = this;
        world.calls.mission_removed = [](void* p, KingdomsGame&, KingdomsUnit& u) {
            auto& m = of(p);
            ++m.removals;
            if (m.sweeping)
                m.observe(
                    u.step_code == 0 ? sweep_calls_remove : sweep_calls_death, u, u.step_code >> 4
                );
            if (m.death && u.slot_index == 3) {
                const auto& call = m.deaths.take(death_calls_sweep);
                OA_CHECK(static_cast<uint8_t>(call.arguments[0].offset) == u.seat_byte);
            }
        };
        world.calls.notify_removed = [](void*, KingdomsUnit&) {};
        world.calls.place_feature = [](void*, KingdomsUnit&, int32_t, int32_t, int32_t, int32_t) {};
        world.calls.release_script = [](void*, KingdomsUnit&, int32_t) {};
        world.calls.notify_activity = [](void*, KingdomsUnit&, int32_t) {};
        auto& hooks = env.death;
        hooks.context = this;
        hooks.credit_seat = [](void* p, uint32_t word) -> uint8_t {
            auto& m = of(p);
            if (m.death && m.applied++ == 0) {
                const auto& call = m.deaths.take(death_calls_apply);
                OA_CHECK(call.arguments[1].offset == 1);
            }
            OA_CHECK(word == 12345);
            return 2;
        };
        hooks.mark_death = [](void*, KingdomsUnit&, int32_t) {};
        hooks.assign_squad = [](void*, KingdomsUnit&, int32_t) {};
        hooks.stop_orders = [](void*, KingdomsUnit&, int32_t) {};
        hooks.clear_callbacks = [](void*, KingdomsUnit&) {};
        hooks.clear_hold = [](void*, KingdomsUnit&) {};
        hooks.detach_carried =
            [](void* p, KingdomsUnit*, KingdomsUnit& u, int32_t, int32_t, int32_t) {
                of(p).unit[1].chain = u.chain_next;
            };
        hooks.reparent = [](void*, KingdomsUnit*, int32_t, int32_t, int32_t, int32_t) {};
        hooks.find_dying = [](void*, KingdomsUnit&, const char*) -> int32_t { return -1; };
        hooks.hold = [](void*, const KingdomsUnit&) -> int8_t { return 1; };
        env.calls.context = this;
        env.calls.explode = [](void* p, KingdomsUnit& u, int32_t which) {
            of(p).observe(sweep_calls_explode, u, which);
        };
        env.calls.credit_id = [](void* p, uint8_t seat) -> uint32_t {
            auto& m = of(p);
            if (m.death) {
                const auto& call = m.deaths.take(death_calls_credit);
                OA_CHECK(seat == call.arguments[0].offset);
                return static_cast<uint32_t>(call.result.offset);
            }
            return 12345;
        };
        env.calls.send_death = [](void* p, uint32_t id, const pool::KillRecord& r) {
            auto& m = of(p);
            ++m.announced;
            if (m.death) {
                const auto& call = m.deaths.take(death_calls_send);
                OA_CHECK(id == call.arguments[0].offset);
                OA_CHECK(call.arguments[2].offset == 11);
                OA_CHECK(std::memcmp(&r, death_bytes[m.death - death_cases], 11) == 0);
            } else {
                OA_CHECK(r.wreck == 0xa0);
                // The local handler ignores slot zero. The sweep must remove it itself.
                if (m.sweeping && r.slot == 0)
                    m.observe(sweep_calls_death, m.unit[2], r.wreck >> 4);
            }
        };
        env.scripts.context = this;
        env.scripts.query_script = [](void* p,
                                      oa_ref32 script,
                                      const char* name,
                                      int32_t* percent,
                                      int32_t* wreck,
                                      int32_t* kind,
                                      int32_t* tail) -> int32_t {
            auto& m = of(p);
            const auto& call = m.deaths.take(death_calls_query);
            const auto& args = query_inputs[m.death - death_cases];
            OA_CHECK(script == call.arguments[0].offset);
            OA_CHECK(std::strcmp(name, "Killed") == 0);
            OA_CHECK(*percent == args[0]);
            OA_CHECK(*wreck == args[1]);
            OA_CHECK(*kind == args[2]);
            OA_CHECK(tail == nullptr);
            if (call.result.offset != 0) {
                *percent = 42;
                *wreck = 45;
                *kind = 18;
            }
            return static_cast<int32_t>(call.result.offset);
        };
    }
};

void check_death(const DeathCase& c, bool stale_credit) {
    Match m;
    m.death = &c;
    m.deaths.remaining = std::span(death_calls).subspan(c.first_call, c.call_count);
    auto& u = m.unit[1];
    u.seat_byte = c.unit_player;
    u.seat = c.unit_player + 1;
    u.flags = c.unit_flags;
    u.script = 77;
    u.health = c.unit_health;
    u.build_remaining = std::bit_cast<float>(c.unit_build);
    u.place_mark_b = c.unit_previous;
    u.credit_unit = c.unit_killer.buffer == death_other ? 3 : 0;
    constexpr uint32_t pool = 4096;
    m.game->unit_array_begin = pool;
    u.chain = c.unit_chain.buffer == death_other ? pool + 2 * sizeof(KingdomsUnit) : 0;
    if (stale_credit) {
        // A reference just past the window resolves to the same absent killer.
        m.world.unit_count = 4;
        u.credit_unit = 5;
    }
    m.unit[2].flags = c.other_flags;
    m.unit[2].chain_next = c.other_next.buffer == death_tail ? pool + 4 * sizeof(KingdomsUnit) : 0;
    m.unit[4].flags = 0x01000000;
    m.defs[1].capability_flags = c.defn_caps;
    m.defs[1].max_damage = c.defn_maximum;
    m.defs[2].capability_flags = c.second_caps;
    m.defs[4].capability_flags = c.third_caps;
    m.settings.monarch_death = c.settings_rule;
    m.mission.kind = c.mission_kind;
    auto& seat = m.game->players[c.unit_player];
    seat.index = c.unit_player;
    seat.unit_limit = 5;
    m.unit[3].seat_byte = c.unit_player;
    m.unit[3].seat = u.seat;
    seat.occupied = c.owner_present;
    seat.directplay_id = c.owner_route;
    seat.status = c.owner_status;
    seat.units_begin = 3;
    seat.units_end = 3;
    m.unit[3].flags = 0x11000000;
    net_send_unit_death(m.env, u, c.reason);
    OA_CHECK(m.deaths.remaining.empty());
    if (c.call_count) {
        const auto& bytes = death_bytes[&c - death_cases];
        OA_CHECK(u.activity_gate == bytes[9]);
        OA_CHECK(u.step_code == bytes[10]);
        OA_CHECK(u.credit_unit == (bytes[7] ? 3u : 0u));
    }
}

void check_deaths() {
    for (const auto& c : death_cases) {
        check_death(c, false);
        if (c.unit_killer.buffer != death_other)
            check_death(c, true);
    }
}

void check_sweeps() {
    constexpr uint32_t alive = 0x01000000;
    for (const auto& c : sweep_cases) {
        Match m;
        m.sweeping = true;
        m.sweep.remaining = std::span(sweep_calls).subspan(c.first_call, c.call_count);
        auto& seat = m.game->players[1];
        seat.occupied = c.owner_present;
        seat.status = c.owner_status;
        seat.units_begin = static_cast<uint32_t>(c.game_first.offset / 312);
        seat.units_end = static_cast<uint32_t>(c.game_last.offset / 312);
        seat.unit_limit = c.game_count;
        m.unit[1].flags = c.units_state1;
        m.unit[2].flags = c.units_state2;
        m.unit[2].slot_index = c.units_slot2;
        m.unit[3].flags = c.units_state3;
        const auto calls = m.sweep.remaining;
        sim_destroy_player_units(m.env, c.index);
        OA_CHECK(m.sweep.remaining.empty());
        uint32_t removed = 0;
        for (const auto& call : calls) {
            if (call.called == sweep_calls_explode)
                continue;
            const auto& u = m.unit[call.arguments[0].offset / 312];
            if (call.called == sweep_calls_death && u.slot_index == 0)
                continue;
            if (call.called == sweep_calls_death)
                OA_CHECK((u.step_code >> 4) == call.arguments[1].offset);
            OA_CHECK((u.flags & alive) == 0);
            ++removed;
        }
        OA_CHECK(m.removals == removed);
        for (const auto& change :
             std::span(sweep_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == sweep_units);
            OA_CHECK(reinterpret_cast<const uint8_t*>(m.unit)[change.offset] == change.value);
        }
    }
}

struct HitChecks {
    ExpectedCalls<HitCall> expected_calls{};
    const uint8_t* bytes{};
    const KingdomsUnit& victim;

    static HitChecks& of(void* p) { return *static_cast<HitChecks*>(p); }

    static void apply(void* p, const HitRecord& r) {
        auto& h = of(p);
        const auto& call = h.expected_calls.take(hit_calls_apply);
        OA_CHECK(call.arguments[0].buffer == -2);
        OA_CHECK(std::memcmp(&r, h.bytes, 9) == 0);
    }

    static uint32_t route(void* p) {
        return static_cast<uint32_t>(of(p).expected_calls.take(hit_calls_fallback).result.offset);
    }

    static void send(void* p, uint32_t route, const HitRecord& r) {
        auto& h = of(p);
        // Healing is applied by the shared path itself before the send.
        if (h.bytes[8] == 12) {
            const auto& call = h.expected_calls.take(hit_calls_apply);
            OA_CHECK(call.arguments[0].buffer == -2);
            OA_CHECK(h.victim.health == (h.bytes[5] == 51 ? 62 : 87));
        }
        const auto& call = h.expected_calls.take(hit_calls_send);
        OA_CHECK(route == call.arguments[0].offset);
        OA_CHECK(call.arguments[2].offset == 9);
        OA_CHECK(std::memcmp(&r, h.bytes, 9) == 0);
    }
};

void check_hits() {
    for (const auto& c : hit_cases) {
        Match m;
        auto& victim = m.unit[1];
        auto& source = m.unit[2];
        auto& owner = m.game->players[1];
        auto& sender = m.game->players[2];
        source.flags = c.source_flags;
        source.seat = 3;
        if (c.victim_definition.buffer == -1) {
            victim.def = 0;
            m.world.defs = nullptr;
        }
        victim.flags = c.victim_flags;
        victim.activity = c.victim_activity;
        victim.health = 11;
        m.defs[1].damage_modifier = c.defn_scale;
        m.defs[1].max_damage = 100;
        owner.occupied = c.owner_present;
        owner.directplay_id = c.owner_route;
        owner.status = c.owner_status;
        sender.occupied = c.sender_present;
        sender.status = c.sender_status;
        sender.directplay_id = c.sender_route;
        HitChecks seen{
            {std::span(hit_calls).subspan(c.first_call, c.call_count)},
            hit_bytes[&c - hit_cases],
            victim
        };
        auto& calls = m.env.calls;
        calls.context = &seen;
        calls.local_route = HitChecks::route;
        calls.apply_hit = HitChecks::apply;
        calls.send_hit = HitChecks::send;
        auto before = victim;
        net_send_weapon_hit(
            m.env,
            c.attacker.buffer == hit_source ? &source : nullptr,
            victim,
            c.amount,
            c.kind,
            c.angle
        );
        OA_CHECK(seen.expected_calls.remaining.empty());
        if (seen.bytes[8] != 12)
            OA_CHECK(std::memcmp(&before, &victim, sizeof victim) == 0);
    }
}

void check_healing() {
    for (const auto& c : healing_cases) {
        Match m;
        auto& victim = m.unit[1];
        victim.flags = 0x01000000;
        victim.activity = 2;
        m.world.unit_count = 2;
        victim.slot_index = c.units_slot;
        victim.health = c.units_health;
        m.defs[1].damage_modifier = c.defn_scale;
        m.defs[1].max_damage = c.defn_maximum;
        const auto before = victim;
        net_send_weapon_hit(m.env, nullptr, victim, c.amount, c.kind, c.angle);
        check_changes(
            victim,
            before,
            std::span(healing_changes).subspan(c.first_change, c.change_count),
            healing_units,
            312
        );
    }
}

// clang-format off
enum SpellCostBuffer : int8_t { spell_cost_unit, spell_cost_definition, spell_cost_spell };

struct SpellCostCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref owner{};
    oa::test::Ref unit_type{};
    int32_t unit_experience{};
    uint32_t unit_override_bits{};
    uint32_t definition_step{};
    uint32_t definition_flags{};
    uint32_t spell_price{};
    int32_t limit{};
    uint32_t gain{};
    /// The 80-bit result's low 64 bits.
    uint64_t result_low{};
    /// Its sign and exponent.
    uint16_t result_high{};
    bool limit_written{};
    int32_t limit_after{};
    bool gain_written{};
    uint32_t gain_after{};
};

inline const auto& spell_cost_cases = reference_file.cases<SpellCostCase, 22>("spell_cost");

// clang-format on

void check_mana() {
    using namespace sim::core::walk;
    for (const auto& c : spell_cost_cases) {
        struct Context {
            KingdomsUnitDef type{};
            int32_t limit{};
            int32_t reads{};
        } context{};

        context.type.experience = c.definition_step;
        context.type.special_flags = c.definition_flags;
        context.limit = c.limit;
        WalkHooks walk{};
        walk.context = &context;
        walk.veteran_step = std::bit_cast<float>(c.gain);
        walk.record_at = [](void* p, RecordKind kind, oa_ref32 ref) -> void* {
            auto& live = *static_cast<Context*>(p);
            OA_CHECK(kind == RecordKind::definition && ref == 1);
            ++live.reads;
            return &live.type;
        };
        walk.veteran_level = [](void* p, const KingdomsUnit& unit) {
            const auto& live = *static_cast<Context*>(p);
            return sim::health::veteran_level(unit, live.type, live.limit);
        };
        KingdomsUnit unit{};
        unit.def = 1;
        unit.experience = c.unit_experience;
        unit.level_override = std::bit_cast<float>(c.unit_override_bits);
        KingdomsWeapon spell{};
        spell.mana_per_shot = std::bit_cast<float>(c.spell_price);
        const bool present = c.owner.buffer == spell_cost_unit;
        const auto price = mana_per_shot(spell, present ? &unit : nullptr, walk);
        const auto magnitude =
            std::ldexp(static_cast<double>(c.result_low), (c.result_high & 32767) - 16383 - 63);
        const auto expected = (c.result_high & 32768) ? -magnitude : magnitude;
        OA_CHECK(std::bit_cast<uint64_t>(price) == std::bit_cast<uint64_t>(expected));
        OA_CHECK(context.reads == (present ? 1 : 0));
        OA_CHECK(!c.limit_written && !c.gain_written);
    }
}

// clang-format off
enum SpellTickBuffer : int8_t { spell_tick_unit, spell_tick_definition, spell_tick_weapons, spell_tick_thread, spell_tick_game, spell_tick_actions, spell_tick_methods, spell_tick_shot };

struct SpellTickCase {
    oa::test::Ref actor{};
    uint32_t unit_script{};
    oa::test::Ref unit_def{};
    uint32_t unit_flags{};
    uint32_t unit_dirty{};
    uint32_t unit_due{};
    uint32_t unit_mana{};
    oa::test::Ref unit_link0{};
    uint16_t unit_timer0{};
    uint16_t unit_state0{};
    oa::test::Ref unit_link1{};
    uint16_t unit_timer1{};
    uint16_t unit_state1{};
    oa::test::Ref unit_link2{};
    uint16_t unit_timer2{};
    uint16_t unit_state2{};
    uint32_t definition_traits{};
    uint32_t definition_special{};
    oa::test::Ref definition_ref0{};
    oa::test::Ref definition_ref1{};
    oa::test::Ref definition_ref2{};
    oa::test::Ref weapons_handle0{};
    uint16_t weapons_reload0{};
    uint16_t weapons_wait0{};
    uint32_t weapons_cost0{};
    oa::test::Ref weapons_handle1{};
    uint16_t weapons_reload1{};
    uint16_t weapons_wait1{};
    uint32_t weapons_cost1{};
    oa::test::Ref weapons_handle2{};
    uint16_t weapons_reload2{};
    uint16_t weapons_wait2{};
    uint32_t weapons_cost2{};
    uint32_t thread_seed{};
    uint32_t game_tick{};
    oa::test::Ref actions_a{};
    oa::test::Ref actions_b{};
    oa::test::Ref actions_c{};
    uint32_t methods_spawn{};
    oa::test::Ref match{};
    /// Index into spell_tick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spell_tick_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SpellTickCalled : uint8_t { spell_tick_calls_state, spell_tick_calls_script, spell_tick_calls_after, spell_tick_calls_aim, spell_tick_calls_ready, spell_tick_calls_claim, spell_tick_calls_spawn, spell_tick_calls_target };
using SpellTickCall = oa::test::Call<SpellTickCalled, 9>;

inline const auto& spell_tick_cases = reference_file.cases<SpellTickCase, 32>("spell_tick");
inline const auto& spell_tick_changes = reference_file.changes<256>("spell_tick");
inline const auto& spell_tick_calls = reference_file.calls<SpellTickCalled, 9, 204>("spell_tick");

// clang-format on

struct SpellPass {
    Match match{};
    ShotPool pool{};
    ShotEnv shots{};
    sim::core::walk::WalkHooks walk{};
    KingdomsWeapon spells[4]{};
    ExpectedCalls<SpellTickCall> calls{};
    uint32_t seed{};

    static SpellPass& of(void* p) { return *static_cast<SpellPass*>(p); }

    bool check_aim(
        SpellTickCalled method, oa_ref32 handle, KingdomsUnit& unit, KingdomsWeaponSlot& slot
    ) {
        const auto& call = calls.take(method);
        OA_CHECK(handle == 1 + call.arguments[0].offset / 4);
        OA_CHECK(call.arguments[1].buffer == spell_tick_unit && &unit == &match.unit[1]);
        OA_CHECK(
            call.arguments[2].offset ==
            reinterpret_cast<const char*>(&slot) - reinterpret_cast<const char*>(&unit)
        );
        return call.result.offset != 0;
    }

    static void script(
        void* context,
        oa_ref32 ref,
        const char* name,
        int32_t callback,
        int32_t now,
        int32_t count,
        int32_t a,
        int32_t b,
        int32_t c,
        int32_t d
    ) {
        auto& sequence = of(context).calls;
        const bool fire = !sequence.remaining.empty() &&
                          sequence.remaining.front().called == spell_tick_calls_state;
        if (fire)
            sequence.take(spell_tick_calls_state);
        const auto& call = sequence.take(spell_tick_calls_script);
        const bool clear = !sequence.remaining.empty() &&
                           sequence.remaining.front().called == spell_tick_calls_script;
        OA_CHECK(
            std::strcmp(
                name,
                fire    ? "FireWeapon"
                : clear ? "TargetCleared"
                        : "SwitchWeapon"
            ) == 0
        );
        OA_CHECK(ref == call.arguments[0].offset);
        const int32_t args[] = {callback, now, count, a, b, c, d};
        for (std::size_t i = 0; i < std::size(args); ++i)
            OA_CHECK(args[i] == call.arguments[i + 2].offset);
    }

    void run(const SpellTickCase& row) {
        auto& u = match.unit[1];
        u = {};
        u.def = 1;
        u.flags = row.unit_flags;
        u.script = row.unit_script;
        u.dirty_bits = row.unit_dirty;
        u.callback_cleared = row.unit_due;
        u.mana_current = std::bit_cast<float>(row.unit_mana);
        match.game->sim_tick = row.game_tick;
        auto& def = match.defs[1];
        def.trait_flags = row.definition_traits;
        def.special_flags = row.definition_special;
        def.weapon_1 = 1;
        def.weapon_2 = 2;
        def.weapon_3 = 3;
        auto set = [&](int i,
                       oa::test::Ref link,
                       uint16_t delay,
                       uint16_t flags,
                       oa::test::Ref handle,
                       uint16_t reload,
                       uint16_t wait,
                       uint32_t price) {
            u.weapons[i].weapon =
                link.buffer == spell_tick_weapons
                    ? 1 + static_cast<oa_ref32>(link.offset / sizeof(KingdomsWeapon))
                    : 0;
            u.weapons[i].switch_reload = delay;
            u.weapons[i].flags = flags;
            auto& spell = spells[i + 1];
            spell.behavior = 1 + static_cast<oa_ref32>(handle.offset / 4);
            spell.reload_time = reload;
            spell.switch_reload_time = wait;
            spell.mana_per_shot = std::bit_cast<float>(price);
        };
        set(0,
            row.unit_link0,
            row.unit_timer0,
            row.unit_state0,
            row.weapons_handle0,
            row.weapons_reload0,
            row.weapons_wait0,
            row.weapons_cost0);
        set(1,
            row.unit_link1,
            row.unit_timer1,
            row.unit_state1,
            row.weapons_handle1,
            row.weapons_reload1,
            row.weapons_wait1,
            row.weapons_cost1);
        set(2,
            row.unit_link2,
            row.unit_timer2,
            row.unit_state2,
            row.weapons_handle2,
            row.weapons_reload2,
            row.weapons_wait2,
            row.weapons_cost2);

        // The allocator runs directly. Its recorded return determines available capacity.
        std::vector<SpellTickCall> external;
        bool full = false;
        int32_t claimed = 0;
        for (const auto& call :
             std::span(spell_tick_calls).subspan(row.first_call, row.call_count)) {
            if (call.called == spell_tick_calls_claim) {
                if (call.result.buffer == spell_tick_shot)
                    ++claimed;
                else
                    full = true;
            } else
                external.push_back(call);
        }
        calls.remaining = external;
        if (full)
            pool.count = ShotPool::capacity;
        const auto initial_count = pool.count;
        const auto unused = pool.shots[0];
        match.world.shots = &shots;
        shots.game = match.game.get();
        shots.definitions = {match.defs, 5};
        shots.units = {match.unit, match.unit + 4};
        shots.weapons = {spells, 4};
        shots.pool = &pool;
        seed = row.thread_seed;
        shots.random_state = &seed;
        shots.walk = &walk;
        walk.context = &def;
        walk.record_at = [](void* p, sim::core::walk::RecordKind kind, oa_ref32 ref) {
            OA_CHECK(kind == sim::core::walk::RecordKind::definition && ref == 1);
            return p;
        };
        auto& hooks = match.env.calls;
        hooks.context = shots.calls.context = this;
        hooks.aim = [](void* p, oa_ref32 h, KingdomsUnit& unit, KingdomsWeaponSlot& slot) {
            return of(p).check_aim(spell_tick_calls_aim, h, unit, slot);
        };
        hooks.ready = [](void* p, oa_ref32 h, KingdomsUnit& unit, KingdomsWeaponSlot& slot) {
            return of(p).check_aim(spell_tick_calls_ready, h, unit, slot);
        };
        shots.calls.run_script = script;
        shots.calls.after_fire = [](void* p, KingdomsUnit& unit, int32_t index) {
            const auto& call = of(p).calls.take(spell_tick_calls_after);
            OA_CHECK(&unit == &of(p).match.unit[1] && index == call.arguments[1].offset);
        };
        hooks.weapon_target = [](void* p, KingdomsUnit& unit, uint32_t index) -> KingdomsUnit* {
            auto& pass = of(p);
            const auto& call = pass.calls.take(spell_tick_calls_target);
            OA_CHECK(&unit == &pass.match.unit[1] && index == call.arguments[1].offset);
            return nullptr;
        };
        hooks.slot_position = [](void*, const KingdomsWeaponSlot&) {
            return sim::map::CellPoint{};
        };
        shots.calls.on_spawn = [](void* p,
                                  oa_ref32 handle,
                                  KingdomsShot& shot,
                                  KingdomsUnit& unit,
                                  KingdomsWeaponSlot& slot) {
            auto& pass = of(p);
            const auto& call = pass.calls.take(spell_tick_calls_spawn);
            OA_CHECK(handle == 1 + call.arguments[0].offset / 4);
            OA_CHECK(&unit == &pass.match.unit[1] && &shot == &pass.pool.shots[0]);
            OA_CHECK(
                call.arguments[3].offset ==
                reinterpret_cast<const char*>(&slot) - reinterpret_cast<const char*>(&unit)
            );
            OA_CHECK(shot.weapon == slot.weapon && shot.tick == pass.match.game->sim_tick);
        };
        const auto before = u;
        sim_step_weapon_slots(match.env, u);
        OA_CHECK(calls.remaining.empty());
        OA_CHECK(pool.count == initial_count + claimed);
        const auto changes =
            std::span(spell_tick_changes).subspan(row.first_change, row.change_count);
        check_changes(u, before, changes, spell_tick_unit);
        check_changes(seed, row.thread_seed, changes, spell_tick_thread, 20);
        // The recording stores pointers to the caster and one of three consecutive spells.
        auto shot = pool.shots[0];
        if (shot.owner == 2)
            shot.owner = 0x38001000u;
        if (shot.weapon >= 1 && shot.weapon <= 3)
            shot.weapon =
                0x38001500u + (shot.weapon - 1) * static_cast<uint32_t>(sizeof(KingdomsWeapon));
        check_changes(shot, unused, changes, spell_tick_shot);
    }
};

void check_spell_pass() {
    for (const auto& row : spell_tick_cases) {
        SpellPass pass;
        pass.run(row);
    }
}

struct Launch {
    sim::core::walk::WalkHooks walk{};
    Match m{};
    ShotEnv shots{};
    ShotPool pool{};
    KingdomsWeapon weapons[2]{};
    KingdomsWeaponSlot slot{};
    const LaunchCase& c;
    ExpectedCalls<LaunchCall> expected_calls{};
    bool cost_read{};

    static Launch& of(void* p) { return *static_cast<Launch*>(p); }

    static KingdomsUnit* target(void* p, KingdomsUnit& unit, uint32_t index) {
        auto& l = of(p);
        const auto& call = l.expected_calls.take(launch_calls_target);
        OA_CHECK(call.arguments[0].buffer == launch_unit && &unit == &l.m.unit[1]);
        OA_CHECK(index == call.arguments[1].offset);
        return call.result.buffer == launch_victim ? &l.m.unit[2] : nullptr;
    }

    static sim::map::CellPoint position(void* p, const KingdomsWeaponSlot& slot) {
        auto& l = of(p);
        OA_CHECK(&slot == &l.slot);
        return {l.c.slot_x, l.c.slot_y, l.c.slot_z};
    }

    static void spawn(
        void* p, oa_ref32 behavior, KingdomsShot& shot, KingdomsUnit& unit, KingdomsWeaponSlot& slot
    ) {
        auto& l = of(p);
        const auto& call = l.expected_calls.take(launch_calls_spawn);
        OA_CHECK(call.arguments[0].buffer == launch_behavior && behavior == 97);
        OA_CHECK(call.arguments[1].buffer == launch_shot && &shot == &l.pool.shots[0]);
        OA_CHECK(call.arguments[2].buffer == launch_unit && &unit == &l.m.unit[1]);
        OA_CHECK(call.arguments[3].buffer == launch_slot && &slot == &l.slot);
        OA_CHECK(slot.flags == l.c.slot_flags);
        OA_CHECK(shot.pos_a == l.c.slot_x && shot.pos_b == l.c.slot_y && shot.pos_c == l.c.slot_z);
        if (std::strcmp(l.c.name, "placement changes aim") == 0) {
            shot.pos_a = static_cast<int32_t>(0x98761234u);
            slot.flags = 0x1ff1;
        }
    }

    static void* resolve(void* p, sim::core::walk::RecordKind kind, oa_ref32 ref) {
        auto& l = of(p);
        OA_CHECK(kind == sim::core::walk::RecordKind::definition && ref == l.m.unit[1].def);
        constexpr uint16_t firing = 0xf0;
        OA_CHECK((l.slot.flags & firing) == 0);
        OA_CHECK(!l.cost_read);
        l.cost_read = true;
        return &l.m.defs[1];
    }

    void check_balance() {
        OA_CHECK(cost_read);
        auto before = m.unit[1];
        before.mana_current = std::bit_cast<float>(c.unit_mana);
        const auto changes = std::span(launch_changes).subspan(c.first_change, c.change_count);
        check_changes(m.unit[1], before, changes, launch_unit);
    }

    static int32_t keep(void* p, oa_ref32 behavior) {
        auto& l = of(p);
        const auto& call = l.expected_calls.take(launch_calls_keep);
        l.check_balance();
        OA_CHECK(call.arguments[0].buffer == launch_behavior && behavior == 97);
        return static_cast<int32_t>(call.result.offset);
    }

    static void send(void* p, uint32_t route, const ProjectileNotice& notice) {
        auto& l = of(p);
        const auto& call = l.expected_calls.take(launch_calls_send);
        OA_CHECK(route == call.arguments[0].offset && call.arguments[2].offset == 14);
        OA_CHECK(std::memcmp(&notice, launch_bytes[&l.c - launch_cases], 14) == 0);
    }

    static void rock(
        void* p,
        oa_ref32 script,
        const char* name,
        int32_t callback,
        int32_t now,
        int32_t count,
        int32_t a,
        int32_t b,
        int32_t third,
        int32_t fourth
    ) {
        auto& l = of(p);
        const auto& call = l.expected_calls.take(launch_calls_rock);
        l.check_balance();
        OA_CHECK(script == call.arguments[0].offset);
        OA_CHECK(std::strcmp(name, "RockUnit") == 0);
        const int32_t args[] = {callback, now, count, a, b, third, fourth};
        for (std::size_t i = 0; i < std::size(args); ++i)
            OA_CHECK(static_cast<uint32_t>(args[i]) == call.arguments[i + 2].offset);
    }

    explicit Launch(const LaunchCase& input) : c(input) {
        expected_calls.remaining = std::span(launch_calls).subspan(c.first_call, c.call_count);
        auto& u = m.unit[1];
        u.seat = 3;
        u.seat_byte = 2;
        u.flags = c.unit_flags;
        u.heading = c.unit_heading;
        u.script = 77;
        u.mana_current = std::bit_cast<float>(c.unit_mana);
        u.level_override = std::bit_cast<float>(c.unit_level);
        m.unit[2].flags = c.victim_flags;
        m.game->players[2].directplay_id = c.seat_route;
        m.game->sim_tick = c.game_tick;
        m.game->send_enable = c.game_enable;
        weapons[1].burst = c.weapon_burst;
        weapons[1].rock_unit = c.weapon_rock;
        weapons[1].mana_per_shot = std::bit_cast<float>(c.weapon_cost);
        slot.weapon = 1;
        slot.flags = c.slot_flags;
        slot.aim_a = c.slot_a;
        slot.aim_b = c.slot_b;
        pool.count = c.used;
        pool.shots[0].flags = c.shot_flags;
        shots.units = {m.unit, m.unit + 4};
        shots.weapons = {weapons, 2};
        shots.game = m.game.get();
        shots.pool = &pool;
        shots.calls.context = this;
        shots.calls.on_spawn = spawn;
        shots.calls.run_script = rock;
        m.world.shots = &shots;
        auto& calls = m.env.calls;
        calls.context = this;
        calls.weapon_target = target;
        calls.slot_position = position;
        walk.context = this;
        walk.record_at = resolve;
        shots.walk = &walk;
        calls.keep_shot = keep;
        calls.send_projectile = send;
    }
};

void check_launches() {
    for (const auto& c : launch_cases) {
        Launch l(c);
        const auto before = l.m.unit[1];
        const auto slot = l.slot;
        const auto shot = l.pool.shots[0];
        net_send_projectile(l.m.env, 97, l.m.unit[1], l.slot);
        OA_CHECK(l.pool.count == (c.used_written ? c.used_after : c.used));
        OA_CHECK(l.cost_read == c.used_written);
        OA_CHECK(l.expected_calls.remaining.empty());
        const auto changes = std::span(launch_changes).subspan(c.first_change, c.change_count);
        for (const auto& change : changes)
            OA_CHECK(
                change.buffer == launch_unit || change.buffer == launch_slot ||
                change.buffer == launch_shot
            );
        check_changes(l.m.unit[1], before, changes, launch_unit);
        check_changes(l.slot, slot, changes, launch_slot);
        // Map the three pool references back to the corresponding case buffers.
        auto actual = l.pool.shots[0];
        if (actual.weapon == 1)
            actual.weapon = 0x3801ba00u;
        if (actual.owner == 2)
            actual.owner = 0x3801b200u;
        if (actual.target == 3)
            actual.target = 0x3801b600u;
        check_changes(actual, shot, changes, launch_shot);
    }
}

void check_missing_inputs() {
    oa::test::expect_not_implemented("weapon_damage", [] {
        Launch l(launch_cases[0]);
        l.m.unit[1].weapons[0] = l.slot;
        (void)sim_slot_target_range(l.m.env, l.m.unit[1], l.m.unit[2], 0);
    });
    oa::test::expect_not_implemented("unit definition", [] {
        Match m;
        m.unit[1].flags = 0x01000000;
        m.unit[1].def = 5;
        net_send_unit_death(m.env, m.unit[1], 9);
    });
    oa::test::expect_not_implemented("unit window", [] {
        Match m;
        m.game->players[1].units_begin = 5;
        m.game->players[1].units_end = 5;
        sim_destroy_player_units(m.env, 1);
    });
    oa::test::expect_not_implemented("player index", [] {
        Match m;
        sim_destroy_player_units(m.env, 11);
    });
    for (uint32_t seat : {0u, 12u}) {
        oa::test::expect_not_implemented("unit seat", [seat] {
            Match m;
            m.unit[1].flags = 0x01000000;
            m.unit[1].seat = seat;
            net_send_unit_death(m.env, m.unit[1], 9);
        });
    }
    for (uint32_t missing : {0u, 2u}) {
        oa::test::expect_not_implemented("slot weapon", [missing] {
            Launch l(launch_cases[0]);
            l.slot.weapon = missing;
            net_send_projectile(l.m.env, 97, l.m.unit[1], l.slot);
        });
    }
    oa::test::expect_not_implemented("slot_position", [] {
        Launch l(launch_cases[0]);
        l.m.env.calls.slot_position = nullptr;
        net_send_projectile(l.m.env, 97, l.m.unit[1], l.slot);
    });
}
} // namespace

int main() {
    check_cleanup();
    check_deaths();
    check_sweeps();
    check_hits();
    check_healing();
    check_mana();
    check_spell_pass();
    check_launches();
    check_hit_values();
    check_missing_inputs();
    return oa::test::check_exit_status();
}
