// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Issuing a building and seeking a site.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <csignal>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::orders::BuildOrderNode;
using oa::kingdoms::sim::orders::BuildSiteHooks;
using oa::kingdoms::sim::orders::BuildSquad;
using oa::kingdoms::sim::orders::BuildOrderKind;
using oa::kingdoms::sim::orders::SitePoint;
using oa::kingdoms::sim::orders::SquadInner;
using oa::kingdoms::sim::orders::SquadPace;
using oa::kingdoms::sim::orders::SquadState;
using oa::kingdoms::sim::orders::BuildSquadTable;
using oa::kingdoms::sim::orders::build_search_radius;
using oa::kingdoms::sim::orders::build_sites_not_implemented;
using oa::kingdoms::sim::orders::build_spacing;
using oa::kingdoms::sim::orders::build_spacing_scaled;
using oa::kingdoms::sim::orders::find_empty_high_squad_slot;
using oa::kingdoms::sim::orders::issue_scattered_build;
using oa::kingdoms::sim::orders::nearest_builder_squad;
using oa::kingdoms::sim::orders::nearest_builder_squad_under_quota;
using oa::kingdoms::sim::orders::open_builder_slot;
using oa::kingdoms::sim::orders::paired_squad_count;
using oa::kingdoms::sim::orders::remember_build_unit;
using oa::kingdoms::sim::orders::saved_build_unit;
using oa::kingdoms::sim::orders::sim_gate_building_build;
using oa::kingdoms::sim::orders::sim_issue_building_build;
using oa::kingdoms::sim::orders::sim_seek_build_site;
using oa::kingdoms::sim::orders::squad_has_yard_solid_piece;

namespace {

KingdomsGame g_game{};

constexpr int k_calls = 48;

struct ScriptCall {
    int32_t kind = 0;
    uint8_t byte = 0;
    SitePoint point{};
};

struct QueueCall {
    uint32_t word = 0;
    int32_t second = 0;
    int32_t sixth = 0;
    int32_t seventh = 0;
    SitePoint point{};
};

struct FootCall {
    uint32_t slot_word = 0;
    uint32_t cell_word = 0;
    int32_t one = 0;
    int32_t zero = 0;
};

struct World {
    BuildSiteHooks hooks{};
    SquadPace pace{};
    SquadInner inner{};
    BuildSquadTable table{};
    SquadState state{};
    BuildSquad squad{};
    BuildSquad band[0x50]{};
    SquadState band_state[0x50]{};
    KingdomsUnitDef self{};
    KingdomsUnitDef pieces[8]{};
    KingdomsWeapon weapon{};
    KingdomsUnit unit{};
    KingdomsUnit pool[4]{};
    KingdomsUnit nearby{};
    KingdomsUnit selected[2]{};
    KingdomsUnit* gathered_ptr[2]{};
    BuildOrderNode node{};
    BuildOrderNode second_node{};
    BuildOrderKind kind{};
    SitePoint placed{};
    int32_t measure = 0;
    int32_t measure_which = 0;
    int position_calls = 0;
    int position_fail_after = -1;
    SitePoint position_out{};
    int order_node_calls = 0;
    int order_kind_calls = 0;
    int order_count_calls = 0;
    int32_t order_count_value = 0;
    int piece_calls = 0;
    int32_t piece_flags[4]{};
    uint32_t piece_values[2]{0, 0};
    int class_calls = 0;
    int32_t class_value = 0;
    int place_calls = 0;
    int32_t place_radius = 0;
    uint8_t place_result = 1;
    int probe_calls = 0;
    int32_t probe_origin = 0;
    int32_t probe_ones = 0;
    int32_t probe_cell = 0;
    int32_t probe_foot = 0;
    int32_t probe_one = 0;
    int32_t probe_water = 0;
    uint8_t probe_result = 1;
    void* motion = nullptr;
    int phase_calls = 0;
    int32_t phases[4]{};
    int clear_calls = 0;
    int gather_calls = 0;
    int32_t gather_radius = 0;
    uint8_t gather_marker = 0;
    int32_t gather_count = 0;
    int release_calls = 0;
    int foot_calls = 0;
    FootCall feet[k_calls]{};
    int32_t foot_result = 0;
    int script_calls = 0;
    ScriptCall scripts[k_calls]{};
    uint8_t script_byte = 1;
    int queue_calls = 0;
    QueueCall queues[k_calls]{};
    int issue_calls = 0;
    const char* issued_name = nullptr;
    int note_calls = 0;
    int32_t note_slot = -1;
    int32_t note_zero = -1;
    const SquadInner* note_inner = nullptr;
    int position_band_calls = 0;
    int32_t band_x[0x50]{};
    uint8_t band_position_ok[0x50]{};
    int weapon_slot = -1;
    int behavior_calls = 0;
    uint8_t behavior = 0;
    int reach_calls = 0;
    int32_t reach = 1;
    int cost_calls = 0;
    float costs[2]{};
    int id_calls = 0;
    const char* id_name = nullptr;
    uint8_t id_value = 0;
    KingdomsUnit* node_unit = nullptr;
};

World* g_world = nullptr;

void reset(World& w) {
    w = World{};
    w.hooks.context = &w;
    w.inner.pace = &w.pace;
    w.table.inner = &w.inner;
    w.squad.parent = &w.table;
    w.squad.state = &w.state;
    w.squad.query = &w.squad;
    w.table.squads[0] = &w.band[0];
    w.band[0].parent = &w.table;
    w.band[0].state = &w.band_state[0];
    for (int32_t slot = 0x15; slot <= 0x4f; slot += 2) {
        w.band[slot].parent = &w.table;
        w.band[slot].state = &w.band_state[slot];
        w.table.squads[slot] = &w.band[slot];
    }
    w.position_out = SitePoint{15000 << 16, 0, 15000 << 16};
    w.place_result = 1;
    w.probe_result = 1;
    w.script_byte = 1;
    w.reach = 1;
    g_game.map_pixels_x = 30000;
    g_game.map_pixels_y = 30000;
    g_game.phase_timer.phase_marks = 0;
    g_game.sim_tick = 0;
}

float f32(uint32_t bits) {
    return std::bit_cast<float>(bits);
}

uint32_t draw(uint32_t& state, uint32_t bound) {
    return oa::base::game_math::random_bounded(state, bound);
}

int32_t wrap_add(int32_t left, int32_t right) {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

int32_t wrap_neg(int32_t value) {
    return static_cast<int32_t>(0u - static_cast<uint32_t>(value));
}

SitePoint shifted(int32_t x, int32_t y, int32_t z, int32_t magnitude, uint32_t heading) {
    const auto angle = static_cast<uint16_t>(heading);
    const int32_t sine = oa::base::game_math::sine_scaled(angle, magnitude);
    const int32_t cosine = oa::base::game_math::cosine_scaled(angle, magnitude);
    return SitePoint{wrap_add(x, wrap_neg(sine)), y, wrap_add(z, wrap_neg(cosine))};
}

uint8_t on_position(void* context, const BuildSquad& squad, SitePoint& point) {
    auto& w = *static_cast<World*>(context);
    ++w.position_calls;
    if (&squad == &w.squad) {
        point = w.position_out;
        if (w.position_fail_after >= 0 && w.position_calls > w.position_fail_after)
            return 0;
        return 1;
    }
    const int32_t slot = static_cast<int32_t>(&squad - w.band);
    ++w.position_band_calls;
    if (slot < 0 || slot >= 0x50 || w.band_position_ok[slot] == 0)
        return 0;
    point = SitePoint{w.band_x[slot], 0, 0};
    return 1;
}

void on_query(void* context, const void*, SitePoint& point) {
    auto& w = *static_cast<World*>(context);
    point = w.position_out;
}

const KingdomsUnitDef* on_definition(void* context, const KingdomsUnit&) {
    return &static_cast<World*>(context)->self;
}

const KingdomsUnitDef* on_definition_at(void* context, const KingdomsGame&, uint16_t) {
    return &static_cast<World*>(context)->self;
}

const KingdomsUnitDef* on_table(void* context, const KingdomsGame&) {
    return static_cast<World*>(context)->pieces;
}

const KingdomsWeapon* on_weapon(void* context, const KingdomsUnit&, int32_t slot) {
    auto& w = *static_cast<World*>(context);
    w.weapon_slot = slot;
    if (slot == 2 && w.cost_calls < 0)
        return nullptr;
    if (slot == 0 && w.reach < 0)
        return nullptr;
    return &w.weapon;
}

BuildOrderNode* on_node(void* context, const KingdomsUnit& unit) {
    auto& w = *static_cast<World*>(context);
    ++w.order_node_calls;
    w.node_unit = const_cast<KingdomsUnit*>(&unit);
    if ((unit.flags & 0x01000000u) != 0 && &unit != &w.unit)
        return &w.second_node;
    if (w.node.command == 0 && w.node.flags == 0 && w.node.next == nullptr &&
        w.order_node_calls > 0 && w.node.target_unit == nullptr && w.node.target_x == 0)
        return nullptr;
    return &w.node;
}

void* on_motion(void* context, const KingdomsUnit&) {
    return static_cast<World*>(context)->motion;
}

int32_t on_measure(void* context, const BuildSquad&, int32_t which) {
    auto& w = *static_cast<World*>(context);
    w.measure_which = which;
    return w.measure;
}

int32_t on_count(void* context, const BuildSquad&, int32_t) {
    auto& w = *static_cast<World*>(context);
    ++w.order_count_calls;
    return w.order_count_value;
}

int32_t on_progress(void* context, const BuildSquad&, int32_t) {
    (void)context;
    return 0;
}

const BuildOrderKind* on_kind(void* context, const BuildOrderNode&) {
    auto& w = *static_cast<World*>(context);
    ++w.order_kind_calls;
    return &w.kind;
}

uint8_t on_id(void* context, const char* name) {
    auto& w = *static_cast<World*>(context);
    ++w.id_calls;
    w.id_name = name;
    return w.id_value;
}

uint32_t on_piece(void* context, const void*, const KingdomsUnit&, int32_t flag) {
    auto& w = *static_cast<World*>(context);
    if (w.piece_calls < 4)
        w.piece_flags[w.piece_calls] = flag;
    const uint32_t value = w.piece_values[w.piece_calls < 2 ? w.piece_calls : 0];
    ++w.piece_calls;
    return value;
}

int32_t on_class(void* context, const void*, uint32_t) {
    auto& w = *static_cast<World*>(context);
    ++w.class_calls;
    return w.class_value;
}

uint8_t on_place(
    void* context,
    const void*,
    const SitePoint&,
    int32_t radius,
    const KingdomsUnitDef&,
    SitePoint& out_point
) {
    auto& w = *static_cast<World*>(context);
    ++w.place_calls;
    w.place_radius = radius;
    out_point.x = w.placed.x;
    out_point.z = w.placed.z;
    return w.place_result;
}

uint8_t on_probe(
    void* context,
    void*,
    int32_t origin,
    int32_t ones,
    int32_t cell,
    int32_t foot,
    int32_t one,
    int32_t water
) {
    auto& w = *static_cast<World*>(context);
    ++w.probe_calls;
    w.probe_origin = origin;
    w.probe_ones = ones;
    w.probe_cell = cell;
    w.probe_foot = foot;
    w.probe_one = one;
    w.probe_water = water;
    return w.probe_result;
}

void on_phase(void* context, oa::kingdoms::KingdomsPhaseTimer&, int32_t mark) {
    auto& w = *static_cast<World*>(context);
    if (w.phase_calls < 4)
        w.phases[w.phase_calls] = mark;
    ++w.phase_calls;
}

void on_clear(void* context, KingdomsUnit&, int32_t) {
    ++static_cast<World*>(context)->clear_calls;
}

float on_cost(void* context, const KingdomsWeapon&, const KingdomsUnit&) {
    auto& w = *static_cast<World*>(context);
    const float value = w.costs[w.cost_calls < 2 ? w.cost_calls : 0];
    ++w.cost_calls;
    return value;
}

int32_t on_reach(void* context, const KingdomsWeapon&, const KingdomsUnit&) {
    auto& w = *static_cast<World*>(context);
    ++w.reach_calls;
    return w.reach;
}

uint8_t on_behavior(void* context, const KingdomsWeapon&) {
    auto& w = *static_cast<World*>(context);
    ++w.behavior_calls;
    return w.behavior;
}

void on_note(void* context, const SquadInner* inner, int32_t slot, int32_t zero) {
    auto& w = *static_cast<World*>(context);
    ++w.note_calls;
    w.note_inner = inner;
    w.note_slot = slot;
    w.note_zero = zero;
}

void on_gather(
    void* context,
    uint8_t,
    const SitePoint&,
    int32_t radius,
    int32_t,
    KingdomsUnit** storage,
    int32_t capacity,
    int32_t& count,
    uint8_t marker
) {
    auto& w = *static_cast<World*>(context);
    ++w.gather_calls;
    w.gather_radius = radius;
    w.gather_marker = marker;
    count = w.gather_count;
    const int32_t filled = count < capacity ? count : capacity;
    if (filled > 2) {
        for (int32_t i = 0; i < filled; ++i)
            storage[i] = &w.nearby;
        return;
    }
    for (int32_t i = 0; i < filled; ++i)
        storage[i] = w.gathered_ptr[i];
}

void on_release(void* context, KingdomsUnit**, int32_t, uint8_t) {
    ++static_cast<World*>(context)->release_calls;
}

int32_t on_foot(
    void* context,
    const KingdomsUnitDef&,
    uint32_t slot_word,
    uint32_t cell_word,
    int32_t one,
    int32_t zero
) {
    auto& w = *static_cast<World*>(context);
    if (w.foot_calls < k_calls) {
        w.feet[w.foot_calls] = FootCall{slot_word, cell_word, one, zero};
    }
    ++w.foot_calls;
    return w.foot_result;
}

uint8_t* on_script(
    void* context,
    uint8_t* slot,
    int32_t kind,
    KingdomsUnit*,
    int32_t,
    const SitePoint* point,
    int32_t
) {
    auto& w = *static_cast<World*>(context);
    if (w.script_byte != 0xff)
        *slot = w.script_byte;
    if (w.script_calls < k_calls) {
        w.scripts[w.script_calls].kind = kind;
        w.scripts[w.script_calls].byte = *slot;
        if (point != nullptr)
            w.scripts[w.script_calls].point = *point;
    }
    ++w.script_calls;
    return slot;
}

void on_queue(
    void* context,
    uint32_t word,
    int32_t second,
    KingdomsUnit*,
    int32_t,
    const SitePoint* point,
    int32_t sixth,
    int32_t seventh,
    int32_t,
    int32_t,
    int32_t,
    int32_t
) {
    auto& w = *static_cast<World*>(context);
    if (w.queue_calls < k_calls) {
        w.queues[w.queue_calls].word = word;
        w.queues[w.queue_calls].second = second;
        w.queues[w.queue_calls].sixth = sixth;
        w.queues[w.queue_calls].seventh = seventh;
        if (point != nullptr)
            w.queues[w.queue_calls].point = *point;
    }
    ++w.queue_calls;
}

void on_issue(void* context, const char* name, KingdomsUnit&, int32_t) {
    auto& w = *static_cast<World*>(context);
    ++w.issue_calls;
    w.issued_name = name;
}

void bind(World& w) {
    w.hooks.squad_position = on_position;
    w.hooks.query_position = on_query;
    w.hooks.unit_definition = on_definition;
    w.hooks.definition_at = on_definition_at;
    w.hooks.definition_table = on_table;
    w.hooks.slot_weapon = on_weapon;
    w.hooks.order_node = on_node;
    w.hooks.motion_probe = on_motion;
    w.hooks.site_measure = on_measure;
    w.hooks.order_count = on_count;
    w.hooks.build_progress = on_progress;
    w.hooks.order_kind = on_kind;
    w.hooks.order_id = on_id;
    w.hooks.piece_index = on_piece;
    w.hooks.piece_class = on_class;
    w.hooks.place_footprint = on_place;
    w.hooks.probe_cell = on_probe;
    w.hooks.phase_mark = on_phase;
    w.hooks.clear_order = on_clear;
    w.hooks.shot_cost = on_cost;
    w.hooks.weapon_reach = on_reach;
    w.hooks.weapon_behavior = on_behavior;
    w.hooks.note_empty_slot = on_note;
    w.hooks.gather_units = on_gather;
    w.hooks.release_nearby = on_release;
    w.hooks.footprint_ok = on_foot;
    w.hooks.begin_script = on_script;
    w.hooks.queue_script = on_queue;
    w.hooks.issue_by_name = on_issue;
}

void fill_list(SquadState& state, KingdomsUnit** begin, int32_t count) {
    state.units_begin = begin;
    state.units_end = begin + count;
}

void test_spacing() {
    OA_CHECK(build_spacing(0) == 14);
    OA_CHECK(build_spacing(1) == 10);
    OA_CHECK(build_spacing(2) == 7);
    OA_CHECK(build_spacing(3) == 5);
    OA_CHECK(build_spacing(4) == 1);
    OA_CHECK(build_spacing(-1) == 1);
    OA_CHECK(build_spacing_scaled(0) == 70);
    OA_CHECK(build_spacing_scaled(1) == 50);
    OA_CHECK(build_spacing_scaled(2) == 35);
    OA_CHECK(build_spacing_scaled(3) == 25);
    OA_CHECK(build_spacing_scaled(4) == 5);
}

void test_radius(World& w) {
    bind(w);
    int32_t radius = 99;
    w.measure = 144;
    OA_CHECK(build_search_radius(w.squad, 0, radius, w.hooks) == 1);
    OA_CHECK(radius == 1344);
    OA_CHECK(w.measure_which == 1);
    w.measure = 16;
    OA_CHECK(build_search_radius(w.squad, 0, radius, w.hooks) == 1);
    OA_CHECK(radius == 1120);
    w.measure = 100;
    OA_CHECK(build_search_radius(w.squad, 1, radius, w.hooks) == 1);
    OA_CHECK(radius == 800);
    w.measure = 0;
    OA_CHECK(build_search_radius(w.squad, 0, radius, w.hooks) == 1);
    OA_CHECK(radius == 1120);
    const int32_t kept = radius;
    w.position_fail_after = 0;
    OA_CHECK(build_search_radius(w.squad, 0, radius, w.hooks) == 0);
    OA_CHECK(radius == kept);
}

void test_yard(World& w) {
    bind(w);
    KingdomsUnit* one = &w.unit;
    fill_list(w.state, &one, 1);
    w.node.flags = 8;
    w.node.piece_index = 2;
    w.pieces[2].capability_flags = 0x80000000u;
    OA_CHECK(squad_has_yard_solid_piece(w.squad, w.pieces, w.hooks) == 1);
    w.pieces[2].capability_flags = 0x40000000u;
    OA_CHECK(squad_has_yard_solid_piece(w.squad, w.pieces, w.hooks) == 0);
    w.pieces[2].capability_flags = 1;
    OA_CHECK(squad_has_yard_solid_piece(w.squad, w.pieces, w.hooks) == 0);
    w.pieces[2].capability_flags = 0x80000000u;
    w.node.flags = 1;
    OA_CHECK(squad_has_yard_solid_piece(w.squad, w.pieces, w.hooks) == 0);
    w.node.flags = 0x100;
    OA_CHECK(squad_has_yard_solid_piece(w.squad, w.pieces, w.hooks) == 0);
    w.node.flags = 8;
    w.state.units_begin = nullptr;
    w.state.units_end = nullptr;
    const int nodes = w.order_node_calls;
    OA_CHECK(squad_has_yard_solid_piece(w.squad, w.pieces, w.hooks) == 0);
    OA_CHECK(w.order_node_calls == nodes);
}

void test_memory(World& w) {
    remember_build_unit(w.squad, nullptr);
    OA_CHECK(w.state.saved_slot == 0);
    w.unit.flags = 0;
    w.unit.slot_index = 7;
    remember_build_unit(w.squad, &w.unit);
    OA_CHECK(w.state.saved_slot == 0);
    w.unit.flags = 1;
    remember_build_unit(w.squad, &w.unit);
    OA_CHECK(w.state.saved_slot == 0);
    w.unit.flags = 0x01000000u;
    remember_build_unit(w.squad, &w.unit);
    OA_CHECK(w.state.saved_slot == 7);
    w.unit.slot_index = 0;
    remember_build_unit(w.squad, &w.unit);
    OA_CHECK(w.state.saved_slot == 0);
    OA_CHECK(saved_build_unit(w.squad, w.pool, w.pool + 1) == nullptr);

    w.pool[1].flags = 0x01000000u;
    w.pool[1].slot_index = 1;
    w.state.saved_slot = 1;
    OA_CHECK(saved_build_unit(w.squad, w.pool, &w.pool[1]) == &w.pool[1]);
    w.pool[1].flags = 0;
    OA_CHECK(saved_build_unit(w.squad, w.pool, &w.pool[1]) == nullptr);
    w.pool[1].flags = 0x01000000u;
    OA_CHECK(saved_build_unit(w.squad, w.pool, &w.pool[0]) == nullptr);
    w.state.saved_slot = 0x10001;
    OA_CHECK(saved_build_unit(w.squad, w.pool, &w.pool[1]) == &w.pool[1]);
}

void test_counts(World& w) {
    KingdomsUnit* own[2] = {&w.unit, &w.pool[0]};
    KingdomsUnit* other[3] = {&w.pool[1], &w.pool[2], &w.pool[3]};
    fill_list(w.state, own, 2);
    w.state.paired_index = 0x17;
    fill_list(w.band_state[0x17], other, 3);
    OA_CHECK(paired_squad_count(w.squad) == 5);
    w.band_state[0x17].units_begin = nullptr;
    OA_CHECK(paired_squad_count(w.squad) == 2);
    w.state.units_begin = nullptr;
    fill_list(w.band_state[0x17], other, 3);
    OA_CHECK(paired_squad_count(w.squad) == 3);

    bind(w);
    OA_CHECK(find_empty_high_squad_slot(w.table) == 0x33);
    KingdomsUnit* held = &w.unit;
    fill_list(w.band_state[0x33], &held, 1);
    OA_CHECK(find_empty_high_squad_slot(w.table) == 0x35);
    for (int32_t slot = 0x33; slot <= 0x4f; slot += 2)
        fill_list(w.band_state[slot], &held, 1);
    w.band_state[0x4f].units_begin = nullptr;
    w.band_state[0x4f].units_end = nullptr;
    OA_CHECK(find_empty_high_squad_slot(w.table) == 0x4f);
    fill_list(w.band_state[0x4f], &held, 1);
    OA_CHECK(find_empty_high_squad_slot(w.table) == 0);

    for (int32_t slot = 0x33; slot <= 0x4f; slot += 2) {
        w.band_state[slot].units_begin = nullptr;
        w.band_state[slot].units_end = nullptr;
    }
    OA_CHECK(open_builder_slot(w.table, w.hooks) == 0x15);
    OA_CHECK(w.band_state[0x15].cleared == 0);
    OA_CHECK(w.note_calls == 1);
    OA_CHECK(w.note_slot == 0x15);
    OA_CHECK(w.note_zero == 0);
    OA_CHECK(w.note_inner == w.table.inner);
    for (int32_t slot = 0x15; slot <= 0x31; slot += 2)
        fill_list(w.band_state[slot], &held, 1);
    w.band_state[0x31].units_begin = nullptr;
    w.band_state[0x31].units_end = nullptr;
    OA_CHECK(open_builder_slot(w.table, w.hooks) == 0x31);
    for (int32_t slot = 0x15; slot <= 0x31; slot += 2)
        fill_list(w.band_state[slot], &held, 1);
    const int notes = w.note_calls;
    OA_CHECK(open_builder_slot(w.table, w.hooks) == 0);
    OA_CHECK(w.note_calls == notes);
}

void test_nearest(World& w) {
    bind(w);
    KingdomsUnit* held = &w.unit;
    for (int32_t slot = 0x15; slot <= 0x31; slot += 2)
        fill_list(w.band_state[slot], &held, 1);
    w.band_state[0x15].units_begin = nullptr;
    w.band_position_ok[0x17] = 1;
    w.band_x[0x17] = 0;
    w.band_position_ok[0x19] = 1;
    w.band_x[0x19] = 0;
    const SitePoint point{0, 5, 0};
    OA_CHECK(nearest_builder_squad(w.table, point, w.hooks) == 0x17);
    w.band_x[0x17] = 0x20000;
    w.band_x[0x19] = 0x10000;
    OA_CHECK(nearest_builder_squad(w.table, point, w.hooks) == 0x19);
    w.band_position_ok[0x17] = 0;
    OA_CHECK(nearest_builder_squad(w.table, point, w.hooks) == 0x19);

    w.band_state[0x15].units_begin = &held;
    w.band_state[0x15].units_end = &held + 1;
    w.band_state[0x15].quota = 1;
    w.band_state[0x15].paired_index = 0;
    w.band_position_ok[0x15] = 1;
    w.band_state[0x17].quota = 5;
    w.band_state[0x17].paired_index = 0;
    w.position_band_calls = 0;
    OA_CHECK(nearest_builder_squad_under_quota(w.table, point, w.hooks) == 0x17);
    OA_CHECK(w.position_band_calls == 1);
}

void test_gate(World& w) {
    bind(w);
    w.squad.query = &w.squad;
    std::memcpy(w.self.unitname, "Wall", 5);
    w.piece_values[0] = 1;
    w.id_value = 0x2a;
    auto pace_of = [](uint32_t bits) { return f32(bits); };
    w.pace.level = pace_of(0);
    uint32_t state = 1;
    sim_gate_building_build(w.squad, w.unit, g_game, state, w.hooks);
    OA_CHECK(w.issue_calls == 0);
    w.pace.level = pace_of(0x3e6eeeee);
    sim_gate_building_build(w.squad, w.unit, g_game, state, w.hooks);
    OA_CHECK(w.issue_calls == 0);
    w.pace.level = pace_of(0x3e6eeeef);
    w.node.command = 0x2a;
    w.node.next = nullptr;
    sim_gate_building_build(w.squad, w.unit, g_game, state, w.hooks);
    OA_CHECK(w.issue_calls == 0);
    OA_CHECK(std::strcmp(w.id_name, "BUILDINGBUILD") == 0);
    w.node.command = 0;
    w.piece_values[0] = 0;
    sim_gate_building_build(w.squad, w.unit, g_game, state, w.hooks);
    OA_CHECK(w.issue_calls == 0);

    w.piece_values[0] = 1;
    w.pace.level = 1.0f;
    w.self.build_cost = 100.0f;
    state = 1787802177u;
    sim_gate_building_build(w.squad, w.unit, g_game, state, w.hooks);
    OA_CHECK(w.issue_calls == 1);
    OA_CHECK(state == 1787802177u);
    OA_CHECK(w.issued_name == w.self.unitname);

    w.issue_calls = 0;
    w.pace.level = pace_of(0x3f333332);
    w.self.build_cost = 500.0f;
    w.inner.draw_word = 0;
    state = 1787802177u;
    sim_gate_building_build(w.squad, w.unit, g_game, state, w.hooks);
    OA_CHECK(w.issue_calls == 1);
    OA_CHECK(state == 1787802177u);

    w.issue_calls = 0;
    w.self.build_cost = 800.0f;
    state = 1787802177u;
    sim_gate_building_build(w.squad, w.unit, g_game, state, w.hooks);
    OA_CHECK(w.issue_calls == 1);
    OA_CHECK(state != 1787802177u);

    w.issue_calls = 0;
    w.self.build_cost = f32(0x44f9ffff);
    state = 2003611059u;
    sim_gate_building_build(w.squad, w.unit, g_game, state, w.hooks);
    OA_CHECK(w.issue_calls == 1);

    w.issue_calls = 0;
    w.self.build_cost = 800.0f;
    w.inner.draw_word = 10;
    state = 1808245253u;
    sim_gate_building_build(w.squad, w.unit, g_game, state, w.hooks);
    OA_CHECK(w.issue_calls == 0);
    w.inner.draw_word = 31;
    state = 1808245253u;
    sim_gate_building_build(w.squad, w.unit, g_game, state, w.hooks);
    OA_CHECK(w.issue_calls == 1);
}

void test_scatter(World& w) {
    bind(w);
    w.unit.pos_y = 99;
    w.unit.slot_index = 7;
    w.unit.footprint_x = 0;
    w.unit.footprint_z = 32;
    w.position_out = SitePoint{0x7ffff, 50, 0x107ffff};
    w.measure = 0;
    w.foot_result = 0;
    uint32_t state = 160;
    issue_scattered_build(w.squad, w.unit, state, w.hooks);
    OA_CHECK(w.foot_calls == 20);
    OA_CHECK(w.feet[0].cell_word == 0);
    OA_CHECK(w.feet[0].slot_word == 0x01000007u);
    OA_CHECK(w.feet[0].one == 1);
    OA_CHECK(w.feet[0].zero == 0);
    OA_CHECK(w.queue_calls == 0);
    OA_CHECK(w.gather_calls == 0);

    reset(w);
    bind(w);
    w.unit.pos_y = 99;
    w.self.trait_flags = 0x800;
    w.measure = 0;
    w.script_byte = 0;
    w.position_out = SitePoint{1000, 7, 2000};
    state = 160;
    issue_scattered_build(w.squad, w.unit, state, w.hooks);
    OA_CHECK(w.script_calls == 1);
    OA_CHECK(w.scripts[0].kind == 2);
    OA_CHECK(w.scripts[0].point.y == 99);
    OA_CHECK(w.scripts[0].point.x == 1000);
    OA_CHECK(w.queue_calls == 0);
    uint32_t replay = 160;
    for (int i = 0; i < 40; ++i)
        (void)draw(replay, 2);
    OA_CHECK(state == replay);

    reset(w);
    bind(w);
    w.unit.pos_y = 99;
    w.self.trait_flags = 0x800;
    w.measure = 0;
    w.gather_count = 0x101;
    w.script_byte = 0x02;
    w.position_out = SitePoint{1000, 7, 2000};
    state = 160;
    issue_scattered_build(w.squad, w.unit, state, w.hooks);
    OA_CHECK(w.queue_calls == 2);
    OA_CHECK(w.queues[0].word == 0x102u);
    OA_CHECK(w.queues[0].sixth == 0x10);
    OA_CHECK(w.queues[0].second == 0);
    OA_CHECK(w.queues[1].second == 1);
    OA_CHECK(w.scripts[0].kind == 2);
    OA_CHECK(w.scripts[1].kind == 9);
    uint32_t fly = 160;
    for (int i = 0; i < 40; ++i)
        (void)draw(fly, 2);
    const uint32_t span = draw(fly, 5) + 4;
    const uint32_t heading = draw(fly, 0x10000);
    const SitePoint extra = shifted(
        w.queues[0].point.x,
        w.queues[0].point.y,
        w.queues[0].point.z,
        static_cast<int32_t>(span << 20),
        heading
    );
    OA_CHECK(w.queues[1].point.x == extra.x);
    OA_CHECK(w.queues[1].point.z == extra.z);
    OA_CHECK(w.queues[1].point.y == w.queues[0].point.y);
}

void test_issue(World& w) {
    bind(w);
    w.pace.level = 1.0f;
    w.node.flags = 8;
    sim_issue_building_build(w.squad, w.unit, 0, g_game, w.state.saved_slot, w.hooks);
    OA_CHECK(w.position_calls == 1);
    OA_CHECK(w.order_node_calls == 1);
    OA_CHECK(w.gather_calls == 0);
    OA_CHECK(w.script_calls == 0);

    reset(w);
    bind(w);
    w.pace.level = 1.0f;
    w.self.capability_flags = 0x00040000u;
    w.self.max_damage = 100;
    w.unit.mana_current = 1;
    w.unit.mana_max = 1;
    w.unit.health = 22;
    w.order_count_value = 1;
    w.cost_calls = -1;
    w.script_byte = 0;
    w.measure = 0;
    uint32_t state = 1;
    sim_issue_building_build(w.squad, w.unit, 1, g_game, state, w.hooks);
    OA_CHECK(w.gather_calls == 1);
    OA_CHECK(w.order_node_calls == 1);
    OA_CHECK(w.script_calls == 1);

    reset(w);
    bind(w);
    w.pace.level = 1.0f;
    w.self.capability_flags = 0x00040000u;
    w.self.max_damage = 100;
    w.unit.mana_current = 1;
    w.unit.mana_max = 4;
    w.unit.health = 30;
    w.order_count_value = 1;
    w.cost_calls = -1;
    w.script_byte = 0;
    w.measure = 0;
    state = 1;
    sim_issue_building_build(w.squad, w.unit, 1, g_game, state, w.hooks);
    OA_CHECK(w.gather_calls == 1);

    reset(w);
    bind(w);
    w.pace.level = 1.0f;
    w.self.capability_flags = 0x00040000u;
    w.self.max_damage = 100;
    w.unit.mana_current = 1;
    w.unit.mana_max = 2;
    w.unit.health = 30;
    w.order_count_value = 1;
    w.cost_calls = -1;
    w.script_byte = 0;
    state = 1;
    sim_issue_building_build(w.squad, w.unit, 1, g_game, state, w.hooks);
    OA_CHECK(w.gather_calls == 1);

    reset(w);
    bind(w);
    w.pace.level = 1.0f;
    w.self.capability_flags = 0x00040000u;
    w.self.max_damage = 100;
    w.unit.mana_current = 1;
    w.unit.mana_max = 1;
    w.unit.health = 100;
    w.node.flags = 1;
    w.kind.code = 1;
    state = 1;
    sim_issue_building_build(w.squad, w.unit, 1, g_game, state, w.hooks);
    OA_CHECK(w.order_kind_calls == 1);
    OA_CHECK(w.gather_calls == 0);
    OA_CHECK(w.order_node_calls == 1);

    reset(w);
    bind(w);
    w.pace.level = 1.0f;
    w.pieces[3].bmcode = 1;
    w.piece_values[0] = 3;
    w.piece_values[1] = 0;
    w.measure = 100;
    w.placed = SitePoint{0x7ffff, 0, 0x107ffff};
    w.motion = &w;
    g_game.phase_timer.phase_marks = 1;
    w.self.build_distance = 0;
    w.pieces[3].footprint_x = 0;
    w.pieces[3].footprint_z = 32;
    w.script_byte = 0x5a;
    w.node.flags = 0x2000;
    w.unit.flags = 0;
    state = 1;
    sim_issue_building_build(w.squad, w.unit, 0, g_game, state, w.hooks);
    OA_CHECK(w.place_calls == 1);
    OA_CHECK(w.place_radius == 560);
    OA_CHECK(w.measure_which == 1);
    OA_CHECK(w.phase_calls == 2);
    OA_CHECK(w.phases[0] == 0x21);
    OA_CHECK(w.phases[1] == 0x22);
    OA_CHECK(w.probe_ones == 0x00010001);
    OA_CHECK(w.probe_one == 1);
    OA_CHECK(w.probe_water == 0);
    OA_CHECK(w.probe_cell == 0);
    OA_CHECK(static_cast<uint32_t>(w.probe_foot) == 32u << 16);
    OA_CHECK(w.queue_calls == 1);
    OA_CHECK(w.queues[0].sixth == 3);
    OA_CHECK(w.queues[0].seventh == 1);
    OA_CHECK(w.scripts[0].kind == 0x0e);
    const uint32_t bits = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&w.unit));
    OA_CHECK(w.queues[0].word == ((bits & 0x00ffff00u) | (0x5au << 24) | 0x5au));
    OA_CHECK(w.order_node_calls >= 2);
}

void test_seek(World& w) {
    bind(w);
    w.node.flags = 0x2000;
    w.unit.flags = 0;
    w.position_fail_after = -1;
    uint32_t state = 1664373296u;
    const int before = w.position_calls;
    w.measure = 0;
    w.self.max_damage = 10;
    w.unit.health = 100;
    g_game.map_pixels_x = 0;
    g_game.map_pixels_y = 0;
    sim_seek_build_site(w.squad, w.unit, 0, g_game, state, w.hooks);
    OA_CHECK(w.position_calls > before);

    reset(w);
    bind(w);
    w.measure = 100;
    w.self.max_damage = 10;
    w.unit.health = 100;
    w.unit.pos_y = 99;
    w.position_out = SitePoint{15000 << 16, 1, 15000 << 16};
    w.foot_result = 1;
    state = 1;
    sim_seek_build_site(w.squad, w.unit, 0, g_game, state, w.hooks);
    OA_CHECK(w.script_calls >= 2);
    uint32_t replay = 1;
    const uint32_t magnitude = (draw(replay, 400) + draw(replay, 800)) << 16;
    const uint32_t heading = draw(replay, 0x10000);
    const SitePoint expect =
        shifted(w.position_out.x, 99, w.position_out.z, static_cast<int32_t>(magnitude), heading);
    OA_CHECK(w.scripts[1].point.x == expect.x);
    OA_CHECK(w.scripts[1].point.z == expect.z);
    OA_CHECK(w.scripts[1].point.y == 99);
    OA_CHECK(w.scripts[0].kind == 2);
    OA_CHECK(w.scripts[1].kind == 2);

    reset(w);
    bind(w);
    w.measure = 100;
    w.self.max_damage = 100;
    w.unit.health = 1;
    w.unit.pos_y = 99;
    w.position_out = SitePoint{15000 << 16, 1, 15000 << 16};
    w.foot_result = 1;
    state = 1;
    sim_seek_build_site(w.squad, w.unit, 0, g_game, state, w.hooks);
    replay = 1;
    const uint32_t shrunk = (draw(replay, 80) + draw(replay, 160)) << 16;
    const uint32_t shrunk_heading = draw(replay, 0x10000);
    const SitePoint shrunk_point = shifted(
        w.position_out.x, 99, w.position_out.z, static_cast<int32_t>(shrunk), shrunk_heading
    );
    OA_CHECK(w.scripts[1].point.x == shrunk_point.x);

    reset(w);
    bind(w);
    w.position_fail_after = 1;
    w.self.max_damage = 10;
    w.unit.health = 100;
    w.unit.pos_y = 99;
    w.position_out = SitePoint{15000 << 16, 1, 15000 << 16};
    w.foot_result = 1;
    state = 1;
    sim_seek_build_site(w.squad, w.unit, 0, g_game, state, w.hooks);
    replay = 1;
    const uint32_t fallback = (draw(replay, 0xa0) + draw(replay, 0x140)) << 16;
    const uint32_t fallback_heading = draw(replay, 0x10000);
    const SitePoint fallback_point = shifted(
        w.position_out.x, 99, w.position_out.z, static_cast<int32_t>(fallback), fallback_heading
    );
    OA_CHECK(w.scripts[1].point.x == fallback_point.x);

    reset(w);
    bind(w);
    w.position_fail_after = 1;
    w.self.max_damage = 100;
    w.unit.health = 1;
    w.unit.pos_y = 99;
    w.position_out = SitePoint{15000 << 16, 1, 15000 << 16};
    w.foot_result = 1;
    state = 1;
    sim_seek_build_site(w.squad, w.unit, 0, g_game, state, w.hooks);
    replay = 1;
    const uint32_t floored = (draw(replay, 0x50) + draw(replay, 0xa0)) << 16;
    const uint32_t floored_heading = draw(replay, 0x10000);
    const SitePoint floored_point = shifted(
        w.position_out.x, 99, w.position_out.z, static_cast<int32_t>(floored), floored_heading
    );
    OA_CHECK(w.scripts[1].point.x == floored_point.x);

    reset(w);
    bind(w);
    w.measure = 100;
    w.self.max_damage = 10;
    w.unit.health = 100;
    w.foot_result = 0;
    w.position_out = SitePoint{15000 << 16, 0, 15000 << 16};
    state = 1;
    sim_seek_build_site(w.squad, w.unit, 0, g_game, state, w.hooks);
    OA_CHECK(w.foot_calls == 10);
    OA_CHECK(w.release_calls == 1);
    OA_CHECK(w.script_calls == 0);

    reset(w);
    bind(w);
    w.unit.flags = 0x08000000u;
    w.self.max_damage = 10;
    w.self.sight_distance = 50;
    w.unit.health = 100;
    w.weapon.range = 4;
    w.measure = 0;
    w.behavior = 0;
    w.reach = 1;
    w.gather_count = 2;
    w.selected[0].flags = 0x01000000u;
    w.selected[1].flags = 0x01000000u;
    w.selected[0].pos_x = (15000 << 16) + (2000 << 16);
    w.selected[1].pos_x = w.selected[0].pos_x;
    w.selected[0].pos_z = 15000 << 16;
    w.selected[1].pos_z = 15000 << 16;
    w.gathered_ptr[0] = &w.selected[0];
    w.gathered_ptr[1] = &w.selected[1];
    w.node.flags = 0x2000;
    w.position_out = SitePoint{15000 << 16, 0, 15000 << 16};
    w.foot_result = 0;
    state = 1;
    sim_seek_build_site(w.squad, w.unit, 0x5a000001u, g_game, state, w.hooks);
    OA_CHECK(w.gather_marker == 0x5a);
    OA_CHECK(w.foot_calls == 1);
    OA_CHECK(w.release_calls == 1);

    reset(w);
    bind(w);
    w.unit.flags = 0x08000000u;
    w.self.max_damage = 10;
    w.self.sight_distance = 50;
    w.unit.health = 100;
    w.weapon.range = 4;
    w.measure = 0;
    w.reach = 1;
    w.gather_count = 2;
    w.selected[0].flags = 0x01000000u;
    w.selected[1].flags = 0x01000000u | 1u;
    w.selected[0].pos_x = (15000 << 16) + (2000 << 16);
    w.selected[1].pos_x = w.selected[0].pos_x;
    w.gathered_ptr[0] = &w.selected[0];
    w.gathered_ptr[1] = &w.selected[1];
    w.behavior = 1;
    w.node.flags = 0;
    w.position_out = SitePoint{15000 << 16, 0, 15000 << 16};
    w.foot_result = 0;
    state = 1;
    sim_seek_build_site(w.squad, w.unit, 1, g_game, state, w.hooks);
    OA_CHECK(w.foot_calls == 11);
}

#ifndef _WIN32
void expect_abort(void (*call)(), const char* text) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
        }
        _exit(1);
    }
    close(pipe_fds[1]);
    char got[160] = {};
    const ssize_t size = read(pipe_fds[0], got, sizeof got - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(size > 0);
    OA_CHECK(std::strcmp(got, text) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_position() {
    int32_t radius = 0;
    (void)build_search_radius(g_world->squad, 0, radius, g_world->hooks);
}

void abort_gather() {
    g_world->gather_count = 5001;
    g_world->self.trait_flags = 0x800;
    g_world->measure = 0;
    uint32_t state = 1;
    issue_scattered_build(g_world->squad, g_world->unit, state, g_world->hooks);
}
#endif

} // namespace

int main() {
    std::printf("not implemented %zu\n", build_sites_not_implemented.size());
    OA_CHECK(build_sites_not_implemented.size() == 0);
    static World world;
    g_world = &world;
    reset(world);
    test_spacing();
    test_radius(world);
    reset(world);
    test_yard(world);
    reset(world);
    test_memory(world);
    reset(world);
    test_counts(world);
    reset(world);
    test_nearest(world);
    reset(world);
    test_gate(world);
    reset(world);
    test_scatter(world);
    reset(world);
    test_issue(world);
    reset(world);
    test_seek(world);
#ifndef _WIN32
    reset(world);
    bind(world);
    world.hooks.squad_position = nullptr;
    expect_abort(abort_position, "not implemented: squad_position\n");
    reset(world);
    bind(world);
    expect_abort(abort_gather, "list full: nearby units\n");
#endif
    return oa::test::check_exit_status();
}
