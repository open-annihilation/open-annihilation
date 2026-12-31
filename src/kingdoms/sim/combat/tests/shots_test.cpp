// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Claiming a shot, firing it, and stepping a mind, stone or freeze shot.
// Expected numbers are written out in full.

#include "oa/kingdoms/sim/combat.hpp"

#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace {
using oa::kingdoms::KingdomsShot;
using oa::kingdoms::sim::combat::DamageScale;
using oa::kingdoms::sim::combat::DefTable;
using oa::kingdoms::sim::combat::EffectLabels;
using oa::kingdoms::sim::combat::ProjectileNotice;
using oa::kingdoms::sim::combat::ShotEnv;
using oa::kingdoms::sim::combat::ShotPool;
using oa::kingdoms::sim::combat::SpreadBurst;
using oa::kingdoms::sim::combat::SpreadSource;
using oa::kingdoms::sim::combat::UnitWindow;
using oa::kingdoms::sim::combat::WeaponTable;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::sim::map::MapPlot;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/combat/tests/cases/shots_test.txt"
};

enum SpreadBuffer : int8_t {
    spread_object,
    spread_source,
    spread_config,
    spread_extra,
    spread_position
};

struct SpreadCase {
    oa::test::Ref object_ptr{};
    uint32_t subject{};
    uint32_t marks{};
    oa::test::Ref object_part{};
    uint32_t source_piece{};
    oa::test::Ref config_opts{};
    uint8_t extra_show{};
    int32_t position_xyz[3]{};
    uint32_t seed{};
    oa::test::Ref settings{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into spread_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SpreadCalled : uint8_t { spread_calls_burst, spread_calls_position, spread_calls_picture };

inline const auto& spread_cases = reference_file.cases<SpreadCase, 3>("spread");
inline const auto& spread_calls = reference_file.calls<SpreadCalled, 3, 12>("spread");

struct EmitAt {
    int32_t x = 0;
    int32_t y = 0;
    int32_t z = 0;
    int32_t kind = 0;
    int32_t extra = 0;
};

enum class FlightAction { release, start, impact, step };

struct FlightCall {
    FlightAction action{};
    const oa::kingdoms::KingdomsShot* shot = nullptr;
    uint8_t* state = nullptr;
    oa_ref32 art = 0;
    int32_t frame = 0;
};

enum class RollAction { level, take, hit, emit, release, sound, class_sound, wide };

struct RollCall {
    RollAction action{};
    uint32_t random_state{};
};

namespace terrain = oa::kingdoms::sim::map;
namespace walk = oa::kingdoms::sim::core::walk;

struct World {
    std::vector<FlightCall> flight_calls;
    std::vector<RollCall> roll_calls;
    const oa::kingdoms::KingdomsUnit* level_unit = nullptr;
    oa::kingdoms::KingdomsUnit* hit_owner = nullptr;
    oa::kingdoms::KingdomsUnit* hit_victim = nullptr;
    oa::kingdoms::KingdomsUnit* take_unit = nullptr;
    oa::kingdoms::KingdomsPlayer* take_seat = nullptr;
    int32_t take_mode = -1;
    std::vector<oa::kingdoms::KingdomsUnit> units;
    std::vector<oa::kingdoms::KingdomsUnitDef> defs;
    std::vector<oa::kingdoms::KingdomsWeapon> weapons;
    std::vector<oa::kingdoms::KingdomsFeature> features;
    ShotPool pool;
    std::unique_ptr<oa::kingdoms::KingdomsGame> game =
        std::make_unique<oa::kingdoms::KingdomsGame>();
    uint32_t random_state = 1;
    uint32_t draw_state = 1;
    DamageScale damage_scale{};
    ShotEnv env{};
    MapPlot plot{};
    bool off_map = false;
    bool shrink_steps = false;
    int32_t spread_xyz[3] = {9, 8, 7};
    int32_t* spread_return = nullptr;
    uint32_t fire_armed_count = 0;
    const oa::kingdoms::KingdomsUnit* armed_unit = nullptr;
    uint32_t armed_seed = 0;
    const oa::kingdoms::KingdomsWeapon* damage_weapon = nullptr;
    const oa::kingdoms::KingdomsUnit* damage_unit = nullptr;
    uint32_t seed_at_damage = 0;
    oa_ref32 spread_piece = 0;
    oa_ref32 spread_subject = 0;
    uint32_t seed_at_burst = 0;
    std::vector<SpreadCalled> spread_trace;
    int32_t level = 0;
    std::string script_name;
    int32_t script_args[7]{};
    uint32_t script_count = 0;
    uint32_t after_count = 0;
    uint32_t seed_at_script = 0;
    oa::kingdoms::KingdomsUnit* after_unit = nullptr;
    oa_ref32 script_ref = 0;
    int32_t after_slot = -1;
    int32_t damage_value = 0;
    int hit_count = 0;
    int32_t hit_damage = 0;
    int32_t hit_kind = 0;
    int32_t hit_heading = 0;
    bool hit_owner_null = false;
    std::vector<EmitAt> emits;
    uint32_t smoke_count = 0;
    int32_t smoke_kind = -1;
    int32_t smoke_position[3]{};
    int spawn_count = 0;
    oa_ref32 spawn_behavior = 0;
    oa::kingdoms::KingdomsShot* spawned_shot = nullptr;
    oa::kingdoms::KingdomsUnit* spawned_unit = nullptr;
    oa::kingdoms::KingdomsWeaponSlot* spawned_slot = nullptr;
    uint8_t hits_byte = 0;
    int32_t blocks = 1;
    int plot_calls = 0;
    int release_count = 0;
    oa::kingdoms::KingdomsShot* wide_shot = nullptr;
    bool visit_wide_unit = false;
    uint16_t sound = 0;
    int32_t sound_class = 0;
    int32_t channel = 0;
    terrain::CellPoint sound_position{};
    int start_count = 0;
    int step_count = 0;
    int spread_calls = 0;
    int burst_count = 0;
    SpreadBurst burst{};
    int take_count = 0;
};

World& from(void* context) {
    return *static_cast<World*>(context);
}

void on_fire_armed(void* context, oa::kingdoms::KingdomsUnit& unit) {
    auto& world = from(context);
    ++world.fire_armed_count;
    world.armed_unit = &unit;
    world.armed_seed = world.draw_state;
}

int32_t on_level(void* context, const oa::kingdoms::KingdomsUnit& unit) {
    World& world = from(context);
    world.level_unit = &unit;
    world.roll_calls.push_back({RollAction::level, world.random_state});
    return world.level;
}

void on_script(
    void* context,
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
    World& world = from(context);
    ++world.script_count;
    world.seed_at_script = world.random_state;
    world.script_ref = script;
    world.script_name = name;
    world.script_args[0] = a;
    world.script_args[1] = b;
    world.script_args[2] = c;
    world.script_args[3] = d;
    world.script_args[4] = e;
    world.script_args[5] = f;
    world.script_args[6] = g;
}

void on_after(void* context, oa::kingdoms::KingdomsUnit& unit, int32_t slot_index) {
    World& world = from(context);
    OA_CHECK(world.script_count == 1);
    ++world.after_count;
    world.after_unit = &unit;
    world.after_slot = slot_index;
}

int32_t on_damage(
    void* context,
    const oa::kingdoms::KingdomsWeapon& weapon,
    const oa::kingdoms::KingdomsUnit& unit
) {
    auto& world = from(context);
    world.damage_weapon = &weapon;
    world.damage_unit = &unit;
    world.seed_at_damage = world.random_state;
    return world.damage_value;
}

void on_hit(
    void* context,
    oa::kingdoms::KingdomsUnit* owner,
    oa::kingdoms::KingdomsUnit& victim,
    int32_t damage,
    int32_t kind,
    int32_t heading
) {
    World& world = from(context);
    ++world.hit_count;
    world.hit_owner = owner;
    world.hit_victim = &victim;
    world.roll_calls.push_back({RollAction::hit, world.random_state});
    world.hit_owner_null = owner == nullptr;
    world.hit_damage = damage;
    world.hit_kind = kind;
    world.hit_heading = heading;
}

void on_smoke(void* context, int32_t* live, int32_t kind) {
    auto& world = from(context);
    ++world.smoke_count;
    world.smoke_kind = kind;
    std::memcpy(world.smoke_position, live, sizeof world.smoke_position);
}

void on_emit_at(void* context, const int32_t* position, int32_t kind, int32_t extra) {
    from(context).spread_trace.push_back(spread_calls_picture);
    EmitAt row;
    row.x = position[0];
    row.y = position[1];
    row.z = position[2];
    row.kind = kind;
    row.extra = extra;
    from(context).emits.push_back(row);
    from(context).roll_calls.push_back({RollAction::emit, from(context).random_state});
}

void on_spawn(
    void* context,
    oa_ref32 behavior,
    oa::kingdoms::KingdomsShot& shot,
    oa::kingdoms::KingdomsUnit& unit,
    oa::kingdoms::KingdomsWeaponSlot& slot
) {
    World& world = from(context);
    ++world.spawn_count;
    world.spawn_behavior = behavior;
    world.spawned_shot = &shot;
    world.spawned_unit = &unit;
    world.spawned_slot = &slot;
}

int32_t on_hits(void* context, oa_ref32) {
    return from(context).hits_byte;
}

int32_t on_blocks(void* context, const oa::kingdoms::KingdomsUnit&, const int32_t*) {
    return from(context).blocks;
}

const MapPlot* on_plot(void* context, const int32_t*) {
    World& world = from(context);
    ++world.plot_calls;
    world.flight_calls.push_back({FlightAction::impact});
    if (world.shrink_steps && !world.weapons.empty())
        world.weapons[1].velocity_divisor = 0;
    if (world.off_map)
        return nullptr;
    return &world.plot;
}

void on_release(void* context, oa::kingdoms::KingdomsShot& shot) {
    from(context).flight_calls.push_back({FlightAction::release, &shot});
    ++from(context).release_count;
    from(context).roll_calls.push_back({RollAction::release, from(context).random_state});
}

void on_sound(void* context, uint16_t sound, int32_t channel, const terrain::CellPoint& pos) {
    auto& world = from(static_cast<ShotEnv*>(context)->calls.context);
    world.roll_calls.push_back({RollAction::sound, world.random_state});
    world.sound = sound;
    world.channel = channel;
    world.sound_position = pos;
}

void on_class_sound(
    void* context,
    int32_t sound_class,
    const char* body,
    int32_t channel,
    const terrain::CellPoint& pos
) {
    auto& world = from(static_cast<ShotEnv*>(context)->calls.context);
    OA_CHECK(body == world.defs[1].body_type);
    world.roll_calls.push_back({RollAction::class_sound, world.random_state});
    world.sound_class = sound_class;
    world.channel = channel;
    world.sound_position = pos;
}

void on_wide(
    const terrain::ImpactHooks& hooks, oa::kingdoms::KingdomsShot& shot, terrain::ImpactScore score
) {
    auto& env = *static_cast<ShotEnv*>(hooks.context);
    auto& world = from(env.calls.context);
    OA_CHECK(&world.env == &env);
    world.wide_shot = &shot;
    OA_CHECK(score != nullptr);
    if (!world.visit_wide_unit) {
        world.roll_calls.push_back({RollAction::wide, world.random_state});
        return;
    }
    // The area contains just the one air unit. Give it the score and hooks
    // received from the map, including the match that owns this shot.
    terrain::sim_attribute_impact_value(
        shot, world.units[1], &world.game->players[shot.owner_byte], score, hooks
    );
}

void on_start(void* context, uint8_t* state, oa_ref32 art, int32_t frame) {
    from(context).flight_calls.push_back({FlightAction::start, nullptr, state, art, frame});
    ++from(context).start_count;
}

void on_step_art(void* context, uint8_t* state) {
    from(context).flight_calls.push_back({FlightAction::step, nullptr, state});
    ++from(context).step_count;
}

int32_t* on_spread(void* context, int32_t out[3], oa_ref32 piece, oa_ref32 subject) {
    World& world = from(context);
    ++world.spread_calls;
    world.spread_piece = piece;
    world.spread_subject = subject;
    world.spread_trace.push_back(spread_calls_position);
    out[0] = world.spread_xyz[0];
    out[1] = world.spread_xyz[1];
    out[2] = world.spread_xyz[2];
    return world.spread_return != nullptr ? world.spread_return : out;
}

void on_burst(void* context, const SpreadBurst& burst) {
    World& world = from(context);
    ++world.burst_count;
    world.seed_at_burst = world.draw_state;
    world.spread_trace.push_back(spread_calls_burst);
    world.burst = burst;
}

void on_take(
    void* context,
    oa::kingdoms::KingdomsUnit& unit,
    oa::kingdoms::KingdomsPlayer& seat,
    int32_t mode
) {
    World& world = from(context);
    world.take_unit = &unit;
    world.take_seat = &seat;
    world.take_mode = mode;
    world.roll_calls.push_back({RollAction::take, world.random_state});
    ++from(context).take_count;
}

void bind(World& world) {
    world.units.resize(2);
    world.defs.resize(2);
    world.weapons.resize(2);
    world.features.resize(2);
    world.env.units = UnitWindow{world.units.data(), world.units.data() + 1};
    world.env.weapons = WeaponTable{world.weapons.data(), 2};
    world.env.definitions = DefTable{world.defs.data(), 2};
    world.env.pool = &world.pool;
    world.env.game = world.game.get();
    world.env.features = world.features.data();
    world.env.random_state = &world.random_state;
    world.env.draw_state = &world.draw_state;
    world.env.damage_scale = &world.damage_scale;
    world.env.calls.context = &world;
    world.env.calls.fire_armed = on_fire_armed;
    world.env.calls.experience_scale = walk::unit_strength_scale;
    world.env.calls.veteran_level = on_level;
    world.env.calls.run_script = on_script;
    world.env.calls.after_fire = on_after;
    world.env.calls.weapon_damage = on_damage;
    world.env.calls.submit_hit = on_hit;
    world.env.calls.emit_smoke = on_smoke;
    world.env.calls.emit_at = on_emit_at;
    world.env.calls.on_spawn = on_spawn;
    world.env.calls.hits_unit = on_hits;
    world.env.calls.point_inside_unit = on_blocks;
    world.env.calls.plot_at = on_plot;
    world.env.calls.release_shot = on_release;
    world.env.effects.play_sound = on_sound;
    world.env.effects.play_class = on_class_sound;
    world.env.effects.scatter_wide = on_wide;
    world.env.calls.start_art = on_start;
    world.env.calls.step_art = on_step_art;
    world.env.calls.spread_position = on_spread;
    world.env.calls.emit_burst = on_burst;
    world.env.calls.take_mind = on_take;
    world.game->feature_def_count = 2;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    world.units[1].motion = 1;
    world.units[1].def = 1;
    world.units[1].seat_byte = 2;
}

enum DirtyBuffer : int8_t { dirty_shot, dirty_unit };

struct DirtyCase {
    oa::test::Ref shot_ptr{};
    int32_t second{};
    int32_t third{};
    oa::test::Ref shot_owner{};
    uint32_t shot_flags{};
    uint32_t unit_bits{};
    /// Index into dirty_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& dirty_cases = reference_file.cases<DirtyCase, 7>("dirty");
inline const auto& dirty_changes = reference_file.changes<6>("dirty");

enum PointBuffer : int8_t { point_unit, point_goal, point_weapon };

struct PointCase {
    oa::test::Ref unit_ptr{};
    oa::test::Ref goal_ptr{};
    oa::test::Ref weapon_ptr{};
    int32_t unit_x{};
    int32_t unit_z{};
    int32_t goal_x{};
    int32_t goal_y{};
    int32_t goal_z{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint8_t result{};
};

inline const auto& point_cases = reference_file.cases<PointCase, 7>("point");

enum DropPointBuffer : int8_t { drop_point_unit, drop_point_goal, drop_point_weapon };

struct DropPointCase {
    oa::test::Ref unit_ptr{};
    oa::test::Ref goal_ptr{};
    oa::test::Ref weapon_ptr{};
    int32_t unit_x{};
    int32_t unit_z{};
    int32_t goal_x{};
    int32_t goal_y{};
    int32_t goal_z{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint8_t result{};
};

inline const auto& drop_point_cases = reference_file.cases<DropPointCase, 7>("drop_point");

enum AimedBuffer : int8_t { aimed_unit, aimed_goal, aimed_weapon };

struct AimedCase {
    oa::test::Ref unit_ptr{};
    oa::test::Ref goal_ptr{};
    oa::test::Ref weapon_ptr{};
    int32_t unit_x{};
    int32_t unit_z{};
    int32_t goal_x{};
    int32_t goal_y{};
    int32_t goal_z{};
    uint32_t goal_flags{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint8_t result{};
};

inline const auto& aimed_cases = reference_file.cases<AimedCase, 13>("aimed");

enum DropAimedBuffer : int8_t { drop_aimed_unit, drop_aimed_goal, drop_aimed_weapon };

struct DropAimedCase {
    oa::test::Ref unit_ptr{};
    oa::test::Ref goal_ptr{};
    oa::test::Ref weapon_ptr{};
    int32_t unit_x{};
    int32_t unit_z{};
    int32_t goal_x{};
    int32_t goal_y{};
    int32_t goal_z{};
    uint32_t goal_flags{};
    int32_t weapon_reach{};
    uint32_t weapon_flags{};
    uint8_t result{};
};

inline const auto& drop_aimed_cases = reference_file.cases<DropAimedCase, 13>("drop_aimed");

enum CooldownBuffer : int8_t { cooldown_unit, cooldown_piece, cooldown_game };

struct CooldownCase {
    oa::test::Ref unit_ptr{};
    oa::test::Ref piece_ptr{};
    uint32_t unused{};
    uint32_t unit_flags{};
    uint32_t piece_gate{};
    uint32_t piece_wake{};
    uint32_t game_tick{};
    oa::test::Ref match{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into cooldown_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cooldown_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CooldownCalled : uint8_t { cooldown_calls_armed };

inline const auto& cooldown_cases = reference_file.cases<CooldownCase, 3>("cooldown");
inline const auto& cooldown_changes = reference_file.changes<6>("cooldown");
inline const auto& cooldown_calls = reference_file.calls<CooldownCalled, 1, 2>("cooldown");

enum TokensBuffer : int8_t { tokens_labels, tokens_text, tokens_config, tokens_output };

struct TokensCase {
    oa::test::Ref labels_ptr{};
    oa::test::Ref labels_words[6]{};
    int32_t labels_count{};
    oa::test::Ref config_result{};
    uint8_t output_flag{};
    oa::test::Ref settings{};
    /// Index into tokens_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& tokens_cases = reference_file.cases<TokensCase, 4>("tokens");
inline const auto& tokens_changes = reference_file.changes<4>("tokens");

enum VeteranBuffer : int8_t { veteran_veteran, veteran_target, veteran_first, veteran_second };

struct VeteranCase {
    oa::test::Ref veteran_ptr{};
    oa::test::Ref target_ptr{};
    int32_t count{};
    oa::test::Ref veteran_definition{};
    /// Bit pattern.
    uint32_t veteran_experience{};
    oa::test::Ref target_definition{};
    uint32_t first_health{};
    /// Bit pattern.
    uint32_t first_time{};
    uint32_t second_health{};
    /// Bit pattern.
    uint32_t second_time{};
    int32_t result{};
};

inline const auto& veteran_cases = reference_file.cases<VeteranCase, 10>("veteran");

enum SmokeBuffer : int8_t { smoke_shot, smoke_weapon, smoke_game };

struct SmokeCase {
    oa::test::Ref shot_ptr{};
    oa::test::Ref shot_weapon{};
    int32_t shot_xyz[3]{};
    uint32_t shot_due{};
    uint32_t weapon_flags{};
    int32_t weapon_delay{};
    uint32_t game_tick{};
    oa::test::Ref match{};
    /// Index into smoke_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into smoke_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SmokeCalled : uint8_t { smoke_calls_puff };

inline const auto& smoke_cases = reference_file.cases<SmokeCase, 7>("smoke");
inline const auto& smoke_changes = reference_file.changes<7>("smoke");
inline const auto& smoke_calls = reference_file.calls<SmokeCalled, 2, 4>("smoke");

enum ScatterBuffer : int8_t {
    scatter_shot,
    scatter_victim,
    scatter_weapon,
    scatter_config,
    scatter_options,
    scatter_thread
};

struct ScatterCase {
    oa::test::Ref shot_ptr{};
    oa::test::Ref victim_ptr{};
    /// Bit pattern.
    uint32_t scale{};
    oa::test::Ref shot_weapon{};
    int32_t shot_x{};
    /// Bit pattern.
    uint32_t victim_armor{};
    uint32_t weapon_flags{};
    oa::test::Ref config_scale{};
    uint8_t options_double_hit{};
    uint8_t options_half_hit{};
    uint32_t thread_seed{};
    oa::test::Ref settings{};
    uint8_t enabled{};
    int32_t result{};
    bool enabled_written{};
    uint8_t enabled_after{};
    /// Index into scatter_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scatter_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScatterCalled : uint8_t {
    scatter_calls_damage,
    scatter_calls_random_state,
    scatter_calls_hit
};

inline const auto& scatter_cases = reference_file.cases<ScatterCase, 11>("scatter");
inline const auto& scatter_changes = reference_file.changes<33>("scatter");
inline const auto& scatter_calls = reference_file.calls<ScatterCalled, 5, 33>("scatter");

namespace combat = oa::kingdoms::sim::combat;

template <typename Record, typename Row, typename Change>
Record
with_changes(Record initial, const Row& row, const Change* changes, int buffer, uint32_t base = 0) {
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        const auto offset = change.offset - base;
        OA_CHECK(change.buffer == buffer && offset < sizeof(initial));
        if (change.buffer == buffer && offset < sizeof(initial))
            reinterpret_cast<unsigned char*>(&initial)[offset] = change.value;
    }
    return initial;
}

void check_mark() {
    oa::kingdoms::KingdomsUnit only{};
    OA_CHECK(combat::unit_from({&only, nullptr}, 1) == nullptr);
    OA_CHECK(combat::unit_from({&only, &only}, 2) == nullptr);
    OA_CHECK(combat::unit_from({&only, &only}, 1) == &only);

    for (const auto& row : dirty_cases) {
        World world;
        bind(world);
        oa::kingdoms::KingdomsShot shot{};
        const bool owned = row.shot_owner.buffer == dirty_unit;
        shot.owner = owned ? 2u : 0u;
        shot.flags = row.shot_flags;
        auto& owner = world.units[1];
        owner.dirty_bits = row.unit_bits;
        const auto expected = with_changes(owner, row, dirty_changes, dirty_unit);
        OA_CHECK(
            combat::sim_mark_weapon_bits(shot, row.second, row.third, world.env) ==
            (owned ? &owner : nullptr)
        );
        OA_CHECK(std::memcmp(&expected, &owner, sizeof owner) == 0);
    }
}

void check_range() {
    oa::kingdoms::KingdomsUnit unit{};
    oa::kingdoms::KingdomsWeapon weapon{};
    auto points = [&](const auto& cases, auto check) {
        for (const auto& row : cases) {
            unit.pos_x = row.unit_x;
            unit.pos_z = row.unit_z;
            const int32_t point[] = {row.goal_x, row.goal_y, row.goal_z};
            weapon.range = row.weapon_reach;
            weapon.flags = row.weapon_flags;
            OA_CHECK(check(unit, point, weapon) == row.result);
        }
    };
    auto targets = [&](const auto& cases, auto check) {
        for (const auto& row : cases) {
            unit.pos_x = row.unit_x;
            unit.pos_z = row.unit_z;
            oa::kingdoms::KingdomsUnit target{};
            target.pos_x = row.goal_x;
            target.pos_y = row.goal_y;
            target.pos_z = row.goal_z;
            target.flags = row.goal_flags;
            weapon.range = row.weapon_reach;
            weapon.flags = row.weapon_flags;
            OA_CHECK(check(unit, target, weapon) == row.result);
        }
    };
    points(point_cases, combat::sim_point_in_weapon_range);
    points(drop_point_cases, combat::sim_forward_point_range);
    targets(aimed_cases, combat::sim_target_in_weapon_range);
    targets(drop_aimed_cases, combat::sim_forward_target_range);
}

void check_arm_and_labels() {
    for (const auto& row : cooldown_cases) {
        World world;
        bind(world);
        world.draw_state = row.seed;
        world.units[1].flags = row.unit_flags;
        world.game->sim_tick = row.game_tick;
        oa::kingdoms::sim::orders::OrderPiece piece{};
        piece.pieces = row.piece_gate;
        piece.wake_tick = row.piece_wake;
        const auto expected = with_changes(piece, row, cooldown_changes, cooldown_piece);
        OA_CHECK(
            combat::sim_order_weapon_wait(world.units[1], piece, row.unused, world.env) ==
            row.result
        );
        OA_CHECK(std::memcmp(&piece, &expected, sizeof piece) == 0);
        OA_CHECK(world.draw_state == row.seed_after);
        OA_CHECK(world.fire_armed_count == row.call_count);
        if (row.call_count) {
            const auto& call = cooldown_calls[row.first_call];
            OA_CHECK(
                call.called == cooldown_calls_armed && call.arguments[0].buffer == cooldown_unit
            );
            OA_CHECK(world.armed_unit == &world.units[1] && world.armed_seed == row.seed);
        }
    }
    for (const auto& row : tokens_cases) {
        constexpr char text[][16] = {"command", "fire", "joy", "frozen", "bluefire", "reloadtime"};
        EffectLabels labels{};
        labels.count = row.labels_count;
        for (std::size_t i = 0; i < std::size(row.labels_words); ++i) {
            const auto word = row.labels_words[i];
            if (word.buffer == tokens_text)
                labels.entry[i] = text[static_cast<std::size_t>(word.offset) / sizeof text[0]];
        }
        uint8_t flag = row.output_flag;
        combat::sim_command_bluefire_reload(labels, flag);
        OA_CHECK(flag == with_changes(row.output_flag, row, tokens_changes, tokens_output, 4));
    }
}

namespace levels {
enum VeteranBuffer : int8_t { veteran_veteran, veteran_target, veteran_first, veteran_second };

struct VeteranCase {
    oa::test::Ref veteran_ptr{};
    oa::test::Ref target_ptr{};
    int32_t count{};
    oa::test::Ref veteran_definition{};
    /// Bit pattern.
    uint32_t veteran_experience{};
    int32_t veteran_xp{};
    oa::test::Ref target_definition{};
    uint32_t first_health{};
    /// Bit pattern.
    uint32_t first_time{};
    int32_t first_step{};
    uint32_t second_health{};
    /// Bit pattern.
    uint32_t second_time{};
    int32_t result{};
};

inline const auto& veteran_cases = reference_file.cases<VeteranCase, 2>("levels_veteran");

} // namespace levels

void check_spread_trace() {
    for (const auto& row : spread_cases) {
        World world;
        bind(world);
        SpreadSource source{};
        source.piece = row.source_piece;
        world.draw_state = row.seed;
        world.env.spread_extra = row.extra_show;
        int32_t position[] = {row.position_xyz[0], row.position_xyz[1], row.position_xyz[2]};
        world.spread_return = position;
        combat::cob_emit_piece_burst(source, row.subject, row.marks, world.env);
        OA_CHECK(world.draw_state == (row.seed_written ? row.seed_after : row.seed));
        OA_CHECK(world.spread_trace.size() == row.call_count);
        std::size_t picture = 0;
        for (uint32_t i = 0; i < row.call_count && i < world.spread_trace.size(); ++i) {
            const auto& call = spread_calls[row.first_call + i];
            OA_CHECK(world.spread_trace[i] == call.called);
            if (call.called == spread_calls_position) {
                OA_CHECK(
                    world.spread_piece == call.arguments[1].offset &&
                    world.spread_subject == call.arguments[2].offset
                );
            } else if (call.called == spread_calls_picture) {
                OA_CHECK(picture < world.emits.size());
                if (picture >= world.emits.size())
                    break;
                const auto& emit = world.emits[picture++];
                OA_CHECK(
                    emit.kind == call.arguments[1].offset &&
                    emit.extra == static_cast<int32_t>(call.arguments[2].offset)
                );
                OA_CHECK(emit.x == 4 && emit.y == 5 && emit.z == 6);
            } else {
                const auto& burst = world.burst;
                OA_CHECK(burst.source == 42u && burst.subject == 7u && burst.reach == 900);
                OA_CHECK(burst.zero_a == 0 && burst.zero_b == 0 && burst.zero_c == 0);
                OA_CHECK(
                    burst.along == 53248 && burst.across == 147456 && burst.vertical == -53248
                );
                OA_CHECK(burst.primary == (row.marks == 0 ? 0 : 1));
                OA_CHECK(burst.marks == (row.marks == 0 ? 0u : 111u));
                OA_CHECK(world.seed_at_burst == row.seed_after);
            }
        }
    }
}

void check_smoke() {
    for (const auto& row : smoke_cases) {
        World world;
        bind(world);
        world.game->sim_tick = row.game_tick;
        world.weapons[1].flags = row.weapon_flags;
        world.weapons[1].smoke_delay = row.weapon_delay;
        oa::kingdoms::KingdomsShot shot{};
        shot.weapon = 1;
        shot.live_x = row.shot_xyz[0];
        shot.live_y = row.shot_xyz[1];
        shot.live_z = row.shot_xyz[2];
        shot.smoke_due = static_cast<int32_t>(row.shot_due);
        const auto expected = with_changes(shot, row, smoke_changes, smoke_shot);
        combat::sim_pulse_weapon_effect(shot, world.env);
        OA_CHECK(std::memcmp(&shot, &expected, sizeof shot) == 0);
        OA_CHECK(world.smoke_count == row.call_count);
        if (row.call_count) {
            const auto& call = smoke_calls[row.first_call];
            OA_CHECK(call.called == smoke_calls_puff && call.arguments[0].buffer == smoke_shot);
            OA_CHECK(call.arguments[0].offset == offsetof(oa::kingdoms::KingdomsShot, live_x));
            OA_CHECK(world.smoke_kind == call.arguments[1].offset);
            OA_CHECK(std::memcmp(world.smoke_position, row.shot_xyz, sizeof row.shot_xyz) == 0);
        }
    }
}

void check_scatter() {
    for (const auto& row : scatter_cases) {
        World world;
        bind(world);
        auto& victim = world.units[1];
        victim.armor_work = std::bit_cast<float>(row.victim_armor);
        world.env.damage_scatter = row.enabled;
        world.damage_scale.doubled = row.options_double_hit;
        world.damage_scale.halved = row.options_half_hit;
        world.random_state = row.thread_seed;
        world.weapons[1].flags = row.weapon_flags;
        oa::kingdoms::KingdomsShot shot{};
        shot.weapon = 1;
        shot.live_x = row.shot_x;
        OA_CHECK(row.call_count == 3);
        const auto* calls = scatter_calls + row.first_call;
        OA_CHECK(
            calls[0].called == scatter_calls_damage &&
            calls[1].called == scatter_calls_random_state && calls[2].called == scatter_calls_hit
        );
        world.damage_value = static_cast<int32_t>(calls[0].result.offset);
        const auto before = shot;
        const auto unit = victim;
        OA_CHECK(
            combat::sim_scatter_weapon_damage(
                shot, victim, std::bit_cast<float>(row.scale), world.env
            ) == row.result
        );
        OA_CHECK(
            std::memcmp(&shot, &before, sizeof shot) == 0 &&
            std::memcmp(&victim, &unit, sizeof victim) == 0
        );
        OA_CHECK(world.damage_weapon == &world.weapons[1] && world.damage_unit == &victim);
        OA_CHECK(world.seed_at_damage == row.thread_seed);
        OA_CHECK(
            world.random_state ==
            with_changes(row.thread_seed, row, scatter_changes, scatter_thread, 20)
        );
        OA_CHECK(
            world.roll_calls.size() == 1 &&
            world.roll_calls.front().random_state == world.random_state
        );
        const auto& args = calls[2].arguments;
        OA_CHECK(world.hit_count == 1 && world.hit_owner == nullptr && world.hit_victim == &victim);
        OA_CHECK(world.hit_damage == static_cast<int32_t>(args[2].offset));
        OA_CHECK(
            world.hit_kind == args[3].offset &&
            world.hit_heading == static_cast<uint16_t>(args[4].offset)
        );
    }
}

enum ClaimSlotBuffer : int8_t { claim_slot_shots };

struct ClaimSlotCase {
    int32_t shots_x{};
    uint32_t shots_target{};
    uint32_t shots_effect{};
    uint32_t shots_a{};
    uint32_t shots_b{};
    uint32_t shots_c{};
    uint8_t shots_cleared[4]{};
    uint32_t shots_flags{};
    uint32_t shots_last{};
    int32_t count{};
    oa::test::Ref pool{};
    oa::test::Ref result{};
    bool count_written{};
    int32_t count_after{};
    /// Index into claim_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& claim_slot_cases = reference_file.cases<ClaimSlotCase, 3>("claim_slot");
inline const auto& claim_slot_changes = reference_file.changes<11>("claim_slot");

enum EmptyPoolBuffer : int8_t { empty_pool_shots };

struct EmptyPoolCase {
    uint32_t shots_first{};
    uint32_t shots_middle{};
    uint32_t shots_last{};
    int32_t count{};
    oa::test::Ref pool{};
    bool count_written{};
    int32_t count_after{};
    /// Index into empty_pool_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into empty_pool_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EmptyPoolCalled : uint8_t { empty_pool_calls_allocate };

inline const auto& empty_pool_cases = reference_file.cases<EmptyPoolCase, 1>("empty_pool");
inline const auto& empty_pool_changes = reference_file.changes<3>("empty_pool");
inline const auto& empty_pool_calls = reference_file.calls<EmptyPoolCalled, 2, 1>("empty_pool");

enum CloseGapsBuffer : int8_t { close_gaps_game, close_gaps_shots };

struct CloseGapsCase {
    oa::test::Ref game_focus{};
    uint32_t game_focus_word{};
    uint32_t shots_first{};
    uint32_t shots_second{};
    int32_t shots_source{};
    int32_t shots_destination{};
    oa::test::Ref shots_link{};
    oa::test::Ref match{};
    int32_t count{};
    oa::test::Ref pool{};
    bool count_written{};
    int32_t count_after{};
    /// Index into close_gaps_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& close_gaps_cases = reference_file.cases<CloseGapsCase, 2>("close_gaps");
inline const auto& close_gaps_changes = reference_file.changes<14>("close_gaps");

enum AttachSlotsBuffer : int8_t {
    attach_slots_unit,
    attach_slots_def,
    attach_slots_weapon,
    attach_slots_slow
};

struct AttachSlotsCase {
    oa::test::Ref actor{};
    uint32_t unit_script{};
    oa::test::Ref unit_def{};
    oa::test::Ref unit_first{};
    oa::test::Ref unit_middle{};
    oa::test::Ref unit_last{};
    uint32_t unit_old_a{};
    uint32_t unit_old_b{};
    uint32_t unit_old_c{};
    uint16_t unit_a{};
    uint16_t unit_b{};
    uint16_t unit_c{};
    uint16_t unit_first_flags{};
    uint16_t unit_middle_flags{};
    uint16_t unit_last_flags{};
    oa::test::Ref def_a{};
    oa::test::Ref def_b{};
    oa::test::Ref def_c{};
    uint32_t def_first{};
    uint32_t def_second{};
    uint16_t weapon_time{};
    uint16_t slow_time{};
    /// Index into attach_slots_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into attach_slots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AttachSlotsCalled : uint8_t { attach_slots_calls_script };

inline const auto& attach_slots_cases = reference_file.cases<AttachSlotsCase, 2>("attach_slots");
inline const auto& attach_slots_changes = reference_file.changes<21>("attach_slots");
inline const auto& attach_slots_calls =
    reference_file.calls<AttachSlotsCalled, 9, 2>("attach_slots");

enum FireSlotBuffer : int8_t {
    fire_slot_unit,
    fire_slot_slot,
    fire_slot_def,
    fire_slot_weapon,
    fire_slot_thread
};

struct FireSlotCase {
    oa::test::Ref actor{};
    oa::test::Ref which{};
    uint32_t unit_script{};
    oa::test::Ref unit_def{};
    uint32_t unit_flags{};
    uint32_t unit_dirty{};
    uint16_t slot_flags{};
    oa::test::Ref slot_weapon{};
    uint16_t slot_reload{};
    uint32_t def_traits{};
    uint16_t weapon_time{};
    uint32_t weapon_flags{};
    uint32_t thread_seed{};
    /// Index into fire_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fire_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FireSlotCalled : uint8_t {
    fire_slot_calls_state,
    fire_slot_calls_script,
    fire_slot_calls_after
};

inline const auto& fire_slot_cases = reference_file.cases<FireSlotCase, 5>("fire_slot");
inline const auto& fire_slot_changes = reference_file.changes<28>("fire_slot");
inline const auto& fire_slot_calls = reference_file.calls<FireSlotCalled, 9, 15>("fire_slot");

enum SpawnSlotBuffer : int8_t {
    spawn_slot_game,
    spawn_slot_units,
    spawn_slot_behavior,
    spawn_slot_methods,
    spawn_slot_weapon,
    spawn_slot_notice,
    spawn_slot_shot
};

struct SpawnSlotCase {
    oa::test::Ref action{};
    oa::test::Ref actor{};
    oa::test::Ref message{};
    oa::test::Ref game_begin{};
    uint32_t game_base{};
    oa::test::Ref game_end{};
    uint32_t game_tick{};
    uint8_t units_seat{};
    oa::test::Ref units_weapon{};
    uint32_t units_weapon_word{};
    uint16_t units_flags{};
    uint32_t units_target_flags{};
    uint16_t units_aim_a{};
    uint16_t units_aim_b{};
    oa::test::Ref behavior_table{};
    uint16_t weapon_burst{};
    int16_t notice_x{};
    int16_t notice_y{};
    int16_t notice_z{};
    uint8_t notice_a{};
    uint8_t notice_b{};
    uint16_t notice_target{};
    uint8_t notice_index{};
    uint32_t shot_flags{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into spawn_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spawn_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SpawnSlotCalled : uint8_t { spawn_slot_calls_claim, spawn_slot_calls_place };

inline const auto& spawn_slot_cases = reference_file.cases<SpawnSlotCase, 3>("spawn_slot");
inline const auto& spawn_slot_changes = reference_file.changes<36>("spawn_slot");
inline const auto& spawn_slot_calls = reference_file.calls<SpawnSlotCalled, 4, 5>("spawn_slot");

enum NoticeSlotBuffer : int8_t {
    notice_slot_game,
    notice_slot_units,
    notice_slot_def,
    notice_slot_weapon,
    notice_slot_notice
};

struct NoticeSlotCase {
    uint32_t unused{};
    oa::test::Ref message{};
    oa::test::Ref game_begin{};
    uint32_t game_base{};
    oa::test::Ref game_end{};
    uint32_t game_tick{};
    oa::test::Ref units_base_def{};
    uint32_t units_base_flags{};
    oa::test::Ref units_other_def{};
    uint32_t units_other_flags{};
    oa::test::Ref def_second{};
    uint32_t weapon_behavior{};
    uint16_t notice_shooter{};
    uint8_t notice_index{};
    oa::test::Ref match{};
    /// Index into notice_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NoticeSlotCalled : uint8_t { notice_slot_calls_spawn };

inline const auto& notice_slot_cases = reference_file.cases<NoticeSlotCase, 5>("notice_slot");
inline const auto& notice_slot_calls = reference_file.calls<NoticeSlotCalled, 3, 1>("notice_slot");

// Apply the recorded edits to a copy so that stray writes also fail the check.
template <typename Record, typename Change>
void apply_slot_change(Record& expected, const Change& change, uint32_t start = 0) {
    const uint32_t offset = change.offset - start;
    OA_CHECK(offset < sizeof(expected));
    if (offset < sizeof(expected))
        reinterpret_cast<unsigned char*>(&expected)[offset] = change.value;
}

/// Applies a change to the byte it names in a pool's records.
template <class Change>
void apply_slot_change(combat::ShotArray& expected, const Change& change) {
    const auto bytes = std::as_writable_bytes(std::span{expected});
    OA_CHECK(change.offset < bytes.size());
    if (change.offset < bytes.size())
        bytes[change.offset] = static_cast<std::byte>(change.value);
}

/// Compares two pools' records byte by byte.
bool same_shots(const combat::ShotArray& a, const combat::ShotArray& b) {
    return a.size() == b.size() &&
           std::memcmp(a.data(), b.data(), a.size() * sizeof(KingdomsShot)) == 0;
}

// A larger pool (weapons.projectile-pool) hands out every record it holds.
void check_larger_pool() {
    std::array<KingdomsShot, 301> room{};
    ShotPool pool{};
    pool.shots.larger = room;
    pool.count = 300;
    OA_CHECK(oa::kingdoms::sim::combat::sim_claim_shot(pool) == &pool.shots[300]);
    OA_CHECK(oa::kingdoms::sim::combat::sim_claim_shot(pool) == nullptr);
}

void check_claim_and_clear() {
    check_larger_pool();
    OA_CHECK(ShotPool::capacity == 300);
    for (const auto& row : claim_slot_cases) {
        ShotPool pool{};
        pool.count = row.count;
        auto& first = pool.shots[0];
        first.live_x = row.shots_x;
        first.target = row.shots_target;
        first.effect = row.shots_effect;
        first.object_a = row.shots_a;
        first.object_b = row.shots_b;
        first.object_c = row.shots_c;
        first.model = std::bit_cast<uint32_t>(row.shots_cleared);
        first.flags = row.shots_flags;
        pool.shots[299].flags = row.shots_last;
        auto expected = pool;
        for (uint32_t i = 0; i < row.change_count; ++i)
            apply_slot_change(expected.shots, claim_slot_changes[row.first_change + i]);

        const auto* shot = oa::kingdoms::sim::combat::sim_claim_shot(pool);
        if (row.result.buffer == claim_slot_shots) {
            const auto index = static_cast<std::size_t>(row.result.offset) / sizeof(*shot);
            OA_CHECK(shot == &pool.shots[index]);
        } else {
            OA_CHECK(shot == nullptr);
        }
        OA_CHECK(pool.count == (row.count_written ? row.count_after : row.count));
        OA_CHECK(same_shots(pool.shots, expected.shots));
    }
    for (const auto& row : empty_pool_cases) {
        ShotPool pool{};
        pool.count = row.count;
        pool.shots[0].weapon = row.shots_first;
        pool.shots[150].weapon = row.shots_middle;
        pool.shots[299].flags = row.shots_last;
        auto expected = pool;
        for (uint32_t i = 0; i < row.change_count; ++i)
            apply_slot_change(expected.shots, empty_pool_changes[row.first_change + i]);

        oa::kingdoms::sim::combat::sim_alloc_weapon_array(pool);
        const auto& allocation = empty_pool_calls[row.first_call];
        OA_CHECK(
            static_cast<int64_t>(pool.shots.size() * sizeof(KingdomsShot)) ==
            allocation.arguments[1].offset
        );
        OA_CHECK(pool.count == row.count_after);
        OA_CHECK(same_shots(pool.shots, expected.shots));
    }
}

enum RetireShotBuffer : int8_t {
    retire_shot_game,
    retire_shot_shots,
    retire_shot_spell,
    retire_shot_objects
};

struct RetireShotCase {
    const char* name{};
    oa::test::Ref subject{};
    oa::test::Ref game_focus{};
    uint32_t game_x{};
    int32_t game_y{};
    uint32_t game_z{};
    uint16_t game_hold{};
    oa::test::Ref shots_weapon{};
    int32_t shots_x{};
    int32_t shots_y{};
    int32_t shots_z{};
    oa::test::Ref shots_effect{};
    oa::test::Ref shots_a{};
    oa::test::Ref shots_b{};
    oa::test::Ref shots_c{};
    uint32_t shots_flags{};
    uint16_t spell_hold{};
    oa::test::Ref match{};
    /// Index into retire_shot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into retire_shot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RetireShotCalled : uint8_t {
    retire_shot_calls_attachment,
    retire_shot_calls_effect,
    retire_shot_calls_free_effect
};

inline const auto& retire_shot_cases = reference_file.cases<RetireShotCase, 8>("retire_shot");
inline const auto& retire_shot_changes = reference_file.changes<125>("retire_shot");
inline const auto& retire_shot_calls = reference_file.calls<RetireShotCalled, 2, 15>("retire_shot");

struct Retirement {
    uint32_t next{};
    uint32_t end{};

    void check(RetireShotCalled called, oa_ref32 object, int32_t flag = 0) {
        OA_CHECK(next < end);
        if (next >= end)
            return;
        const auto& call = retire_shot_calls[next++];
        OA_CHECK(call.called == called);
        OA_CHECK(call.arguments[0].buffer == retire_shot_objects);
        OA_CHECK(call.arguments[0].offset == object);
        if (called == retire_shot_calls_attachment)
            OA_CHECK(call.arguments[1].offset == flag);
    }
};

void check_retirement(const RetireShotCase& row, bool use_focus_pointer) {
    World world;
    bind(world);
    auto& pool = world.pool;
    pool.count = 2;
    auto& game = *world.game;
    constexpr auto stride = static_cast<uint32_t>(sizeof(pool.shots[0]));
    game.focus_object = row.game_focus.buffer == retire_shot_shots
                            ? 1 + static_cast<oa_ref32>(row.game_focus.offset) / stride
                            : 0;
    auto* focus = game.focus_object == 0 ? nullptr : &pool.shots[game.focus_object - 1];
    if (use_focus_pointer)
        world.env.focus = &focus;
    game.hold_x = row.game_x;
    game.hold_y = row.game_y;
    game.hold_z = row.game_z;
    game.view_hold = std::bit_cast<int16_t>(row.game_hold);
    world.weapons[1].hold_time = row.spell_hold;
    auto& shot = pool.shots[static_cast<uint32_t>(row.subject.offset) / stride];
    shot.weapon = 1;
    shot.live_x = row.shots_x;
    shot.live_y = row.shots_y;
    shot.live_z = row.shots_z;
    shot.object_a = static_cast<oa_ref32>(row.shots_a.offset);
    shot.object_b = static_cast<oa_ref32>(row.shots_b.offset);
    shot.object_c = static_cast<oa_ref32>(row.shots_c.offset);
    shot.effect = static_cast<oa_ref32>(row.shots_effect.offset);
    shot.flags = row.shots_flags;

    auto expected_game = std::make_unique<oa::kingdoms::KingdomsGame>(game);
    auto expected = pool;
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = retire_shot_changes[row.first_change + i];
        if (change.buffer == retire_shot_game)
            apply_slot_change(*expected_game, change);
        else {
            OA_CHECK(change.buffer == retire_shot_shots);
            apply_slot_change(expected.shots, change);
        }
    }

    Retirement trace{row.first_call, row.first_call + row.call_count};
    auto& calls = world.env.calls;
    calls.context = &trace;
    calls.release_attachment = [](void* context, oa_ref32 object, int32_t flag) {
        static_cast<Retirement*>(context)->check(retire_shot_calls_attachment, object, flag);
    };
    calls.destroy_effect = [](void* context, oa_ref32 effect) {
        auto& record = *static_cast<Retirement*>(context);
        record.check(retire_shot_calls_effect, effect);
        record.check(retire_shot_calls_free_effect, effect);
    };

    oa::kingdoms::sim::combat::render_release_focus_object(shot, world.env);
    OA_CHECK(trace.next == trace.end);
    OA_CHECK(pool.count == expected.count);
    OA_CHECK(same_shots(pool.shots, expected.shots));
    OA_CHECK(std::memcmp(&game, expected_game.get(), sizeof(game)) == 0);
    if (use_focus_pointer) {
        const auto slot = expected_game->focus_object;
        OA_CHECK(focus == (slot == 0 ? nullptr : &pool.shots[slot - 1]));
    }
}

void check_compact() {
    for (const auto& row : close_gaps_cases) {
        World world;
        bind(world);
        auto& shots = world.pool.shots;
        world.pool.count = row.count;
        shots[0].flags = row.shots_first;
        shots[1].flags = row.shots_second;
        shots[2].live_x = row.shots_source;
        shots[3].live_x = row.shots_destination;
        const auto stride = static_cast<uint32_t>(sizeof(shots[0]));
        const auto focus_offset = static_cast<uint32_t>(row.game_focus.offset);
        const auto base = row.game_focus_word - focus_offset;
        auto* focus =
            row.game_focus.buffer == close_gaps_shots ? &shots[focus_offset / stride] : nullptr;
        world.env.focus = &focus;
        world.game->focus_object = row.game_focus_word;
        const auto link_offset = static_cast<uint32_t>(row.shots_link.offset);
        auto expected = world.pool;
        if (row.shots_link.buffer == close_gaps_shots) {
            shots[2].slide_link = 1 + link_offset / stride;
            expected.shots[2].slide_link = base + link_offset;
        }
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = close_gaps_changes[row.first_change + i];
            if (change.buffer == close_gaps_game)
                apply_slot_change(*world.game, change);
            else
                apply_slot_change(expected.shots, change);
        }
        oa::kingdoms::sim::combat::sim_compact_shots(world.env);
        OA_CHECK(world.pool.count == row.count_after);
        const auto final_focus = world.game->focus_object;
        OA_CHECK(focus == (final_focus == 0 ? nullptr : &shots[(final_focus - base) / stride]));
        // A slide link names a shot by its one-based slot in the pool.
        for (auto& shot : expected.shots)
            if (shot.slide_link != 0)
                shot.slide_link = 1 + (shot.slide_link - base) / stride;
        OA_CHECK(same_shots(shots, expected.shots));
    }
}

template <typename Call>
void check_slot_script(const World& world, const Call& call, const char* name) {
    OA_CHECK(world.script_count == 1);
    OA_CHECK(world.script_ref == call.arguments[0].offset);
    OA_CHECK(world.script_name == name);
    for (int i = 0; i < 7; ++i)
        OA_CHECK(world.script_args[i] == call.arguments[i + 2].offset);
}

oa_ref32 attached_weapon(oa::test::Ref ref) {
    if (ref.buffer == attach_slots_weapon)
        return 1;
    if (ref.buffer == attach_slots_slow)
        return 2;
    return 0;
}

void check_attach() {
    for (const auto& row : attach_slots_cases) {
        World world;
        bind(world);
        auto& unit = world.units[1];
        unit.script = row.unit_script;
        unit.node_list = 0x11111111u;
        unit.weapons[0].weapon = attached_weapon(row.unit_first);
        unit.weapons[1].weapon = attached_weapon(row.unit_middle);
        unit.weapons[2].weapon = attached_weapon(row.unit_last);
        unit.weapons[0].flags = row.unit_first_flags;
        unit.weapons[1].flags = row.unit_middle_flags;
        unit.weapons[2].flags = row.unit_last_flags;
        unit.weapons[0].switch_reload = row.unit_a;
        unit.weapons[1].switch_reload = row.unit_b;
        unit.weapons[2].switch_reload = row.unit_c;
        world.defs[1].weapon_1 = attached_weapon(row.def_a);
        world.defs[1].weapon_2 = attached_weapon(row.def_b);
        world.defs[1].weapon_3 = attached_weapon(row.def_c);
        world.weapons.resize(3);
        world.env.weapons = WeaponTable{world.weapons.data(), 3};
        world.weapons[1].reload_time = row.weapon_time;
        world.weapons[2].reload_time = row.slow_time;
        auto expected = unit;
        expected.weapons[0].weapon = row.unit_old_a;
        expected.weapons[1].weapon = row.unit_old_b;
        expected.weapons[2].weapon = row.unit_old_c;
        for (uint32_t i = 0; i < row.change_count; ++i)
            apply_slot_change(expected, attach_slots_changes[row.first_change + i]);
        for (auto& slot : expected.weapons) {
            if (slot.weapon == 0)
                continue;
            OA_CHECK(slot.weapon == row.def_first || slot.weapon == row.def_second);
            slot.weapon = slot.weapon == row.def_first ? 1u : 2u;
        }
        oa::kingdoms::sim::combat::sim_init_weapon_slots(unit, world.env);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof(unit)) == 0);
        check_slot_script(world, attach_slots_calls[row.first_call], "SetMaxReloadTime");
        OA_CHECK(world.after_count == 0);
    }
}

// clang-format off
enum SwitchSlotBuffer : int8_t { switch_slot_unit, switch_slot_definition, switch_slot_weapons };

struct SwitchSlotCase {
    oa::test::Ref actor{};
    uint32_t choice{};
    uint32_t unit_script{};
    oa::test::Ref unit_def{};
    uint32_t unit_flags{};
    uint32_t unit_dirty{};
    uint32_t unit_equipped0{};
    uint32_t unit_target0{};
    uint16_t unit_timer0{};
    uint32_t unit_equipped1{};
    uint32_t unit_target1{};
    uint16_t unit_timer1{};
    uint32_t unit_equipped2{};
    uint32_t unit_target2{};
    uint16_t unit_timer2{};
    uint32_t definition_traits{};
    oa::test::Ref definition_ref0{};
    oa::test::Ref definition_ref1{};
    oa::test::Ref definition_ref2{};
    uint16_t weapons_time0{};
    uint16_t weapons_time1{};
    uint16_t weapons_time2{};
    /// Index into switch_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into switch_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SwitchSlotCalled : uint8_t { switch_slot_calls_script };

inline const auto& switch_slot_cases = reference_file.cases<SwitchSlotCase, 36>("switch_slot");
inline const auto& switch_slot_changes = reference_file.changes<71>("switch_slot");
inline const auto& switch_slot_calls = reference_file.calls<SwitchSlotCalled, 9, 20>("switch_slot");

// clang-format on

void check_switch() {
    for (const auto& row : switch_slot_cases) {
        World world;
        bind(world);
        auto& unit = world.units[1];
        unit.flags = row.unit_flags;
        unit.dirty_bits = row.unit_dirty;
        unit.script = row.unit_script;
        auto& def = world.defs[1];
        def.trait_flags = row.definition_traits;
        def.weapon_1 = 1;
        def.weapon_2 = 2;
        def.weapon_3 = 3;
        world.weapons.resize(4);
        world.env.weapons = {world.weapons.data(), 4};
        world.weapons[1].switch_reload_time = row.weapons_time0;
        world.weapons[2].switch_reload_time = row.weapons_time1;
        world.weapons[3].switch_reload_time = row.weapons_time2;
        const auto equip = [&](int index, oa_ref32 ref, uint32_t target, uint16_t timer) {
            auto& slot = unit.weapons[index];
            slot.weapon = ref;
            std::memcpy(slot.block_after_weapon, &target, sizeof target);
            slot.switch_reload = timer;
        };
        equip(0, row.unit_equipped0, row.unit_target0, row.unit_timer0);
        equip(1, row.unit_equipped1, row.unit_target1, row.unit_timer1);
        equip(2, row.unit_equipped2, row.unit_target2, row.unit_timer2);
        auto expected = unit;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = switch_slot_changes[row.first_change + i];
            OA_CHECK(change.buffer == switch_slot_unit);
            apply_slot_change(expected, change);
        }

        struct Calls {
            const SwitchSlotCase& row;
            uint32_t count{};
        } calls{row};

        world.env.calls.context = &calls;
        world.env.calls.run_script = [](void* context,
                                        oa_ref32 script,
                                        const char* name,
                                        int32_t callback,
                                        int32_t immediate,
                                        int32_t count,
                                        int32_t a,
                                        int32_t b,
                                        int32_t c,
                                        int32_t d) {
            auto& trace = *static_cast<Calls*>(context);
            OA_CHECK(trace.count < trace.row.call_count);
            if (trace.count >= trace.row.call_count)
                return;
            const auto& call = switch_slot_calls[trace.row.first_call + trace.count++];
            OA_CHECK(script == call.arguments[0].offset);
            const char* event =
                trace.count == trace.row.call_count ? "SwitchWeapon" : "TargetCleared";
            OA_CHECK(std::strcmp(name, event) == 0);
            const int32_t args[] = {callback, immediate, count, a, b, c, d};
            for (int i = 0; i < 7; ++i)
                OA_CHECK(args[i] == call.arguments[i + 2].offset);
        };
        sim_switch_weapon(unit, row.choice, world.env);
        OA_CHECK(calls.count == row.call_count);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
    }
}

void check_fire() {
    for (const auto& row : fire_slot_cases) {
        World world;
        bind(world);
        auto& unit = world.units[1];
        unit.flags = row.unit_flags;
        unit.script = row.unit_script;
        unit.dirty_bits = row.unit_dirty;
        world.defs[1].trait_flags = row.def_traits;
        world.weapons[1].reload_time = row.weapon_time;
        world.weapons[1].flags = row.weapon_flags;
        oa::kingdoms::KingdomsWeaponSlot slot{};
        slot.weapon = 1;
        slot.flags = row.slot_flags;
        slot.switch_reload = row.slot_reload;
        world.random_state = row.thread_seed;
        auto expected_unit = unit;
        auto expected_slot = slot;
        auto expected_seed = row.thread_seed;
        constexpr uint32_t seed_offset = 20;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = fire_slot_changes[row.first_change + i];
            if (change.buffer == fire_slot_unit)
                apply_slot_change(expected_unit, change);
            else if (change.buffer == fire_slot_slot)
                apply_slot_change(expected_slot, change);
            else
                apply_slot_change(expected_seed, change, seed_offset);
        }
        oa::kingdoms::sim::combat::sim_start_fire_weapon(unit, slot, world.env);
        OA_CHECK(std::memcmp(&unit, &expected_unit, sizeof(unit)) == 0);
        OA_CHECK(std::memcmp(&slot, &expected_slot, sizeof(slot)) == 0);
        OA_CHECK(world.random_state == expected_seed);
        OA_CHECK(world.seed_at_script == expected_seed);
        check_slot_script(world, fire_slot_calls[row.first_call + 1], "FireWeapon");
        const auto& after = fire_slot_calls[row.first_call + 2];
        OA_CHECK(world.after_count == 1);
        OA_CHECK(world.after_unit == &unit);
        OA_CHECK(world.after_slot == after.arguments[1].offset);
    }
}

void check_spawn() {
    for (const auto& row : spawn_slot_cases) {
        World world;
        bind(world);
        auto& unit = world.units[0];
        unit.seat_byte = row.units_seat;
        auto& slot = unit.weapons[2];
        slot.weapon = 1;
        slot.flags = row.units_flags;
        slot.aim_a = row.units_aim_a;
        slot.aim_b = row.units_aim_b;
        world.units[1].flags = row.units_target_flags;
        world.weapons[1].burst = row.weapon_burst;
        world.game->sim_tick = row.game_tick;
        auto& first = world.pool.shots[0];
        first.flags = row.shot_flags;
        ProjectileNotice notice{};
        notice.x = row.notice_x;
        notice.y = row.notice_y;
        notice.z = row.notice_z;
        notice.aim_a = row.notice_a;
        notice.aim_b = row.notice_b;
        notice.target = row.notice_target;
        notice.weapon_index = row.notice_index;
        const auto& claim = spawn_slot_calls[row.first_call];
        const bool full = claim.result.buffer != spawn_slot_shot;
        world.pool.count = full ? 300 : 0;
        auto expected_unit = unit;
        auto expected_shot = first;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = spawn_slot_changes[row.first_change + i];
            if (change.buffer == spawn_slot_units)
                apply_slot_change(expected_unit, change);
            else
                apply_slot_change(expected_shot, change);
        }
        if (!full) {
            OA_CHECK(expected_shot.weapon == row.units_weapon_word);
            expected_shot.weapon = 1;
            OA_CHECK(expected_shot.owner == row.game_base);
            expected_shot.owner = 1;
            if (expected_shot.target != 0) {
                OA_CHECK(expected_shot.target == row.game_base + sizeof(unit));
                expected_shot.target = 2;
            }
        }
        const auto* shot = oa::kingdoms::sim::combat::sim_spawn_shot(9, unit, notice, world.env);
        OA_CHECK(std::memcmp(&unit, &expected_unit, sizeof(unit)) == 0);
        OA_CHECK(std::memcmp(&first, &expected_shot, sizeof(first)) == 0);
        OA_CHECK(world.pool.count == (full ? 300 : 1));
        OA_CHECK(world.spawn_count == static_cast<int>(row.call_count) - 1);
        OA_CHECK(shot == (full ? nullptr : &first));
        if (!full) {
            const auto& place = spawn_slot_calls[row.first_call + 1];
            OA_CHECK(world.spawn_behavior == 9);
            OA_CHECK(world.spawned_shot == &first);
            OA_CHECK(world.spawned_unit == &unit);
            OA_CHECK(world.spawned_slot == &slot);
            OA_CHECK(
                place.arguments[3].offset ==
                static_cast<int64_t>(
                    offsetof(oa::kingdoms::KingdomsUnit, weapons) + 2 * sizeof(slot)
                )
            );
        }
    }
}

void check_projectile() {
    for (const auto& row : notice_slot_cases) {
        World world;
        bind(world);
        world.units[0].flags = row.units_base_flags;
        world.units[0].def = 1;
        world.units[1].flags = row.units_other_flags;
        for (auto& unit : world.units)
            unit.weapons[1].weapon = 1;
        world.defs[1].weapon_2 = row.def_second.buffer == notice_slot_weapon ? 1u : 0u;
        world.weapons[1].behavior = row.weapon_behavior;
        ProjectileNotice notice{};
        notice.shooter = row.notice_shooter;
        notice.weapon_index = row.notice_index;
        oa::kingdoms::sim::combat::net_handle_projectile(row.unused, notice, world.env);
        OA_CHECK(world.spawn_count == static_cast<int>(row.call_count));
        OA_CHECK(world.pool.count == static_cast<int32_t>(row.call_count));
        if (row.call_count != 0) {
            const auto& call = notice_slot_calls[row.first_call];
            const auto index =
                static_cast<std::size_t>(call.arguments[1].offset) / sizeof(world.units[0]);
            OA_CHECK(world.spawn_behavior == call.arguments[0].offset);
            OA_CHECK(world.spawned_unit == &world.units[index]);
            OA_CHECK(world.spawned_slot == &world.units[index].weapons[1]);
            OA_CHECK(world.spawned_shot == &world.pool.shots[0]);
        }
    }
}

void check_spread() {
    World world;
    bind(world);
    SpreadSource source{};
    source.piece = 42;
    world.draw_state = 1;
    oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, 0, world.env);
    OA_CHECK(world.burst_count == 1);
    OA_CHECK(world.burst.source == 42u && world.burst.subject == 7u);
    OA_CHECK(world.burst.along == 53248);
    OA_CHECK(world.burst.across == 147456);
    OA_CHECK(world.burst.vertical == -53248);
    OA_CHECK(world.burst.reach == 900);
    OA_CHECK(world.burst.primary == 0 && world.burst.marks == 0u);
    OA_CHECK(world.spread_calls == 0);
    world.burst_count = 0;
    oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, 1u, world.env);
    OA_CHECK(world.burst.primary == 1 && world.burst.marks == 4u);
    world.burst_count = 0;
    oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, 3u, world.env);
    OA_CHECK(world.burst.marks == 36u && world.burst.primary == 1);
    world.burst_count = 0;
    oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, 0x5fu, world.env);
    OA_CHECK(world.burst.marks == 111u);
    const uint32_t alone[][2] = {{2u, 0x10u}, {4u, 8u}, {8u, 2u}, {0x10u, 1u}, {0x40u, 0x40u}};
    for (const auto& row : alone) {
        world.burst_count = 0;
        oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, row[0], world.env);
        OA_CHECK(world.burst.marks == row[1]);
        OA_CHECK(world.burst.primary == 0);
    }
    world.burst_count = 0;
    oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, 0x20u, world.env);
    OA_CHECK(world.burst_count == 0);
    const int32_t pictures[][3] = {
        {0x100, 0, 0},
        {0x200, 1, 1},
        {0x400, 2, 2},
        {0x800, 3, 2},
        {0x1000, 4, -1},
        {0x2000, 5, -1},
        {0x4000, 6, -1},
        {0x8000, 7, -1},
        {0x10000, 8, -1},
    };
    world.env.spread_extra = 1;
    int32_t elsewhere[3] = {4, 5, 6};
    world.spread_return = elsewhere;
    for (const auto& row : pictures) {
        world.emits.clear();
        world.spread_calls = 0;
        oa::kingdoms::sim::combat::cob_emit_piece_burst(
            source, 7, static_cast<uint32_t>(row[0]), world.env
        );
        OA_CHECK(world.spread_calls == 1);
        OA_CHECK(world.emits.size() == 1u);
        OA_CHECK(world.emits[0].kind == row[1] && world.emits[0].extra == row[2]);
        OA_CHECK(world.emits[0].x == 4 && world.emits[0].y == 5 && world.emits[0].z == 6);
    }
    world.env.spread_extra = 0;
    world.emits.clear();
    oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, 0x1000u, world.env);
    OA_CHECK(world.emits.empty());
    world.spread_calls = 0;
    oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 7, 1u, world.env);
    OA_CHECK(world.spread_calls == 0);
}

void check_scatter_owner() {
    World world;
    bind(world);
    world.env.damage_scatter = 1;
    world.damage_value = 100;
    world.weapons[1].flags = 3;
    oa::kingdoms::KingdomsShot shot{};
    shot.weapon = 1;
    shot.live_x = 1;
    shot.live_z = 0;
    world.units[1].armor_work = 1.f;
    world.random_state = 1;
    int32_t damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 85);
    OA_CHECK(world.hit_count == 1);
    OA_CHECK(world.hit_owner_null);
    OA_CHECK(world.hit_damage == 85 && world.hit_kind == 3 && world.hit_heading == 16384);
    world.units[1].heading = 100;
    world.random_state = 1;
    world.hit_count = 0;
    damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 85);
    OA_CHECK(world.hit_heading == 16284);
    world.damage_scale.halved = 1;
    world.random_state = 1;
    world.units[1].heading = 0;
    damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 42);
    world.damage_value = 40;
    world.random_state = 1;
    damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 17);
    world.damage_value = 100;
    world.damage_scale.halved = 0;
    world.damage_scale.doubled = 1;
    world.random_state = 1;
    damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 170);
    world.damage_scale.doubled = 0;
    world.units[1].armor_work = 2.f;
    world.random_state = 1;
    damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 43);
    world.units[1].armor_work = 0.f;
    shot.owner = 2;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    world.units[1].attack_work = 2.f;
    world.random_state = 1;
    damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 170);
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE | (1u << 12);
    world.random_state = 1;
    damage =
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    OA_CHECK(damage == 85);
    world.env.damage_scatter = 0;
    world.hit_count = 0;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(
            shot, world.units[1], 1.f, world.env
        ) == 0
    );
    OA_CHECK(world.hit_count == 0);
}

void prepare_shot(World& world, oa::kingdoms::KingdomsShot& shot) {
    shot.weapon = 1;
    shot.owner = 2;
    shot.owner_byte = 1;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    world.weapons[1].velocity_divisor = 1;
    world.weapons[1].weapon_art = 3;
    world.weapons[1].shadow = 0;
    world.game->sim_tick = 5;
    shot.ready_tick = 0;
    shot.next_tick = 100;
    shot.step_component_a = 10;
    shot.live_x = 0;
    world.off_map = true;
}

void check_steps_and_handlers() {
    World world;
    bind(world);
    oa::kingdoms::KingdomsShot shot{};
    prepare_shot(world, shot);
    shot.ready_tick = 9;
    world.units[1].flags = 0;
    oa::kingdoms::sim::combat::sim_step_convert_shot(shot, world.env);
    OA_CHECK(world.release_count == 1);
    OA_CHECK(world.plot_calls == 0);
    world.release_count = 0;
    oa::kingdoms::sim::combat::sim_step_kind14_shot(shot, world.env);
    OA_CHECK(world.release_count == 1);
    world.release_count = 0;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE | (1u << 12);
    shot.ready_tick = 0;
    oa::kingdoms::sim::combat::sim_step_convert_shot(shot, world.env);
    OA_CHECK(world.release_count == 1);
    OA_CHECK(world.plot_calls == 1);
    OA_CHECK(shot.live_x == 10);
    world.release_count = 0;
    world.plot_calls = 0;
    shot.live_x = 0;
    oa::kingdoms::sim::combat::sim_step_kind14_shot(shot, world.env);
    OA_CHECK(world.release_count == 0);
    OA_CHECK(world.plot_calls == 1);
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    shot.ready_tick = 5;
    world.game->sim_tick = 5;
    world.weapons[1].shadow = 4;
    world.start_count = 0;
    world.plot_calls = 0;
    oa::kingdoms::sim::combat::sim_step_kind15_shot(shot, world.env);
    OA_CHECK(world.start_count == 2);
    OA_CHECK(world.plot_calls == 0);
    world.weapons[1].velocity_divisor = 5;
    world.shrink_steps = true;
    world.off_map = true;
    world.plot = {};
    shot.ready_tick = 0;
    world.game->sim_tick = 8;
    world.plot_calls = 0;
    shot.live_x = 0;
    oa::kingdoms::sim::combat::sim_step_convert_shot(shot, world.env);
    OA_CHECK(world.plot_calls == 1);
}

enum ImpactBuffer : int8_t {
    impact_shot,
    impact_other,
    impact_weapon,
    impact_behavior,
    impact_methods,
    impact_game,
    impact_units,
    impact_def,
    impact_plots,
    impact_features,
    impact_mission
};

struct ImpactCase {
    const char* name{};
    oa::test::Ref projectile{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    int32_t shot_step{};
    oa::test::Ref shot_link{};
    uint8_t shot_owner{};
    uint32_t weapon_flags{};
    uint32_t game_last_value{};
    int32_t game_count{};
    uint8_t game_sea{};
    uint32_t units_flags{};
    uint16_t plots_anchor{};
    uint16_t plots_ground{};
    uint16_t plots_air{};
    uint8_t plots_low{};
    uint16_t plots_feature{};
    uint32_t mission_water{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into impact_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into impact_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ImpactCalled : uint8_t { impact_calls_plot, impact_calls_hits, impact_calls_inside };

using ImpactCall = oa::test::Call<ImpactCalled, 2>;

inline const auto& impact_cases = reference_file.cases<ImpactCase, 43>("impact");
inline const auto& impact_changes = reference_file.changes<116>("impact");
inline const auto& impact_calls = reference_file.calls<ImpactCalled, 2, 57>("impact");

struct ImpactTrace {
    const ImpactCase& sample;
    const oa::kingdoms::KingdomsUnit& target;
    MapPlot plots[2]{};
    uint32_t count = 0;

    ImpactCall next(ImpactCalled called, uint8_t arguments) {
        OA_CHECK(count < sample.call_count);
        if (count >= sample.call_count)
            return {};
        const ImpactCall call = impact_calls[sample.first_call + count++];
        OA_CHECK(call.called == called && call.argument_count == arguments);
        return call;
    }

    void check_live(oa::test::Ref argument, const int32_t* live) const {
        OA_CHECK(argument.buffer == impact_shot && argument.offset == 4);
        const int32_t point[] = {sample.shot_x, sample.shot_y, sample.shot_z};
        OA_CHECK(live != nullptr && std::memcmp(live, point, sizeof(point)) == 0);
    }

    static const MapPlot* plot_at(void* context, const int32_t* live) {
        auto& trace = *static_cast<ImpactTrace*>(context);
        const ImpactCall call = trace.next(impact_calls_plot, 1);
        trace.check_live(call.arguments[0], live);
        if (call.result.buffer == -1)
            return nullptr;
        OA_CHECK(call.result.buffer == impact_plots && call.result.offset == 14);
        return &trace.plots[1];
    }

    static int32_t hits_unit(void* context, oa_ref32 behavior) {
        auto& trace = *static_cast<ImpactTrace*>(context);
        const ImpactCall call = trace.next(impact_calls_hits, 1);
        OA_CHECK(call.arguments[0].buffer == impact_behavior && call.arguments[0].offset == 0);
        OA_CHECK(behavior == 37u);
        return static_cast<int32_t>(call.result.offset);
    }

    static int32_t
    inside(void* context, const oa::kingdoms::KingdomsUnit& unit, const int32_t* live) {
        auto& trace = *static_cast<ImpactTrace*>(context);
        const ImpactCall call = trace.next(impact_calls_inside, 2);
        OA_CHECK(call.arguments[0].buffer == impact_units && call.arguments[0].offset == 312);
        OA_CHECK(&unit == &trace.target);
        trace.check_live(call.arguments[1], live);
        return static_cast<int32_t>(call.result.offset);
    }
};

void check_shot_impact() {
    World world;
    bind(world);
    // With a full table the first reserved word would hit a tall feature
    // if the probe mistakenly treated it as a direct index.
    world.features.resize(65536);
    world.env.features = world.features.data();
    world.features[1].height = 10;
    world.features[2].height = 10;
    world.features[3].height = 10;
    world.features[0xfffa].height = world.features[2].height;
    world.game->map_tiles_x = 2;
    world.game->map_tiles_y = 1;
    world.units[1].pos_y = 4 << 16;
    world.units[1].seat_byte = 2;
    world.units[1].def = 1;
    world.defs[1].extent_min_y = 1 << 16;
    world.defs[1].extent_or_model = 3 << 16;
    world.weapons[1].behavior = 37;
    world.weapons[1].area_of_effect = 3;
    world.pool.count = 1;
    world.pool.shots[0].live_y = 5 << 16;
    world.env.calls.plot_at = ImpactTrace::plot_at;
    world.env.calls.hits_unit = ImpactTrace::hits_unit;
    world.env.calls.point_inside_unit = ImpactTrace::inside;
    for (const ImpactCase& sample : impact_cases) {
        const int before = oa::test::failed_checks();
        ImpactTrace trace{sample, world.units[1]};
        world.env.calls.context = &trace;
        trace.plots[0].feature = sample.plots_anchor;
        MapPlot& plot = trace.plots[1];
        plot.back_x = 1;
        plot.high_height = 11;
        plot.low_height = sample.plots_low;
        plot.ground_unit = sample.plots_ground;
        plot.air_unit = sample.plots_air;
        plot.feature = sample.plots_feature;
        world.env.mission_water = sample.mission_water;
        world.game->feature_def_count = sample.game_count;
        world.game->sea_level = sample.game_sea;
        world.units[1].flags = sample.units_flags;
        world.weapons[1].flags = sample.weapon_flags;
        oa::kingdoms::KingdomsShot shot{};
        shot.weapon = 1;
        shot.owner_byte = sample.shot_owner;
        shot.live_x = sample.shot_x;
        shot.live_y = sample.shot_y;
        shot.live_z = sample.shot_z;
        shot.step_y = sample.shot_step;
        shot.hit_unit = 9;
        shot.slide_link = sample.shot_link.buffer == impact_other ? 1u : 0u;
        shot.sample_height = 99;

        auto expected = shot;
        for (uint32_t i = 0; i < sample.change_count; ++i) {
            const auto& change = impact_changes[sample.first_change + i];
            OA_CHECK(change.buffer == impact_shot && change.offset < sizeof(expected));
            if (change.buffer == impact_shot && change.offset < sizeof(expected))
                reinterpret_cast<unsigned char*>(&expected)[change.offset] = change.value;
        }
        // The last unit in this two-unit window has the one-based reference 2.
        if (expected.hit_unit == sample.game_last_value)
            expected.hit_unit = 2;
        // Also exercise a row of real cells for the continuation cases.
        if (plot.feature == 0xfffeu && sample.call_count == 1) {
            auto mapped = shot;
            mapped.live_x = 1 << 20;
            world.env.plots = trace.plots;
            OA_CHECK(combat::sim_probe_shot_cell(mapped, world.env) == sample.result);
            OA_CHECK(mapped.sample_height == expected.sample_height);
            OA_CHECK(mapped.hit_unit == expected.hit_unit);
            world.env.plots = {};
        }
        OA_CHECK(oa::kingdoms::sim::combat::sim_probe_shot_cell(shot, world.env) == sample.result);
        OA_CHECK(trace.count == sample.call_count);
        OA_CHECK(shot.hit_unit == expected.hit_unit);
        OA_CHECK(shot.sample_height == expected.sample_height);
        OA_CHECK(shot.step_y == expected.step_y);
        OA_CHECK(std::memcmp(&shot, &expected, sizeof(shot)) == 0);
        if (before != oa::test::failed_checks())
            std::fprintf(stderr, "Shot impact case %s failed\n", sample.name);
    }
}

enum FlyMindBuffer : int8_t { fly_mind_shot, fly_mind_weapon, fly_mind_owner, fly_mind_game };

struct FlyMindCase {
    oa::test::Ref input_shot{};
    oa::test::Ref shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    int16_t shot_angle[3]{};
    uint32_t shot_ready{};
    uint32_t shot_expiry{};
    oa::test::Ref shot_owner{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    uint16_t weapon_spin[3]{};
    int32_t weapon_velocity{};
    uint32_t owner_flags{};
    uint32_t game_tick{};
    oa::test::Ref match{};
    /// Index into fly_mind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fly_mind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlyMindCalled : uint8_t {
    fly_mind_calls_release,
    fly_mind_calls_start,
    fly_mind_calls_impact,
    fly_mind_calls_step
};

inline const auto& fly_mind_cases = reference_file.cases<FlyMindCase, 3>("fly_mind");
inline const auto& fly_mind_changes = reference_file.changes<24>("fly_mind");
inline const auto& fly_mind_calls = reference_file.calls<FlyMindCalled, 3, 11>("fly_mind");

enum FlyStoneBuffer : int8_t { fly_stone_shot, fly_stone_weapon, fly_stone_owner, fly_stone_game };

struct FlyStoneCase {
    oa::test::Ref input_shot{};
    oa::test::Ref shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    int16_t shot_angle[3]{};
    uint32_t shot_ready{};
    uint32_t shot_expiry{};
    oa::test::Ref shot_owner{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    uint16_t weapon_spin[3]{};
    int32_t weapon_velocity{};
    uint32_t owner_flags{};
    uint32_t game_tick{};
    oa::test::Ref match{};
    /// Index into fly_stone_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fly_stone_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlyStoneCalled : uint8_t {
    fly_stone_calls_release,
    fly_stone_calls_start,
    fly_stone_calls_impact,
    fly_stone_calls_step
};

inline const auto& fly_stone_cases = reference_file.cases<FlyStoneCase, 3>("fly_stone");
inline const auto& fly_stone_changes = reference_file.changes<24>("fly_stone");
inline const auto& fly_stone_calls = reference_file.calls<FlyStoneCalled, 3, 10>("fly_stone");

enum FlyFreezeBuffer : int8_t {
    fly_freeze_shot,
    fly_freeze_weapon,
    fly_freeze_owner,
    fly_freeze_game
};

struct FlyFreezeCase {
    oa::test::Ref input_shot{};
    oa::test::Ref shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    int16_t shot_angle[3]{};
    uint32_t shot_ready{};
    uint32_t shot_expiry{};
    oa::test::Ref shot_owner{};
    uint32_t weapon_art{};
    uint32_t weapon_shadow{};
    uint16_t weapon_spin[3]{};
    int32_t weapon_velocity{};
    uint32_t owner_flags{};
    uint32_t game_tick{};
    oa::test::Ref match{};
    /// Index into fly_freeze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fly_freeze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlyFreezeCalled : uint8_t {
    fly_freeze_calls_release,
    fly_freeze_calls_start,
    fly_freeze_calls_impact,
    fly_freeze_calls_step
};

inline const auto& fly_freeze_cases = reference_file.cases<FlyFreezeCase, 3>("fly_freeze");
inline const auto& fly_freeze_changes = reference_file.changes<24>("fly_freeze");
inline const auto& fly_freeze_calls = reference_file.calls<FlyFreezeCalled, 3, 10>("fly_freeze");

enum RollMindBuffer : int8_t {
    roll_mind_shot,
    roll_mind_weapon,
    roll_mind_owner,
    roll_mind_unit,
    roll_mind_definition,
    roll_mind_game,
    roll_mind_runtime
};

struct RollMindCase {
    oa::test::Ref input_shot{};
    oa::test::Ref input_unit{};
    /// Bit pattern.
    uint32_t scale{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint32_t unit_motion{};
    int32_t unit_xyz[3]{};
    oa::test::Ref unit_def{};
    uint8_t unit_seat{};
    uint32_t runtime_seed{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into roll_mind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into roll_mind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RollMindCalled : uint8_t {
    roll_mind_calls_level,
    roll_mind_calls_state,
    roll_mind_calls_take,
    roll_mind_calls_hit,
    roll_mind_calls_emit
};

inline const auto& roll_mind_cases = reference_file.cases<RollMindCase, 3>("roll_mind");
inline const auto& roll_mind_changes = reference_file.changes<10>("roll_mind");
inline const auto& roll_mind_calls = reference_file.calls<RollMindCalled, 3, 10>("roll_mind");

enum RollStoneBuffer : int8_t {
    roll_stone_shot,
    roll_stone_weapon,
    roll_stone_owner,
    roll_stone_unit,
    roll_stone_definition,
    roll_stone_game,
    roll_stone_runtime
};

struct RollStoneCase {
    oa::test::Ref input_shot{};
    oa::test::Ref input_unit{};
    /// Bit pattern.
    uint32_t scale{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint32_t unit_motion{};
    int32_t unit_xyz[3]{};
    oa::test::Ref unit_def{};
    uint8_t unit_seat{};
    uint32_t runtime_seed{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into roll_stone_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into roll_stone_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RollStoneCalled : uint8_t {
    roll_stone_calls_level,
    roll_stone_calls_state,
    roll_stone_calls_take,
    roll_stone_calls_hit,
    roll_stone_calls_emit
};

inline const auto& roll_stone_cases = reference_file.cases<RollStoneCase, 3>("roll_stone");
inline const auto& roll_stone_changes = reference_file.changes<10>("roll_stone");
inline const auto& roll_stone_calls = reference_file.calls<RollStoneCalled, 5, 10>("roll_stone");

enum RollFreezeBuffer : int8_t {
    roll_freeze_shot,
    roll_freeze_weapon,
    roll_freeze_owner,
    roll_freeze_unit,
    roll_freeze_definition,
    roll_freeze_game,
    roll_freeze_runtime
};

struct RollFreezeCase {
    oa::test::Ref input_shot{};
    oa::test::Ref input_unit{};
    /// Bit pattern.
    uint32_t scale{};
    oa::test::Ref shot_weapon{};
    oa::test::Ref shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint32_t unit_motion{};
    int32_t unit_xyz[3]{};
    oa::test::Ref unit_def{};
    uint8_t unit_seat{};
    uint32_t runtime_seed{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into roll_freeze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into roll_freeze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RollFreezeCalled : uint8_t {
    roll_freeze_calls_level,
    roll_freeze_calls_state,
    roll_freeze_calls_take,
    roll_freeze_calls_hit,
    roll_freeze_calls_emit
};

inline const auto& roll_freeze_cases = reference_file.cases<RollFreezeCase, 3>("roll_freeze");
inline const auto& roll_freeze_changes = reference_file.changes<10>("roll_freeze");
inline const auto& roll_freeze_calls = reference_file.calls<RollFreezeCalled, 5, 10>("roll_freeze");

template <typename Cases, typename Changes, typename Calls, typename Step>
void check_flight(const Cases& cases, const Changes& changes, const Calls& calls, Step advance) {
    using Shot = oa::kingdoms::KingdomsShot;
    for (const auto& row : cases) {
        World world;
        bind(world);
        world.off_map = true;
        world.game->sim_tick = row.game_tick;
        world.units[0].flags = row.owner_flags;
        auto& weapon = world.weapons[1];
        weapon.weapon_art = row.weapon_art;
        weapon.shadow = row.weapon_shadow;
        weapon.spin_roll = row.weapon_spin[0];
        weapon.spin_heading = row.weapon_spin[1];
        weapon.spin_pitch = row.weapon_spin[2];
        weapon.velocity_divisor = row.weapon_velocity;
        Shot shot{};
        shot.weapon = 1;
        shot.owner = 1;
        shot.ready_tick = row.shot_ready;
        shot.next_tick = row.shot_expiry;
        shot.live_x = row.shot_live[0];
        shot.live_y = row.shot_live[1];
        shot.live_z = row.shot_live[2];
        shot.step_component_a = row.shot_delta[0];
        shot.step_y = row.shot_delta[1];
        shot.step_component_b = row.shot_delta[2];
        shot.roll = row.shot_angle[0];
        shot.spray_base = row.shot_angle[1];
        shot.spray_heading = row.shot_angle[2];
        unsigned char expected[sizeof shot];
        std::memcpy(expected, &shot, sizeof shot);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = changes[row.first_change + i];
            OA_CHECK(change.buffer == row.input_shot.buffer);
            expected[change.offset] = change.value;
        }
        advance(shot, world.env);
        OA_CHECK(std::memcmp(&shot, expected, sizeof shot) == 0);
        OA_CHECK(world.flight_calls.size() == row.call_count);
        int steps = 0;
        int starts = 0;
        for (uint32_t i = 0; i < row.call_count && i < world.flight_calls.size(); ++i) {
            const auto& actual = world.flight_calls[i];
            const auto& call = calls[row.first_call + i];
            const auto& args = call.arguments;
            OA_CHECK(args[0].buffer == row.input_shot.buffer);
            switch (static_cast<FlyMindCalled>(call.called)) {
            case fly_mind_calls_release:
                OA_CHECK(actual.action == FlightAction::release && actual.shot == &shot);
                break;
            case fly_mind_calls_impact:
                OA_CHECK(actual.action == FlightAction::impact && call.result.offset == 1);
                break;
            case fly_mind_calls_start:
            case fly_mind_calls_step:
                if (call.argument_count == 3) {
                    ++starts;
                    OA_CHECK(actual.action == FlightAction::start);
                    OA_CHECK(actual.art == args[1].offset && actual.frame == args[2].offset);
                } else {
                    ++steps;
                    OA_CHECK(actual.action == FlightAction::step);
                }
                if (args[0].offset == offsetof(Shot, weapon_art_state)) {
                    OA_CHECK(actual.state == shot.weapon_art_state);
                } else {
                    OA_CHECK(args[0].offset == offsetof(Shot, weapon_shadow_state));
                    OA_CHECK(actual.state == shot.weapon_shadow_state);
                }
                break;
            }
        }
        OA_CHECK(world.step_count == steps);
        OA_CHECK(world.start_count == starts);
    }
}

template <typename Cases, typename Changes, typename Calls>
void check_rolls(
    const Cases& cases,
    const Changes& changes,
    const Calls& calls,
    oa::kingdoms::sim::combat::ShotHandler apply
) {
    for (const auto& row : cases) {
        World world;
        bind(world);
        world.random_state = row.runtime_seed;
        world.weapons[1].explosion_class = row.weapon_picture;
        world.weapons[1].lightmap = row.weapon_extra;
        auto& unit = world.units[1];
        unit.seat_byte = row.unit_seat;
        unit.motion = row.unit_motion;
        unit.pos_x = row.unit_xyz[0];
        unit.pos_y = row.unit_xyz[1];
        unit.pos_z = row.unit_xyz[2];
        oa::kingdoms::KingdomsShot shot{};
        shot.weapon = 1;
        shot.owner = 1;
        shot.owner_byte = row.shot_seat;
        const auto before = shot;
        const auto victim = unit;
        const auto result = apply(shot, &unit, std::bit_cast<float>(row.scale), world.env);
        OA_CHECK(result == row.result);
        OA_CHECK(std::memcmp(&shot, &before, sizeof shot) == 0);
        OA_CHECK(std::memcmp(&unit, &victim, sizeof unit) == 0);
        const auto& draw = calls[row.first_call + 1];
        OA_CHECK(static_cast<RollMindCalled>(draw.called) == roll_mind_calls_state);
        constexpr uint32_t seed_offset = 20;
        uint32_t seed = row.runtime_seed;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = changes[row.first_change + i];
            OA_CHECK(change.buffer == draw.result.buffer);
            reinterpret_cast<unsigned char*>(&seed)[change.offset - seed_offset] = change.value;
        }
        OA_CHECK(world.random_state == seed);
        OA_CHECK(world.roll_calls.size() + 1 == row.call_count);
        for (uint32_t i = 0; i < world.roll_calls.size() && i + 1 < row.call_count; ++i) {
            const auto& event = world.roll_calls[i];
            const auto& call = calls[row.first_call + (i == 0 ? 0 : i + 1)];
            const auto& args = call.arguments;
            OA_CHECK(event.random_state == (i == 0 ? row.runtime_seed : seed));
            switch (static_cast<RollMindCalled>(call.called)) {
            case roll_mind_calls_level:
                OA_CHECK(event.action == RollAction::level && world.level_unit == &unit);
                OA_CHECK(world.level == call.result.offset);
                break;
            case roll_mind_calls_take:
                OA_CHECK(event.action == RollAction::take && world.take_unit == &unit);
                OA_CHECK(world.take_seat == &world.game->players[row.shot_seat]);
                OA_CHECK(
                    args[1].offset == static_cast<int64_t>(
                                          offsetof(oa::kingdoms::KingdomsGame, players) +
                                          row.shot_seat * sizeof(oa::kingdoms::KingdomsPlayer)
                                      )
                );
                OA_CHECK(world.take_mode == args[2].offset);
                break;
            case roll_mind_calls_hit:
                OA_CHECK(event.action == RollAction::hit);
                OA_CHECK(world.hit_owner == &world.units[0] && world.hit_victim == &unit);
                OA_CHECK(
                    args[0].buffer == row.shot_owner.buffer &&
                    args[1].buffer == row.input_unit.buffer
                );
                if constexpr (sizeof(args) == 5 * sizeof(args[0])) {
                    OA_CHECK(world.hit_damage == args[2].offset);
                    OA_CHECK(world.hit_kind == args[3].offset);
                    OA_CHECK(world.hit_heading == args[4].offset);
                }
                break;
            case roll_mind_calls_emit:
                OA_CHECK(event.action == RollAction::emit && world.emits.size() == 1);
                if (!world.emits.empty()) {
                    const auto& picture = world.emits.front();
                    OA_CHECK(
                        picture.x == row.unit_xyz[0] && picture.y == row.unit_xyz[1] &&
                        picture.z == row.unit_xyz[2]
                    );
                    OA_CHECK(picture.kind == args[1].offset && picture.extra == args[2].offset);
                }
                break;
            case roll_mind_calls_state:
                OA_CHECK(false);
                break;
            }
        }
    }
}

enum LandFreezeBuffer : int8_t {
    land_freeze_shot,
    land_freeze_weapon,
    land_freeze_units,
    land_freeze_definition,
    land_freeze_game,
    land_freeze_plots,
    land_freeze_mission,
    land_freeze_runtime
};

struct LandFreezeCase {
    const char* name{};
    oa::test::Ref projectile{};
    oa::test::Ref shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    uint32_t shot_ready{};
    oa::test::Ref shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint16_t weapon_area{};
    uint16_t weapon_sound{};
    int32_t weapon_hit_class{};
    uint32_t weapon_velocity{};
    oa::test::Ref units_player{};
    uint32_t units_dirty{};
    uint32_t units_owner_flags{};
    uint32_t units_motion{};
    int32_t units_xyz[3]{};
    oa::test::Ref units_def{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    int32_t definition_top{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t game_last_value{};
    oa::test::Ref game_mission{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_plots{};
    uint32_t game_tick{};
    uint16_t plots_air{};
    uint8_t plots_high{};
    uint8_t plots_low{};
    uint32_t runtime_seed{};
    oa::test::Ref match{};
    /// Index into land_freeze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into land_freeze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LandFreezeCalled : uint8_t {
    land_freeze_calls_release,
    land_freeze_calls_sound,
    land_freeze_calls_level,
    land_freeze_calls_state,
    land_freeze_calls_take,
    land_freeze_calls_hit,
    land_freeze_calls_emit,
    land_freeze_calls_wide
};

inline const auto& land_freeze_cases = reference_file.cases<LandFreezeCase, 2>("land_freeze");
inline const auto& land_freeze_changes = reference_file.changes<18>("land_freeze");
inline const auto& land_freeze_calls = reference_file.calls<LandFreezeCalled, 5, 9>("land_freeze");

enum LandMindBuffer : int8_t {
    land_mind_shot,
    land_mind_weapon,
    land_mind_units,
    land_mind_definition,
    land_mind_game,
    land_mind_plots,
    land_mind_mission,
    land_mind_runtime
};

struct LandMindCase {
    const char* name{};
    oa::test::Ref projectile{};
    oa::test::Ref shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    uint32_t shot_ready{};
    oa::test::Ref shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint16_t weapon_area{};
    uint16_t weapon_sound{};
    int32_t weapon_hit_class{};
    uint32_t weapon_velocity{};
    oa::test::Ref units_player{};
    uint32_t units_dirty{};
    uint32_t units_owner_flags{};
    uint32_t units_motion{};
    int32_t units_xyz[3]{};
    oa::test::Ref units_def{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    int32_t definition_top{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t game_last_value{};
    oa::test::Ref game_mission{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_plots{};
    uint32_t game_tick{};
    uint16_t plots_air{};
    uint8_t plots_high{};
    uint8_t plots_low{};
    uint32_t runtime_seed{};
    oa::test::Ref match{};
    /// Index into land_mind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into land_mind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LandMindCalled : uint8_t {
    land_mind_calls_release,
    land_mind_calls_sound,
    land_mind_calls_level,
    land_mind_calls_state,
    land_mind_calls_take,
    land_mind_calls_hit,
    land_mind_calls_emit,
    land_mind_calls_wide
};

inline const auto& land_mind_cases = reference_file.cases<LandMindCase, 2>("land_mind");
inline const auto& land_mind_changes = reference_file.changes<18>("land_mind");
inline const auto& land_mind_calls = reference_file.calls<LandMindCalled, 3, 9>("land_mind");

enum LandStoneBuffer : int8_t {
    land_stone_shot,
    land_stone_weapon,
    land_stone_units,
    land_stone_definition,
    land_stone_game,
    land_stone_plots,
    land_stone_mission,
    land_stone_runtime
};

struct LandStoneCase {
    const char* name{};
    oa::test::Ref projectile{};
    oa::test::Ref shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    uint32_t shot_ready{};
    oa::test::Ref shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint16_t weapon_area{};
    uint16_t weapon_sound{};
    int32_t weapon_hit_class{};
    uint32_t weapon_velocity{};
    oa::test::Ref units_player{};
    uint32_t units_dirty{};
    uint32_t units_owner_flags{};
    uint32_t units_motion{};
    int32_t units_xyz[3]{};
    oa::test::Ref units_def{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    int32_t definition_top{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t game_last_value{};
    oa::test::Ref game_mission{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_plots{};
    uint32_t game_tick{};
    uint16_t plots_air{};
    uint8_t plots_high{};
    uint8_t plots_low{};
    uint32_t runtime_seed{};
    oa::test::Ref match{};
    /// Index into land_stone_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into land_stone_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LandStoneCalled : uint8_t {
    land_stone_calls_release,
    land_stone_calls_sound,
    land_stone_calls_level,
    land_stone_calls_state,
    land_stone_calls_take,
    land_stone_calls_hit,
    land_stone_calls_emit,
    land_stone_calls_wide,
    land_stone_calls_class_sound
};

inline const auto& land_stone_cases = reference_file.cases<LandStoneCase, 3>("land_stone");
inline const auto& land_stone_changes = reference_file.changes<29>("land_stone");
inline const auto& land_stone_calls = reference_file.calls<LandStoneCalled, 5, 15>("land_stone");

enum WideFreezeBuffer : int8_t {
    wide_freeze_shot,
    wide_freeze_weapon,
    wide_freeze_units,
    wide_freeze_definition,
    wide_freeze_game,
    wide_freeze_plots,
    wide_freeze_mission,
    wide_freeze_runtime
};

struct WideFreezeCase {
    const char* name{};
    oa::test::Ref projectile{};
    oa::test::Ref shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    uint32_t shot_ready{};
    oa::test::Ref shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint16_t weapon_area{};
    uint16_t weapon_sound{};
    int32_t weapon_hit_class{};
    uint32_t weapon_velocity{};
    oa::test::Ref units_player{};
    uint32_t units_dirty{};
    uint32_t units_owner_flags{};
    uint32_t units_motion{};
    int32_t units_xyz[3]{};
    oa::test::Ref units_def{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    int32_t definition_top{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t game_last_value{};
    oa::test::Ref game_mission{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_plots{};
    uint32_t game_tick{};
    uint16_t plots_air{};
    uint8_t plots_high{};
    uint8_t plots_low{};
    uint16_t plots_feature{};
    uint32_t runtime_seed{};
    oa::test::Ref match{};
    /// Index into wide_freeze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wide_freeze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WideFreezeCalled : uint8_t {
    wide_freeze_calls_release,
    wide_freeze_calls_sound,
    wide_freeze_calls_level,
    wide_freeze_calls_state,
    wide_freeze_calls_take,
    wide_freeze_calls_hit,
    wide_freeze_calls_emit
};

inline const auto& wide_freeze_cases = reference_file.cases<WideFreezeCase, 1>("wide_freeze");
inline const auto& wide_freeze_changes = reference_file.changes<11>("wide_freeze");
inline const auto& wide_freeze_calls = reference_file.calls<WideFreezeCalled, 5, 6>("wide_freeze");

enum WideMindBuffer : int8_t {
    wide_mind_shot,
    wide_mind_weapon,
    wide_mind_units,
    wide_mind_definition,
    wide_mind_game,
    wide_mind_plots,
    wide_mind_mission,
    wide_mind_runtime
};

struct WideMindCase {
    const char* name{};
    oa::test::Ref projectile{};
    oa::test::Ref shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    uint32_t shot_ready{};
    oa::test::Ref shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint16_t weapon_area{};
    uint16_t weapon_sound{};
    int32_t weapon_hit_class{};
    uint32_t weapon_velocity{};
    oa::test::Ref units_player{};
    uint32_t units_dirty{};
    uint32_t units_owner_flags{};
    uint32_t units_motion{};
    int32_t units_xyz[3]{};
    oa::test::Ref units_def{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    int32_t definition_top{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t game_last_value{};
    oa::test::Ref game_mission{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_plots{};
    uint32_t game_tick{};
    uint16_t plots_air{};
    uint8_t plots_high{};
    uint8_t plots_low{};
    uint16_t plots_feature{};
    uint32_t runtime_seed{};
    oa::test::Ref match{};
    /// Index into wide_mind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wide_mind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WideMindCalled : uint8_t {
    wide_mind_calls_release,
    wide_mind_calls_sound,
    wide_mind_calls_level,
    wide_mind_calls_state,
    wide_mind_calls_take,
    wide_mind_calls_hit,
    wide_mind_calls_emit
};

inline const auto& wide_mind_cases = reference_file.cases<WideMindCase, 1>("wide_mind");
inline const auto& wide_mind_changes = reference_file.changes<11>("wide_mind");
inline const auto& wide_mind_calls = reference_file.calls<WideMindCalled, 3, 6>("wide_mind");

enum WideStoneBuffer : int8_t {
    wide_stone_shot,
    wide_stone_weapon,
    wide_stone_units,
    wide_stone_definition,
    wide_stone_game,
    wide_stone_plots,
    wide_stone_mission,
    wide_stone_runtime
};

struct WideStoneCase {
    const char* name{};
    oa::test::Ref projectile{};
    oa::test::Ref shot_weapon{};
    int32_t shot_live[3]{};
    int32_t shot_delta[3]{};
    uint32_t shot_ready{};
    oa::test::Ref shot_owner{};
    uint8_t shot_seat{};
    int32_t weapon_picture{};
    int32_t weapon_extra{};
    uint16_t weapon_area{};
    uint16_t weapon_sound{};
    int32_t weapon_hit_class{};
    uint32_t weapon_velocity{};
    oa::test::Ref units_player{};
    uint32_t units_dirty{};
    uint32_t units_owner_flags{};
    uint32_t units_motion{};
    int32_t units_xyz[3]{};
    oa::test::Ref units_def{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    int32_t definition_top{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t game_last_value{};
    oa::test::Ref game_mission{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_plots{};
    uint32_t game_tick{};
    uint16_t plots_air{};
    uint8_t plots_high{};
    uint8_t plots_low{};
    uint16_t plots_feature{};
    uint32_t runtime_seed{};
    oa::test::Ref match{};
    /// Index into wide_stone_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wide_stone_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WideStoneCalled : uint8_t {
    wide_stone_calls_release,
    wide_stone_calls_sound,
    wide_stone_calls_level,
    wide_stone_calls_state,
    wide_stone_calls_take,
    wide_stone_calls_hit,
    wide_stone_calls_emit
};

inline const auto& wide_stone_cases = reference_file.cases<WideStoneCase, 1>("wide_stone");
inline const auto& wide_stone_changes = reference_file.changes<11>("wide_stone");
inline const auto& wide_stone_calls = reference_file.calls<WideStoneCalled, 5, 6>("wide_stone");

// Each flight uses a real cell. At the area boundary the first recording
// stops at the area walk. The second follows its one unit through scoring.
template <typename Cases, typename Changes, typename Calls, typename Step>
void check_landing(const Cases& cases, const Changes& changes, const Calls& calls, Step advance) {
    for (const auto& row : cases) {
        World world;
        bind(world);
        auto& game = *world.game;
        game.map_tiles_x = row.game_width;
        game.map_tiles_y = row.game_height;
        game.sim_tick = row.game_tick;
        world.plot.air_unit = row.plots_air;
        world.plot.high_height = row.plots_high;
        world.plot.low_height = row.plots_low;
        if constexpr (requires { row.plots_feature; }) {
            world.plot.feature = row.plots_feature;
            world.visit_wide_unit = true;
        }
        world.env.plots = {&world.plot, 1};
        world.env.calls.plot_at = nullptr;
        world.random_state = row.runtime_seed;
        auto& owner = world.units[0];
        auto& unit = world.units[1];
        owner.flags = row.units_owner_flags;
        owner.dirty_bits = row.units_dirty;
        owner.seat_byte = row.shot_seat;
        unit.flags = row.units_flags;
        unit.motion = row.units_motion;
        unit.pos_x = row.units_xyz[0];
        unit.pos_y = row.units_xyz[1];
        unit.pos_z = row.units_xyz[2];
        unit.seat_byte = row.units_seat;
        world.defs[1].extent_or_model = row.definition_top;
        auto& weapon = world.weapons[1];
        weapon.area_of_effect = row.weapon_area;
        weapon.velocity_divisor = row.weapon_velocity;
        weapon.sound_hit = row.weapon_sound;
        weapon.sound_hit_class = static_cast<uint32_t>(row.weapon_hit_class);
        weapon.explosion_class = row.weapon_picture;
        weapon.lightmap = row.weapon_extra;
        oa::kingdoms::KingdomsShot shot{};
        shot.weapon = 1;
        shot.live_x = row.shot_live[0];
        shot.live_y = row.shot_live[1];
        shot.live_z = row.shot_live[2];
        shot.step_component_a = row.shot_delta[0];
        shot.step_y = row.shot_delta[1];
        shot.step_component_b = row.shot_delta[2];
        shot.owner = combat::ref_of(world.env.units, &owner);
        shot.owner_byte = row.shot_seat;
        shot.ready_tick = row.shot_ready;

        auto expected = shot;
        auto expected_owner = owner;
        const auto before = unit;
        uint32_t seed = row.runtime_seed;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = changes[row.first_change + i];
            if (change.buffer == row.projectile.buffer) {
                OA_CHECK(change.offset < sizeof expected);
                if (change.offset < sizeof expected)
                    reinterpret_cast<unsigned char*>(&expected)[change.offset] = change.value;
            } else if (change.buffer == row.shot_owner.buffer) {
                OA_CHECK(change.offset < sizeof expected_owner);
                if (change.offset < sizeof expected_owner)
                    reinterpret_cast<unsigned char*>(&expected_owner)[change.offset] = change.value;
            } else {
                const auto offset = change.offset - 20u;
                OA_CHECK(change.buffer == land_mind_runtime && offset < sizeof seed);
                if (offset < sizeof seed)
                    reinterpret_cast<unsigned char*>(&seed)[offset] = change.value;
            }
        }
        OA_CHECK(expected.hit_unit == row.game_last_value);
        expected.hit_unit = combat::ref_of(world.env.units, &unit);
        advance(shot, world.env);
        OA_CHECK(std::memcmp(&shot, &expected, sizeof shot) == 0);
        OA_CHECK(std::memcmp(&owner, &expected_owner, sizeof owner) == 0);
        OA_CHECK(std::memcmp(&unit, &before, sizeof unit) == 0);
        OA_CHECK(world.random_state == seed);
        OA_CHECK(world.plot_calls == 0 && world.step_count == 0);
        OA_CHECK(world.flight_calls.size() == 1 && world.flight_calls[0].shot == &shot);
        OA_CHECK(
            world.wide_shot ==
            (world.visit_wide_unit || std::strcmp(row.name, "wide") == 0 ? &shot : nullptr)
        );

        // The runtime state read is internal to the shared generator.
        std::size_t seen = 0;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = calls[row.first_call + i];
            const auto& args = call.arguments;
            const auto action = static_cast<unsigned>(call.called);
            if (action == land_mind_calls_state) {
                OA_CHECK(call.result.buffer == land_mind_runtime);
                continue;
            }
            OA_CHECK(seen < world.roll_calls.size());
            if (seen >= world.roll_calls.size())
                break;
            const auto actual = world.roll_calls[seen++];
            switch (action) {
            case land_mind_calls_release:
                OA_CHECK(
                    actual.action == RollAction::release && args[0].buffer == row.projectile.buffer
                );
                break;
            case land_mind_calls_sound:
                OA_CHECK(
                    actual.action == RollAction::sound && world.sound == args[0].offset &&
                    world.channel == args[1].offset
                );
                OA_CHECK(args[2].buffer == row.projectile.buffer && args[2].offset == 4);
                OA_CHECK(
                    world.sound_position.x == expected.live_x &&
                    world.sound_position.y == expected.live_y &&
                    world.sound_position.z == expected.live_z
                );
                break;
            case land_stone_calls_class_sound:
                if constexpr (sizeof args / sizeof args[0] >= 4) {
                    OA_CHECK(
                        actual.action == RollAction::class_sound &&
                        world.sound_class == args[0].offset && world.channel == args[2].offset
                    );
                    OA_CHECK(
                        args[1].buffer == row.units_def.buffer &&
                        args[1].offset == offsetof(oa::kingdoms::KingdomsUnitDef, body_type)
                    );
                    OA_CHECK(args[3].buffer == row.projectile.buffer && args[3].offset == 4);
                    OA_CHECK(
                        world.sound_position.x == expected.live_x &&
                        world.sound_position.y == expected.live_y &&
                        world.sound_position.z == expected.live_z
                    );
                } else {
                    OA_CHECK(false);
                }
                break;
            case land_mind_calls_wide:
                OA_CHECK(
                    actual.action == RollAction::wide && args[0].buffer == row.projectile.buffer &&
                    args[1].buffer == -3
                );
                break;
            case land_mind_calls_level:
                OA_CHECK(
                    actual.action == RollAction::level && world.level_unit == &unit &&
                    actual.random_state == row.runtime_seed
                );
                OA_CHECK(
                    args[0].offset == row.game_last.offset && world.level == call.result.offset
                );
                break;
            case land_mind_calls_take:
                OA_CHECK(
                    actual.action == RollAction::take && world.take_unit == &unit &&
                    actual.random_state == seed
                );
                OA_CHECK(
                    world.take_seat == &game.players[row.shot_seat] &&
                    world.take_mode == args[2].offset
                );
                OA_CHECK(
                    args[0].offset == row.game_last.offset &&
                    args[1].offset == row.units_player.offset
                );
                break;
            case land_mind_calls_hit:
                if constexpr (sizeof args / sizeof args[0] == 5) {
                    OA_CHECK(
                        actual.action == RollAction::hit && world.hit_owner == &owner &&
                        world.hit_victim == &unit && actual.random_state == seed
                    );
                    OA_CHECK(
                        args[0].offset == row.shot_owner.offset &&
                        args[1].offset == row.game_last.offset
                    );
                    OA_CHECK(
                        world.hit_damage == args[2].offset && world.hit_kind == args[3].offset &&
                        world.hit_heading == args[4].offset
                    );
                } else {
                    OA_CHECK(false);
                }
                break;
            case land_mind_calls_emit:
                OA_CHECK(
                    actual.action == RollAction::emit && actual.random_state == seed &&
                    world.emits.size() == 1
                );
                if (!world.emits.empty()) {
                    const auto& effect = world.emits.front();
                    OA_CHECK(
                        effect.x == unit.pos_x && effect.y == unit.pos_y && effect.z == unit.pos_z
                    );
                    OA_CHECK(effect.kind == args[1].offset && effect.extra == args[2].offset);
                }
                break;
            default:
                OA_CHECK(false);
            }
        }
        OA_CHECK(seen == world.roll_calls.size());
    }
}

void check_recorded_special_shots() {
    check_landing(
        land_mind_cases, land_mind_changes, land_mind_calls, combat::sim_step_convert_shot
    );
    check_landing(
        land_stone_cases, land_stone_changes, land_stone_calls, combat::sim_step_kind14_shot
    );
    check_landing(
        land_freeze_cases, land_freeze_changes, land_freeze_calls, combat::sim_step_kind15_shot
    );
    check_landing(
        wide_mind_cases, wide_mind_changes, wide_mind_calls, combat::sim_step_convert_shot
    );
    check_landing(
        wide_stone_cases, wide_stone_changes, wide_stone_calls, combat::sim_step_kind14_shot
    );
    check_landing(
        wide_freeze_cases, wide_freeze_changes, wide_freeze_calls, combat::sim_step_kind15_shot
    );
    using namespace oa::kingdoms::sim::combat;
    check_flight(fly_mind_cases, fly_mind_changes, fly_mind_calls, sim_step_convert_shot);
    check_flight(fly_stone_cases, fly_stone_changes, fly_stone_calls, sim_step_kind14_shot);
    check_flight(fly_freeze_cases, fly_freeze_changes, fly_freeze_calls, sim_step_kind15_shot);
    check_rolls(roll_mind_cases, roll_mind_changes, roll_mind_calls, sim_roll_convert_target);
    check_rolls(roll_stone_cases, roll_stone_changes, roll_stone_calls, sim_roll_kind14_damage);
    check_rolls(roll_freeze_cases, roll_freeze_changes, roll_freeze_calls, sim_roll_kind15_damage);
}

void check_apply() {
    World world;
    bind(world);
    oa::kingdoms::KingdomsShot shot{};
    shot.owner_byte = 1;
    shot.weapon = 1;
    world.weapons[1].explosion_class = 6;
    world.weapons[1].lightmap = 8;
    world.units[1].pos_x = 3;
    world.units[1].pos_y = 4;
    world.units[1].pos_z = 5;
    world.level = 0;
    world.random_state = 1;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, nullptr, 1.f, world.env) == 0
    );
    world.units[1].seat_byte = 1;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    world.units[1].seat_byte = 2;
    world.units[1].motion = 0;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind14_damage(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    world.units[1].motion = 1;
    world.defs[1].capability_flags = OA_KINGDOMS_CAP_COMMANDER;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind15_damage(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    world.defs[1].capability_flags = 0;
    world.defs[1].special_flags = OA_KINGDOMS_SPECIAL_CANT_STONE;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind14_damage(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, &world.units[1], 1.f, world.env) ==
        2
    );
    world.defs[1].special_flags = OA_KINGDOMS_SPECIAL_CANT_FREEZE;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind15_damage(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    world.defs[1].special_flags = 0;
    world.units[1].build_remaining = 1.f;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind14_damage(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    world.units[1].build_remaining = 0.f;
    world.units[1].carrier = 4;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    world.random_state = 1;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind14_damage(shot, &world.units[1], 1.f, world.env) ==
        2
    );
    OA_CHECK(world.hit_damage == 1 && world.hit_kind == 14 && world.hit_heading == 0);
    world.units[1].carrier = 0;
    world.defs[1].capability_flags = OA_KINGDOMS_CAP_CANT_CAPTURE;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, &world.units[1], 1.f, world.env) ==
        0
    );
    world.defs[1].capability_flags = 0;
    world.random_state = 8016;
    world.take_count = 0;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, &world.units[1], 1.f, world.env) ==
        1
    );
    OA_CHECK(world.take_count == 0);
    world.random_state = 7916;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind15_damage(shot, &world.units[1], 1.f, world.env) ==
        2
    );
    OA_CHECK(world.hit_kind == 15);
    world.level = 100;
    world.random_state = 9923;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, &world.units[1], 1.f, world.env) ==
        1
    );
    world.level = 0;
    world.random_state = 88;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_convert_target(
            shot, &world.units[1], 0.02f, world.env
        ) == 2
    );
    world.random_state = 20694252;
    OA_CHECK(
        oa::kingdoms::sim::combat::sim_roll_kind14_damage(
            shot, &world.units[1], 0.425f, world.env
        ) == 2
    );
    OA_CHECK(world.emits.back().kind == 6 && world.emits.back().extra == 8);
    OA_CHECK(world.emits.back().x == 3 && world.emits.back().y == 4 && world.emits.back().z == 5);
}

/// air.off-map-targets: past the edge a shot flies on toward another player's aircraft within
/// the margin and strikes one it is inside.
void check_off_map_aircraft() {
    World world;
    bind(world);
    world.env.features = world.features.data();
    world.game->map_tiles_x = world.game->map_tiles_y = 4;
    world.env.calls.plot_at = [](void*, const int32_t*) -> const MapPlot* { return nullptr; };
    auto& unit = world.units[1];
    unit.flags = OA_KINGDOMS_UNIT_ALIVE | 2u;
    unit.def = 1;
    unit.seat_byte = 2;
    unit.cell[0] = -3;
    unit.cell[1] = 1;
    unit.footprint_x = unit.footprint_z = 1;
    unit.pos_y = 100 << 16;
    world.defs[1].extent_min_y = 0;
    world.defs[1].extent_or_model = 20 << 16;
    oa::data::match_rules::MatchRules rules{};
    std::array<oa::kingdoms::KingdomsUnit*, 64> aircraft_room{};
    combat::AircraftList aircraft{.units = aircraft_room};
    world.env.rules = &rules;
    world.env.aircraft = &aircraft;
    const auto probe = [&](int32_t margin, int32_t cell_x, int32_t height, uint8_t owner = 0) {
        rules.air.off_map_targets.margin_cells = margin;
        oa::kingdoms::KingdomsShot shot{};
        shot.weapon = 1;
        shot.owner_byte = owner;
        shot.live_x = cell_x * (1 << 20);
        shot.live_y = height * (1 << 16);
        shot.live_z = 1 << 20;
        const int32_t result = combat::sim_probe_shot_cell(shot, world.env);
        OA_CHECK(shot.hit_unit == (result == 2 ? combat::ref_of(world.env.units, &unit) : 0u));
        return result;
    };
    OA_CHECK(probe(0, -3, 110) == 1);
    OA_CHECK(probe(3, -1, 110) == 0);
    OA_CHECK(probe(3, -3, 110) == 2);
    OA_CHECK(probe(3, -3, 150) == 0);
    OA_CHECK(probe(3, -3, -1) == 1);
    OA_CHECK(probe(2, -2, 110) == 1);
    OA_CHECK(probe(3, -4, 110) == 1);
    OA_CHECK(probe(3, -3, 110, 2) == 1);
}

void check_missing_calls() {
    uint8_t flag = 0;
    EffectLabels labels{{"command", "fire", "joy", "frozen", nullptr}, 5};
    oa::test::expect_not_implemented("command_token", [&] {
        combat::sim_command_bluefire_reload(labels, flag);
    });
    labels.entry[1] = nullptr;
    oa::test::expect_not_implemented("command_token", [&] {
        combat::sim_command_bluefire_reload(labels, flag);
    });
    World world;
    bind(world);
    world.units[1].flags = OA_KINGDOMS_UNIT_ARMED;
    oa::kingdoms::sim::orders::OrderPiece piece{};
    world.env.calls.fire_armed = nullptr;
    oa::test::expect_not_implemented("fire_armed", [&] {
        combat::sim_order_weapon_wait(world.units[1], piece, 0, world.env);
    });
    world.env.calls.fire_armed = on_fire_armed;
    oa::test::expect_not_implemented("sim_tick", [&] {
        world.env.game = nullptr;
        combat::sim_order_weapon_wait(world.units[1], piece, 0, world.env);
    });
    world.env.calls.experience_scale = nullptr;
    world.env.calls.emit_burst = nullptr;
    SpreadSource source{};
    oa::test::expect_not_implemented("emit_burst", [&] {
        oa::kingdoms::sim::combat::cob_emit_piece_burst(source, 0, 0, world.env);
    });
    world.env.damage_scatter = 1;
    world.env.calls.weapon_damage = nullptr;
    oa::kingdoms::KingdomsShot shot{};
    shot.weapon = 1;
    oa::test::expect_not_implemented("weapon_damage", [&] {
        oa::kingdoms::sim::combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    });
    world.env.calls.weapon_damage = on_damage;
    oa::test::expect_not_implemented("damage_scale", [&] {
        world.env.damage_scale = nullptr;
        combat::sim_scatter_weapon_damage(shot, world.units[1], 1.f, world.env);
    });
    oa::test::expect_not_implemented("shot_pool", [&] {
        world.env.pool = nullptr;
        combat::sim_probe_shot_cell(shot, world.env);
    });
    oa::test::expect_not_implemented("game", [&] {
        world.env.game = nullptr;
        combat::sim_probe_shot_cell(shot, world.env);
    });
    oa::test::expect_not_implemented("features", [&] {
        world.env.features = nullptr;
        combat::sim_probe_shot_cell(shot, world.env);
    });
    oa::test::expect_not_implemented("sim_tick", [&] {
        prepare_shot(world, shot);
        world.env.calls.plot_at = [](void* context, const int32_t*) -> const MapPlot* {
            from(context).env.game = nullptr;
            return nullptr;
        };
        combat::sim_step_kind15_shot(shot, world.env);
    });
    world.env.calls.plot_at = nullptr;
    oa::test::expect_not_implemented("plot_at", [&] {
        oa::kingdoms::sim::combat::sim_probe_shot_cell(shot, world.env);
    });
    world.env.pool = nullptr;
    oa::test::expect_not_implemented("shot_pool", [&] {
        oa::kingdoms::sim::combat::sim_compact_shots(world.env);
    });
    world.env.pool = &world.pool;
    oa::test::expect_not_implemented("release_attachment", [&] {
        shot.object_a = static_cast<oa_ref32>(retire_shot_cases[0].shots_a.offset);
        combat::render_release_focus_object(shot, world.env);
    });
    oa::test::expect_not_implemented("render_destroy_effect", [&] {
        shot.effect = static_cast<oa_ref32>(retire_shot_cases[0].shots_effect.offset);
        combat::render_release_focus_object(shot, world.env);
    });
    world.env.calls.run_script = nullptr;
    oa::test::expect_not_implemented("run_script", [&] {
        oa::kingdoms::sim::combat::sim_init_weapon_slots(world.units[1], world.env);
    });
    world.units[1].flags = 0;
    shot.owner = 2;
    shot.ready_tick = 9;
    world.game->sim_tick = 1;
    world.env.calls.release_shot = nullptr;
    oa::test::expect_not_implemented("release_shot", [&] {
        oa::kingdoms::sim::combat::sim_step_convert_shot(shot, world.env);
    });
    world.env.calls.veteran_level = nullptr;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    world.units[1].motion = 1;
    world.units[1].seat_byte = 2;
    shot.owner_byte = 1;
    oa::test::expect_not_implemented("veteran_level", [&] {
        oa::kingdoms::sim::combat::sim_roll_convert_target(shot, &world.units[1], 1.f, world.env);
    });
    world.env.calls.run_script = on_script;
    world.env.calls.after_fire = nullptr;
    world.weapons[1].flags = 0;
    oa::kingdoms::KingdomsWeaponSlot slot{};
    slot.weapon = 1;
    oa::test::expect_not_implemented("after_fire", [&] {
        oa::kingdoms::sim::combat::sim_start_fire_weapon(world.units[1], slot, world.env);
    });
    oa::kingdoms::sim::combat::sim_alloc_weapon_array(world.pool);
    world.env.calls.on_spawn = nullptr;
    ProjectileNotice notice{};
    notice.weapon_index = 0;
    world.units[1].weapons[0].weapon = 1;
    oa::test::expect_not_implemented("on_spawn", [&] {
        oa::kingdoms::sim::combat::sim_spawn_shot(1, world.units[1], notice, world.env);
    });
    world.weapons[1].flags = OA_KINGDOMS_WEAPON_SMOKE_TRAIL;
    world.game->sim_tick = 1;
    shot.smoke_due = 0;
    shot.weapon = 1;
    world.env.calls.emit_smoke = nullptr;
    oa::test::expect_not_implemented("emit_smoke", [&] {
        oa::kingdoms::sim::combat::sim_pulse_weapon_effect(shot, world.env);
    });
}

enum SpellRangeBuffer : int8_t { spell_range_caster, spell_range_spells };

struct SpellRangeCase {
    oa::test::Ref unit{};
    uint32_t slot{};
    oa::test::Ref caster_spell0{};
    oa::test::Ref caster_spell1{};
    oa::test::Ref caster_spell2{};
    int32_t spells_range0{};
    int32_t spells_range1{};
    int32_t spells_range2{};
    int32_t result{};
};

inline const auto& spell_range_cases = reference_file.cases<SpellRangeCase, 6>("spell_range");

enum SpellMinimumBuffer : int8_t { spell_minimum_caster, spell_minimum_spells };

struct SpellMinimumCase {
    oa::test::Ref unit{};
    uint32_t slot{};
    oa::test::Ref caster_spell0{};
    oa::test::Ref caster_spell1{};
    oa::test::Ref caster_spell2{};
    int32_t spells_range0{};
    int32_t spells_range1{};
    int32_t spells_range2{};
    int32_t result{};
};

inline const auto& spell_minimum_cases = reference_file.cases<SpellMinimumCase, 6>("spell_minimum");

void check_spell_range(
    const auto& cases,
    int8_t buffer,
    oa::kingdoms::sim::combat::SpellRange bound,
    int32_t oa::kingdoms::KingdomsWeapon::* field
) {
    using oa::kingdoms::KingdomsUnit;
    using oa::kingdoms::KingdomsWeapon;
    for (const auto& c : cases) {
        KingdomsWeapon spells[4]{};
        spells[1].*field = c.spells_range0;
        spells[2].*field = c.spells_range1;
        spells[3].*field = c.spells_range2;
        KingdomsUnit caster{};
        const decltype(c.caster_spell0) slots[] = {
            c.caster_spell0, c.caster_spell1, c.caster_spell2
        };
        for (size_t i = 0; i < std::size(slots); ++i) {
            OA_CHECK(slots[i].buffer == buffer);
            caster.weapons[i].weapon =
                1 + static_cast<oa_ref32>(slots[i].offset) / sizeof(KingdomsWeapon);
        }
        const WeaponTable table{spells, 4};
        OA_CHECK(
            oa::kingdoms::sim::combat::sim_spell_range(table, caster, c.slot, bound) == c.result
        );
    }
}

} // namespace

int main() {
    using oa::kingdoms::sim::combat::SpellRange;
    using oa::kingdoms::KingdomsWeapon;
    check_spell_range(
        spell_range_cases, spell_range_spells, SpellRange::maximum, &KingdomsWeapon::range
    );
    check_spell_range(
        spell_minimum_cases, spell_minimum_spells, SpellRange::minimum, &KingdomsWeapon::min_range
    );
    check_mark();
    check_range();
    check_claim_and_clear();
    for (const auto& row : retire_shot_cases) {
        check_retirement(row, false);
        check_retirement(row, true);
    }
    check_compact();
    check_arm_and_labels();
    check_spread();
    check_spread_trace();
    check_scatter_owner();
    check_scatter();
    check_attach();
    check_switch();
    check_fire();
    check_spawn();
    check_projectile();
    check_smoke();
    check_shot_impact();
    check_steps_and_handlers();
    check_recorded_special_shots();
    check_apply();
    check_off_map_aircraft();
    check_missing_calls();
    return oa::test::check_exit_status();
}
