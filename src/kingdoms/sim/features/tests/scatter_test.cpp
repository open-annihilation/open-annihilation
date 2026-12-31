// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Wide impacts, including the combat and feature event paths.
#include "oa/kingdoms/sim/features/scatter.hpp"

#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/features/events.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <type_traits>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::features;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/features/tests/cases/scatter_test.txt"
};

enum AreaBuffer : int8_t {
    area_shot,
    area_game,
    area_weapon,
    area_units,
    area_kind,
    area_player,
    area_plots,
    area_features,
    area_animations,
    area_config,
    area_options,
    area_thread,
    area_mission
};

struct AreaCase {
    const char* name{};
    oa::test::Ref shot_ptr{};
    oa::test::Ref shot_weapon{};
    int32_t shot_point[3]{};
    oa::test::Ref shot_owner{};
    uint8_t shot_seat{};
    uint32_t shot_flags{};
    uint32_t shot_next{};
    int32_t game_width{};
    int32_t game_depth{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_features{};
    oa::test::Ref game_animations{};
    oa::test::Ref game_mission{};
    uint32_t weapon_flags{};
    uint16_t weapon_damage{};
    uint16_t weapon_area{};
    /// Bit pattern.
    uint32_t weapon_edge{};
    uint32_t units_dirty{};
    /// Bit pattern.
    uint32_t units_work{};
    oa::test::Ref units_player{};
    oa::test::Ref units_player1{};
    int32_t units_point0[3]{};
    oa::test::Ref units_kind0{};
    uint8_t units_seat0{};
    uint32_t units_flags0{};
    int32_t units_point1[3]{};
    oa::test::Ref units_kind1{};
    uint8_t units_seat1{};
    uint32_t units_flags1{};
    int32_t units_point2[3]{};
    oa::test::Ref units_kind2{};
    uint8_t units_seat2{};
    uint32_t units_flags2{};
    int32_t units_point3[3]{};
    oa::test::Ref units_kind3{};
    uint8_t units_seat3{};
    uint32_t units_flags3{};
    int32_t units_point4[3]{};
    oa::test::Ref units_kind4{};
    uint8_t units_seat4{};
    uint32_t units_flags4{};
    int32_t kind_extents[6]{};
    uint32_t plots_slots0{};
    uint32_t plots_tile0{};
    uint16_t plots_marks0{};
    uint32_t plots_slots1{};
    uint32_t plots_tile1{};
    uint16_t plots_marks1{};
    uint32_t plots_slots2{};
    uint32_t plots_tile2{};
    uint16_t plots_marks2{};
    uint32_t plots_slots3{};
    uint32_t plots_tile3{};
    uint16_t plots_marks3{};
    uint32_t plots_slots4{};
    uint32_t plots_tile4{};
    uint16_t plots_marks4{};
    uint32_t plots_slots5{};
    uint32_t plots_tile5{};
    uint16_t plots_marks5{};
    uint32_t plots_slots6{};
    uint32_t plots_tile6{};
    uint16_t plots_marks6{};
    uint32_t plots_slots7{};
    uint32_t plots_tile7{};
    uint16_t plots_marks7{};
    uint32_t plots_slots8{};
    uint32_t plots_tile8{};
    uint16_t plots_marks8{};
    uint32_t plots_slots9{};
    uint32_t plots_tile9{};
    uint16_t plots_marks9{};
    uint32_t plots_slots10{};
    uint32_t plots_tile10{};
    uint16_t plots_marks10{};
    uint32_t plots_slots11{};
    uint32_t plots_tile11{};
    uint16_t plots_marks11{};
    uint32_t plots_tile65{};
    uint32_t plots_tile66{};
    uint16_t features_size[2]{};
    uint16_t features_threshold{};
    uint32_t features_flags{};
    int32_t animations_point[3]{};
    uint16_t animations_cell[2]{};
    int32_t animations_last_point[3]{};
    uint16_t animations_last_cell[2]{};
    oa::test::Ref config_scale{};
    uint32_t thread_seed{};
    oa::test::Ref match{};
    oa::test::Ref settings{};
    uint8_t enabled{};
    bool enabled_written{};
    uint8_t enabled_after{};
    /// Index into area_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into area_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AreaCalled : uint8_t {
    area_calls_score,
    area_calls_damage,
    area_calls_random_state,
    area_calls_hit,
    area_calls_mode,
    area_calls_sound
};

using AreaCall = oa::test::Call<AreaCalled, 4>;

inline const auto& area_cases = reference_file.cases<AreaCase, 35>("area");
inline const auto& area_changes = reference_file.changes<195>("area");
inline const auto& area_calls = reference_file.calls<AreaCalled, 4, 272>("area");

enum DirectBuffer : int8_t {
    direct_shot,
    direct_game,
    direct_weapon,
    direct_units,
    direct_kind,
    direct_player,
    direct_plots,
    direct_features,
    direct_animations,
    direct_config,
    direct_options,
    direct_thread,
    direct_mission
};

struct DirectCase {
    const char* name{};
    oa::test::Ref shot_ptr{};
    oa::test::Ref callback_ptr{};
    oa::test::Ref shot_weapon{};
    int32_t shot_point[3]{};
    oa::test::Ref shot_owner{};
    uint8_t shot_seat{};
    uint32_t shot_flags{};
    uint32_t shot_next{};
    int32_t game_width{};
    int32_t game_depth{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_features{};
    oa::test::Ref game_animations{};
    oa::test::Ref game_mission{};
    uint32_t weapon_flags{};
    uint16_t weapon_damage{};
    uint16_t weapon_area{};
    /// Bit pattern.
    uint32_t weapon_edge{};
    uint32_t units_dirty{};
    /// Bit pattern.
    uint32_t units_work{};
    oa::test::Ref units_player{};
    oa::test::Ref units_player1{};
    int32_t units_point0[3]{};
    oa::test::Ref units_kind0{};
    uint8_t units_seat0{};
    uint32_t units_flags0{};
    int32_t units_point1[3]{};
    oa::test::Ref units_kind1{};
    uint8_t units_seat1{};
    uint32_t units_flags1{};
    int32_t units_point2[3]{};
    oa::test::Ref units_kind2{};
    uint8_t units_seat2{};
    uint32_t units_flags2{};
    int32_t units_point3[3]{};
    oa::test::Ref units_kind3{};
    uint8_t units_seat3{};
    uint32_t units_flags3{};
    int32_t units_point4[3]{};
    oa::test::Ref units_kind4{};
    uint8_t units_seat4{};
    uint32_t units_flags4{};
    int32_t kind_extents[6]{};
    uint32_t plots_slots0{};
    uint32_t plots_tile0{};
    uint16_t plots_marks0{};
    uint32_t plots_slots1{};
    uint32_t plots_tile1{};
    uint16_t plots_marks1{};
    uint32_t plots_slots2{};
    uint32_t plots_tile2{};
    uint16_t plots_marks2{};
    uint32_t plots_slots3{};
    uint32_t plots_tile3{};
    uint16_t plots_marks3{};
    uint32_t plots_slots4{};
    uint32_t plots_tile4{};
    uint16_t plots_marks4{};
    uint32_t plots_slots5{};
    uint32_t plots_tile5{};
    uint16_t plots_marks5{};
    uint32_t plots_slots6{};
    uint32_t plots_tile6{};
    uint16_t plots_marks6{};
    uint32_t plots_slots7{};
    uint32_t plots_tile7{};
    uint16_t plots_marks7{};
    uint32_t plots_slots8{};
    uint32_t plots_tile8{};
    uint16_t plots_marks8{};
    uint32_t plots_slots9{};
    uint32_t plots_tile9{};
    uint16_t plots_marks9{};
    uint32_t plots_slots10{};
    uint32_t plots_tile10{};
    uint16_t plots_marks10{};
    uint32_t plots_slots11{};
    uint32_t plots_tile11{};
    uint16_t plots_marks11{};
    uint32_t plots_tile65{};
    uint32_t plots_tile66{};
    uint16_t features_size[2]{};
    uint16_t features_threshold{};
    uint32_t features_flags{};
    int32_t animations_point[3]{};
    uint16_t animations_cell[2]{};
    oa::test::Ref config_scale{};
    uint32_t thread_seed{};
    oa::test::Ref match{};
    oa::test::Ref settings{};
    uint8_t enabled{};
    bool enabled_written{};
    uint8_t enabled_after{};
    /// Index into direct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into direct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DirectCalled : uint8_t {
    direct_calls_score,
    direct_calls_damage,
    direct_calls_random_state,
    direct_calls_hit,
    direct_calls_mode,
    direct_calls_sound
};

using DirectCall = oa::test::Call<DirectCalled, 5>;

inline const auto& direct_cases = reference_file.cases<DirectCase, 4>("direct");
inline const auto& direct_changes = reference_file.changes<9>("direct");
inline const auto& direct_calls = reference_file.calls<DirectCalled, 5, 12>("direct");

/// All records visible to the area walk.
struct Records {
    KingdomsGame game{};
    KingdomsShot shot{};
    KingdomsWeapon weapons[2]{};
    KingdomsUnitDef kinds[2]{};
    KingdomsUnit units[22]{};
    KingdomsFeature definitions[1]{};
    map::MapPlot plots[72]{};
    FeatureAnimation animations[257]{};
    combat::DamageScale options{};
    uint32_t seed{};

    /// Give a unit the common box and its own position and seat.
    void unit(std::size_t i, const int32_t* point, uint8_t seat, uint32_t flags) {
        auto& u = units[i];
        u.def = 1;
        u.pos_x = point[0];
        u.pos_y = point[1];
        u.pos_z = point[2];
        u.seat_byte = seat;
        u.flags = flags;
    }

    /// Split each pair of occupant slots and the feature's two back steps.
    void plot(std::size_t i, uint32_t slots, uint32_t tile, uint16_t marks) {
        auto& cell = plots[i];
        cell.ground_unit = static_cast<uint16_t>(slots);
        cell.air_unit = static_cast<uint16_t>(slots >> 16);
        cell.feature = static_cast<uint16_t>(tile);
        cell.back_z = static_cast<uint8_t>(tile >> 16);
        cell.back_x = static_cast<uint8_t>(tile >> 24);
        cell.marks = marks;
    }

    /// Translate buffer references to the match's unit and definition numbers.
    template <class Case>
    explicit Records(const Case& c) {
        game.mission = c.game_mission.buffer >= 0 ? 1 : 0;
        game.map_tiles_x = c.game_width;
        std::memcpy(shot.block_after_tick, &c.shot_next, sizeof(c.shot_next));
        game.map_tiles_y = c.game_depth;
        shot.weapon = 1;
        shot.owner =
            c.shot_owner.buffer >= 0 ? static_cast<oa_ref32>(c.shot_owner.offset / 312 + 1) : 0;
        shot.live_x = c.shot_point[0];
        shot.live_y = c.shot_point[1];
        shot.live_z = c.shot_point[2];
        shot.owner_byte = c.shot_seat;
        shot.flags = c.shot_flags;
        auto& w = weapons[1];
        w.flags = c.weapon_flags;
        w.area_of_effect = c.weapon_area;
        w.damage_default = c.weapon_damage;
        w.edge_effectiveness = std::bit_cast<float>(c.weapon_edge);
        auto& k = kinds[1];
        k.extent_min_x = c.kind_extents[0];
        k.extent_min_y = c.kind_extents[1];
        k.extent_min_z = c.kind_extents[2];
        k.extent_max_x = c.kind_extents[3];
        k.extent_or_model = c.kind_extents[4];
        k.extent_max_z = c.kind_extents[5];
        units[0].dirty_bits = c.units_dirty;
        units[0].attack_work = std::bit_cast<float>(c.units_work);
        units[0].seat = 1;
        units[1].seat = c.units_player1.buffer >= 0 ? 1 : 0;
        unit(0, c.units_point0, c.units_seat0, c.units_flags0);
        unit(1, c.units_point1, c.units_seat1, c.units_flags1);
        unit(2, c.units_point2, c.units_seat2, c.units_flags2);
        unit(3, c.units_point3, c.units_seat3, c.units_flags3);
        unit(4, c.units_point4, c.units_seat4, c.units_flags4);
        // The larger map adds identical live units at the origin.
        for (std::size_t i = 5; i <= static_cast<std::size_t>(c.game_end.offset / 312); ++i) {
            units[i].def = 1;
            units[i].flags = c.units_flags1;
        }
        plot(65, 0, c.plots_tile65, 0);
        plot(66, 0, c.plots_tile66, 0);
        plot(0, c.plots_slots0, c.plots_tile0, c.plots_marks0);
        plot(1, c.plots_slots1, c.plots_tile1, c.plots_marks1);
        plot(2, c.plots_slots2, c.plots_tile2, c.plots_marks2);
        plot(3, c.plots_slots3, c.plots_tile3, c.plots_marks3);
        plot(4, c.plots_slots4, c.plots_tile4, c.plots_marks4);
        plot(5, c.plots_slots5, c.plots_tile5, c.plots_marks5);
        plot(6, c.plots_slots6, c.plots_tile6, c.plots_marks6);
        plot(7, c.plots_slots7, c.plots_tile7, c.plots_marks7);
        plot(8, c.plots_slots8, c.plots_tile8, c.plots_marks8);
        plot(9, c.plots_slots9, c.plots_tile9, c.plots_marks9);
        plot(10, c.plots_slots10, c.plots_tile10, c.plots_marks10);
        plot(11, c.plots_slots11, c.plots_tile11, c.plots_marks11);
        definitions[0].footprint_x = c.features_size[0];
        definitions[0].footprint_z = c.features_size[1];
        definitions[0].damage = c.features_threshold;
        definitions[0].flags = c.features_flags;
        animations[0].pos_x = c.animations_point[0];
        animations[0].pos_y = c.animations_point[1];
        animations[0].pos_z = c.animations_point[2];
        animations[0].cell_x = static_cast<int16_t>(c.animations_cell[0]);
        animations[0].cell_z = static_cast<int16_t>(c.animations_cell[1]);
        if constexpr (std::is_same_v<Case, AreaCase>) {
            animations[256].pos_x = c.animations_last_point[0];
            animations[256].pos_y = c.animations_last_point[1];
            animations[256].pos_z = c.animations_last_point[2];
            animations[256].cell_x = static_cast<int16_t>(c.animations_last_cell[0]);
            animations[256].cell_z = static_cast<int16_t>(c.animations_last_cell[1]);
        }
        seed = c.thread_seed;
    }

    /// Apply one expected byte to a copy of the initial records.
    template <class Case>
    void change(const oa::test::Change& edit) {
        auto write = [&](auto& record, uint32_t start = 0) {
            OA_CHECK(edit.offset >= start && edit.offset - start < sizeof(record));
            if (edit.offset >= start && edit.offset - start < sizeof(record))
                reinterpret_cast<unsigned char*>(&record)[edit.offset - start] = edit.value;
        };
        if constexpr (std::is_same_v<Case, DirectCase>) {
            switch (edit.buffer) {
            case direct_units:
                write(units);
                break;
            case direct_plots:
                write(plots);
                break;
            case direct_thread:
                write(seed, 20);
                break;
            default:
                OA_CHECK(false);
                break;
            }
        } else {
            switch (edit.buffer) {
            case area_units:
                write(units);
                break;
            case area_plots:
                write(plots);
                break;
            case area_animations:
                write(animations);
                break;

            default:
                OA_CHECK(false);
                break;
            }
        }
    }
};

/// The score, mode query and combat calls share a single sequence.
struct Replay {
    Records& state;
    std::span<const AreaCall> impact{};
    std::span<const DirectCall> direct{};

    /// Match the next call in order.
    template <class Call, class Kind>
    static const Call& next(std::span<const Call>& remaining, Kind kind, uint8_t count) {
        OA_CHECK(!remaining.empty());
        if (remaining.empty()) {
            static constexpr Call empty{};
            return empty;
        }
        const auto& call = remaining.front();
        remaining = remaining.subspan(1);
        OA_CHECK(call.called == kind);
        OA_CHECK(call.argument_count == count);
        return call;
    }

    /// Resolve the match's combat context independently of the feature hooks.
    static Replay& from(void* context) { return *static_cast<Replay*>(context); }

    /// Compare the unit's place in the array, including slot zero.
    void check_unit(const KingdomsUnit& unit, oa::test::Ref ref, int8_t units) const {
        OA_CHECK(ref.buffer == units);
        OA_CHECK(ref.offset == (&unit - state.units) * 312);
    }

    /// The map plays the impact sound before walking the area.
    static void sound(
        void* context, int32_t kind, const char* body, int32_t channel, const map::CellPoint& pos
    ) {
        auto& replay = from(static_cast<combat::ShotEnv*>(context)->calls.context);
        const auto& call = next(replay.impact, area_calls_sound, 4);
        OA_CHECK(kind == call.arguments[0].offset);
        OA_CHECK(!body && !call.arguments[1].offset);
        OA_CHECK(channel == call.arguments[2].offset);
        OA_CHECK(call.arguments[3].buffer == area_shot && call.arguments[3].offset == 4);
        OA_CHECK(pos.x == replay.state.shot.live_x);
        OA_CHECK(pos.y == replay.state.shot.live_y);
        OA_CHECK(pos.z == replay.state.shot.live_z);
    }

    /// Check target, shot and every bit of the scale, then supply the score.
    static int32_t score(void* context, KingdomsShot& shot, KingdomsUnit& unit, float scale) {
        auto& replay = from(static_cast<combat::ShotEnv*>(context)->calls.context);
        const auto& call = next(replay.impact, area_calls_score, 3);
        OA_CHECK(call.arguments[0].buffer == area_shot);
        OA_CHECK(&shot == &replay.state.shot);
        replay.check_unit(unit, call.arguments[1], area_units);
        OA_CHECK(call.arguments[2].offset == std::bit_cast<uint32_t>(scale));
        return static_cast<int32_t>(call.result.offset);
    }

    /// Read the local session kind when a feature is damaged.
    static uint32_t mode(void* context, oa_ref32 mission) {
        auto& replay = *static_cast<Replay*>(context);
        if (!replay.impact.empty()) {
            const auto& call = next(replay.impact, area_calls_mode, 1);
            OA_CHECK(mission == 1 && call.arguments[0].buffer == area_mission);
            return static_cast<uint32_t>(call.result.offset);
        }
        const auto& call = next(replay.direct, direct_calls_mode, 1);
        OA_CHECK(mission == call.arguments[0].offset);
        return static_cast<uint32_t>(call.result.offset);
    }

    /// Combat looks up the base amount for this unit.
    static int32_t damage(void* context, const KingdomsWeapon& weapon, const KingdomsUnit& unit) {
        auto& replay = from(context);
        const auto& call = next(replay.direct, direct_calls_damage, 2);
        OA_CHECK(call.arguments[0].buffer == direct_weapon);
        OA_CHECK(&weapon == &replay.state.weapons[1]);
        replay.check_unit(unit, call.arguments[1], direct_units);
        return static_cast<int32_t>(call.result.offset);
    }

    /// Combat draws directly from the match stream before submitting each hit.
    static void
    hit(void* context,
        KingdomsUnit* owner,
        KingdomsUnit& unit,
        int32_t amount,
        int32_t kind,
        int32_t heading) {
        auto& replay = from(context);
        const auto& stream = next(replay.direct, direct_calls_random_state, 0);
        OA_CHECK(stream.result.buffer == direct_thread);
        const auto& call = next(replay.direct, direct_calls_hit, 5);
        OA_CHECK(owner != nullptr);
        if (owner)
            replay.check_unit(*owner, call.arguments[0], direct_units);
        replay.check_unit(unit, call.arguments[1], direct_units);
        OA_CHECK(amount == call.arguments[2].offset);
        OA_CHECK(kind == call.arguments[3].offset);
        OA_CHECK(heading == call.arguments[4].offset);
    }
};

/// Run the match binding and compare the complete state after the walk.
template <class Case>
void run(const Case& c) {
    auto data = std::make_unique<Records>(c);
    auto& r = *data;
    auto expected = std::make_unique<Records>(r);
    Replay replay{r};
    if constexpr (std::is_same_v<Case, AreaCase>) {
        replay.impact = std::span(area_calls).subspan(c.first_call, c.call_count);
        for (const auto& edit : std::span(area_changes).subspan(c.first_change, c.change_count))
            expected->template change<Case>(edit);
    } else {
        replay.direct = std::span(direct_calls).subspan(c.first_call, c.call_count);
        for (const auto& edit : std::span(direct_changes).subspan(c.first_change, c.change_count))
            expected->template change<Case>(edit);
    }
    // Give the walk exactly the visible rows, including the last cell.
    const auto plots =
        std::span{r.plots}.first(static_cast<std::size_t>(c.game_width * c.game_depth));
    FeatureObjects objects{r.game, plots, r.definitions, r.animations};
    FeatureEvents events{objects, r.seed, 0, &replay, Replay::mode};
    combat::ShotEnv env{};
    env.units = {r.units + c.game_begin.offset / 312, r.units + c.game_end.offset / 312};
    env.weapons = {r.weapons, 2};
    env.definitions = {r.kinds, 2};
    env.game = &r.game;
    env.plots = plots;
    env.features = r.definitions;
    env.damage_scale = &r.options;
    env.random_state = &r.seed;
    env.damage_scatter = c.enabled;
    env.feature_events = &events;
    env.calls.context = &replay;
    env.calls.weapon_damage = Replay::damage;
    env.calls.submit_hit = Replay::hit;
    map::ImpactHooks hooks{};
    hooks.context = &env;
    hooks.scatter_wide = net_send_area_tile_damage;
    if constexpr (std::is_same_v<Case, AreaCase>) {
        hooks.play_class = Replay::sound;
        map::sim_resolve_area_impact(
            r.game,
            plots,
            r.shot,
            r.weapons[1],
            nullptr,
            nullptr,
            nullptr,
            0,
            0,
            0,
            Replay::score,
            hooks
        );
    } else {
        OA_CHECK(!c.callback_ptr.offset);
        hooks.scatter_wide(hooks, r.shot, nullptr);
    }
    OA_CHECK(replay.impact.empty());
    OA_CHECK(replay.direct.empty());
    auto same = [](const auto& actual, const auto& wanted) {
        return std::memcmp(&actual, &wanted, sizeof(actual)) == 0;
    };
    OA_CHECK(same(r.game, expected->game));
    OA_CHECK(same(r.shot, expected->shot));
    OA_CHECK(same(r.weapons, expected->weapons));
    OA_CHECK(same(r.kinds, expected->kinds));
    OA_CHECK(same(r.units, expected->units));
    OA_CHECK(same(r.definitions, expected->definitions));
    OA_CHECK(same(r.plots, expected->plots));
    OA_CHECK(same(r.animations, expected->animations));
    OA_CHECK(same(r.options, expected->options));
    OA_CHECK(r.seed == expected->seed);
}

/// A match must supply complete map rows and storage for every selected record.
void check_limits() {
    auto data = std::make_unique<Records>(direct_cases[0]);
    combat::ShotEnv env{};
    env.game = &data->game;
    env.weapons = {data->weapons, 2};
    env.plots = data->plots;
    FeatureObjects objects{data->game, data->plots, data->definitions, data->animations};
    FeatureEvents events{objects, data->seed, 1};
    env.feature_events = &events;
    map::ImpactHooks hooks{};
    hooks.context = &env;
    hooks.scatter_wide = net_send_area_tile_damage;
    oa::test::expect_abort([&] {
        env.weapons.count = 1;
        hooks.scatter_wide(hooks, data->shot, nullptr);
    });
    oa::test::expect_abort([&] {
        data->shot.weapon = 0;
        hooks.scatter_wide(hooks, data->shot, nullptr);
    });
    oa::test::expect_abort([&] {
        objects.plots = objects.plots.first(objects.plots.size() - 1);
        hooks.scatter_wide(hooks, data->shot, nullptr);
    });
    oa::test::expect_abort([&] {
        map::MapPlot separate[72]{};
        objects.plots = separate;
        hooks.scatter_wide(hooks, data->shot, nullptr);
    });
    for (auto& plot : data->plots) {
        plot = {};
        plot.feature = 0xffffu;
    }
    oa::test::expect_abort([&] {
        // The last row begins in the span but its right edge is missing.
        env.plots = env.plots.first(10);
        objects.plots = objects.plots.first(10);
        data->weapons[1].area_of_effect = 64;
        hooks.scatter_wide(hooks, data->shot, nullptr);
    });
    oa::test::expect_abort([&] {
        data->plots[5].feature = 0;
        objects.definitions = objects.definitions.first(0);
        hooks.scatter_wide(hooks, data->shot, nullptr);
    });
    oa::test::expect_abort([&] {
        auto& plot = data->plots[5];
        plot.feature = 0;
        plot.marks = 0x800;
        plot.back_x = 1;
        objects.animations = objects.animations.first(256);
        hooks.scatter_wide(hooks, data->shot, nullptr);
    });

    // The first live occupant has a valid slot but needs a definition.
    env.units = {data->units, data->units + 4};
    data->plots[5].ground_unit = 1;
    const auto score = [](void*, KingdomsShot&, KingdomsUnit&, float) -> int32_t { return 0; };
    oa::test::expect_abort([&] {
        env.definitions = {nullptr, 2};
        hooks.scatter_wide(hooks, data->shot, score);
    });
    oa::test::expect_abort([&] {
        env.definitions = {data->kinds, 2};
        data->units[1].def = 0;
        hooks.scatter_wide(hooks, data->shot, score);
    });
    oa::test::expect_abort([&] {
        env.definitions = {data->kinds, -1};
        hooks.scatter_wide(hooks, data->shot, score);
    });
    oa::test::expect_abort([&] {
        env.definitions = {data->kinds, 1};
        hooks.scatter_wide(hooks, data->shot, score);
    });
}

/// Aircraft the map's cells do not hold: three over one crowded cell and one past the edge.
void check_aircraft_off_the_cells() {
    auto data = std::make_unique<Records>(direct_cases[0]);
    auto& r = *data;
    r.game.map_tiles_x = r.game.map_tiles_y = 8;
    for (auto& plot : r.plots) {
        plot = {};
        plot.feature = map::feature_none;
    }
    for (auto& unit : r.units)
        unit = {};
    const auto fly = [&](std::size_t slot, int16_t cell_x) {
        const int32_t at[] = {cell_x << 20, 0, 2 << 20};
        r.unit(slot, at, 1, OA_KINGDOMS_UNIT_ALIVE | 2u);
        r.units[slot].cell[0] = cell_x;
        r.units[slot].cell[1] = 2;
        r.units[slot].footprint_x = r.units[slot].footprint_z = 1;
    };
    for (std::size_t slot = 1; slot <= 3; ++slot)
        fly(slot, 1);
    fly(4, -2);
    r.plots[2 * 8 + 1].air_unit = map::feature_none;
    r.shot.owner = 0;
    r.shot.live_x = 0;
    r.shot.live_y = 0;
    r.shot.live_z = 2 << 20;
    r.weapons[1].area_of_effect = 200;
    combat::ShotEnv env{};
    env.game = &r.game;
    env.weapons = {r.weapons, 2};
    env.definitions = {r.kinds, 2};
    env.units = {r.units, r.units + 4};
    env.plots = std::span{r.plots}.first(64);
    FeatureObjects objects{r.game, std::span{r.plots}.first(64), r.definitions, r.animations};
    FeatureEvents events{objects, r.seed, 1};
    env.feature_events = &events;
    oa::data::match_rules::MatchRules rules{};
    std::array<KingdomsUnit*, 64> aircraft_room{};
    std::array<const KingdomsUnit*, 64> met_room{};
    combat::AircraftList aircraft{.units = aircraft_room, .met = met_room};
    env.rules = &rules;
    env.aircraft = &aircraft;
    map::ImpactHooks hooks{};
    hooks.context = &env;
    static std::vector<const KingdomsUnit*> hurt;
    const auto score = [](void*, KingdomsShot&, KingdomsUnit& unit, float) -> int32_t {
        hurt.push_back(&unit);
        return 1;
    };
    const auto blast = [&](int32_t stacked, int32_t margin) {
        rules.weapons.stacked_aircraft_damage.extra_per_cell = stacked;
        rules.air.off_map_targets.margin_cells = margin;
        hurt.clear();
        net_send_area_tile_damage(hooks, r.shot, score);
        return hurt;
    };
    using Hurt = std::vector<const KingdomsUnit*>;
    OA_CHECK(blast(0, 0).empty());
    OA_CHECK((blast(2, 0) == Hurt{&r.units[1], &r.units[2]}));
    OA_CHECK((blast(6, 0) == Hurt{&r.units[1], &r.units[2], &r.units[3]}));
    OA_CHECK(blast(0, 1).empty());
    OA_CHECK((blast(0, 2) == Hurt{&r.units[4]}));
    r.units[4].flags &= ~OA_KINGDOMS_UNIT_ALIVE;
    OA_CHECK(blast(0, 2).empty());
}

} // namespace

int main() {
    check_limits();
    check_aircraft_off_the_cells();
    for (const auto& c : area_cases)
        run(c);
    for (const auto& c : direct_cases)
        run(c);
    return oa::test::check_exit_status();
}
