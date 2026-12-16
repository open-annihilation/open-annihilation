// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The player walk, the timed effects on one unit, and the shutdown step.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/sim/combat.hpp"
#include "oa/kingdoms/sim/visibility.hpp"
#include "oa/sim/unit_events.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

using namespace oa::kingdoms;
namespace walk = oa::kingdoms::sim::core::walk;
namespace map = oa::kingdoms::sim::map;
namespace movement = oa::kingdoms::sim::movement;
namespace orders = oa::kingdoms::sim::orders;
namespace units = oa::kingdoms::sim::core::units;

constexpr uint32_t walk_mark = 0x10u;
constexpr uint32_t walk_extra = 0x40u;
constexpr uint32_t walk_hold = 0x1000u;
constexpr uint32_t walk_alive = 0x01000000u;
constexpr uint32_t walk_dying = 0x10000000u;
constexpr uint32_t walk_shutdown = 0x20000000u;
constexpr uint32_t not_a_number = 0x7fc00000u;

struct Slot {
    oa_ref32 id = 0;
    void* pointer = nullptr;
};

struct Tally {
    int veteran = 0;
    int32_t level = 0;
    int wind = 0;
    int weapons = 0;
    int send = 0;
    int present = 0;
    int remove = 0;
    int desktop = 0;
    int refresh = 0;
    int pools = 0;
    KingdomsPlayerPool* pool_seen[4] = {};
    int visits = 0;
    int water = 0;
    int heal = 0;
    int script = 0;
    int excluded = 0;
    int key = 0;
    int place = 0;
    int willing_calls = 0;
    int side_calls = 0;
    int cell_calls = 0;
    uint32_t willing = 0x101u;
    uint32_t side_id = 0x10001u;
    uint8_t death_kind = 0;
    int32_t reach = 0;
    const int32_t* position = nullptr;
    KingdomsAdjust* adjusts[4] = {};
    int32_t modes[4] = {};
    float damage = 0.0f;
    int damage_kind = -1;
    int water_kind = -1;
    int water_zero = -1;
    int water_tail = -1;
    uint32_t water_arg = 0;
    char trace[640] = {};
    int trace_len = 0;
    char marks[160] = {};
    int marks_len = 0;
};

Tally g;
Slot g_slots[48];
int g_slot_count = 0;
walk::ScriptMachine* g_machine = nullptr;
KingdomsUnit* g_worker = nullptr;

struct Emitter {
    void (*tick)(Emitter&){};
};

Emitter* g_slot_objects[5] = {};

uint32_t fbits(float value) {
    return std::bit_cast<uint32_t>(value);
}

uint64_t dbits(double value) {
    return std::bit_cast<uint64_t>(value);
}

void append(char* text, int& length, int room, const char* more) {
    const int extra = static_cast<int>(std::strlen(more));
    if (length + extra >= room)
        return;
    std::memcpy(text + length, more, static_cast<std::size_t>(extra));
    length += extra;
    text[length] = '\0';
}

void note(const char* text) {
    append(g.trace, g.trace_len, static_cast<int>(sizeof g.trace), text);
}

void clear_trace() {
    g.trace_len = 0;
    g.trace[0] = '\0';
    g.marks_len = 0;
    g.marks[0] = '\0';
}

// Record slots handed out by `remember` start at 100, so a test can give the
// small ids the unit routines read as seat and definition numbers.
oa_ref32 remember_at(oa_ref32 id, void* pointer) {
    for (int i = 0; i < g_slot_count; ++i) {
        if (g_slots[i].id == id) {
            g_slots[i].pointer = pointer;
            return id;
        }
    }
    g_slots[g_slot_count].id = id;
    g_slots[g_slot_count].pointer = pointer;
    ++g_slot_count;
    return id;
}

oa_ref32 remember(void* pointer) {
    return remember_at(static_cast<oa_ref32>(100 + g_slot_count), pointer);
}

void* on_record(oa_ref32 slot) {
    for (int i = 0; i < g_slot_count; ++i) {
        if (g_slots[i].id == slot)
            return g_slots[i].pointer;
    }
    return nullptr;
}

// The routines the walk calls directly, given parts that note what they are asked.
struct World {
    units::UnitEnv units{};
    KingdomsUnit place_units[3]{};
    KingdomsUnitDef place_defs[2]{};
    KingdomsPlayerPool place_pools[11]{};
    uint32_t draw = 1;
    uint32_t slot_seed = 1;
    sim::combat::ShotEnv shots{};
    sim::visibility::SightHooks sight{};
    sim::visibility::SightQueue queue{};
    movement::FlyerWorld flyers{};
    KingdomsUnitDef flyer_defs[2]{};
    map::MapPlot plots[16]{};
    orders::OrderPiece pieces[4]{};
    uint8_t used[4]{};
    orders::OrderPieceStore store{};
    orders::OrderScript order_script{};
    orders::OrderQueueEnv order_queue{};
    orders::OrderPieceEnv orders{};
    int navigator = 0;
    KingdomsMatchSettings settings{};
    uint32_t grid_link = 0;
    uint8_t los_byte = 0;
    uint16_t sight_word = 0;
};

World w;

void on_activity(void*, KingdomsUnit&, uint8_t bit, int32_t mode) noexcept {
    OA_CHECK(bit == 4);
    note(mode == 0 ? "act0," : "act1,");
}

const KingdomsUnitDef* on_order_def(void*, oa_ref32 def) {
    return static_cast<const KingdomsUnitDef*>(on_record(def));
}

const KingdomsPlayer* on_order_player(void*, oa_ref32 seat) {
    note("order,");
    return static_cast<const KingdomsPlayer*>(on_record(seat));
}

const orders::OrderScript* on_order_script(void*, uint8_t) {
    return &w.order_script;
}

int32_t
on_order_handler(void*, const orders::OrderScript&, uint32_t, orders::OrderPiece&, uint32_t) {
    note("piece,");
    return orders::k_result_shift;
}

void on_navigator_step(void*, void* navigator) {
    OA_CHECK(navigator == &w.navigator);
    note("nav,");
}

uint32_t on_navigator_query(void*, void*) {
    return 0;
}

int32_t on_goal(void*, const movement::LiveNavigator&) {
    note("steer,");
    return 0;
}

int32_t on_terrain(void*, const movement::LiveNavigator&) {
    return 0;
}

void on_motion_phase(void*, KingdomsGame&, int32_t phase) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "p%d,", phase);
    note(buf);
}

void on_unit_quiet(void*, KingdomsUnit&) {
}

void on_unit_slot(void*, KingdomsUnit&, int32_t) {
}

void on_retarget(void*, KingdomsUnit&, uint32_t) {
    note("place,");
    ++g.place;
}

void on_motion_tick(void*, oa_ref32, uint32_t) {
}

uint32_t* on_grid_word(void*, KingdomsUnit&) {
    return &w.grid_link;
}

void on_class_grids(void*, KingdomsUnit&) {
}

void on_unit_pair(void*, KingdomsUnit&, KingdomsUnit&) {
}

void on_unit_mission(void*, KingdomsGame&, KingdomsUnit&) {
}

void on_unit_removed(void*, KingdomsUnit&) {
    ++g.remove;
}

void on_unit_log(void*, const char*, int32_t) {
}

void on_unit_release_machine(void*, oa_ref32) {
}

KingdomsUnitDef* quiet_definitions() {
    static KingdomsUnitDef defs[160];
    return defs;
}

int32_t on_seat_limit(void*, uint32_t, uint32_t, int32_t) {
    return 0;
}

void on_script_run(
    void*, oa_ref32, const char*, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t
) {
}

map::CellPoint* on_piece_position(void*, map::CellPoint* out, const KingdomsUnit&, int32_t) {
    note("piece-at,");
    out->x = 7 << 16;
    out->y = 0;
    out->z = 7 << 16;
    return out;
}

movement::PiecePose* on_piece_pose(void*, movement::PiecePose* out, const KingdomsUnit&, int32_t) {
    out->bank_heading = 0;
    out->pitch = 0;
    return out;
}

// Binds every part of the world to `game` and clears what an earlier test left.
walk::WalkWorld world_for(KingdomsGame& game) {
    w = World{};
    w.units.game = &game;
    w.units.units = w.place_units;
    w.units.unit_count = 3;
    w.units.defs = w.place_defs;
    w.units.def_count = 2;
    w.units.pools = w.place_pools;
    w.units.pool_count = 11;
    w.units.draw_state = &w.draw;
    w.units.slot_seed = &w.slot_seed;
    w.units.shots = &w.shots;
    w.units.sight = &w.sight;
    w.units.sight_queue = &w.queue;
    w.units.settings = &w.settings;
    w.units.los_bytes = &w.los_byte;
    w.units.sight_words = &w.sight_word;
    w.units.map.game = &game;
    w.units.map.definitions = quiet_definitions();
    w.units.map.definition_count = 160;
    w.units.footprint.note_motion_tick = on_motion_tick;
    w.units.footprint.retarget_grid_link = on_retarget;
    w.units.footprint.grid_link = on_grid_word;
    w.units.footprint.stamp_class_grids = on_class_grids;
    w.units.settle.settle_pieces = on_unit_quiet;
    for (KingdomsUnit& unit : w.place_units)
        unit.seat = 1;
    units::UnitCalls& calls = w.units.calls;
    calls.bind_script = on_unit_quiet;
    calls.clear_weapon_words = on_unit_slot;
    calls.ready_weapon_slot = on_unit_slot;
    calls.assign_squad = on_unit_slot;
    calls.send_unit_spawn = on_unit_quiet;
    calls.send_build_complete = on_unit_pair;
    calls.notify_placed = on_unit_quiet;
    calls.mission_placed = on_unit_mission;
    calls.write_log = on_unit_log;
    calls.mission_removed = on_unit_mission;
    calls.notify_removed = on_unit_removed;
    calls.release_script_machine = on_unit_release_machine;
    calls.seat_type_limit = on_seat_limit;
    w.shots.definitions.items = w.place_defs;
    w.shots.definitions.count = 2;
    w.shots.calls.run_script = on_script_run;
    w.flyers.plots = std::span<map::MapPlot>(w.plots);
    w.flyers.definitions.items = w.flyer_defs;
    w.flyers.definitions.count = 2;
    w.flyers.random_state = &w.draw;
    w.store.orders = w.pieces;
    w.store.in_use = w.used;
    w.store.capacity = 4;
    w.order_queue.game = &game;
    w.order_queue.orders = &w.store;
    w.orders.queue = &w.order_queue;
    w.orders.draw_state = &w.draw;
    w.orders.hooks.definition = on_order_def;
    w.orders.hooks.player_for_seat = on_order_player;
    w.orders.hooks.script_by_kind = on_order_script;
    w.orders.hooks.run_handler = on_order_handler;

    walk::WalkWorld world{};
    world.units = &w.units;
    world.flyers = &w.flyers;
    world.plots = std::span<const map::MapPlot>(w.plots);
    world.activity.send = on_activity;
    world.orders = &w.orders;
    world.motion.navigator_step = on_navigator_step;
    world.motion.navigator_query = on_navigator_query;
    world.motion.accumulate_phase = on_motion_phase;
    world.motion.piece_world_position = on_piece_position;
    world.motion.piece_orientation = on_piece_pose;
    world.ground.goal_present = on_goal;
    world.ground.terrain_enabled = on_terrain;
    return world;
}

int32_t on_veteran(void*, const KingdomsUnit&) {
    ++g.veteran;
    return g.level;
}

void on_visit(void*, const int32_t* position, int32_t reach, walk::AreaQuery* query) {
    if (g.visits < 4) {
        g.adjusts[g.visits] = query->adjust;
        g.modes[g.visits] = query->mode;
    }
    g.reach = reach;
    g.position = position;
    if (query->mode == 0)
        query->found = 4;
    ++g.visits;
}

void on_mark(void*, KingdomsPhaseTimer&, int32_t slot) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "m%d,", slot);
    note(buf);
    append(g.marks, g.marks_len, static_cast<int>(sizeof g.marks), buf);
}

void on_wind(void*, KingdomsUnit&) {
    ++g.wind;
}

void on_weapons(void*, KingdomsUnit&) {
    ++g.weapons;
}

void on_send(void*, KingdomsPlayer&) {
    ++g.send;
}

void on_pool(void*, KingdomsPlayerPool& pool) {
    if (g.pools < 4)
        g.pool_seen[g.pools] = &pool;
    ++g.pools;
}

int32_t on_key(void*, int32_t key) {
    OA_CHECK(key == 0x198);
    note("key,");
    return g.key;
}

void on_refresh(void*, int32_t value) {
    OA_CHECK(value == 0);
    ++g.refresh;
}

void on_desktop(void*) {
    ++g.desktop;
}

void on_script(void*, void*, int32_t mode) {
    OA_CHECK(mode == 1);
    note("script,");
    ++g.script;
}

void on_sequence(void*, walk::ScriptSequence& sequence) {
    if (g_machine == nullptr)
        note("seq?,");
    else if (&sequence == &g_machine->ring)
        note("shift,");
    else if (&sequence == &g_machine->foreground)
        note("steady,");
    else if (&sequence == &g_machine->background)
        note("late,");
    else
        note("seq?,");
}

void on_present(void*, KingdomsUnit&) {
    note("present,");
    ++g.present;
}

walk::MissionWater on_mission(void*, const KingdomsGame&) {
    note("mw,");
    return walk::MissionWater{1, 9};
}

void on_water(void*, int32_t zero, KingdomsUnit&, uint32_t argument, int32_t kind, int32_t tail) {
    note("water,");
    ++g.water;
    g.water_zero = zero;
    g.water_arg = argument;
    g.water_kind = kind;
    g.water_tail = tail;
}

void on_damage(void*, KingdomsUnit&, KingdomsUnit&, float amount, int32_t kind) {
    note("heal,");
    ++g.heal;
    g.damage = amount;
    g.damage_kind = kind;
}

uint32_t on_willing(void*, uint8_t seat) {
    OA_CHECK(seat == 4);
    note("will,");
    ++g.willing_calls;
    return g.willing;
}

uint8_t on_side(void*, const KingdomsPlayerInfo&) {
    note("side,");
    return 2;
}

uint32_t on_side_unit(void*, const KingdomsGame&, uint8_t side) {
    OA_CHECK(side == 2);
    note("id,");
    ++g.side_calls;
    return g.side_id;
}

walk::CellPair on_cell(void*, const KingdomsUnitDef&, int16_t, int16_t) {
    note("cell,");
    ++g.cell_calls;
    return walk::CellPair{3, 4};
}

void on_death(void*, KingdomsUnit&, uint8_t kind) {
    ++g.excluded;
    g.death_kind = kind;
}

KingdomsUnit* on_worker(void*, KingdomsUnit&) {
    return g_worker;
}

void on_slot(Emitter& self) {
    for (int i = 0; i < 5; ++i) {
        if (g_slot_objects[i] == &self) {
            char buf[16];
            std::snprintf(buf, sizeof buf, "slot%d,", i);
            note(buf);
            return;
        }
    }
    note("slot?,");
}

void on_open(Emitter&) {
    note("open,");
}

void on_close(Emitter&) {
    note("close,");
}

void reset() {
    g = {};
    g_slot_count = 0;
    g_machine = nullptr;
    g_worker = nullptr;
    for (auto*& slot : g_slot_objects)
        slot = nullptr;
}

walk::WalkHooks quiet() {
    walk::WalkHooks hooks{};
    hooks.veteran_step = 0.1f;
    hooks.record_at = [](void*, walk::RecordKind, oa_ref32 slot) { return on_record(slot); };
    hooks.veteran_level = on_veteran;
    hooks.visit_area = on_visit;
    hooks.phase_mark = on_mark;
    hooks.start_wind_change = on_wind;
    hooks.step_weapons = on_weapons;
    hooks.send_state = on_send;
    hooks.step_pool = on_pool;
    hooks.key_held = on_key;
    hooks.refresh_ui = on_refresh;
    hooks.show_desktop = on_desktop;
    hooks.step_script = on_script;
    hooks.step_sequence = on_sequence;
    hooks.step_emitter = [](void*, oa_ref32 link) {
        auto& slot = *static_cast<Emitter*>(on_record(link));
        slot.tick(slot);
    };
    hooks.show_range = [](void*, const KingdomsUnitDef& def) {
        return static_cast<const KingdomsAdjust*>(on_record(def.show_range));
    };
    hooks.present_unit = on_present;
    hooks.mission_water = on_mission;
    hooks.water_hit = on_water;
    hooks.apply_damage = on_damage;
    hooks.god_willing = on_willing;
    hooks.side_byte = on_side;
    hooks.side_unit = on_side_unit;
    hooks.god_cell = on_cell;
    hooks.announce_death = on_death;
    hooks.worker_target = on_worker;
    return hooks;
}

walk::WalkHooks quiet(KingdomsGame& game) {
    walk::WalkHooks hooks = quiet();
    hooks.world = world_for(game);
    return hooks;
}

void set_countdown(KingdomsUnit& unit, int32_t value) {
    unit.occupy_follow = static_cast<uint32_t>(value);
}

int32_t countdown_of(const KingdomsUnit& unit) {
    return static_cast<int32_t>(unit.occupy_follow);
}

void set_tail(KingdomsUnit& unit, uint8_t kind, uint8_t percent, uint8_t previous) {
    unit.health_extra = 0;
    unit.credit_state = kind;
    unit.place_mark_a = percent;
    unit.place_mark_b = previous;
}

void arm_seat(KingdomsPlayer& player, KingdomsPlayerPool& pool, int status, int index) {
    player.occupied = 1;
    player.status = static_cast<uint8_t>(status);
    player.index = static_cast<uint8_t>(index);
    player.float_object = remember(&pool);
}

void bind_range(
    KingdomsGame& game, KingdomsPlayer& player, KingdomsUnit* begin, KingdomsUnit* end
) {
    player.units_begin = remember(begin);
    player.units_end = remember(end);
    game.unit_array_begin = player.units_begin;
    game.unit_array_end = player.units_end;
}

/// An 80-bit value as the recorded cases state it: the low 64 bits and the
/// sign and exponent.
struct Extended {
    uint64_t low = 0;
    uint16_t high = 0;
};

/// Widens a double exactly. Zero, normal values and NaN are enough here.
Extended widen(double value) {
    const uint64_t bits = dbits(value);
    const auto sign = static_cast<uint16_t>((bits >> 63) << 15);
    const auto exponent = static_cast<uint32_t>((bits >> 52) & 0x7ffu);
    const uint64_t fraction = bits & ((uint64_t{1} << 52) - 1);
    if (exponent == 0 && fraction == 0)
        return Extended{0, sign};
    const uint64_t low = (uint64_t{1} << 63) | (fraction << 11);
    if (exponent == 0x7ffu)
        return Extended{low, static_cast<uint16_t>(sign | 0x7fffu)};
    return Extended{low, static_cast<uint16_t>(sign | (exponent - 1023u + 16383u))};
}

// The program's results for the strength scale.
// Reference cases, generated: set nqpwrtxwyv, 8 cases. Do not edit by hand.
enum UnitStrengthScaleBuffer : int8_t { unit_strength_scale_unit, unit_strength_scale_def };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitStrengthScaleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UnitStrengthScaleCase {
    const char* name{};
    UnitStrengthScaleRef subject{};
    UnitStrengthScaleRef unit_def{};
    /// Bit pattern.
    uint32_t unit_level_override{};
    uint32_t def_special_flags{};
    /// The 80-bit result's low 64 bits.
    uint64_t result_low{};
    /// Its sign and exponent.
    uint16_t result_high{};
    bool veteran_step_written{};
    uint32_t veteran_step_after{};
    /// Index into unit_strength_scale_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UnitStrengthScaleCase unit_strength_scale_cases[] = {
    {"no veterans",
     {unit_strength_scale_unit, 0},
     {unit_strength_scale_def, 0},
     0x00000000u,
     16u,
     0x8000000000000000ull,
     16383u,
     false,
     0,
     0,
     0},
    {"zero override, level 2",
     {unit_strength_scale_unit, 0},
     {unit_strength_scale_def, 0},
     0x00000000u,
     0u,
     0x999999a000000000ull,
     16383u,
     false,
     0,
     0,
     1},
    {"negative zero override, level 4",
     {unit_strength_scale_unit, 0},
     {unit_strength_scale_def, 0},
     0x80000000u,
     0u,
     0xb333334000000000ull,
     16383u,
     false,
     0,
     1,
     1},
    {"override one half",
     {unit_strength_scale_unit, 0},
     {unit_strength_scale_def, 0},
     0x3f000000u,
     0u,
     0x8000000000000000ull,
     16382u,
     false,
     0,
     2,
     0},
    {"override minus one half",
     {unit_strength_scale_unit, 0},
     {unit_strength_scale_def, 0},
     0xbf000000u,
     0u,
     0x8000000000000000ull,
     49150u,
     false,
     0,
     2,
     0},
    {"not-a-number override, level 2",
     {unit_strength_scale_unit, 0},
     {unit_strength_scale_def, 0},
     0x7fc00000u,
     0u,
     0x999999a000000000ull,
     16383u,
     false,
     0,
     2,
     1},
    {"step one half, level 2",
     {unit_strength_scale_unit, 0},
     {unit_strength_scale_def, 0},
     0x00000000u,
     0u,
     0x8000000000000000ull,
     16384u,
     false,
     0,
     3,
     1},
    {"level minus 3, other bits set",
     {unit_strength_scale_unit, 0},
     {unit_strength_scale_def, 0},
     0x00000000u,
     4294967279u,
     0xb333332000000000ull,
     16382u,
     false,
     0,
     4,
     1},
};

enum UnitStrengthScaleCalled : uint8_t { unit_strength_scale_calls_veteran_level };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnitStrengthScaleCall {
    UnitStrengthScaleCalled called{};
    uint8_t argument_count{};
    UnitStrengthScaleRef arguments[1]{};
    UnitStrengthScaleRef result{};
};

inline constexpr UnitStrengthScaleCall unit_strength_scale_calls[] = {
    {unit_strength_scale_calls_veteran_level, 1, {{unit_strength_scale_unit, 0}}, {-1, 2}},
    {unit_strength_scale_calls_veteran_level, 1, {{unit_strength_scale_unit, 0}}, {-1, 4}},
    {unit_strength_scale_calls_veteran_level, 1, {{unit_strength_scale_unit, 0}}, {-1, 2}},
    {unit_strength_scale_calls_veteran_level, 1, {{unit_strength_scale_unit, 0}}, {-1, 2}},
    {unit_strength_scale_calls_veteran_level, 1, {{unit_strength_scale_unit, 0}}, {-1, 4294967293}},
};
// End of reference cases nqpwrtxwyv.

// The program's results for the selection clear.
// Reference cases, generated: set mhqvrnxtgt, 5 cases. Do not edit by hand.
enum ClearSelectedUnitsBuffer : int8_t { clear_selected_units_game, clear_selected_units_units };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearSelectedUnitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearSelectedUnitsCase {
    const char* name{};
    ClearSelectedUnitsRef game_unit_array_begin{};
    ClearSelectedUnitsRef game_unit_array_end{};
    uint32_t units_flags{};
    uint32_t units_flags1{};
    uint32_t units_flags2{};
    uint32_t units_flags3{};
    int32_t result{};
    /// Index into clear_selected_units_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClearSelectedUnitsCase clear_selected_units_cases[] = {
    {"three units, one selected",
     {clear_selected_units_units, 0},
     {clear_selected_units_units, 624},
     1090519248u,
     16u,
     16777216u,
     0u,
     1,
     0,
     1},
    {"grouped first, selected last",
     {clear_selected_units_units, 0},
     {clear_selected_units_units, 312},
     16777280u,
     16777232u,
     0u,
     0u,
     1,
     1,
     2},
    {"every mark on four live units",
     {clear_selected_units_units, 0},
     {clear_selected_units_units, 936},
     16777456u,
     16777471u,
     16777232u,
     16777344u,
     3,
     3,
     4},
    {"one unit",
     {clear_selected_units_units, 0},
     {clear_selected_units_units, 0},
     16777232u,
     0u,
     0u,
     0u,
     1,
     7,
     1},
    {"end before begin",
     {clear_selected_units_units, 624},
     {clear_selected_units_units, 0},
     16777232u,
     0u,
     16777232u,
     0u,
     0,
     8,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearSelectedUnitsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearSelectedUnitsChange clear_selected_units_changes[] = {
    {clear_selected_units_units, 304, 0x00},
    {clear_selected_units_units, 304, 0x00},
    {clear_selected_units_units, 616, 0x00},
    {clear_selected_units_units, 304, 0x20},
    {clear_selected_units_units, 616, 0x2f},
    {clear_selected_units_units, 928, 0x00},
    {clear_selected_units_units, 1240, 0x00},
    {clear_selected_units_units, 304, 0x00},
};
// End of reference cases mhqvrnxtgt.

void check_names() {
    OA_CHECK(walk::not_implemented_routines().empty());
}

void check_notify() {
    struct Watch {
        int object = 0;
        int watched = 0;
        int notified = 0;
        int unlinked = 0;
    };

    Watch kept{};
    kept.object = 1;
    kept.watched = 7;
    const auto tell = [](Watch& order) {
        if (order.object != 0)
            order.notified = 8;
    };
    const auto drop = [](Watch& order) { order.unlinked = 1; };
    oa::sim::unit_events::notify_and_unlink(kept, &Watch::watched, tell, drop);
    OA_CHECK(kept.notified == 8);
    OA_CHECK(kept.unlinked == 1);
    OA_CHECK(kept.watched == 7);

    Watch replaced{};
    replaced.object = 1;
    replaced.watched = 7;
    const auto rewrite = [](Watch& order) {
        order.notified = 8;
        order.watched = 99;
    };
    oa::sim::unit_events::notify_and_unlink(replaced, &Watch::watched, rewrite, drop);
    OA_CHECK(replaced.notified == 8);
    OA_CHECK(replaced.unlinked == 0);
    OA_CHECK(replaced.watched == 99);

    Watch missing{};
    missing.watched = 7;
    oa::sim::unit_events::notify_and_unlink(missing, &Watch::watched, tell, drop);
    OA_CHECK(missing.notified == 0);
    OA_CHECK(missing.unlinked == 1);
}

const KingdomsUnit* g_scale_unit = nullptr;
int32_t g_scale_answer = 0;

int32_t on_scale_veteran(void*, const KingdomsUnit& unit) {
    OA_CHECK(&unit == g_scale_unit);
    ++g.veteran;
    return g_scale_answer;
}

void check_scale() {
    OA_CHECK(fbits(walk::WalkHooks{}.veteran_step) == 0x3dcccccdu);
    for (const UnitStrengthScaleCase& one : unit_strength_scale_cases) {
        reset();
        KingdomsUnit unit{};
        KingdomsUnitDef def{};
        OA_CHECK(one.unit_def.buffer == unit_strength_scale_def);
        unit.def = remember(&def);
        unit.level_override = std::bit_cast<float>(one.unit_level_override);
        def.special_flags = one.def_special_flags;
        walk::WalkHooks hooks = quiet();
        hooks.veteran_level = on_scale_veteran;
        // The case named for the step is the one recorded with a step of one half.
        hooks.veteran_step = std::strcmp(one.name, "step one half, level 2") == 0 ? 0.5f : 0.1f;
        g_scale_unit = &unit;
        g_scale_answer = 0;
        if (one.call_count != 0) {
            const UnitStrengthScaleCall& call = unit_strength_scale_calls[one.first_call];
            OA_CHECK(call.arguments[0].buffer == unit_strength_scale_unit);
            g_scale_answer = static_cast<int32_t>(call.result.offset);
        }
        const Extended result = widen(walk::unit_strength_scale(unit, hooks));
        OA_CHECK(result.low == one.result_low);
        OA_CHECK(result.high == one.result_high);
        OA_CHECK(g.veteran == static_cast<int>(one.call_count));
        OA_CHECK(!one.veteran_step_written);
    }
}

void check_clear() {
    for (const ClearSelectedUnitsCase& one : clear_selected_units_cases) {
        reset();
        KingdomsGame game{};
        KingdomsUnit units[4];
        std::memset(units, 0, sizeof units);
        units[0].flags = one.units_flags;
        units[1].flags = one.units_flags1;
        units[2].flags = one.units_flags2;
        units[3].flags = one.units_flags3;
        const auto at = [&](const ClearSelectedUnitsRef& ref) {
            OA_CHECK(ref.buffer == clear_selected_units_units);
            return &units[ref.offset / static_cast<int64_t>(sizeof(KingdomsUnit))];
        };
        game.unit_array_begin = remember(at(one.game_unit_array_begin));
        game.unit_array_end = remember(at(one.game_unit_array_end));
        uint8_t expected[sizeof units];
        std::memcpy(expected, units, sizeof units);
        for (uint32_t i = one.first_change; i < one.first_change + one.change_count; ++i) {
            const ClearSelectedUnitsChange& change = clear_selected_units_changes[i];
            OA_CHECK(change.buffer == clear_selected_units_units);
            expected[change.offset] = change.value;
        }
        OA_CHECK(walk::clear_selected_units(game, quiet()) == one.result);
        OA_CHECK(std::memcmp(expected, units, sizeof units) == 0);
    }

    reset();
    KingdomsGame game{};
    OA_CHECK(walk::clear_selected_units(game, quiet()) == 0);
}

void check_advance() {
    reset();
    KingdomsGame game{};
    KingdomsUnit units[3]{};
    units[0].flags = 0x01000020u;
    units[1].flags = 0x01000020u;
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[1]);
    walk::advance_selection(game, quiet());
    OA_CHECK(units[0].flags == 0x01000030u);
    OA_CHECK(units[1].flags == 0x01000020u);
    OA_CHECK(g.desktop == 1);

    reset();
    units[0].flags = 0x01000030u;
    units[1].flags = 0x01000020u;
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[1]);
    walk::advance_selection(game, quiet());
    OA_CHECK(units[0].flags == 0x01000020u);
    OA_CHECK(units[1].flags == 0x01000030u);
    OA_CHECK(g.desktop == 1);

    // The program: selected, not selectable, selectable becomes the third selected.
    reset();
    units[0].flags = 0x01000030u;
    units[1].flags = 0x01000000u;
    units[2].flags = 0x01000020u;
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[2]);
    walk::advance_selection(game, quiet());
    OA_CHECK(units[0].flags == 0x01000020u);
    OA_CHECK(units[1].flags == 0x01000000u);
    OA_CHECK(units[2].flags == 0x01000030u);
    OA_CHECK(g.desktop == 1);

    reset();
    KingdomsUnit only{};
    only.flags = 0x01000030u;
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &only, &only);
    walk::advance_selection(game, quiet());
    OA_CHECK(only.flags == 0x01000030u);
    OA_CHECK(g.desktop == 1);

    reset();
    units[0] = {};
    units[1] = {};
    units[0].flags = 0x01000000u;
    units[1].flags = 0x01000000u;
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[1]);
    walk::advance_selection(game, quiet());
    OA_CHECK(units[0].flags == 0x01000000u);
    OA_CHECK(g.desktop == 1);

    reset();
    KingdomsUnit carrier{};
    carrier.flags = 0;
    units[0] = {};
    units[1] = {};
    units[0].flags = 0x01000020u;
    units[0].carrier = remember(&carrier);
    units[1].flags = 0x01000020u;
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[1]);
    walk::advance_selection(game, quiet());
    OA_CHECK((units[0].flags & walk_mark) == 0);
    OA_CHECK(units[1].flags == 0x01000030u);

    reset();
    carrier.flags = 0x04000000u;
    units[0] = {};
    units[0].flags = 0x01000020u;
    units[0].carrier = remember(&carrier);
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[0]);
    walk::advance_selection(game, quiet());
    OA_CHECK(units[0].flags == 0x01000030u);

    // The program: a build time that is not a number counts as zero, so the
    // first unit is selectable and takes the selection.
    reset();
    units[0] = {};
    units[1] = {};
    units[0].flags = 0x01000020u;
    units[0].build_remaining = std::bit_cast<float>(not_a_number);
    units[1].flags = 0x01000020u;
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[1]);
    walk::advance_selection(game, quiet());
    OA_CHECK(units[0].flags == 0x01000030u);
    OA_CHECK(units[1].flags == 0x01000020u);
    OA_CHECK(g.desktop == 1);

    reset();
    units[0].flags = 0x01000030u;
    units[1].flags = 0x01000020u;
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[1]);
    walk::advance_selection(game, quiet());
    OA_CHECK(units[0].flags == 0x01000020u);
    OA_CHECK(units[1].flags == 0x01000030u);
    OA_CHECK(g.desktop == 1);

    reset();
    units[0] = {};
    units[1] = {};
    units[0].flags = 0x01000020u;
    set_countdown(units[0], 3);
    units[1].flags = 0x01000020u;
    game = {};
    game.periodic_seat = 0;
    bind_range(game, game.players[0], &units[0], &units[1]);
    walk::advance_selection(game, quiet());
    OA_CHECK(countdown_of(units[0]) == 3);
    OA_CHECK((units[0].flags & walk_mark) == 0);
    OA_CHECK(units[1].flags == 0x01000030u);
    OA_CHECK(g.desktop == 1);

    reset();
    units[0] = {};
    units[1] = {};
    units[0].flags = 0x01000020u;
    units[1].flags = 0x01000020u;
    game = {};
    game.periodic_seat = 2;
    bind_range(game, game.players[2], &units[1], &units[1]);
    game.players[0].units_begin = remember(&units[0]);
    game.players[0].units_end = game.players[0].units_begin;
    walk::advance_selection(game, quiet());
    OA_CHECK((units[0].flags & walk_mark) == 0);
    OA_CHECK(units[1].flags == 0x01000030u);
    OA_CHECK(g.desktop == 1);
}

void check_flagged() {
    reset();
    KingdomsGame game{};
    KingdomsUnit unit{};
    walk::ScriptMachine machine{};
    Emitter opened{};
    Emitter closing{};
    int script = 1;
    opened.tick = on_open;
    closing.tick = on_close;
    unit.script = remember(&script);
    unit.script_machine = remember(&machine);
    machine.build_emitter = remember(&opened);
    machine.wake_emitter = remember(&closing);
    unit.flags = 0x010000d0u;
    machine.silhouette = 0;
    machine.opacity = std::bit_cast<float>(0x3d4ccccdu);
    walk::sim_step_flagged_unit(game, unit, quiet());
    OA_CHECK(std::strcmp(g.trace, "script,close,") == 0);
    OA_CHECK(fbits(machine.opacity) == 0x3d4ccccdu);
    OA_CHECK((unit.flags & walk_mark) == 0);
    OA_CHECK((unit.flags & walk_extra) != 0);
    OA_CHECK((unit.flags & walk_shutdown) == 0);

    clear_trace();
    machine.silhouette = 1;
    walk::sim_step_flagged_unit(game, unit, quiet());
    OA_CHECK(std::strcmp(g.trace, "close,") == 0);
    OA_CHECK(fbits(machine.opacity) == 0x3ca3d70bu);
    OA_CHECK((unit.flags & walk_shutdown) == 0);

    machine.opacity = std::bit_cast<float>(0x3ca3d70au);
    walk::sim_step_flagged_unit(game, unit, quiet());
    OA_CHECK(fbits(machine.opacity) == 0);
    OA_CHECK((unit.flags & walk_shutdown) != 0);

    machine.opacity = std::bit_cast<float>(not_a_number);
    unit.flags = 0x01000000u;
    walk::sim_step_flagged_unit(game, unit, quiet());
    OA_CHECK(fbits(machine.opacity) == 0);
    OA_CHECK((unit.flags & walk_shutdown) != 0);

    // The program: with no script and the gate clear, the four closing slots
    // are called in order and the opened slot is not. The selection goes.
    reset();
    Emitter slots[5]{};
    for (int i = 0; i < 5; ++i) {
        slots[i].tick = on_slot;
        g_slot_objects[i] = &slots[i];
    }
    walk::ScriptMachine four{};
    KingdomsUnit plain{};
    plain.script_machine = remember(&four);
    four.build_emitter = remember(&slots[0]);
    four.wake_emitter = remember(&slots[1]);
    four.smoke_emitter = remember(&slots[2]);
    four.spray_emitter = remember(&slots[3]);
    four.damage_flame_emitter = remember(&slots[4]);
    plain.flags = 0x01000010u;
    walk::sim_step_flagged_unit(game, plain, quiet());
    OA_CHECK(std::strcmp(g.trace, "slot1,slot2,slot3,slot4,") == 0);
    OA_CHECK(plain.flags == 0x01000000u);
}

void arm_god(KingdomsGame& game, int16_t footprint_x, int16_t footprint_z);

// A seat 0 in status 1 with its pool, and one unit of it, as the program's
// effect cases had them.
struct EffectRig {
    KingdomsGame game{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    KingdomsPlayerInfo info{};
    KingdomsPlayerPool pool{};
    walk::ScriptMachine machine{};
    KingdomsAdjust range{};
};

walk::WalkHooks arm_effects(EffectRig& rig, uint32_t flags) {
    reset();
    rig = EffectRig{};
    walk::WalkHooks hooks = quiet(rig.game);
    KingdomsPlayer& seat = rig.game.players[0];
    arm_seat(seat, rig.pool, 1, 0);
    seat.player_info = remember(&rig.info);
    rig.unit.seat = remember(&seat);
    rig.unit.def = remember(&rig.def);
    rig.unit.script_machine = remember(&rig.machine);
    rig.unit.flags = flags;
    rig.def.max_damage = 100;
    rig.def.show_range = remember(&rig.range);
    g_machine = &rig.machine;
    return hooks;
}

void check_effects() {
    reset();
    KingdomsGame game{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    walk::ScriptMachine machine{};
    unit.def = remember(&def);
    unit.script_machine = remember(&machine);
    unit.flags = 0x01000030u;
    def.max_damage = 200;
    unit.health = 50;
    set_tail(unit, 0, 7, 40);
    game.sim_tick = 0;
    walk::sim_apply_unit_effects(game, unit, quiet(game));
    OA_CHECK(unit.place_mark_a == 25);
    OA_CHECK(unit.place_mark_b == 7);
    OA_CHECK(g.excluded == 0);

    unit.health = -1;
    def.max_damage = 100;
    walk::sim_apply_unit_effects(game, unit, quiet(game));
    OA_CHECK(unit.place_mark_a == 100);

    unit.health = -1;
    def.max_damage = 1;
    walk::sim_apply_unit_effects(game, unit, quiet(game));
    OA_CHECK(unit.place_mark_a == 0);

    unit.health = 200;
    def.max_damage = 100;
    walk::sim_apply_unit_effects(game, unit, quiet(game));
    OA_CHECK(unit.place_mark_a == 100);

    game.sim_tick = 1;
    unit.flags = 0x01000030u;
    unit.build_remaining = 0.0f;
    set_countdown(unit, 1);
    unit.attach_extra = 3;
    walk::sim_apply_unit_effects(game, unit, quiet(game));
    OA_CHECK(countdown_of(unit) == 0);
    OA_CHECK((unit.flags & walk_mark) != 0);
    OA_CHECK(unit.attach_extra == 2);

    unit.flags = 0x01000030u;
    set_countdown(unit, 5);
    walk::sim_apply_unit_effects(game, unit, quiet(game));
    OA_CHECK(countdown_of(unit) == 4);
    OA_CHECK((unit.flags & walk_mark) == 0);

    unit.flags = 0x01001030u;
    set_countdown(unit, 0);
    walk::sim_apply_unit_effects(game, unit, quiet(game));
    OA_CHECK((unit.flags & walk_mark) == 0);
    OA_CHECK((unit.flags & walk_hold) != 0);

    g.excluded = 0;
    unit.flags = 0x01001000u;
    set_tail(unit, 9, 0, 0);
    walk::sim_apply_unit_effects(game, unit, quiet(game));
    OA_CHECK(g.excluded == 1);
    OA_CHECK(g.death_kind == 9);
    OA_CHECK(g.water == 0);

    g.key = 1;
    machine.ring.sequence = 0;
    machine.ring_radius = 7;
    KingdomsAdjust range{};
    range.adjustment = 1.5f;
    range.radius = 20;
    def.show_range = remember(&range);
    walk::sim_apply_unit_effects(game, unit, quiet(game));
    OA_CHECK(machine.ring_radius == 7);
    OA_CHECK(machine.ring.sequence == 0);

    g.key = 0;
    machine.ring.sequence = 1;
    machine.ring_radius = 5;
    walk::sim_apply_unit_effects(game, unit, quiet(game));
    OA_CHECK(machine.ring_radius == 0);
    OA_CHECK(machine.ring.sequence == 0);

    g.key = 1;
    machine.ring.sequence = 1;
    machine.ring_radius = 1;
    range.radius = 10;
    walk::sim_apply_unit_effects(game, unit, quiet(game));
    OA_CHECK(machine.ring_radius == 0);

    g.key = 1;
    machine.ring.sequence = 1;
    machine.ring_radius = 1;
    range.radius = 20;
    walk::sim_apply_unit_effects(game, unit, quiet(game));
    OA_CHECK(machine.ring_radius == 13);
}

// Cases recorded from the program on one unit of a commanded seat.
void check_effects_recorded() {
    EffectRig rig;

    // A selected unit whose build time is not a number keeps the selection.
    walk::WalkHooks hooks = arm_effects(rig, 0x01000030u);
    rig.unit.build_remaining = std::bit_cast<float>(not_a_number);
    rig.game.sim_tick = 1;
    walk::sim_apply_unit_effects(rig.game, rig.unit, hooks);
    OA_CHECK(rig.unit.flags == 0x01000030u);

    // A heal time that is not a number does not heal.
    hooks = arm_effects(rig, 0x01000000u);
    rig.unit.health = 10;
    rig.def.heal_time = std::bit_cast<float>(not_a_number);
    walk::sim_apply_unit_effects(rig.game, rig.unit, hooks);
    OA_CHECK(g.heal == 0);

    // A build time that is not a number counts as finished for the heal.
    hooks = arm_effects(rig, 0x01000000u);
    rig.unit.health = 10;
    rig.def.heal_time = 3.0f;
    rig.unit.build_remaining = std::bit_cast<float>(not_a_number);
    walk::sim_apply_unit_effects(rig.game, rig.unit, hooks);
    OA_CHECK(g.heal == 1);
    OA_CHECK(fbits(g.damage) == 0x3f4ccccbu);
    OA_CHECK(g.damage_kind == 0);

    // Health samples and heals at tick 0, heal time 3.0, previous percent 7.
    struct Sample {
        int16_t health;
        uint32_t max_damage;
        uint8_t percent;
        int heals;
    };

    constexpr Sample samples[] = {
        {199, 200, 99, 1}, {100, 100, 100, 0}, {-1, 100, 100, 0}, {99, 100, 99, 1}
    };
    for (const Sample& one : samples) {
        hooks = arm_effects(rig, 0x01000000u);
        rig.unit.health = one.health;
        rig.def.max_damage = one.max_damage;
        rig.def.heal_time = 3.0f;
        rig.unit.place_mark_a = 7;
        walk::sim_apply_unit_effects(rig.game, rig.unit, hooks);
        OA_CHECK(rig.unit.place_mark_a == one.percent);
        OA_CHECK(rig.unit.place_mark_b == 7);
        OA_CHECK(g.heal == one.heals);
    }

    // The shift sequence: adjustment 1.5 and count 8 give 20, kept by radius 20.
    for (const int32_t radius : {20, 19}) {
        hooks = arm_effects(rig, 0x01000000u);
        rig.game.sim_tick = 1;
        rig.range.adjustment = 1.5f;
        rig.range.radius = radius;
        rig.machine.ring_radius = 8;
        rig.machine.ring.sequence = 1;
        g.key = 1;
        walk::sim_apply_unit_effects(rig.game, rig.unit, hooks);
        OA_CHECK(rig.machine.ring_radius == (radius == 20 ? 20 : 0));
        OA_CHECK(std::strstr(g.trace, "shift,") != nullptr);
    }

    // The god check is read by its low byte and the side's unit by its low word.
    struct God {
        uint32_t willing;
        uint32_t side_id;
        int side_calls;
        int cell_calls;
    };

    constexpr God gods[] = {{0x100u, 0x10001u, 0, 0}, {0x101u, 0x10000u, 1, 0}};
    for (const God& one : gods) {
        hooks = arm_effects(rig, 0x01000000u);
        rig.game.sim_tick = 1;
        rig.def.special_flags = 0x8u;
        rig.unit.seat_byte = 4;
        arm_god(rig.game, 1, 1);
        g.willing = one.willing;
        g.side_id = one.side_id;
        walk::sim_apply_unit_effects(rig.game, rig.unit, hooks);
        OA_CHECK(g.willing_calls == 1);
        OA_CHECK(g.side_calls == one.side_calls);
        OA_CHECK(g.cell_calls == one.cell_calls);
        OA_CHECK(g.place == 0);
    }
}

// Lets the god of definition 1 be placed in slot 2 of the world's units, for
// seat 4. A count gate asks the seat limit, which refuses; slot 1 lies outside
// the seat; the stored mogrium of 2.0 reaches seat 4's pool.
void arm_god(KingdomsGame& game, int16_t footprint_x, int16_t footprint_z) {
    game.unit_defs = remember(w.place_defs);
    game.unit_def_count = 2;
    game.units_per_player = 1;
    KingdomsPlayer& god_seat = game.players[4];
    god_seat.units_begin = 2;
    god_seat.units_end = 2;
    god_seat.unit_limit = 0;
    god_seat.float_object = 5;
    w.place_defs[1].trait_flags = OA_KINGDOMS_TRAIT_ACCEPTED;
    w.place_defs[1].total_allowed = 0xffffffffu;
    w.place_defs[1].footprint_x = footprint_x;
    w.place_defs[1].footprint_z = footprint_z;
    w.place_defs[1].mogrium_storage = 2.0f;
    w.place_units[2].seat = 5;
}

void check_effect_order() {
    reset();
    KingdomsGame game{};
    KingdomsUnit unit{};
    KingdomsUnitDef own{};
    KingdomsPlayerInfo info{};
    walk::ScriptMachine machine{};
    Emitter opened{};
    Emitter closing{};
    KingdomsAdjust range{};
    movement::Motion motion{};
    int script = 1;
    const walk::WalkHooks hooks = quiet(game);
    g_machine = &machine;
    opened.tick = on_open;
    closing.tick = on_close;
    KingdomsPlayer& seat = game.players[0];
    KingdomsPlayerPool pool{};
    arm_seat(seat, pool, 1, 0);
    seat.player_info = remember(&info);
    unit.seat = remember(&seat);
    unit.seat_byte = 4;
    unit.def = remember(&own);
    unit.script = remember(&script);
    unit.script_machine = remember(&machine);
    unit.motion = remember(&motion);
    motion.navigator = remember(&w.navigator);
    unit.flags = 0x01004030u;
    unit.health = 50;
    unit.pos_y = 5 << 16;
    unit.cell[0] = 6;
    unit.cell[1] = 7;
    own.max_damage = 200;
    own.heal_time = 3.0f;
    own.mana_recharge = 2.0f;
    unit.mana_max = 10.0f;
    own.special_flags = 0x8u;
    own.show_range = remember(&range);
    range.adjustment = 1.5f;
    range.radius = 20;
    machine.build_emitter = remember(&opened);
    machine.wake_emitter = remember(&closing);
    machine.smoke_emitter = remember(&closing);
    machine.spray_emitter = remember(&closing);
    machine.damage_flame_emitter = remember(&closing);
    machine.foreground.sequence = 1;
    machine.background.sequence = 1;
    machine.ring.sequence = 1;
    machine.ring_radius = 1;
    unit.flagged_node_list = 1;
    w.used[1] = 1;
    w.pieces[1].marks = 0x20000;
    arm_god(game, 9, 2);
    game.sim_tick = 0;
    game.sea_level = 5;
    game.phase_timer.phase_marks = 1;
    g.key = 1;
    walk::sim_apply_unit_effects(game, unit, hooks);
    OA_CHECK(
        std::strcmp(
            g.trace,
            "m1,script,m26,present,m1,open,close,close,close,close,steady,late,key,shift,m37,"
            "mw,water,heal,act0,m1,order,piece,m32,p38,nav,p41,p41,steer,p40,m38,"
            "will,side,id,cell,place,"
        ) == 0
    );
    OA_CHECK(unit.mana_current == 2.0f);
    OA_CHECK(fbits(g.damage) == 0x3f4ccccbu);
    OA_CHECK(g.damage_kind == 0);
    OA_CHECK(g.water_zero == 0);
    OA_CHECK(g.water_tail == 0);
    OA_CHECK(g.water_kind == 13);
    OA_CHECK(g.water_arg == 9);
    // The program places the god of seat 4 at x 7864320 and z 5242880 for a
    // footprint of 9 by 2 and the cell (3, 4).
    const KingdomsUnit& god = w.place_units[2];
    OA_CHECK(g.place == 1);
    OA_CHECK(god.type_index == 1);
    OA_CHECK(god.pos_x == 7864320);
    OA_CHECK(god.pos_y == 0);
    OA_CHECK(god.pos_z == 5242880);
    OA_CHECK((god.flags & 3u) == 1u);
    OA_CHECK(fbits(w.place_pools[4].level) == 0x40000000u);
    OA_CHECK(god.build_remaining == 0.0f);
    OA_CHECK(game.players[4].unit_limit == 1);
    OA_CHECK(machine.ring_radius == 13);
    OA_CHECK(unit.place_mark_a == 25);
    // The settle after the motion step clears the unit's settle flag.
    OA_CHECK(unit.flags == 0x01000030u);

    // A footprint of 2 by 9: the program places it at x 4194304 and z 8912896.
    reset();
    game = {};
    const walk::WalkHooks again = quiet(game);
    arm_seat(game.players[0], pool, 1, 0);
    game.players[0].player_info = remember(&info);
    unit = {};
    own = {};
    machine = {};
    unit.seat = remember(&game.players[0]);
    unit.seat_byte = 4;
    unit.def = remember(&own);
    unit.script_machine = remember(&machine);
    unit.flags = 0x01000000u;
    own.max_damage = 100;
    own.special_flags = 0x8u;
    arm_god(game, 2, 9);
    game.sim_tick = 1;
    walk::sim_apply_unit_effects(game, unit, again);
    OA_CHECK(g.place == 1);
    OA_CHECK(w.place_units[2].pos_x == 4194304);
    OA_CHECK(w.place_units[2].pos_z == 8912896);
}

// The motion step reads the unit's seat, its own motion and its carrier
// through the links the walk gives it.
void check_motion_links() {
    EffectRig rig;
    movement::Motion motion{};
    walk::WalkHooks hooks = arm_effects(rig, 0x01000000u);
    rig.unit.motion = remember(&motion);
    motion.navigator = remember(&w.navigator);
    rig.game.sim_tick = 1;
    walk::sim_apply_unit_effects(rig.game, rig.unit, hooks);
    OA_CHECK(std::strstr(g.trace, "steer,") != nullptr);
    OA_CHECK(rig.unit.pos_x == 0);

    KingdomsUnit carrier{};
    hooks = arm_effects(rig, 0x01000000u);
    motion = {};
    motion.navigator = remember(&w.navigator);
    rig.unit.motion = remember(&motion);
    rig.unit.carrier = remember(&carrier);
    rig.game.sim_tick = 1;
    walk::sim_apply_unit_effects(rig.game, rig.unit, hooks);
    OA_CHECK(std::strstr(g.trace, "piece-at,") != nullptr);
    OA_CHECK(rig.unit.pos_x == 7 << 16);
    OA_CHECK(rig.unit.pos_z == 7 << 16);
}

void check_water_heal() {
    reset();
    KingdomsGame game{};
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    walk::ScriptMachine machine{};
    KingdomsPlayerPool pool{};
    const walk::WalkHooks hooks = quiet(game);
    KingdomsPlayer& seat = game.players[0];
    arm_seat(seat, pool, 1, 0);
    unit.seat = remember(&seat);
    unit.def = remember(&def);
    unit.script_machine = remember(&machine);
    unit.flags = 0x01000000u;
    unit.health = 10;
    def.max_damage = 100;
    def.heal_time = 3.0f;
    def.trait_flags = 0x1000u;
    game.sim_tick = 0;
    game.sea_level = 5;
    walk::sim_apply_unit_effects(game, unit, hooks);
    OA_CHECK(g.water == 0);
    OA_CHECK(g.heal == 1);
    OA_CHECK(fbits(g.damage) == 0x3f4ccccbu);
    OA_CHECK(g.damage_kind == 0);
    OA_CHECK(g.excluded == 0);

    g.heal = 0;
    def.trait_flags = 0;
    unit.pos_y = 6 << 16;
    walk::sim_apply_unit_effects(game, unit, hooks);
    OA_CHECK(g.water == 0);
    OA_CHECK(g.heal == 1);

    unit.pos_y = 5 << 16;
    walk::sim_apply_unit_effects(game, unit, hooks);
    OA_CHECK(g.water == 1);
    OA_CHECK(g.water_kind == 13);
    OA_CHECK(g.water_zero == 0);
    OA_CHECK(g.water_tail == 0);
    OA_CHECK(g.water_arg == 9);

    g.heal = 0;
    game.sim_tick = 1;
    walk::sim_apply_unit_effects(game, unit, hooks);
    OA_CHECK(g.heal == 0);

    game.sim_tick = 8;
    walk::sim_apply_unit_effects(game, unit, hooks);
    OA_CHECK(g.heal == 1);

    g.heal = 0;
    game.sim_tick = 30;
    walk::sim_apply_unit_effects(game, unit, hooks);
    OA_CHECK(g.heal == 0);
    OA_CHECK(g.water == 2);
}

void check_walk() {
    struct Rig {
        KingdomsGame game{};
        KingdomsUnit unit{};
        KingdomsUnitDef def{};
        walk::ScriptMachine machine{};
        KingdomsPlayerPool pool{};
    };

    Rig rig;
    walk::WalkHooks hooks{};
    const auto start = [&](uint32_t flags, float build, int status) {
        reset();
        rig.game = {};
        rig.unit = {};
        rig.def = {};
        rig.machine = {};
        rig.pool = {};
        hooks = quiet(rig.game);
        arm_seat(rig.game.players[0], rig.pool, status, 0);
        rig.unit.flags = flags;
        rig.unit.build_remaining = build;
        rig.unit.def = remember(&rig.def);
        rig.unit.script_machine = remember(&rig.machine);
        bind_range(rig.game, rig.game.players[0], &rig.unit, &rig.unit);
        rig.game.sim_tick = 1;
        rig.game.map_tiles_x = 4;
        rig.game.map_tiles_y = 4;
        rig.def.special_flags = 0x10u;
        rig.def.max_damage = 100;
    };

    start(0x01000000u, 0.0f, 1);
    rig.def.special_flags = 0;
    g.level = 1;
    rig.unit.attack_scale = 2.0f;
    rig.unit.armor_scale = 4.0f;
    rig.unit.attack_work = 9.0f;
    rig.unit.armor_work = 9.0f;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(fbits(rig.unit.attack_work) == 0x400ccccdu);
    OA_CHECK(fbits(rig.unit.armor_work) == 0x408ccccdu);
    OA_CHECK(g.veteran == 1);
    OA_CHECK(g.wind == 1);
    OA_CHECK(g.weapons == 1);
    OA_CHECK(rig.game.alive_count == 1);

    // The program: a build time that is not a number is finished, so the unit
    // is scaled at level 5 and its income reaches the pool.
    start(0x01000000u, std::bit_cast<float>(not_a_number), 1);
    rig.def.special_flags = 0;
    rig.def.mogrium_income = 3.0f;
    g.level = 5;
    rig.unit.attack_scale = 2.0f;
    rig.unit.armor_scale = 4.0f;
    rig.unit.seat = remember(&rig.game.players[0]);
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(fbits(rig.unit.attack_work) == 0x40400000u);
    OA_CHECK(fbits(rig.unit.armor_work) == 0x40c00000u);
    OA_CHECK(fbits(rig.pool.level) == 0x3dcccccbu);
    OA_CHECK(g.veteran == 1);

    start(0x01000000u, 0.0f, 1);
    rig.def.special_flags = 0;
    rig.def.adjust_armor.radius = 3;
    rig.def.adjust_attack.radius = 3;
    rig.def.adjust_joy.radius = 3;
    rig.game.sim_tick = 30;
    rig.unit.pos_x = 123;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(g.visits == 4);
    OA_CHECK(g.adjusts[0] == &rig.def.adjust_armor);
    OA_CHECK(g.adjusts[1] == &rig.def.adjust_attack);
    OA_CHECK(g.adjusts[2] == &rig.def.adjust_joy);
    OA_CHECK(g.adjusts[3] == &rig.def.adjust_joy);
    OA_CHECK(g.modes[0] == 0);
    OA_CHECK(g.modes[3] == 1);
    OA_CHECK(g.reach == 196608);
    OA_CHECK(g.position == &rig.unit.pos_x);

    start(0x01000000u, 0.0f, 1);
    rig.def.adjust_armor.radius = 3;
    rig.def.adjust_attack.radius = 3;
    rig.def.adjust_joy.radius = 3;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(g.visits == 2);

    start(0x01000000u, 0.0f, 1);
    rig.def.mogrium_income = 30.0f;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(fbits(rig.pool.level) == 0x3f7ffffeu);
    OA_CHECK(dbits(rig.pool.total) == 0x3fefffffca501acbull);
    OA_CHECK(fbits(rig.pool.produced) == 0x3f7ffffeu);
    OA_CHECK(fbits(rig.pool.cap) == 0x3f800000u);

    start(0x01000000u, 0.0f, 1);
    rig.def.mogrium_storage = 5.0f;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(fbits(rig.pool.cap) == 0x40a00000u);
    OA_CHECK(fbits(rig.pool.ratio) == 0x3f800000u);

    start(0x01000000u, 0.0f, 1);
    rig.pool.level = std::bit_cast<float>(0x3e800000u);
    rig.pool.gate = 1.0f;
    rig.def.mogrium_income = 30.0f;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(fbits(rig.pool.level) == 0x3e800000u);
    OA_CHECK(dbits(rig.pool.total) == 0);

    start(0x01000000u, 0.0f, 1);
    rig.pool.gate = std::bit_cast<float>(not_a_number);
    rig.def.mogrium_income = 6.0f;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(fbits(rig.pool.level) == 0x3e4ccccbu);
    OA_CHECK(dbits(rig.pool.total) == 0x3fc999996ea67bd6ull);

    start(0x01000000u, 0.0f, 1);
    KingdomsUnit target{};
    KingdomsUnitDef target_def{};
    target.def = remember(&target_def);
    target_def.build_rate = 3.0f;
    target_def.build_cost = 5.0f;
    rig.def.worker_time = 2.0f;
    rig.unit.activity = 0x08u;
    g_worker = &target;
    rig.pool.level = std::bit_cast<float>(0x3e800000u);
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(fbits(rig.pool.ratio) == 0x3e800001u);
    OA_CHECK(fbits(rig.pool.level) == 0x3e800000u);
    OA_CHECK(dbits(rig.pool.total) == 0);

    // A yard-solid unit at cell (1, 0) whose cell continues the feature of
    // cell (0, 0). The program's results for each feature word and sacred value.
    struct Sacred {
        float sacred;
        uint16_t anchor;
        uint16_t here;
        uint32_t level;
        uint64_t total;
    };

    constexpr Sacred sacred_cases[] = {
        {2.0f, 0, 0xfffe, 0x3e888888u, 0x3fd11110f46efd39ull},
        {2.0f, 0xfffa, 0xfffe, 0, 0},
        {0.0f, 0, 0, 0, 0},
        {2.0f, 0, 0, 0x3e888888u, 0x3fd11110f46efd39ull},
    };
    KingdomsFeature feature{};
    for (const Sacred& one : sacred_cases) {
        start(0x01000000u, 0.0f, 1);
        feature = {};
        feature.sacred_site = one.sacred;
        feature.footprint_x = 1;
        feature.footprint_z = 1;
        rig.game.feature_defs = remember(&feature);
        rig.game.feature_def_count = 1;
        rig.def.capability_flags = 0x80000000u;
        rig.def.mogrium_income = 4.0f;
        rig.def.mogrium_storage = 5.0f;
        rig.unit.footprint_x = 1;
        rig.unit.footprint_z = 1;
        rig.unit.cell[0] = 1;
        rig.unit.cell[1] = 0;
        w.plots[0].feature = one.anchor;
        w.plots[1].feature = one.here;
        w.plots[1].back_x = 1;
        walk::sim_step_units_and_send_state(rig.game, hooks);
        OA_CHECK(fbits(rig.pool.level) == one.level);
        OA_CHECK(dbits(rig.pool.total) == one.total);
    }

    // A footprint of two cells: the first holds feature 1 with sacred site
    // 2.0, the second feature 0 with 0.0. The program counts only the first
    // and adds its income: level 0x3e888888.
    KingdomsFeature pair[2]{};
    start(0x01000000u, 0.0f, 1);
    pair[1].sacred_site = 2.0f;
    pair[1].footprint_x = 1;
    pair[1].footprint_z = 1;
    pair[0].footprint_x = 1;
    pair[0].footprint_z = 1;
    rig.game.feature_defs = remember(pair);
    rig.game.feature_def_count = 2;
    rig.def.capability_flags = 0x80000000u;
    rig.def.mogrium_income = 4.0f;
    rig.unit.footprint_x = 2;
    rig.unit.footprint_z = 1;
    w.plots[0].feature = 1;
    w.plots[1].feature = 0;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(fbits(rig.pool.level) == 0x3e888888u);
    OA_CHECK(dbits(rig.pool.total) == 0x3fd11110f46efd39ull);

    start(0x01000000u, 0.0f, 1);
    feature = {};
    feature.sacred_site = 2.0f;
    feature.footprint_x = 1;
    feature.footprint_z = 1;
    rig.game.feature_defs = remember(&feature);
    rig.game.feature_def_count = 0;
    rig.def.capability_flags = 0x80000000u;
    rig.def.mogrium_income = 4.0f;
    rig.def.mogrium_storage = 5.0f;
    rig.unit.footprint_x = 1;
    rig.unit.footprint_z = 1;
    w.plots[0].feature = 0;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(fbits(rig.pool.level) == 0);
    OA_CHECK(fbits(rig.pool.cap) == 0x40a00000u);

    start(0x01000000u, 0.0f, 1);
    rig.game.feature_defs = remember(&feature);
    rig.def.capability_flags = 0x80000000u;
    rig.def.mogrium_income = 4.0f;
    rig.unit.footprint_x = 1;
    rig.unit.footprint_z = 1;
    w.plots[0].feature = 0xfffd;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(fbits(rig.pool.level) == 0);

    start(0x01000000u, 0.0f, 1);
    feature.footprint_x = 3;
    feature.footprint_z = 1;
    feature.sacred_site = 2.0f;
    rig.game.feature_defs = remember(&feature);
    rig.game.feature_def_count = 1;
    rig.def.capability_flags = 0x80000000u;
    rig.def.mogrium_income = 4.0f;
    rig.unit.footprint_x = 2;
    rig.unit.footprint_z = 1;
    w.plots[0].feature = 0;
    w.plots[1].feature = 0;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(fbits(rig.pool.level) == 0);

    start(0x01000000u, 0.0f, 1);
    rig.def.capability_flags = 0x80000000u;
    rig.def.mogrium_income = 4.0f;
    rig.def.mogrium_storage = 5.0f;
    rig.unit.footprint_x = 0;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(fbits(rig.pool.level) == 0);
    OA_CHECK(fbits(rig.pool.cap) == 0x40a00000u);

    // A unit whose shutdown has finished is removed through the unit routines,
    // which name its seat by number.
    start(0x31001010u, 1.0f, 1);
    rig.unit.seat = 1;
    rig.game.players[0].unit_limit = 5;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(g.remove == 1);
    OA_CHECK((rig.unit.flags & walk_alive) == 0);
    OA_CHECK(rig.game.players[0].unit_limit == 4);
    OA_CHECK(g.present == 0);
    OA_CHECK(g.wind == 0);
    OA_CHECK(rig.game.alive_count == 1);

    start(0x11001010u, 1.0f, 1);
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(g.remove == 0);
    OA_CHECK(g.present == 0);
    OA_CHECK(g.wind == 0);
    OA_CHECK((rig.unit.flags & walk_mark) == 0);
    OA_CHECK(rig.game.alive_count == 1);

    start(0x11000000u, 1.0f, 1);
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(g.wind == 1);
    OA_CHECK(g.present == 1);
    OA_CHECK(g.weapons == 1);
    OA_CHECK((rig.unit.flags & walk_dying) == 0);
    OA_CHECK((rig.unit.flags & walk_alive) != 0);

    start(0x01000000u, 1.0f, 3);
    w.flyer_defs[1].trait_flags = 0x800u;
    w.flyer_defs[1].max_damage = 100;
    rig.unit.def = remember_at(1, &w.flyer_defs[1]);
    rig.unit.stage = static_cast<int8_t>(11);
    rig.game.send_enable = 0x01u;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(g.wind == 1);
    OA_CHECK(g.weapons == 0);
    OA_CHECK(g.send == 0);
    OA_CHECK(static_cast<uint8_t>(rig.unit.stage) == 11);
    OA_CHECK(rig.unit.saved_cell_x == 0xd8f1u);

    start(0x01000000u, 1.0f, 2);
    rig.game.send_enable = 0x01u;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(g.weapons == 1);
    OA_CHECK(g.send == 1);

    reset();
    KingdomsGame game{};
    hooks = quiet(game);
    KingdomsPlayerPool empty_pool{};
    arm_seat(game.players[0], empty_pool, 1, 0);
    empty_pool.cap = std::bit_cast<float>(0x40e00000u);
    game.sim_tick = 1;
    walk::sim_step_units_and_send_state(game, hooks);
    OA_CHECK(fbits(empty_pool.cap) == 0x3f800000u);
    OA_CHECK(fbits(empty_pool.ratio) == 0x3f800000u);
    OA_CHECK(g.wind == 0);

    reset();
    KingdomsUnit skipped{};
    KingdomsUnit walked{};
    KingdomsUnitDef def{};
    walk::ScriptMachine machine{};
    KingdomsPlayerPool pool_skip{};
    KingdomsPlayerPool pool_walk{};
    game = {};
    hooks = quiet(game);
    game.players[10].occupied = 1;
    game.players[10].status = 1;
    game.players[10].index = 0;
    arm_seat(game.players[0], pool_skip, 1, 10);
    pool_skip.cap = std::bit_cast<float>(0x40e00000u);
    def.special_flags = 0x10u;
    def.max_damage = 100;
    const oa_ref32 def_id = remember(&def);
    const oa_ref32 machine_id = remember(&machine);
    skipped.flags = 0x01000000u;
    skipped.build_remaining = 1.0f;
    skipped.def = def_id;
    skipped.script_machine = machine_id;
    bind_range(game, game.players[0], &skipped, &skipped);
    arm_seat(game.players[9], pool_walk, 1, 9);
    pool_walk.cap = std::bit_cast<float>(0x40800000u);
    walked.flags = 0x01000000u;
    walked.build_remaining = 1.0f;
    walked.def = def_id;
    walked.script_machine = machine_id;
    bind_range(game, game.players[9], &walked, &walked);
    game.sim_tick = 1;
    walk::sim_step_units_and_send_state(game, hooks);
    OA_CHECK(g.wind == 1);
    OA_CHECK(game.alive_count == 1);
    OA_CHECK(fbits(pool_skip.cap) == 0x40e00000u);
    OA_CHECK(fbits(pool_walk.cap) == 0x3f800000u);

    reset();
    game = {};
    hooks = quiet(game);
    game.refresh_gate = 0x01u;
    game.refresh_timer = 1;
    walk::sim_step_units_and_send_state(game, hooks);
    OA_CHECK(game.refresh_timer == 90);
    OA_CHECK(g.desktop == 1);
    OA_CHECK(g.refresh == 1);

    reset();
    game = {};
    hooks = quiet(game);
    game.refresh_gate = 0x01u;
    game.refresh_timer = 2;
    walk::sim_step_units_and_send_state(game, hooks);
    OA_CHECK(game.refresh_timer == 1);
    OA_CHECK(g.desktop == 0);
    OA_CHECK(g.refresh == 0);

    reset();
    game = {};
    hooks = quiet(game);
    game.refresh_gate = 0x01u;
    game.refresh_timer = 2;
    g.key = 1;
    walk::sim_step_units_and_send_state(game, hooks);
    OA_CHECK(game.refresh_timer == 2);
    OA_CHECK(g.desktop == 0);
    OA_CHECK(g.refresh == 0);
}

// Cases recorded from the program for the seat walk.
void check_walk_recorded() {
    struct Seat {
        KingdomsGame game{};
        KingdomsUnit units[5]{};
        KingdomsUnitDef def{};
        walk::ScriptMachine machines[5]{};
        KingdomsPlayerPool pools[4]{};
    };

    static Seat rig;
    walk::WalkHooks hooks{};
    const auto start = [&](int count) {
        reset();
        rig = Seat{};
        hooks = quiet(rig.game);
        KingdomsPlayer& player = rig.game.players[0];
        arm_seat(player, rig.pools[0], 1, 0);
        bind_range(rig.game, player, &rig.units[0], &rig.units[count - 1]);
        rig.def.max_damage = 100;
        rig.def.special_flags = 0x10u;
        for (int k = 0; k < count; ++k) {
            rig.units[k].seat = remember(&player);
            rig.units[k].def = remember(&rig.def);
            rig.units[k].script_machine = remember(&rig.machines[k]);
        }
        rig.game.sim_tick = 1;
    };

    // The unit, its definition, model and seat, and the pool all have the
    // same reference. The array walk uses a position, the seat an index.
    start(1);
    auto& first = rig.game.players[0];
    first.units_begin = first.units_end = first.float_object = 1;
    auto& live = rig.units[1];
    live.flags = OA_KINGDOMS_UNIT_ALIVE | walk::selected_mark | walk::selectable_mark;
    rig.units[0].flags = OA_KINGDOMS_UNIT_ALIVE | walk::selected_mark;
    live.seat = live.def = live.script_machine = 1;
    rig.game.unit_array_begin = rig.game.unit_array_end = 1;
    rig.def.mogrium_storage = 17.0f;
    hooks.context = &rig;
    hooks.record_at = [](void* context, walk::RecordKind kind, oa_ref32 ref) -> void* {
        OA_CHECK(context == &rig && ref == 1);
        auto& state = *static_cast<Seat*>(context);
        switch (kind) {
        case walk::RecordKind::unit_position:
            return &state.units[0];
        case walk::RecordKind::seat_index:
            return &state.units[1];
        case walk::RecordKind::pool:
            return &state.pools[0];
        case walk::RecordKind::definition:
            return &state.def;
        case walk::RecordKind::model:
            return &state.machines[0];
        case walk::RecordKind::player:
            return &state.game.players[0];
        default:
            OA_CHECK(false);
            return nullptr;
        }
    };
    hooks.step_pool = [](void* context, KingdomsPlayerPool& pool) {
        OA_CHECK(context == &rig && &pool == &rig.pools[0]);
        OA_CHECK(pool.cap == 17.0f);
        ++g.pools;
    };
    // Seat status three steps the unit without asking the order queue.
    first.status = 3;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(g.pools == 1 && g.wind == 1 && g.present == 1);
    OA_CHECK(walk::clear_selected_units(rig.game, hooks) == 1);
    OA_CHECK((rig.units[0].flags & walk::selected_mark) == 0);
    OA_CHECK((live.flags & walk::selected_mark) != 0);

    // A dead unit between two live ones is neither counted, copied nor stepped.
    start(3);
    for (int k = 0; k < 3; ++k) {
        rig.units[k].flags = k == 1 ? 0u : 0x01000000u;
        rig.units[k].attack_work = 9.0f;
        rig.units[k].armor_work = 9.0f;
        rig.units[k].attack_scale = 2.0f;
        rig.units[k].armor_scale = 4.0f;
    }
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(rig.game.alive_count == 2);
    OA_CHECK(fbits(rig.units[0].attack_work) == 0x40000000u);
    OA_CHECK(fbits(rig.units[0].armor_work) == 0x40800000u);
    OA_CHECK(fbits(rig.units[1].attack_work) == 0x41100000u);
    OA_CHECK(fbits(rig.units[1].armor_work) == 0x41100000u);
    OA_CHECK(fbits(rig.units[2].attack_work) == 0x40000000u);
    OA_CHECK(fbits(rig.units[2].armor_work) == 0x40800000u);
    OA_CHECK(g.wind == 2);
    OA_CHECK(g.weapons == 2);
    OA_CHECK(g.present == 2);

    // The phase marks of one live unit, and with a flyer the same marks.
    for (const uint32_t traits : {0u, 0x800u}) {
        start(1);
        rig.units[0].flags = 0x01000000u;
        rig.units[0].build_remaining = 1.0f;
        rig.game.phase_timer.phase_marks = 1;
        if (traits != 0) {
            w.flyer_defs[1].trait_flags = traits;
            w.flyer_defs[1].max_damage = 100;
            w.flyer_defs[1].special_flags = 0x10u;
            rig.units[0].def = remember_at(1, &w.flyer_defs[1]);
        }
        walk::sim_step_units_and_send_state(rig.game, hooks);
        OA_CHECK(std::strcmp(g.marks, "m1,m36,m19,m1,m37,m1,m32,m1,m28,") == 0);
    }

    // An excluded live flyer of a commanded seat keeps its saved count.
    start(1);
    w.flyer_defs[1].trait_flags = 0x800u;
    w.flyer_defs[1].max_damage = 100;
    rig.units[0].def = remember_at(1, &w.flyer_defs[1]);
    rig.units[0].flags = 0x01001000u;
    rig.units[0].build_remaining = 1.0f;
    rig.units[0].stage = 11;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(rig.units[0].stage == 11);
    OA_CHECK(g.excluded == 1);

    // Four flyers on a map of 4 by 4. The first is on the ground, so its track
    // count stays 0; the second is in the air over a cell already marked full,
    // so its count becomes -1; the last two share a cell, so each count is 1.
    // The program adjusts saved counts 11, 11, 5 and 128 with track counts 0,
    // -1, 1 and 1 to 8, 24, 6 and 0.
    start(5);
    rig.game.map_tiles_x = 4;
    rig.game.map_tiles_y = 4;
    w.flyer_defs[1].trait_flags = 0x800u;
    w.flyer_defs[1].max_damage = 100;
    w.flyer_defs[1].special_flags = 0x10u;
    w.flyers.units.begin = &rig.units[0];
    w.flyers.units.end = &rig.units[4];
    w.plots[0].air_unit = 0xffffu;
    const int8_t saved[5] = {0, 11, 11, 5, static_cast<int8_t>(0x80)};
    const uint32_t occupy[5] = {0, 0, 2, 2, 2};
    const int16_t cells[5] = {0, 1, 0, 10, 10};
    rig.game.players[0].units_begin = remember(&rig.units[1]);
    for (int k = 1; k < 5; ++k) {
        KingdomsUnit& flyer = rig.units[k];
        flyer.def = remember_at(1, &w.flyer_defs[1]);
        flyer.flags = 0x01000000u | occupy[k];
        flyer.build_remaining = 1.0f;
        flyer.slot_index = static_cast<uint16_t>(k);
        flyer.footprint_x = 1;
        flyer.footprint_z = 1;
        flyer.cell[0] = static_cast<int16_t>(cells[k] % 4);
        flyer.cell[1] = static_cast<int16_t>(cells[k] / 4);
        flyer.saved_cell_x = 0xd8f1u;
        flyer.saved_cell_z = 0xd8f1u;
        flyer.stage = saved[k];
    }
    // The first two flyers last stood at cell (2, 1) and the first one's slot
    // is still there. The walk clears the footprints they last wrote, so that
    // cell empties.
    rig.units[1].saved_cell_x = 2;
    rig.units[1].saved_cell_z = 1;
    rig.units[2].saved_cell_x = 2;
    rig.units[2].saved_cell_z = 1;
    w.plots[6].air_unit = 1;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(w.plots[6].air_unit == 0);
    OA_CHECK(rig.units[1].track_count == 0);
    OA_CHECK(rig.units[2].track_count == -1);
    OA_CHECK(rig.units[3].track_count == 1);
    OA_CHECK(rig.units[4].track_count == 1);
    OA_CHECK(static_cast<uint8_t>(rig.units[1].stage) == 8);
    OA_CHECK(static_cast<uint8_t>(rig.units[2].stage) == 24);
    OA_CHECK(static_cast<uint8_t>(rig.units[3].stage) == 6);
    OA_CHECK(static_cast<uint8_t>(rig.units[4].stage) == 0);

    // Seats 0 and 2 are in play and each steps its own pool once. Seat 1 has
    // status 0 and seat 3 the missing-player index: neither does.
    reset();
    rig = Seat{};
    hooks = quiet(rig.game);
    const uint8_t statuses[4] = {1, 0, 3, 1};
    const uint8_t indexes[4] = {0, 1, 2, 10};
    for (int i = 0; i < 4; ++i) {
        KingdomsPlayer& player = rig.game.players[i];
        arm_seat(player, rig.pools[i], statuses[i], indexes[i]);
        player.units_begin = remember(&rig.units[1]);
        player.units_end = remember(&rig.units[0]);
    }
    rig.game.sim_tick = 1;
    walk::sim_step_units_and_send_state(rig.game, hooks);
    OA_CHECK(g.pools == 2);
    OA_CHECK(g.pool_seen[0] == &rig.pools[0]);
    OA_CHECK(g.pool_seen[1] == &rig.pools[2]);
}

} // namespace

void check_player_walk() {
    check_names();
    check_notify();
    check_scale();
    check_clear();
    check_advance();
    check_flagged();
    check_effects();
    check_effects_recorded();
    check_effect_order();
    check_motion_links();
    check_water_heal();
    check_walk();
    check_walk_recorded();
}
