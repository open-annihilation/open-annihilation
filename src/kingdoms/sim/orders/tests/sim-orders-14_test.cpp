// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL reclaim, mobile build, the piece extent, and the build footprint.
//
// Replay each recorded call and check the complete order. The distance cases
// also run with the live generator on seeds sensitive to a one-word error.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <span>
#include <string_view>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

using oa::base::game_math::cosine_scaled;
using oa::base::game_math::sine_scaled;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::orders::IssueCall;
using oa::kingdoms::sim::orders::IssueOrderHooks;
using oa::kingdoms::sim::orders::KingdomsOrder;
using oa::kingdoms::sim::orders::MobileBuildSource;
using oa::kingdoms::sim::orders::OrderChoiceHooks;
using oa::kingdoms::sim::orders::OrderChoiceView;
using oa::kingdoms::sim::orders::OrderPieceEnv;
using oa::kingdoms::sim::orders::OrderQueueEnv;
using oa::kingdoms::sim::orders::ParkCall;
using oa::kingdoms::sim::orders::ScriptKind;
using oa::kingdoms::sim::orders::VtolBuildHooks;
using oa::kingdoms::sim::orders::VtolUnitSpan;
using oa::kingdoms::sim::orders::VtolVec3;
using oa::kingdoms::sim::orders::goal_slot_bytes;
using oa::kingdoms::sim::orders::sim_issue_build_by_name;
using oa::kingdoms::sim::orders::sim_issue_mobile_build;
using oa::kingdoms::sim::orders::sim_order_vtol_mobile_build;
using oa::kingdoms::sim::orders::sim_order_vtol_reclaim;
using oa::kingdoms::sim::orders::sim_order_vtol_reclaim_area;
using oa::kingdoms::sim::orders::sim_probe_build_footprint;
using oa::kingdoms::sim::orders::sim_vtol_piece_extent;
using oa::kingdoms::sim::orders::vtol_build_not_implemented;

namespace {

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_armed = 0x08000000u;
constexpr uint32_t k_held = 0x1000u;
constexpr uint32_t k_can_build = 0x10u;
constexpr uint32_t k_fly = 0x800u;
constexpr uint32_t k_reclaim = 0x800u;
constexpr uint32_t k_builder = 0x100u;
constexpr int32_t k_priority_high = 0x989680;
constexpr uint32_t k_slots = 8;

struct World {
    VtolBuildHooks hooks{};
    OrderQueueEnv env{};
    OrderPieceEnv pieces{};
    IssueOrderHooks activity{};
    OrderChoiceHooks choice{};
    OrderChoiceView view{};
    ScriptKind script{};
    KingdomsOrder orders[k_slots]{};
    uint8_t order_used[k_slots]{};
    oa::kingdoms::sim::orders::OrderStore order_store{};
    uint8_t goal_mem[k_slots * goal_slot_bytes]{};
    uint8_t goal_used[k_slots]{};
    oa::kingdoms::sim::orders::GoalStore goal_store{};
    KingdomsUnitDef defs[2]{};
    KingdomsUnit units[4]{};
    KingdomsWeapon weapon{};
    KingdomsPlayer quiet{};
    MapPlot plots[2]{};
    uint16_t sight[4]{1, 1, 1, 1};
    int goal_tag = 0;
    int def_calls = 0;
    int motion_calls = 0;
    uint16_t motion = 0;
    bool null_def = false;
    bool null_weapon = false;
    bool null_unit = false;
    bool null_script = false;
    bool split_defs = false;
    int init_n = 0;
    void* init_storage = nullptr;
    VtolVec3 init_point{};
    int limit_n = 0;
    void* limit_goal = nullptr;
    uint16_t limit_word = 0;
    int heading_n = 0;
    uint16_t heading_word = 0;
    int bind_n = 0;
    VtolVec3 bind_point{};
    VtolVec3 bind_zero{1, 1, 1};
    int aim_n = 0;
    uint16_t aim_word = 0;
    int attach_n = 0;
    void* attached = nullptr;
    int clear_n = 0;
    int32_t clear_arg = -1;
    int query_n = 0;
    int32_t query_result = 1;
    int notify_n = 0;
    int32_t notify_code = -1;
    int turn_n = 0;
    uint32_t turn_delta = 0;
    int flight_n = 0;
    int32_t flight_a = -1;
    int32_t flight_b = -1;
    int script_n = 0;
    const char* script_name = nullptr;
    int32_t script_a = -1;
    int32_t script_b = -1;
    int advance_n = 0;
    int32_t advance_result = 0;
    float advance_step = 0;
    int step_n = 0;
    KingdomsUnit* step_unit[2]{};
    int32_t step_a[2]{};
    int32_t step_b[2]{};
    int park_n = 0;
    ParkCall park{};
    int chatter_n = 0;
    const char* chatter = nullptr;
    int search_n = 0;
    int32_t search_result = 1;
    VtolVec3 found{};
    int between_n = 0;
    uint32_t between_value = 0;
    VtolVec3 between_a{};
    VtolVec3 between_b{};
    int within_n = 0;
    int32_t within = 0;
    int32_t within_one = -1;
    int32_t within_five = -1;
    int release_n = 0;
    int find_n = 0;
    const char* found_name[8]{};
    int built_n = 0;
    uint32_t built_type = 0;
    uint32_t built_param = 0;
    int32_t built_amount = 0;
    int issue_n = 0;
    IssueCall issued{};
    VtolVec3 issued_pos{};
    uint8_t issue_seq[4]{};
    int list_n = 0;
    int32_t list_result = 1;
    uint16_t type = 1;
    int chat_n = 0;
    const char* chat = nullptr;
    int32_t chat_a = -1;
    int32_t chat_b = -1;
    int32_t chat_c = -1;
    int yard_n = 0;
    uint32_t yard = 0;
    uint32_t yard_packed = 0;
    KingdomsPlayer* yard_seat = nullptr;
    const KingdomsUnitDef* yard_def = nullptr;
    int place_n = 0;
    uint8_t place = 0;
    int height_n = 0;
    uint8_t height = 0;
    int started_n = 0;
    const char* started = nullptr;
    int slot_n = 0;
    uint32_t slot_state = 0;
    VtolUnitSpan span{};
    bool choice_on = false;
    bool zero_name = false;
    uint8_t choice_index = 6;
};

World* active = nullptr;
KingdomsGame* game = nullptr;

World& world() {
    return *active;
}

const KingdomsUnitDef* on_def(void*, const KingdomsUnit& unit) {
    World& w = world();
    w.def_calls += 1;
    if (w.null_def)
        return nullptr;
    if (w.split_defs && &unit == &w.units[1])
        return &w.defs[1];
    return &w.defs[0];
}

const KingdomsWeapon* on_weapon(void*, const KingdomsUnit&, int32_t) {
    if (world().null_weapon)
        return nullptr;
    return &world().weapon;
}

uint8_t on_slot(void*, const KingdomsUnit&) {
    world().slot_n += 1;
    world().slot_state = 0;
    return 0;
}

uint16_t on_motion(void*, const KingdomsUnit&) {
    world().motion_calls += 1;
    return world().motion;
}

KingdomsUnit* on_unit(void*, uint32_t ref) {
    if (ref == 0 || world().null_unit)
        return nullptr;
    return &world().units[1];
}

VtolUnitSpan on_span(void*, const KingdomsPlayer&) {
    return world().span;
}

uint8_t on_find(void*, const char* name) {
    World& w = world();
    if (w.find_n < 8)
        w.found_name[w.find_n] = name;
    w.find_n += 1;
    if (w.zero_name)
        return 0;
    if (std::strcmp(name, "VTOL_MobileBuild") == 0)
        return 11;
    if (std::strcmp(name, "MOBILEBUILD") == 0)
        return 12;
    if (std::strcmp(name, "VTOL_MOBILEBUILD") == 0)
        return 13;
    if (std::strcmp(name, "BUILDINGBUILD") == 0)
        return 14;
    if (std::strcmp(name, "VTOL_HelpBuild") == 0)
        return 15;
    if (std::strcmp(name, "HelpBuild") == 0)
        return 16;
    if (std::strcmp(name, "VTOL_Move_Formation") == 0)
        return 17;
    if (std::strcmp(name, "MaybeBuilding") == 0)
        return 18;
    if (std::strcmp(name, "UNITCHATTER_CONSTRUCTIONTERMINATED") == 0)
        return 19;
    if (std::strcmp(name, "VTOL_StepOutNoFormation") == 0)
        return 20;
    if (std::strcmp(name, "PARK") == 0)
        return 21;
    if (std::strcmp(name, "BUILDWEAPON") == 0)
        return 22;
    if (std::strcmp(name, "VTOL_RECLAIM") == 0)
        return 6;
    return 1;
}

uint8_t on_issue(void*, const IssueCall& call) {
    World& w = world();
    w.issued = call;
    w.issued_pos = *call.position;
    const uint8_t byte = w.issue_seq[w.issue_n < 4 ? w.issue_n : 0];
    w.issue_n += 1;
    return byte;
}

int32_t on_list(void*, KingdomsUnit&, uint16_t) {
    world().list_n += 1;
    return world().list_result;
}

uint16_t on_type(void*, const char*) {
    return world().type;
}

void on_chat(void*, const char* text, int32_t seven, int32_t zero, int32_t mark) {
    World& w = world();
    w.chat_n += 1;
    w.chat = text;
    w.chat_a = seven;
    w.chat_b = zero;
    w.chat_c = mark;
}

uint8_t on_place(void*) {
    world().place_n += 1;
    return world().place;
}

uint32_t on_yard(
    void*,
    const KingdomsUnitDef& definition,
    uint32_t packed,
    int32_t zero,
    KingdomsPlayer& seat,
    int32_t tail
) {
    World& w = world();
    w.yard_n += 1;
    w.yard_def = &definition;
    w.yard_packed = packed;
    w.yard_seat = &seat;
    OA_CHECK(zero == 0);
    OA_CHECK(tail == 0);
    return w.yard;
}

uint8_t on_height(void*, const KingdomsUnitDef&, uint32_t) {
    world().height_n += 1;
    return world().height;
}

void* on_init(void*, void* storage, KingdomsOrder&, const VtolVec3& point) {
    World& w = world();
    w.init_n += 1;
    w.init_storage = storage;
    w.init_point = point;
    return &w.goal_tag;
}

void on_limit(void*, void* goal, uint16_t limit) {
    World& w = world();
    w.limit_n += 1;
    w.limit_goal = goal;
    w.limit_word = limit;
}

void on_goal_heading(void*, void* goal, uint16_t heading) {
    World& w = world();
    w.heading_n += 1;
    w.limit_goal = goal;
    w.heading_word = heading;
}

void* on_bind(void*, void* storage, KingdomsOrder&, const VtolVec3& point, const VtolVec3& zero) {
    World& w = world();
    w.bind_n += 1;
    w.init_storage = storage;
    w.bind_point = point;
    w.bind_zero = zero;
    return &w.goal_tag;
}

void on_aim(void*, void* goal, uint16_t heading) {
    World& w = world();
    w.aim_n += 1;
    w.attached = goal;
    w.aim_word = heading;
}

void on_attach(void*, KingdomsOrder&, void* goal) {
    World& w = world();
    w.attach_n += 1;
    w.attached = goal;
}

void on_clear(void*, KingdomsOrder&, int32_t value) {
    World& w = world();
    w.clear_n += 1;
    w.clear_arg = value;
}

int32_t on_query(void*, KingdomsUnit&, KingdomsUnit&) {
    world().query_n += 1;
    return world().query_result;
}

void on_notify(void*, KingdomsUnit&, int32_t code) {
    world().notify_n += 1;
    world().notify_code = code;
}

void on_turn(void*, KingdomsUnit&, KingdomsOrder&, uint32_t delta) {
    world().turn_n += 1;
    world().turn_delta = delta;
}

void on_flight(void*, KingdomsUnit&, KingdomsOrder&, int32_t zero, int32_t tail) {
    World& w = world();
    w.flight_n += 1;
    w.flight_a = zero;
    w.flight_b = tail;
}

void on_script(void*, KingdomsUnit&, const char* name, int32_t first, int32_t second) {
    World& w = world();
    w.script_n += 1;
    w.script_name = name;
    w.script_a = first;
    w.script_b = second;
}

int32_t on_advance(void*, KingdomsUnit&, KingdomsUnit&, float step) {
    World& w = world();
    w.advance_n += 1;
    w.advance_step = step;
    return w.advance_result;
}

void on_step(void*, KingdomsUnit& unit, int32_t first, int32_t second) {
    World& w = world();
    if (w.step_n < 2) {
        w.step_unit[w.step_n] = &unit;
        w.step_a[w.step_n] = first;
        w.step_b[w.step_n] = second;
    }
    w.step_n += 1;
}

void on_park(void*, const ParkCall& call) {
    world().park_n += 1;
    world().park = call;
}

void on_chatter(void*, KingdomsUnit&, const char* text) {
    world().chatter_n += 1;
    world().chatter = text;
}

int32_t on_search(void*, KingdomsUnit&, const VtolVec3&, const VtolVec3&, VtolVec3& out) {
    World& w = world();
    w.search_n += 1;
    out = w.found;
    return w.search_result;
}

uint32_t on_between(void*, const VtolVec3& first, const VtolVec3& second) {
    World& w = world();
    w.between_n += 1;
    w.between_a = first;
    w.between_b = second;
    return w.between_value;
}

int32_t on_within(void*, KingdomsUnit&, int32_t one, int32_t five) {
    World& w = world();
    w.within_n += 1;
    w.within_one = one;
    w.within_five = five;
    return w.within;
}

void on_release(void*, KingdomsUnit&) {
    world().release_n += 1;
}

const ScriptKind* on_script_at(void*, uint8_t) {
    if (world().null_script)
        return nullptr;
    return &world().script;
}

KingdomsPlayer* on_player(void*, oa::kingdoms::oa_ref32) {
    return &game->players[0];
}

KingdomsPlayer* on_quiet_player(void*, oa::kingdoms::oa_ref32) {
    return &world().quiet;
}

void on_start(void*, oa::kingdoms::oa_ref32, const char* name, int32_t, int32_t) {
    world().started_n += 1;
    world().started = name;
}

const ScriptKind* on_piece_script(void*, uint8_t) {
    return &world().script;
}

void on_issue_built(
    void*,
    uint32_t type_word,
    uint32_t,
    KingdomsUnit&,
    uint32_t,
    uint32_t,
    uint32_t parameter,
    int32_t amount,
    uint32_t,
    uint32_t,
    uint32_t,
    uint32_t
) {
    World& w = world();
    w.built_n += 1;
    w.built_type = type_word;
    w.built_param = parameter;
    w.built_amount = amount;
}

uint8_t on_choice_name(void*, const char* name) {
    if (std::strcmp(name, "VTOL_RECLAIM") == 0)
        return world().choice_index;
    return on_find(nullptr, name);
}

const KingdomsUnitDef* on_choice_def(void*, const KingdomsUnit&) {
    return &world().defs[0];
}

KingdomsPlayer* on_choice_seat(void*, const KingdomsUnit&) {
    return &game->players[0];
}

uint32_t on_can_reclaim(void*, const MapPlot*) {
    return 1;
}

void bind(World& w) {
    w.hooks.context = &w;
    w.hooks.unit_definition = on_def;
    w.hooks.slot_weapon = on_weapon;
    w.hooks.weapon_slot = on_slot;
    w.hooks.motion_word = on_motion;
    w.hooks.unit_from_ref = on_unit;
    w.hooks.seat_units = on_span;
    w.hooks.find_named_index = on_find;
    w.hooks.issue_mobile = on_issue;
    w.hooks.build_list_has = on_list;
    w.hooks.type_id = on_type;
    w.hooks.post_chat = on_chat;
    w.hooks.place_byte = on_place;
    w.hooks.yard_test = on_yard;
    w.hooks.footprint_height = on_height;
    w.hooks.init_goal = on_init;
    w.hooks.set_goal_limit = on_limit;
    w.hooks.set_goal_heading = on_goal_heading;
    w.hooks.bind_area_goal = on_bind;
    w.hooks.aim_goal = on_aim;
    w.hooks.attach_goal = on_attach;
    w.hooks.clear_subject = on_clear;
    w.hooks.begin_query = on_query;
    w.hooks.notify_unit = on_notify;
    w.hooks.turn_toward = on_turn;
    w.hooks.begin_flight = on_flight;
    w.hooks.run_script = on_script;
    w.hooks.advance_build = on_advance;
    w.hooks.step_script = on_step;
    w.hooks.queue_park = on_park;
    w.hooks.chatter = on_chatter;
    w.hooks.search_area = on_search;
    w.hooks.heading_between = on_between;
    w.hooks.within_span = on_within;
    w.hooks.release_follow = on_release;
    w.order_store.orders = w.orders;
    w.order_store.in_use = w.order_used;
    w.order_store.capacity = k_slots;
    w.order_store.cursor = 0;
    w.goal_store.bytes = w.goal_mem;
    w.goal_store.in_use = w.goal_used;
    w.goal_store.slot_count = k_slots;
    w.goal_store.cursor = 0;
    w.env.game = game;
    w.env.units = w.units;
    w.env.unit_count = 4;
    w.env.orders = &w.order_store;
    w.env.goals = &w.goal_store;
    w.env.activity_hooks = &w.activity;
    w.env.hooks.context = &w;
    w.env.hooks.player_from_ref = on_player;
    w.env.hooks.script_at = on_script_at;
    w.activity.context = &w;
    w.activity.player_from_ref = on_quiet_player;
    w.activity.start_script = on_start;
    w.pieces.game = game;
    w.pieces.hooks.context = &w;
    w.pieces.hooks.script_by_kind = on_piece_script;
    w.pieces.hooks.issue_built = on_issue_built;
    w.choice.context = &w;
    w.choice.script_index = on_choice_name;
    w.choice.definition_of = on_choice_def;
    w.choice.seat_of = on_choice_seat;
    w.view.plots = w.plots;
    w.choice.feature_can_reclaim = on_can_reclaim;
    w.view.sight = w.sight;
}

void fresh() {
    *active = World{};
    bind(*active);
    active->query_result = 1;
    active->search_result = 1;
    active->list_result = 1;
    active->type = 1;
    active->choice_index = 6;
    active->span.begin = &active->units[1];
    active->span.end = &active->units[0];
    game->local_seat = 0;
    game->periodic_seat = 0;
    game->order_def = 0;
    game->command_flags = 0;
    game->point_x = 0;
    game->point_y = 0;
    game->point_z = 99;
    game->drag_x0 = 0;
    game->drag_y0 = 0;
    game->drag_x1 = 0;
    game->drag_y1 = 0;
    game->drag_z0 = 0;
    game->drag_z1 = 0;
    game->screen_div_x = 0;
    game->screen_div_y = 0;
    game->altitude_limit = 50;
    game->sim_tick = 100;
    game->unit_array_begin = 0x1000;
    game->map_tiles_x = 0;
    game->map_tiles_y = 0;
    game->players[0].occupied = 1;
    game->players[0].status = 1;
    game->players[0].los_pitch = 1;
    game->players[0].los_rows = 1;
    active->quiet.occupied = 0;
}

void use_choice() {
    world().choice_on = true;
    world().env.choice_hooks = &world().choice;
    world().env.choice_view = &world().view;
    game->map_tiles_x = 2;
    game->map_tiles_y = 1;
}

KingdomsUnit& self() {
    return world().units[0];
}

KingdomsUnit& target() {
    return world().units[1];
}

void arm() {
    self().flags = k_armed | k_alive;
    self().motion = 1;
}

void live_class() {
    target().flags = k_alive | 1u;
}

KingdomsOrder* taken() {
    const uint32_t slot = self().node_list;
    if (slot == 0 || slot >= k_slots)
        return nullptr;
    return &world().orders[slot];
}

int32_t run_area(KingdomsOrder& order, uint32_t bits, int32_t stamp, uint32_t& state) {
    return sim_order_vtol_reclaim_area(
        self(), order, bits, stamp, *game, state, world().env, world().hooks
    );
}

int32_t run_mobile(KingdomsOrder& order, uint32_t bits, int32_t stamp, uint32_t& state) {
    return sim_order_vtol_mobile_build(
        self(), order, bits, stamp, *game, state, world().env, world().hooks
    );
}

std::span<const MapPlot> plot_span() {
    if (game->map_tiles_x == 0)
        return {};
    return std::span<const MapPlot>(world().plots, 2);
}

// clang-format off
// Reference cases, generated: set gjjpvtnyhq, 5 cases. Do not edit by hand.
enum ReclaimAreaLengthBuffer : int8_t { reclaim_area_length_unit, reclaim_area_length_target, reclaim_area_length_order, reclaim_area_length_weapon, reclaim_area_length_def, reclaim_area_length_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReclaimAreaLengthRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReclaimAreaLengthCase {
    const char* name{};
    ReclaimAreaLengthRef unit_arg{};
    ReclaimAreaLengthRef order_arg{};
    uint32_t bits{};
    uint32_t unit_flags{};
    int32_t unit_pos_x{};
    int32_t unit_pos_z{};
    uint32_t unit_stamp{};
    ReclaimAreaLengthRef unit_weapon0{};
    ReclaimAreaLengthRef unit_defp{};
    uint32_t target_flags{};
    int32_t target_pos_x{};
    int32_t target_pos_z{};
    uint8_t target_activity{};
    uint8_t order_state{};
    ReclaimAreaLengthRef order_targetp{};
    int32_t order_wait{};
    uint32_t order_marks{};
    int32_t order_phase{};
    uint16_t weapon_range{};
    uint32_t game_limit{};
    ReclaimAreaLengthRef gamep{};
    int32_t result{};
    /// Index into reclaim_area_length_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ReclaimAreaLengthCase reclaim_area_length_cases[] = {
    {"dx 142475202 dz 132917", {reclaim_area_length_unit, 0}, {reclaim_area_length_order, 0}, 0u, 150994944u, 159252418, 16910133, 5u, {reclaim_area_length_weapon, 0}, {reclaim_area_length_def, 0}, 16777217u, 16777216, 16777216, 0u, 1u, {reclaim_area_length_target, 0}, 0, 0u, 0, 100u, 0u, {reclaim_area_length_game, 0}, 5, 0, 6},
    {"dx 161545746 dz 399509", {reclaim_area_length_unit, 0}, {reclaim_area_length_order, 0}, 0u, 150994944u, 178322962, 17176725, 5u, {reclaim_area_length_weapon, 0}, {reclaim_area_length_def, 0}, 16777217u, 16777216, 16777216, 0u, 1u, {reclaim_area_length_target, 0}, 0, 0u, 0, 100u, 0u, {reclaim_area_length_game, 0}, 5, 6, 6},
    {"dx 185925589 dz 126450", {reclaim_area_length_unit, 0}, {reclaim_area_length_order, 0}, 0u, 150994944u, 202702805, 16903666, 5u, {reclaim_area_length_weapon, 0}, {reclaim_area_length_def, 0}, 16777217u, 16777216, 16777216, 0u, 1u, {reclaim_area_length_target, 0}, 0, 0u, 0, 100u, 0u, {reclaim_area_length_game, 0}, 5, 12, 6},
    {"dx 196608 dz 262144", {reclaim_area_length_unit, 0}, {reclaim_area_length_order, 0}, 0u, 150994944u, 16973824, 17039360, 5u, {reclaim_area_length_weapon, 0}, {reclaim_area_length_def, 0}, 16777217u, 16777216, 16777216, 0u, 1u, {reclaim_area_length_target, 0}, 0, 0u, 0, 100u, 0u, {reclaim_area_length_game, 0}, 5, 18, 6},
    {"dx 461635574 dz 96087", {reclaim_area_length_unit, 0}, {reclaim_area_length_order, 0}, 0u, 150994944u, 478412790, 16873303, 5u, {reclaim_area_length_weapon, 0}, {reclaim_area_length_def, 0}, 16777217u, 16777216, 16777216, 0u, 1u, {reclaim_area_length_target, 0}, 0, 0u, 0, 100u, 0u, {reclaim_area_length_game, 0}, 5, 24, 6},
};
enum ReclaimAreaLengthCalled : uint8_t { reclaim_area_length_calls_within_span, reclaim_area_length_calls_minstd, reclaim_area_length_calls_weapon_slot };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReclaimAreaLengthCall {
    ReclaimAreaLengthCalled called{};
    uint8_t argument_count{};
    ReclaimAreaLengthRef arguments[3]{};
    ReclaimAreaLengthRef result{};
};
inline constexpr ReclaimAreaLengthCall reclaim_area_length_calls[] = {
    {reclaim_area_length_calls_within_span, 3, {{reclaim_area_length_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {reclaim_area_length_calls_weapon_slot, 1, {{reclaim_area_length_unit, 0}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 2174}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 2174}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 2174}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 2}}, {-1, 0}},
    {reclaim_area_length_calls_within_span, 3, {{reclaim_area_length_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {reclaim_area_length_calls_weapon_slot, 1, {{reclaim_area_length_unit, 0}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 2465}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 2465}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 2465}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 2}}, {-1, 0}},
    {reclaim_area_length_calls_within_span, 3, {{reclaim_area_length_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {reclaim_area_length_calls_weapon_slot, 1, {{reclaim_area_length_unit, 0}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 2837}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 2837}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 2837}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 2}}, {-1, 0}},
    {reclaim_area_length_calls_within_span, 3, {{reclaim_area_length_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {reclaim_area_length_calls_weapon_slot, 1, {{reclaim_area_length_unit, 0}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 5}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 5}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 5}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 2}}, {-1, 0}},
    {reclaim_area_length_calls_within_span, 3, {{reclaim_area_length_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {reclaim_area_length_calls_weapon_slot, 1, {{reclaim_area_length_unit, 0}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 7044}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 7044}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 7044}}, {-1, 0}},
    {reclaim_area_length_calls_minstd, 1, {{-1, 2}}, {-1, 0}},
};
// End of reference cases gjjpvtnyhq.
// Reference cases, generated: set ngmjywgshg, 40 cases. Do not edit by hand.
enum VtolPieceExtentBuffer : int8_t { vtol_piece_extent_unit, vtol_piece_extent_motion, vtol_piece_extent_def, vtol_piece_extent_out };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VtolPieceExtentRef {
    int8_t buffer{};
    int64_t offset{};
};
struct VtolPieceExtentCase {
    const char* name{};
    VtolPieceExtentRef unit_arg{};
    VtolPieceExtentRef out_arg{};
    VtolPieceExtentRef unit_motionp{};
    VtolPieceExtentRef unit_defp{};
    uint32_t unit_speed{};
    uint16_t motion_word{};
    uint32_t def_road{};
    uint32_t def_water{};
    /// Index into vtol_piece_extent_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr VtolPieceExtentCase vtol_piece_extent_cases[] = {
    {"e0", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 2147483647u, 0u, 2147483647u, 2147483648u, 0, 4},
    {"e1", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 932386u, 51081u, 2147483648u, 0u, 4, 4},
    {"e2", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 4294967295u, 2048u, 1u, 2147483648u, 8, 4},
    {"e3", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 2147483648u, 21880u, 32768u, 65536u, 12, 4},
    {"e4", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 3648564118u, 4096u, 32768u, 2147483648u, 16, 4},
    {"e5", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 0u, 0u, 572490u, 2011946575u, 20, 4},
    {"e6", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 1u, 0u, 2147483647u, 65536u, 24, 4},
    {"e7", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 1471794434u, 0u, 65536u, 985006728u, 28, 4},
    {"e8", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 796764u, 4096u, 2147483647u, 2147483648u, 32, 4},
    {"e9", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 2147483648u, 0u, 0u, 3663465057u, 36, 4},
    {"e10", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 0u, 0u, 0u, 1u, 40, 4},
    {"e11", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 4294967295u, 2048u, 2147483648u, 1454054035u, 44, 4},
    {"e12", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 2147483648u, 41055u, 0u, 65536u, 48, 4},
    {"e13", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 2147483647u, 6144u, 32768u, 2147483647u, 52, 4},
    {"e14", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 32768u, 50935u, 2147483648u, 446166u, 56, 4},
    {"e15", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 0u, 0u, 3513274617u, 853363u, 60, 4},
    {"e16", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 2147483648u, 4096u, 1u, 1u, 64, 4},
    {"e17", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 204752u, 0u, 65536u, 4294967295u, 68, 4},
    {"e18", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 65536u, 2048u, 0u, 994163u, 72, 4},
    {"e19", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 0u, 2048u, 272663u, 32768u, 76, 4},
    {"e20", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 2147483648u, 4096u, 1u, 4294967295u, 80, 4},
    {"e21", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 65536u, 2048u, 1u, 2430708851u, 84, 4},
    {"e22", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 763415u, 0u, 2147483648u, 1u, 88, 4},
    {"e23", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 2147483648u, 4096u, 0u, 32768u, 92, 4},
    {"e24", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 2147483647u, 4096u, 65536u, 32768u, 96, 4},
    {"e25", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 32768u, 0u, 910565u, 0u, 100, 4},
    {"e26", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 2147483647u, 2048u, 4294967295u, 65536u, 104, 4},
    {"e27", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 0u, 4096u, 2147483647u, 1u, 108, 4},
    {"e28", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 0u, 49258u, 1u, 65536u, 112, 4},
    {"e29", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 2147483648u, 0u, 65536u, 2147483648u, 116, 4},
    {"e30", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 0u, 0u, 0u, 0u, 120, 4},
    {"e31", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 2147483648u, 2048u, 2147483648u, 4294967295u, 124, 4},
    {"e32", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 3687914642u, 2048u, 93660u, 65536u, 128, 4},
    {"e33", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 4294967295u, 0u, 1u, 0u, 132, 4},
    {"e34", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 1142361750u, 2048u, 4294967295u, 4294967295u, 136, 4},
    {"e35", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 65536u, 0u, 2147483647u, 2147483647u, 140, 4},
    {"e36", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 2147483648u, 0u, 2147483647u, 65536u, 144, 4},
    {"e37", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 0u, 34044u, 32768u, 32768u, 148, 4},
    {"e38", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 371026u, 22014u, 0u, 65536u, 152, 4},
    {"e39", {vtol_piece_extent_unit, 0}, {vtol_piece_extent_out, 0}, {vtol_piece_extent_motion, 0}, {vtol_piece_extent_def, 0}, 32768u, 2048u, 2294514217u, 658545u, 156, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct VtolPieceExtentChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr VtolPieceExtentChange vtol_piece_extent_changes[] = {
    {vtol_piece_extent_out, 0, 0xff},
    {vtol_piece_extent_out, 1, 0xff},
    {vtol_piece_extent_out, 2, 0xff},
    {vtol_piece_extent_out, 3, 0x7f},
    {vtol_piece_extent_out, 0, 0x22},
    {vtol_piece_extent_out, 1, 0x3a},
    {vtol_piece_extent_out, 2, 0x0e},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0xff},
    {vtol_piece_extent_out, 1, 0xff},
    {vtol_piece_extent_out, 2, 0xff},
    {vtol_piece_extent_out, 3, 0xff},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x80},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x35},
    {vtol_piece_extent_out, 3, 0xaa},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x01},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x02},
    {vtol_piece_extent_out, 1, 0xcd},
    {vtol_piece_extent_out, 2, 0xb9},
    {vtol_piece_extent_out, 3, 0x57},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0xd2},
    {vtol_piece_extent_out, 3, 0xeb},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x80},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x80},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x80},
    {vtol_piece_extent_out, 0, 0xff},
    {vtol_piece_extent_out, 1, 0xff},
    {vtol_piece_extent_out, 2, 0xff},
    {vtol_piece_extent_out, 3, 0x3f},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x80},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x80},
    {vtol_piece_extent_out, 2, 0xff},
    {vtol_piece_extent_out, 3, 0xff},
    {vtol_piece_extent_out, 0, 0xd0},
    {vtol_piece_extent_out, 1, 0x1f},
    {vtol_piece_extent_out, 2, 0x03},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x80},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x01},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x17},
    {vtol_piece_extent_out, 1, 0xa6},
    {vtol_piece_extent_out, 2, 0x0b},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0xc0},
    {vtol_piece_extent_out, 0, 0xff},
    {vtol_piece_extent_out, 1, 0xff},
    {vtol_piece_extent_out, 2, 0xff},
    {vtol_piece_extent_out, 3, 0x3f},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x80},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x80},
    {vtol_piece_extent_out, 2, 0xff},
    {vtol_piece_extent_out, 3, 0xff},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x80},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x70},
    {vtol_piece_extent_out, 1, 0x0d},
    {vtol_piece_extent_out, 2, 0x4a},
    {vtol_piece_extent_out, 3, 0xcc},
    {vtol_piece_extent_out, 0, 0xff},
    {vtol_piece_extent_out, 1, 0xff},
    {vtol_piece_extent_out, 2, 0xff},
    {vtol_piece_extent_out, 3, 0xff},
    {vtol_piece_extent_out, 0, 0xe8},
    {vtol_piece_extent_out, 1, 0xbb},
    {vtol_piece_extent_out, 2, 0xff},
    {vtol_piece_extent_out, 3, 0xff},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x01},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x80},
    {vtol_piece_extent_out, 0, 0x00},
    {vtol_piece_extent_out, 1, 0x00},
    {vtol_piece_extent_out, 2, 0x00},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x52},
    {vtol_piece_extent_out, 1, 0xa9},
    {vtol_piece_extent_out, 2, 0x05},
    {vtol_piece_extent_out, 3, 0x00},
    {vtol_piece_extent_out, 0, 0x14},
    {vtol_piece_extent_out, 1, 0xc1},
    {vtol_piece_extent_out, 2, 0x61},
    {vtol_piece_extent_out, 3, 0xc4},
};
// End of reference cases ngmjywgshg.
// Reference cases, generated: set nykkmvprkn, 41 cases. Do not edit by hand.
enum VtolReclaimGatesBuffer : int8_t { vtol_reclaim_gates_unit, vtol_reclaim_gates_def, vtol_reclaim_gates_order };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VtolReclaimGatesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct VtolReclaimGatesCase {
    const char* name{};
    VtolReclaimGatesRef unit_arg{};
    VtolReclaimGatesRef order_arg{};
    uint32_t bits{};
    uint32_t unit_motion{};
    VtolReclaimGatesRef unit_defp{};
    uint32_t def_trait{};
    uint32_t def_cap{};
    uint8_t order_state{};
    uint32_t order_target{};
    uint32_t order_c0x{};
    uint32_t order_c0y{};
    uint32_t order_c0z{};
    uint32_t order_c1x{};
    uint32_t order_c1y{};
    uint32_t order_c1z{};
    int32_t result{};
    /// Index into vtol_reclaim_gates_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr VtolReclaimGatesCase vtol_reclaim_gates_cases[] = {
    {"r0", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 0u, {vtol_reclaim_gates_def, 0}, 1645296609u, 2048u, 255u, 0u, 2147483648u, 2147483648u, 252u, 1048576u, 0u, 2147483647u, 7, 0, 0},
    {"r1", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 0u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 0u, 0u, 1048576u, 0u, 2147483648u, 1u, 5u, 1u, 7, 0, 0},
    {"r2", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 4294965247u, 7u, 0u, 0u, 4294967295u, 1048576u, 0u, 1u, 194u, 7, 0, 0},
    {"r3", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 0u, {vtol_reclaim_gates_def, 0}, 3160084895u, 2048u, 7u, 1u, 2147483648u, 1u, 1048576u, 1u, 0u, 2147483647u, 7, 0, 0},
    {"r4", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 0u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 0u, 0u, 1u, 1u, 79u, 4294967295u, 1048576u, 2147483647u, 7, 0, 0},
    {"r5", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 0u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 3u, 0u, 0u, 1u, 2147483647u, 0u, 0u, 0u, 7, 0, 0},
    {"r6", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 3u, 0u, 2147483648u, 5u, 5u, 5u, 5u, 4294967295u, 7, 0, 0},
    {"r7", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 0u, 0u, 5u, 0u, 65u, 1048576u, 4294967295u, 4294967295u, 7, 0, 0},
    {"r8", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 0u, 1u, 0u, 170u, 5u, 0u, 0u, 0u, 7, 0, 0},
    {"r9", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 1130858359u, 2048u, 7u, 0u, 117u, 5u, 0u, 4294967295u, 0u, 4294967295u, 7, 0, 0},
    {"r10", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 0u, 2048u, 7u, 0u, 5u, 1u, 5u, 0u, 4294967295u, 1u, 7, 0, 0},
    {"r11", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 0u, {vtol_reclaim_gates_def, 0}, 4294965247u, 2048u, 3u, 0u, 228u, 1u, 2147483648u, 2147483647u, 2147483648u, 4294967295u, 7, 0, 0},
    {"r12", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 7u, 1u, 43u, 0u, 5u, 5u, 1u, 0u, 7, 0, 0},
    {"r13", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 4294965247u, 4294965247u, 3u, 0u, 5u, 0u, 1u, 2147483648u, 5u, 0u, 7, 0, 0},
    {"r14", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 0u, 0u, 2147483647u, 5u, 0u, 82u, 2147483648u, 0u, 7, 0, 0},
    {"r15", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 4294965247u, 0u, 3u, 0u, 2147483647u, 1u, 0u, 1048576u, 2147483647u, 0u, 7, 0, 0},
    {"r16", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 0u, 2048u, 7u, 1u, 2147483648u, 0u, 1u, 0u, 0u, 4294967295u, 7, 0, 0},
    {"r17", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 4294965247u, 2048u, 3u, 0u, 1u, 2147483647u, 4294967295u, 0u, 1048576u, 2147483648u, 7, 0, 0},
    {"r18", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 0u, 0u, 0u, 5u, 1u, 131u, 118u, 1u, 1, 0, 1},
    {"r19", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 3306600742u, 255u, 0u, 131u, 0u, 0u, 4294967295u, 1048576u, 1u, 7, 1, 0},
    {"r20", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 0u, {vtol_reclaim_gates_def, 0}, 0u, 1514244088u, 3u, 0u, 1048576u, 0u, 1048576u, 5u, 0u, 2147483648u, 7, 1, 0},
    {"r21", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 512470745u, 0u, 1u, 1u, 1u, 0u, 0u, 2147483647u, 5u, 7, 1, 0},
    {"r22", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2983124620u, 185892335u, 0u, 0u, 1u, 2147483648u, 5u, 2147483648u, 4294967295u, 5u, 7, 1, 0},
    {"r23", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 0u, {vtol_reclaim_gates_def, 0}, 423539625u, 0u, 7u, 0u, 2147483647u, 1u, 1048576u, 0u, 5u, 223u, 7, 1, 0},
    {"r24", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 3u, 0u, 5u, 2147483647u, 2147483647u, 5u, 1048576u, 2147483647u, 7, 1, 0},
    {"r25", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 3u, 0u, 4294967295u, 2147483648u, 5u, 5u, 2147483648u, 4294967295u, 7, 1, 0},
    {"r26", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 4294965247u, 0u, 0u, 0u, 4294967295u, 190u, 4294967295u, 2147483647u, 85u, 1u, 7, 1, 0},
    {"r27", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 4294965247u, 770803568u, 255u, 0u, 5u, 4294967295u, 2147483648u, 1048576u, 5u, 5u, 7, 1, 0},
    {"r28", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 0u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 3u, 0u, 63u, 2147483647u, 1u, 28u, 0u, 248u, 7, 1, 0},
    {"r29", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 1034672626u, 0u, 7u, 1u, 1048576u, 1u, 1048576u, 1048576u, 2147483647u, 1048576u, 7, 1, 0},
    {"r30", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 4294965247u, 3u, 0u, 0u, 4294967295u, 1u, 4294967295u, 4294967295u, 1u, 7, 1, 0},
    {"r31", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 4294965247u, 0u, 0u, 1048576u, 5u, 1u, 0u, 4294967295u, 1u, 7, 1, 0},
    {"r32", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 0u, {vtol_reclaim_gates_def, 0}, 0u, 4294965247u, 0u, 0u, 1u, 4294967295u, 0u, 4294967295u, 1u, 0u, 7, 1, 0},
    {"r33", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 0u, 2048u, 0u, 0u, 2147483647u, 5u, 2147483647u, 2147483648u, 2147483648u, 0u, 7, 1, 0},
    {"r34", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 4294965247u, 2048u, 3u, 0u, 2147483648u, 1u, 0u, 4294967295u, 9u, 0u, 7, 1, 0},
    {"r35", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 0u, 2048u, 0u, 0u, 0u, 5u, 5u, 2147483647u, 1u, 150u, 7, 1, 0},
    {"r36", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 0u, {vtol_reclaim_gates_def, 0}, 0u, 2048u, 0u, 0u, 39u, 4294967295u, 2147483648u, 4294967295u, 2147483648u, 71u, 7, 1, 0},
    {"r37", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 0u, {vtol_reclaim_gates_def, 0}, 2048u, 4294965247u, 0u, 0u, 4294967295u, 0u, 0u, 2147483648u, 1048576u, 2147483647u, 7, 1, 0},
    {"r38", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 0u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 7u, 0u, 1048576u, 1048576u, 5u, 2147483647u, 2147483647u, 4294967295u, 7, 1, 0},
    {"r39", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 0u, 0u, 0u, 1u, 0u, 1048576u, 5u, 0u, 1, 1, 1},
    {"corner with only z set", {vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, 0u, 1u, {vtol_reclaim_gates_def, 0}, 2048u, 2048u, 0u, 0u, 0u, 0u, 1u, 10u, 0u, 2u, 1, 2, 1},
};
enum VtolReclaimGatesCalled : uint8_t { vtol_reclaim_gates_calls_begin_flight };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VtolReclaimGatesCall {
    VtolReclaimGatesCalled called{};
    uint8_t argument_count{};
    VtolReclaimGatesRef arguments[4]{};
    VtolReclaimGatesRef result{};
};
inline constexpr VtolReclaimGatesCall vtol_reclaim_gates_calls[] = {
    {vtol_reclaim_gates_calls_begin_flight, 4, {{vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_reclaim_gates_calls_begin_flight, 4, {{vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_reclaim_gates_calls_begin_flight, 4, {{vtol_reclaim_gates_unit, 0}, {vtol_reclaim_gates_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases nykkmvprkn.
// Reference cases, generated: set nhrnvkvgps, 12 cases. Do not edit by hand.
enum PhasesBuffer : int8_t { phases_unit, phases_target, phases_order, phases_weapon, phases_def, phases_motion, phases_goal, phases_game, phases_other, phases_made, phases_scripts };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PhasesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PhasesCase {
    const char* name{};
    PhasesRef unit_arg{};
    PhasesRef order_arg{};
    uint32_t bits{};
    PhasesRef unit_motionp{};
    PhasesRef unit_weapon0{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    uint16_t unit_heading{};
    uint32_t unit_stamp{};
    PhasesRef unit_defp{};
    int32_t unit_speed{};
    uint32_t unit_flags{};
    int32_t target_pos_x{};
    int32_t target_pos_z{};
    uint8_t target_activity{};
    uint32_t target_flags{};
    PhasesRef target_motionp{};
    PhasesRef target_defp{};
    uint8_t order_state{};
    PhasesRef order_targetp{};
    int32_t order_phase{};
    int32_t order_wait{};
    uint32_t order_marks{};
    int32_t order_limit{};
    uint16_t weapon_range{};
    int32_t def_max_velocity{};
    uint32_t def_traits{};
    uint16_t motion_word{};
    int32_t game_limit{};
    uint32_t game_sim_tick{};
    int32_t other_max_velocity{};
    PhasesRef gamep{};
    uint32_t random_state{};
    PhasesRef scriptsp{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into phases_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into phases_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PhasesCase phases_cases[] = {
    {"wide below first wait", {phases_unit, 0}, {phases_order, 0}, 1u, {phases_motion, 0}, {phases_weapon, 0}, 1000, 357, 2000, 32768u, 5u, {phases_def, 0}, 54321, 150994944u, 1000, 2000, 0u, 16777217u, {phases_motion, 0}, {phases_other, 0}, 1u, {phases_target, 0}, 1, 15, 0u, 0, 100u, 0, 2048u, 0u, 0, 100u, 0, {phases_game, 0}, 1u, {phases_scripts, 0}, 2, true, 1622650073u, 0, 3, 0, 6},
    {"back at first wait", {phases_unit, 0}, {phases_order, 0}, 0u, {phases_motion, 0}, {phases_weapon, 0}, 1000, 357, 2000, 32768u, 5u, {phases_def, 0}, 54321, 150994944u, 1000, 2000, 0u, 16777217u, {phases_motion, 0}, {phases_other, 0}, 1u, {phases_target, 0}, 2, 16, 0u, 0, 100u, 0, 2048u, 0u, 0, 100u, 0, {phases_game, 0}, 1u, {phases_scripts, 0}, 2, true, 1144108930u, 3, 6, 6, 6},
    {"scatter wide", {phases_unit, 0}, {phases_order, 0}, 0u, {phases_motion, 0}, {phases_weapon, 0}, 1000, 357, 2000, 32768u, 5u, {phases_def, 0}, 54321, 150994944u, 1000, 2000, 0u, 16777217u, {phases_motion, 0}, {phases_other, 0}, 1u, {phases_target, 0}, 4, 12, 0u, 0, 100u, 0, 2048u, 0u, 0, 100u, 0, {phases_game, 0}, 1u, {phases_scripts, 0}, 2, true, 1622650073u, 9, 3, 12, 6},
    {"scatter back", {phases_unit, 0}, {phases_order, 0}, 0u, {phases_motion, 0}, {phases_weapon, 0}, 1000, 357, 2000, 32768u, 5u, {phases_def, 0}, 54321, 150994944u, 1000, 2000, 0u, 16777217u, {phases_motion, 0}, {phases_other, 0}, 1u, {phases_target, 0}, 5, 1, 0u, 0, 100u, 0, 2048u, 0u, 0, 100u, 0, {phases_game, 0}, 1u, {phases_scripts, 0}, 2, true, 282475249u, 12, 3, 18, 6},
    {"equal speed wide", {phases_unit, 0}, {phases_order, 0}, 0u, {phases_motion, 0}, {phases_weapon, 0}, 1000, 357, 2000, 32768u, 5u, {phases_def, 0}, 54321, 150994944u, 1000, 2000, 0u, 16777217u, {phases_motion, 0}, {phases_other, 0}, 0u, {phases_target, 0}, 0, 0, 0u, 0, 100u, 0, 2048u, 0u, 0, 100u, 0, {phases_game, 0}, 4u, {phases_scripts, 0}, 1, true, 1880845088u, 15, 2, 24, 1},
    {"equal speed narrow", {phases_unit, 0}, {phases_order, 0}, 0u, {phases_motion, 0}, {phases_weapon, 0}, 1000, 357, 2000, 32768u, 5u, {phases_def, 0}, 54321, 150994944u, 1000, 2000, 0u, 16777217u, {phases_motion, 0}, {phases_other, 0}, 0u, {phases_target, 0}, 0, 0, 0u, 0, 100u, 0, 2048u, 0u, 0, 100u, 0, {phases_game, 0}, 1u, {phases_scripts, 0}, 1, true, 470211272u, 17, 2, 25, 1},
    {"leave hover", {phases_unit, 0}, {phases_order, 0}, 0u, {phases_motion, 0}, {phases_weapon, 0}, 1000, 357, 2000, 32768u, 5u, {phases_def, 0}, 54321, 150994944u, 1000, 2000, 0u, 16777217u, {phases_motion, 0}, {phases_other, 0}, 0u, {phases_target, 0}, 4, 0, 0u, 0, 100u, 0, 2048u, 0u, 0, 100u, 0, {phases_game, 0}, 10u, {phases_scripts, 0}, 1, true, 407145426u, 19, 2, 26, 1},
    {"speed cut at minimum", {phases_unit, 0}, {phases_order, 0}, 0u, {phases_motion, 0}, {phases_weapon, 0}, 1000, 357, 2000, 32768u, 5u, {phases_def, 0}, 54321, 150994944u, 1000, 2000, 0u, 16777217u, {phases_motion, 0}, {phases_other, 0}, 0u, {phases_target, 0}, 0, 0, 0u, 0, 100u, 65536, 2048u, 0u, 0, 100u, 0, {phases_game, 0}, 25u, {phases_scripts, 0}, 1, true, 2086533598u, 21, 2, 27, 1},
    {"speed cut below minimum", {phases_unit, 0}, {phases_order, 0}, 0u, {phases_motion, 0}, {phases_weapon, 0}, 1000, 357, 2000, 32768u, 5u, {phases_def, 0}, 54321, 150994944u, 1000, 2000, 0u, 16777217u, {phases_motion, 0}, {phases_other, 0}, 0u, {phases_target, 0}, 0, 0, 0u, 0, 100u, 65536, 2048u, 0u, 0, 100u, 0, {phases_game, 0}, 154u, {phases_scripts, 0}, 1, true, 1313500854u, 23, 2, 28, 1},
    {"queue with limit", {phases_unit, 0}, {phases_order, 0}, 0u, {phases_motion, 0}, {phases_weapon, 0}, 1000, 357, 2000, 32768u, 5u, {phases_def, 0}, 54321, 150994944u, 1000, 2000, 0u, 16777217u, {phases_motion, 0}, {phases_other, 0}, 1u, {phases_target, 0}, 0, 100, 0u, 9, 100u, 0, 2048u, 0u, 0, 100u, 0, {phases_game, 0}, 1u, {phases_scripts, 0}, 0, false, 0, 25, 12, 29, 4},
    {"destroy without limit", {phases_unit, 0}, {phases_order, 0}, 0u, {phases_motion, 0}, {phases_weapon, 0}, 1000, 357, 2000, 32768u, 5u, {phases_def, 0}, 54321, 150994944u, 1000, 2000, 0u, 16777217u, {phases_motion, 0}, {phases_other, 0}, 1u, {phases_target, 0}, 0, 100, 0u, 0, 100u, 0, 2048u, 0u, 0, 100u, 0, {phases_game, 0}, 1u, {phases_scripts, 0}, 7, false, 0, 37, 14, 33, 5},
    {"hover wait between the two sums", {phases_unit, 0}, {phases_order, 0}, 0u, {phases_motion, 0}, {phases_weapon, 0}, 1000, 0, 2000, 0u, 5u, {phases_def, 0}, 0, 150994944u, 1000, 2000, 0u, 16777217u, {phases_motion, 0}, {phases_other, 0}, 1u, {phases_target, 0}, 0, 18, 0u, 0, 100u, 0, 0u, 0u, 0, 100u, 0, {phases_game, 0}, 1u, {phases_scripts, 0}, 2, true, 1144108930u, 51, 6, 38, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PhasesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PhasesChange phases_changes[] = {
    {phases_order, 6, 0x29},
    {phases_order, 10, 0x73},
    {phases_order, 82, 0x00},
    {phases_order, 6, 0x29},
    {phases_order, 10, 0x79},
    {phases_order, 82, 0xfb},
    {phases_order, 83, 0xff},
    {phases_order, 84, 0xff},
    {phases_order, 85, 0xff},
    {phases_order, 6, 0x29},
    {phases_order, 10, 0x6d},
    {phases_order, 82, 0x03},
    {phases_order, 6, 0x29},
    {phases_order, 10, 0x65},
    {phases_order, 82, 0x00},
    {phases_order, 78, 0x05},
    {phases_order, 82, 0x3c},
    {phases_order, 78, 0x02},
    {phases_order, 82, 0x30},
    {phases_order, 78, 0x01},
    {phases_order, 82, 0x27},
    {phases_order, 78, 0x05},
    {phases_order, 82, 0x0a},
    {phases_order, 78, 0x03},
    {phases_order, 82, 0x07},
    {phases_order, 93, 0x08},
    {phases_made, 4, 0x11},
    {phases_made, 10, 0xff},
    {phases_made, 11, 0xff},
    {phases_made, 12, 0xff},
    {phases_made, 13, 0xff},
    {phases_made, 82, 0x01},
    {phases_made, 86, 0xfc},
    {phases_made, 87, 0xff},
    {phases_made, 88, 0xff},
    {phases_made, 89, 0xff},
    {phases_made, 94, 0x64},
    {phases_order, 93, 0x08},
    {phases_made, 10, 0xff},
    {phases_made, 11, 0xff},
    {phases_made, 12, 0xff},
    {phases_made, 13, 0xff},
    {phases_made, 82, 0xff},
    {phases_made, 83, 0xff},
    {phases_made, 84, 0xff},
    {phases_made, 85, 0xff},
    {phases_made, 86, 0xfc},
    {phases_made, 87, 0xff},
    {phases_made, 88, 0xff},
    {phases_made, 89, 0xff},
    {phases_made, 94, 0x64},
    {phases_order, 6, 0x29},
    {phases_order, 10, 0x79},
    {phases_order, 82, 0xfd},
    {phases_order, 83, 0xff},
    {phases_order, 84, 0xff},
    {phases_order, 85, 0xff},
};
enum PhasesCalled : uint8_t { phases_calls_within_span, phases_calls_weapon_slot, phases_calls_allocate, phases_calls_init_goal, phases_calls_set_limit, phases_calls_attach, phases_calls_bind_area_goal, phases_calls_aim_goal, phases_calls_find_named_index, phases_calls_queue, phases_calls_destroy, phases_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PhasesCall {
    PhasesCalled called{};
    uint8_t argument_count{};
    PhasesRef arguments[4]{};
    PhasesRef result{};
};
inline constexpr PhasesCall phases_calls[] = {
    {phases_calls_within_span, 3, {{phases_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {phases_calls_weapon_slot, 1, {{phases_unit, 0}}, {-1, 0}},
    {phases_calls_allocate, 1, {{-1, 54}}, {phases_goal, 0}},
    {phases_calls_init_goal, 3, {{phases_goal, 0}, {phases_order, 0}, {-2, 0}}, {phases_goal, 0}},
    {phases_calls_set_limit, 2, {{phases_goal, 0}, {-1, 16}}, {-1, 0}},
    {phases_calls_attach, 2, {{phases_order, 0}, {phases_goal, 0}}, {-1, 0}},
    {phases_calls_within_span, 3, {{phases_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {phases_calls_weapon_slot, 1, {{phases_unit, 0}}, {-1, 0}},
    {phases_calls_allocate, 1, {{-1, 54}}, {phases_goal, 0}},
    {phases_calls_init_goal, 3, {{phases_goal, 0}, {phases_order, 0}, {-2, 0}}, {phases_goal, 0}},
    {phases_calls_set_limit, 2, {{phases_goal, 0}, {-1, 16}}, {-1, 0}},
    {phases_calls_attach, 2, {{phases_order, 0}, {phases_goal, 0}}, {-1, 0}},
    {phases_calls_within_span, 3, {{phases_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {phases_calls_weapon_slot, 1, {{phases_unit, 0}}, {-1, 0}},
    {phases_calls_allocate, 1, {{-1, 44}}, {phases_goal, 0}},
    {phases_calls_bind_area_goal, 4, {{phases_goal, 0}, {phases_order, 0}, {-2, 0}, {-2, 0}}, {phases_goal, 0}},
    {phases_calls_aim_goal, 2, {{phases_goal, 0}, {-1, 36057}}, {-1, 0}},
    {phases_calls_attach, 2, {{phases_order, 0}, {phases_goal, 0}}, {-1, 0}},
    {phases_calls_within_span, 3, {{phases_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {phases_calls_weapon_slot, 1, {{phases_unit, 0}}, {-1, 0}},
    {phases_calls_allocate, 1, {{-1, 44}}, {phases_goal, 0}},
    {phases_calls_bind_area_goal, 4, {{phases_goal, 0}, {phases_order, 0}, {-2, 0}, {-2, 0}}, {phases_goal, 0}},
    {phases_calls_aim_goal, 2, {{phases_goal, 0}, {-1, 5177}}, {-1, 0}},
    {phases_calls_attach, 2, {{phases_order, 0}, {phases_goal, 0}}, {-1, 0}},
    {phases_calls_within_span, 3, {{phases_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {phases_calls_within_span, 3, {{phases_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {phases_calls_within_span, 3, {{phases_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {phases_calls_within_span, 3, {{phases_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {phases_calls_within_span, 3, {{phases_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {phases_calls_within_span, 3, {{phases_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {phases_calls_allocate, 1, {{-1, 114}}, {phases_made, 0}},
    {phases_calls_find_named_index, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {phases_calls_queue, 2, {{phases_unit, 0}, {phases_made, 0}}, {-1, 0}},
    {phases_calls_within_span, 3, {{phases_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {phases_calls_allocate, 1, {{-1, 114}}, {phases_made, 0}},
    {phases_calls_find_named_index, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {phases_calls_destroy, 1, {{phases_made, 0}}, {-1, 0}},
    {phases_calls_free, 1, {{phases_made, 0}}, {-1, 0}},
    {phases_calls_within_span, 3, {{phases_unit, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {phases_calls_weapon_slot, 1, {{phases_unit, 0}}, {-1, 0}},
    {phases_calls_allocate, 1, {{-1, 54}}, {phases_goal, 0}},
    {phases_calls_init_goal, 3, {{phases_goal, 0}, {phases_order, 0}, {-2, 0}}, {phases_goal, 0}},
    {phases_calls_set_limit, 2, {{phases_goal, 0}, {-1, 16}}, {-1, 0}},
    {phases_calls_attach, 2, {{phases_order, 0}, {phases_goal, 0}}, {-1, 0}},
};
// End of reference cases nhrnvkvgps.
// Reference cases, generated: set mkxnmxjgmw, 4 cases. Do not edit by hand.
enum VtolCornersBuffer : int8_t { vtol_corners_unit, vtol_corners_def, vtol_corners_order, vtol_corners_goal, vtol_corners_made, vtol_corners_game, vtol_corners_plots, vtol_corners_choice, vtol_corners_scripts };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VtolCornersRef {
    int8_t buffer{};
    int64_t offset{};
};
struct VtolCornersCase {
    const char* name{};
    VtolCornersRef unit_arg{};
    VtolCornersRef order_arg{};
    uint32_t bits{};
    uint32_t unit_motion{};
    VtolCornersRef unit_defp{};
    int32_t unit_pos_x{};
    int32_t unit_pos_z{};
    uint32_t unit_flags{};
    uint32_t def_trait{};
    uint32_t def_cap{};
    uint8_t order_state{};
    uint32_t order_target{};
    int32_t order_c0x{};
    int32_t order_c0y{};
    int32_t order_c0z{};
    int32_t order_c1x{};
    int32_t order_c1y{};
    int32_t order_c1z{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    uint32_t game_sim_tick{};
    int32_t game_map_tiles_x{};
    int32_t game_map_tiles_y{};
    VtolCornersRef game_plots{};
    uint8_t choice_index{};
    VtolCornersRef gamep{};
    VtolCornersRef scriptsp{};
    int32_t result{};
    /// Index into vtol_corners_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into vtol_corners_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr VtolCornersCase vtol_corners_cases[] = {
    {"equal x corners", {vtol_corners_unit, 0}, {vtol_corners_order, 0}, 0u, 1u, {vtol_corners_def, 0}, 25, 3, 16777216u, 2048u, 2048u, 0u, 0u, 14, -16, 20, 14, 3, 35, 8, 9, 10, 100u, 2, 1, {vtol_corners_plots, 0}, 0u, {vtol_corners_game, 0}, {vtol_corners_scripts, 0}, 1, 0, 0, 0, 1},
    {"below z span", {vtol_corners_unit, 0}, {vtol_corners_order, 0}, 0u, 1u, {vtol_corners_def, 0}, 25, 3, 16777216u, 2048u, 2048u, 1u, 0u, 14, -16, 20, 1048576, 3, 35, 8, 9, 10, 100u, 2, 1, {vtol_corners_plots, 0}, 0u, {vtol_corners_game, 0}, {vtol_corners_scripts, 0}, 1, 0, 1, 1, 4},
    {"missing script", {vtol_corners_unit, 0}, {vtol_corners_order, 0}, 0u, 1u, {vtol_corners_def, 0}, 25, 3, 16777216u, 2048u, 2048u, 2u, 0u, 14, -16, 20, 1048576, 3, 35, 8, 9, 10, 100u, 2, 1, {vtol_corners_plots, 0}, 0u, {vtol_corners_game, 0}, {vtol_corners_scripts, 0}, 8, 1, 3, 5, 2},
    {"first script", {vtol_corners_unit, 0}, {vtol_corners_order, 0}, 0u, 1u, {vtol_corners_def, 0}, 25, 3, 16777216u, 2048u, 2048u, 2u, 0u, 14, -16, 20, 1048576, 3, 35, 8, 9, 10, 100u, 2, 1, {vtol_corners_plots, 0}, 1u, {vtol_corners_game, 0}, {vtol_corners_scripts, 0}, 3, 4, 11, 7, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct VtolCornersChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr VtolCornersChange vtol_corners_changes[] = {
    {vtol_corners_order, 7, 0x07},
    {vtol_corners_order, 34, 0x00},
    {vtol_corners_order, 36, 0x10},
    {vtol_corners_order, 42, 0x00},
    {vtol_corners_order, 34, 0x00},
    {vtol_corners_order, 36, 0x10},
    {vtol_corners_order, 42, 0x00},
    {vtol_corners_made, 4, 0x01},
    {vtol_corners_made, 10, 0xff},
    {vtol_corners_made, 11, 0xff},
    {vtol_corners_made, 12, 0xff},
    {vtol_corners_made, 13, 0xff},
    {vtol_corners_made, 36, 0x10},
    {vtol_corners_made, 38, 0x09},
    {vtol_corners_made, 94, 0x64},
};
enum VtolCornersCalled : uint8_t { vtol_corners_calls_begin_flight, vtol_corners_calls_allocate, vtol_corners_calls_init_goal, vtol_corners_calls_set_limit, vtol_corners_calls_attach, vtol_corners_calls_search_area, vtol_corners_calls_choose_script, vtol_corners_calls_queue };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VtolCornersCall {
    VtolCornersCalled called{};
    uint8_t argument_count{};
    VtolCornersRef arguments[6]{};
    VtolCornersRef result{};
};
inline constexpr VtolCornersCall vtol_corners_calls[] = {
    {vtol_corners_calls_begin_flight, 4, {{vtol_corners_unit, 0}, {vtol_corners_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_corners_calls_allocate, 1, {{-1, 54}}, {vtol_corners_goal, 0}},
    {vtol_corners_calls_init_goal, 3, {{vtol_corners_goal, 0}, {vtol_corners_order, 0}, {-2, 0}}, {vtol_corners_goal, 0}},
    {vtol_corners_calls_set_limit, 2, {{vtol_corners_goal, 0}, {-1, 64}}, {-1, 0}},
    {vtol_corners_calls_attach, 2, {{vtol_corners_order, 0}, {vtol_corners_goal, 0}}, {-1, 0}},
    {vtol_corners_calls_search_area, 4, {{vtol_corners_unit, 0}, {vtol_corners_order, 54}, {vtol_corners_order, 66}, {-2, 0}}, {-1, 1}},
    {vtol_corners_calls_choose_script, 6, {{-2, 0}, {-1, 12}, {vtol_corners_unit, 0}, {-1, 0}, {vtol_corners_order, 34}, {-1, 0}}, {vtol_corners_choice, 0}},
    {vtol_corners_calls_search_area, 4, {{vtol_corners_unit, 0}, {vtol_corners_order, 54}, {vtol_corners_order, 66}, {-2, 0}}, {-1, 1}},
    {vtol_corners_calls_choose_script, 6, {{-2, 0}, {-1, 12}, {vtol_corners_unit, 0}, {-1, 0}, {vtol_corners_order, 34}, {-1, 0}}, {vtol_corners_choice, 0}},
    {vtol_corners_calls_allocate, 1, {{-1, 114}}, {vtol_corners_made, 0}},
    {vtol_corners_calls_queue, 2, {{vtol_corners_unit, 0}, {vtol_corners_made, 0}}, {-1, 0}},
};
// End of reference cases mkxnmxjgmw.
// Reference cases, generated: set htkrzkwzmp, 2 cases. Do not edit by hand.
enum ProbeBuildFootprintBuffer : int8_t { probe_build_footprint_game, probe_build_footprint_defs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProbeBuildFootprintRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ProbeBuildFootprintCase {
    const char* name{};
    ProbeBuildFootprintRef game_defs{};
    int32_t game_point_x{};
    int32_t game_point_y{};
    uint16_t game_order_def{};
    uint32_t game_command_flags{};
    uint8_t game_local_seat{};
    int16_t defs_foot_x{};
    int16_t defs_foot_z{};
    ProbeBuildFootprintRef gamep{};
    uint32_t result{};
    /// Index into probe_build_footprint_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into probe_build_footprint_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ProbeBuildFootprintCase probe_build_footprint_cases[] = {
    {"yard clear uses the height", {probe_build_footprint_defs, 0}, 2097152, 3145728, 0u, 0u, 0u, 2, 3, {probe_build_footprint_game, 0}, 0u, 0, 6, 0, 2},
    {"yard set uses the place byte", {probe_build_footprint_defs, 0}, 2097152, 3145728, 0u, 0u, 0u, 2, 3, {probe_build_footprint_game, 0}, 1u, 6, 7, 2, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ProbeBuildFootprintChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ProbeBuildFootprintChange probe_build_footprint_changes[] = {
    {probe_build_footprint_game, 95742, 0x10},
    {probe_build_footprint_game, 95746, 0x04},
    {probe_build_footprint_game, 95750, 0x20},
    {probe_build_footprint_game, 95754, 0x30},
    {probe_build_footprint_game, 95758, 0x04},
    {probe_build_footprint_game, 95762, 0x50},
    {probe_build_footprint_game, 95742, 0x10},
    {probe_build_footprint_game, 95746, 0x09},
    {probe_build_footprint_game, 95750, 0x20},
    {probe_build_footprint_game, 95754, 0x30},
    {probe_build_footprint_game, 95758, 0x09},
    {probe_build_footprint_game, 95762, 0x50},
    {probe_build_footprint_game, 95795, 0x80},
};
enum ProbeBuildFootprintCalled : uint8_t { probe_build_footprint_calls_yard, probe_build_footprint_calls_height, probe_build_footprint_calls_place };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ProbeBuildFootprintCall {
    ProbeBuildFootprintCalled called{};
    uint8_t argument_count{};
    ProbeBuildFootprintRef arguments[5]{};
    ProbeBuildFootprintRef result{};
};
inline constexpr ProbeBuildFootprintCall probe_build_footprint_calls[] = {
    {probe_build_footprint_calls_yard, 5, {{probe_build_footprint_defs, 0}, {-1, 131073}, {-1, 0}, {probe_build_footprint_game, 9220}, {-1, 0}}, {-1, 0}},
    {probe_build_footprint_calls_height, 2, {{probe_build_footprint_defs, 0}, {-1, 131073}}, {-1, 4}},
    {probe_build_footprint_calls_yard, 5, {{probe_build_footprint_defs, 0}, {-1, 131073}, {-1, 0}, {probe_build_footprint_game, 9220}, {-1, 0}}, {-1, 1}},
    {probe_build_footprint_calls_place, 0, {}, {-1, 9}},
};
// End of reference cases htkrzkwzmp.
// Reference cases, generated: set nymjxqyrjv, 3 cases. Do not edit by hand.
enum IssueMobileBuildBuffer : int8_t { issue_mobile_build_source, issue_mobile_build_unit, issue_mobile_build_defs, issue_mobile_build_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IssueMobileBuildRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IssueMobileBuildCase {
    const char* name{};
    IssueMobileBuildRef source_arg{};
    int32_t argument{};
    uint32_t source_select_bits{};
    IssueMobileBuildRef unit_defp{};
    uint32_t unit_flags{};
    int16_t defs_foot_x{};
    int16_t defs_foot_z{};
    uint32_t defs_trait{};
    uint32_t defs_cap{};
    IssueMobileBuildRef game_window_begin{};
    IssueMobileBuildRef game_window_end{};
    IssueMobileBuildRef game_defs{};
    int32_t game_point_x{};
    int32_t game_point_y{};
    uint16_t game_order_def{};
    uint32_t game_command_flags{};
    uint8_t game_local_seat{};
    IssueMobileBuildRef gamep{};
    uint32_t result{};
    /// Index into issue_mobile_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr IssueMobileBuildCase issue_mobile_build_cases[] = {
    {"dead unit is not issued", {issue_mobile_build_source, 0}, 4, 0u, {issue_mobile_build_defs, 0}, 0u, 2, 2, 256u, 0u, {issue_mobile_build_unit, 0}, {issue_mobile_build_unit, 0}, {issue_mobile_build_defs, 0}, 0, 0, 0u, 0u, 0u, {issue_mobile_build_game, 0}, 939528448u, 0, 0},
    {"one builder is issued", {issue_mobile_build_source, 0}, 4, 0u, {issue_mobile_build_defs, 0}, 16777232u, 2, 2, 256u, 0u, {issue_mobile_build_unit, 0}, {issue_mobile_build_unit, 0}, {issue_mobile_build_defs, 0}, 0, 0, 0u, 0u, 0u, {issue_mobile_build_game, 0}, 939528449u, 0, 2},
    {"alive without build flag", {issue_mobile_build_source, 0}, 4, 0u, {issue_mobile_build_defs, 0}, 16777217u, 2, 2, 256u, 0u, {issue_mobile_build_unit, 0}, {issue_mobile_build_unit, 0}, {issue_mobile_build_defs, 0}, 0, 0, 0u, 0u, 0u, {issue_mobile_build_game, 0}, 939528448u, 2, 0},
};
enum IssueMobileBuildCalled : uint8_t { issue_mobile_build_calls_named, issue_mobile_build_calls_issue };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct IssueMobileBuildCall {
    IssueMobileBuildCalled called{};
    uint8_t argument_count{};
    IssueMobileBuildRef arguments[10]{};
    IssueMobileBuildRef result{};
};
inline constexpr IssueMobileBuildCall issue_mobile_build_calls[] = {
    {issue_mobile_build_calls_named, 2, {{-2, 0}, {-3, 0}}, {-1, 3141528}},
    {issue_mobile_build_calls_issue, 10, {{-2, 0}, {-1, 0}, {-1, 0}, {issue_mobile_build_unit, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 1}, {-1, 4}, {-1, 1}}, {-1, 1}},
};
// End of reference cases nymjxqyrjv.
// Reference cases, generated: set jzsjwjnkvj, 20 cases. Do not edit by hand.
enum FlightBuffer : int8_t { flight_unit, flight_target, flight_order, flight_def, flight_game, flight_goal, flight_made, flight_seat, flight_motion, flight_script, flight_builder, flight_builder_machine, flight_target_machine };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlightRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FlightCase {
    const char* name{};
    FlightRef unit_arg{};
    FlightRef order_arg{};
    uint32_t bits{};
    FlightRef unit_motionp{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int16_t unit_footprint_x{};
    uint16_t unit_heading{};
    int32_t unit_stamp{};
    FlightRef unit_defp{};
    FlightRef unit_owner{};
    FlightRef unit_script{};
    FlightRef unit_machine{};
    uint8_t unit_activity{};
    int8_t unit_stage{};
    uint32_t unit_flags{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    FlightRef target_defp{};
    FlightRef target_machine{};
    /// Bit pattern.
    uint32_t target_build_remaining{};
    uint32_t target_flags{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    FlightRef order_targetp{};
    int32_t order_extra{};
    int32_t order_limit{};
    /// Bit pattern.
    uint32_t def_worker_time{};
    uint16_t def_build_distance{};
    uint32_t def_trait_flags{};
    int32_t game_screen_div_x{};
    int32_t game_screen_div_y{};
    int32_t game_altitude_limit{};
    uint32_t game_sim_tick{};
    FlightRef gamep{};
    uint32_t random_state{};
    FlightRef scripts{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into flight_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FlightCase flight_cases[] = {
    {"cancel", {flight_unit, 0}, {flight_order, 0}, 2u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 0, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 0u, 16u, {flight_target, 0}, 1, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 5, false, 0, 0, 1, 0, 1},
    {"lost below", {flight_unit, 0}, {flight_order, 0}, 8u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 0, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 0u, 16u, {flight_target, 0}, 9999999, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 8, false, 0, 1, 1, 1, 2},
    {"missing at", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 0, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 0u, 16u, {-1, 0}, 10000000, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 0, false, 0, 2, 3, 3, 1},
    {"dead below", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 0, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 0u, 0u, 16u, {flight_target, 0}, 9999999, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 8, false, 0, 5, 1, 4, 2},
    {"dead above", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 0, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 0u, 0u, 16u, {flight_target, 0}, 10000001, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 0, false, 0, 6, 5, 6, 1},
    {"ceiling", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 50, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 0, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 0u, 16u, {flight_target, 0}, 1, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 0, false, 0, 11, 1, 7, 5},
    {"step out", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 8, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 0u, 16u, {flight_target, 0}, 1, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 0, true, 16807u, 12, 10, 12, 4},
    {"no step", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 8, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 0u, 16u, {flight_target, 0}, 1, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 8, true, 16807u, 22, 6, 16, 4},
    {"start", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 7, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 0u, 16u, {flight_target, 0}, 1, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 1, false, 0, 28, 0, 20, 3},
    {"approach", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 0, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 1u, 16u, {flight_target, 0}, 1, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 1, false, 0, 28, 3, 23, 4},
    {"turn", {flight_unit, 0}, {flight_order, 0}, 1u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 0u, 0, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 2u, 16u, {flight_target, 0}, 1, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 1, false, 0, 31, 1, 27, 4},
    {"removed", {flight_unit, 0}, {flight_order, 0}, 512u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 0u, 0, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 2u, 16u, {flight_target, 0}, 1, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 8, false, 0, 32, 0, 31, 0},
    {"spread", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 0, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 3u, 16u, {flight_target, 0}, 1, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 4, true, 984943658u, 32, 1, 31, 5},
    {"stay clear", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 0, 1u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 4u, 16u, {flight_target, 0}, 1, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 4, false, 0, 33, 1, 36, 0},
    {"stay set", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 0, 4u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 4u, 16u, {flight_target, 0}, 1, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 1, true, 16807u, 34, 0, 36, 0},
    {"stay zero", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 0, 8u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 4u, 16u, {flight_target, 0}, 1, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 50u, {flight_script, 0}, 4, true, 840350u, 34, 1, 36, 0},
    {"build", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 0, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 5u, 16u, {flight_target, 0}, 1, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 4, false, 0, 35, 3, 36, 3},
    {"complete below", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 0, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x00000000u, 16777217u, 5u, 16u, {flight_target, 0}, 9999999, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 5, false, 0, 38, 1, 39, 2},
    {"park at", {flight_unit, 0}, {flight_order, 0}, 0u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 8u, 0, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x00000000u, 16777217u, 5u, 16u, {flight_target, 0}, 10000000, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 0, true, 1622650073u, 39, 6, 41, 7},
    {"cancel while inactive", {flight_unit, 0}, {flight_order, 0}, 2u, {flight_motion, 0}, 1111, -9, 88444111, 3, 4321u, 1, {flight_def, 0}, {flight_seat, 0}, {flight_builder, 0}, {flight_builder_machine, 0}, 0u, 0, 16777217u, 12113333, 37021, 45555111, {flight_def, 0}, {flight_target_machine, 0}, 0x3f800000u, 16777217u, 0u, 16u, {flight_target, 0}, 1, 63, 0x41f00000u, 67u, 2048u, 1100, 1000, 50, 100u, {flight_game, 0}, 1u, {flight_script, 0}, 5, false, 0, 45, 0, 48, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlightChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FlightChange flight_changes[] = {
    {flight_unit, 276, 0x00},
    {flight_unit, 276, 0x00},
    {flight_order, 4, 0x0b},
    {flight_order, 6, 0x11},
    {flight_order, 10, 0x65},
    {flight_unit, 276, 0x00},
    {flight_order, 4, 0x0b},
    {flight_order, 6, 0x11},
    {flight_order, 10, 0x65},
    {flight_order, 23, 0x00},
    {flight_order, 25, 0x00},
    {flight_order, 7, 0x07},
    {flight_unit, 276, 0x00},
    {flight_order, 6, 0x11},
    {flight_order, 10, 0x65},
    {flight_made, 4, 0x14},
    {flight_made, 10, 0xff},
    {flight_made, 11, 0xff},
    {flight_made, 12, 0xff},
    {flight_made, 13, 0xff},
    {flight_made, 78, 0xa0},
    {flight_made, 94, 0x64},
    {flight_made, 10, 0xff},
    {flight_made, 11, 0xff},
    {flight_made, 12, 0xff},
    {flight_made, 13, 0xff},
    {flight_made, 78, 0xa0},
    {flight_made, 94, 0x64},
    {flight_order, 6, 0x00},
    {flight_order, 7, 0x07},
    {flight_order, 86, 0x00},
    {flight_unit, 276, 0x08},
    {flight_order, 5, 0x05},
    {flight_order, 5, 0x03},
    {flight_order, 5, 0x03},
    {flight_order, 5, 0x04},
    {flight_order, 6, 0x1b},
    {flight_order, 10, 0x65},
    {flight_unit, 276, 0x00},
    {flight_unit, 276, 0x00},
    {flight_order, 4, 0x0b},
    {flight_order, 6, 0x11},
    {flight_order, 10, 0x65},
    {flight_order, 23, 0x00},
    {flight_order, 25, 0x00},
};
enum FlightCalled : uint8_t { flight_calls_find_named_index, flight_calls_chatter, flight_calls_heading_between, flight_calls_allocate, flight_calls_init_goal, flight_calls_set_limit, flight_calls_set_goal_heading, flight_calls_attach, flight_calls_begin_query, flight_calls_run_script, flight_calls_begin_flight, flight_calls_notify_unit, flight_calls_turn_toward, flight_calls_advance_build, flight_calls_step_script, flight_calls_queue_park, flight_calls_queue, flight_calls_destroy, flight_calls_free, flight_calls_activity };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlightCall {
    FlightCalled called{};
    uint8_t argument_count{};
    FlightRef arguments[11]{};
    FlightRef result{};
};
inline constexpr FlightCall flight_calls[] = {
    {flight_calls_activity, 3, {{flight_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {flight_calls_chatter, 2, {{flight_unit, 0}, {-3, 0}}, {-1, 0}},
    {flight_calls_activity, 3, {{flight_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {flight_calls_find_named_index, 2, {{-2, 0}, {-3, 0}}, {-1, 3141548}},
    {flight_calls_chatter, 2, {{flight_unit, 0}, {-3, 0}}, {-1, 0}},
    {flight_calls_activity, 3, {{flight_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {flight_calls_find_named_index, 2, {{-2, 0}, {-3, 0}}, {-1, 3141548}},
    {flight_calls_heading_between, 2, {{flight_unit, 104}, {-2, 0}}, {-1, 8192}},
    {flight_calls_allocate, 1, {{-1, 54}}, {flight_goal, 0}},
    {flight_calls_init_goal, 3, {{flight_goal, 0}, {flight_order, 0}, {-2, 0}}, {flight_goal, 0}},
    {flight_calls_set_limit, 2, {{flight_goal, 0}, {-1, 128}}, {-1, 0}},
    {flight_calls_attach, 2, {{flight_order, 0}, {flight_goal, 0}}, {-1, 0}},
    {flight_calls_allocate, 1, {{-1, 114}}, {flight_made, 0}},
    {flight_calls_find_named_index, 2, {{-2, 0}, {-3, 0}}, {-1, 3141504}},
    {flight_calls_queue, 2, {{flight_unit, 0}, {flight_made, 0}}, {-1, 0}},
    {flight_calls_activity, 3, {{flight_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {flight_calls_allocate, 1, {{-1, 114}}, {flight_made, 0}},
    {flight_calls_find_named_index, 2, {{-2, 0}, {-3, 0}}, {-1, 3141504}},
    {flight_calls_destroy, 1, {{flight_made, 0}}, {-1, 0}},
    {flight_calls_free, 1, {{flight_made, 0}}, {-1, 0}},
    {flight_calls_begin_query, 2, {{flight_unit, 0}, {flight_target, 0}}, {-1, 1}},
    {flight_calls_run_script, 4, {{flight_builder, 0}, {-3, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {flight_calls_begin_flight, 4, {{flight_unit, 0}, {flight_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flight_calls_allocate, 1, {{-1, 54}}, {flight_goal, 0}},
    {flight_calls_init_goal, 3, {{flight_goal, 0}, {flight_order, 0}, {flight_target, 104}}, {flight_goal, 0}},
    {flight_calls_set_limit, 2, {{flight_goal, 0}, {-1, 134}}, {-1, 0}},
    {flight_calls_attach, 2, {{flight_order, 0}, {flight_goal, 0}}, {-1, 0}},
    {flight_calls_notify_unit, 2, {{flight_unit, 0}, {-1, 3}}, {-1, 0}},
    {flight_calls_heading_between, 2, {{flight_unit, 104}, {flight_target, 104}}, {-1, 8192}},
    {flight_calls_turn_toward, 3, {{flight_unit, 0}, {flight_order, 0}, {-1, 3871}}, {-1, 0}},
    {flight_calls_activity, 3, {{flight_unit, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {flight_calls_heading_between, 2, {{flight_unit, 104}, {flight_target, 104}}, {-1, 8192}},
    {flight_calls_allocate, 1, {{-1, 54}}, {flight_goal, 0}},
    {flight_calls_init_goal, 3, {{flight_goal, 0}, {flight_order, 0}, {-2, 0}}, {flight_goal, 0}},
    {flight_calls_set_goal_heading, 2, {{flight_goal, 0}, {-1, 5732}}, {-1, 0}},
    {flight_calls_attach, 2, {{flight_order, 0}, {flight_goal, 0}}, {-1, 0}},
    {flight_calls_advance_build, 3, {{flight_unit, 0}, {flight_target, 0}, {-1, 1065353214}}, {-1, 1}},
    {flight_calls_step_script, 3, {{flight_builder_machine, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flight_calls_step_script, 3, {{flight_target_machine, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {flight_calls_advance_build, 3, {{flight_unit, 0}, {flight_target, 0}, {-1, 1065353214}}, {-1, 0}},
    {flight_calls_activity, 3, {{flight_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {flight_calls_advance_build, 3, {{flight_unit, 0}, {flight_target, 0}, {-1, 1065353214}}, {-1, 1}},
    {flight_calls_step_script, 3, {{flight_builder_machine, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flight_calls_step_script, 3, {{flight_target_machine, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {flight_calls_activity, 3, {{flight_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {flight_calls_find_named_index, 2, {{-2, 0}, {-3, 0}}, {-1, 3141508}},
    {flight_calls_queue_park, 11, {{-1, 11}, {-1, 1}, {flight_target, 0}, {-1, 0}, {-1, 0}, {-1, 144}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flight_calls_find_named_index, 2, {{-2, 0}, {-3, 0}}, {-1, 3141548}},
    {flight_calls_activity, 3, {{flight_unit, 0}, {-1, 8}, {-1, 0}}, {-1, 0}},
};
// End of reference cases jzsjwjnkvj.
// Reference cases, generated: set yhzppmxtkn, 1 case. Do not edit by hand.
enum IssueBuildByNameBuffer : int8_t { issue_build_by_name_namebuf, issue_build_by_name_unit, issue_build_by_name_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IssueBuildByNameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IssueBuildByNameCase {
    const char* name{};
    IssueBuildByNameRef name_arg{};
    IssueBuildByNameRef unit_arg{};
    int32_t amount{};
    uint8_t unit_seat{};
    uint8_t game_periodic{};
    IssueBuildByNameRef gamep{};
    /// Index into issue_build_by_name_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr IssueBuildByNameCase issue_build_by_name_cases[] = {
    {"unknown name posts add and stops", {issue_build_by_name_namebuf, 0}, {issue_build_by_name_unit, 0}, 1, 0u, 0u, {issue_build_by_name_game, 0}, 0, 2},
};
enum IssueBuildByNameCalled : uint8_t { issue_build_by_name_calls_chat, issue_build_by_name_calls_type_id };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct IssueBuildByNameCall {
    IssueBuildByNameCalled called{};
    uint8_t argument_count{};
    IssueBuildByNameRef arguments[4]{};
    IssueBuildByNameRef result{};
};
inline constexpr IssueBuildByNameCall issue_build_by_name_calls[] = {
    {issue_build_by_name_calls_chat, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {issue_build_by_name_calls_type_id, 1, {{issue_build_by_name_namebuf, 0}}, {-1, 0}},
};
// End of reference cases yhzppmxtkn.
// clang-format on

/// Keep object identity and the offset separate, even when two buffers have the same contents.
struct Word {
    const void* object{};
    uint32_t value{};

    Word(int64_t number = 0) : value(static_cast<uint32_t>(number)) {}

    template <typename T>
    Word(const T* base, uint32_t offset = 0) : object(base), value(offset) {}

    bool operator==(const Word&) const = default;
};

constexpr char stack_arg[] = "stack";
constexpr char game_text[] = "text";

struct ExpectedCall {
    std::string_view name{};
    std::vector<Word> args{};
    Word result{};
};

struct Replay {
    const char* name{};
    std::vector<ExpectedCall> calls{};
    size_t next{};
    bool stub_draws{};
    bool reserved{};
    bool destroyed{};
    bool queued{};
    KingdomsOrder* order{};
    KingdomsOrder expected{};
    KingdomsOrder made{};
    KingdomsUnit builder{};
    std::vector<VtolVec3> points{};
    size_t point_index{};
    const char* lookup{};
    uint8_t index{};
    bool issuing{};
    bool clear_due{};
    int script{};
    int machines[2]{};

    /// Convert the case's buffer references into the objects the hooks should receive.
    template <typename Case, typename Call>
    void start(
        const Case& row,
        const Call* rows,
        std::initializer_list<const void*> buffers,
        std::initializer_list<std::string_view> names
    ) {
        name = row.name;
        builder = self();
        auto decode = [&](auto ref) -> Word {
            if (ref.buffer == -1)
                return ref.offset;
            if (ref.buffer == -2)
                return stack_arg;
            if (ref.buffer == -3)
                return game_text;
            const auto slot = static_cast<size_t>(ref.buffer);
            if (slot >= buffers.size() || !buffers.begin()[slot]) {
                OA_CHECK(false);
                return {};
            }
            return {buffers.begin()[slot], static_cast<uint32_t>(ref.offset)};
        };
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = rows[row.first_call + i];
            OA_CHECK(call.called < names.size());
            ExpectedCall entry{};
            entry.name = names.begin()[call.called];
            for (uint8_t j = 0; j < call.argument_count; ++j)
                entry.args.push_back(decode(call.arguments[j]));
            entry.result = decode(call.result);
            calls.push_back(entry);
        }
    }

    /// Consume exactly one row, checking both the receiver and every argument.
    Word expect(std::string_view called, std::initializer_list<Word> args) {
        if (next >= calls.size() || calls[next].name != called) {
            std::fprintf(
                stderr,
                "%s call %zu: expected %s, got %s\n",
                name,
                next,
                next < calls.size() ? calls[next].name.data() : "end",
                called.data()
            );
            OA_CHECK(false);
            return {};
        }
        const auto& call = calls[next++];
        OA_CHECK(call.args.size() == args.size());
        size_t i = 0;
        for (const Word arg : args) {
            if (i >= call.args.size() || call.args[i] != arg) {
                std::fprintf(stderr, "%s call %s argument %zu differs\n", name, called.data(), i);
                OA_CHECK(false);
            }
            ++i;
        }
        return call.result;
    }

    /// Rebuild the entire expected records from the input and the recorded byte changes.
    template <typename Case, typename Change>
    void changes(
        KingdomsOrder& input,
        const Case& row,
        const Change* bytes,
        int order_id,
        int made_id,
        int unit_id = -1
    ) {
        order = &input;
        expected = input;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = bytes[row.first_change + i];
            auto write = [&](auto& record) {
                OA_CHECK(change.offset < sizeof record);
                if (change.offset < sizeof record)
                    reinterpret_cast<uint8_t*>(&record)[change.offset] = change.value;
            };
            if (change.buffer == order_id) {
                // Clearing a reference clears the entire slot, including bytes that
                // were already zero in the recorded pointer.
                if (change.offset >= offsetof(KingdomsOrder, target) &&
                    change.offset < offsetof(KingdomsOrder, link_next)) {
                    OA_CHECK(change.value == 0);
                    expected.target = 0;
                } else
                    write(expected);
            } else if (change.buffer == made_id)
                write(made);
            else if (change.buffer == unit_id)
                write(builder);
            else
                OA_CHECK(false);
        }
        // A store slot represents the order's self reference. Method slots stay empty.
        made.self = 1;
    }

    /// Check the three words behind a temporary point, in call order.
    Word temporary(const VtolVec3& point) {
        OA_CHECK(point_index < points.size());
        if (point_index < points.size()) {
            const auto& wanted = points[point_index++];
            OA_CHECK(point.x == wanted.x && point.y == wanted.y && point.z == wanted.z);
        }
        return stack_arg;
    }

    /// The store supplies a slot in place of the allocation. Check it at first use.
    void reserve() {
        OA_CHECK(!reserved);
        OA_CHECK(expect("allocate", {sizeof(KingdomsOrder)}) == Word(&world().orders[1]));
        reserved = true;
    }

    void constructed(KingdomsOrder& actual) {
        OA_CHECK(reserved);
        OA_CHECK(&actual == &world().orders[1]);
        OA_CHECK(world().order_used[1] == 1);
        OA_CHECK(world().order_store.cursor == 1);
        OA_CHECK(std::memcmp(&made, &actual, sizeof made) == 0);
    }

    /// A missing call must fail even if no later call consumes its row.
    void finish() {
        if (destroyed) {
            OA_CHECK(world().order_used[1] == 0);
            expect("free", {&world().orders[1]});
        }
        OA_CHECK(reserved == (queued || destroyed));
        OA_CHECK(self().node_list == (queued ? 1u : 0u));
        OA_CHECK(world().order_store.cursor == (reserved ? 1u : 0u));
        OA_CHECK(point_index == points.size());
        OA_CHECK(!clear_due);
        if (order) {
            if (std::memcmp(order, &expected, sizeof expected) != 0) {
                std::fprintf(stderr, "%s: order differs\n", name);
                OA_CHECK(false);
            }
            OA_CHECK(builder.activity == self().activity);
        }
        if (next != calls.size()) {
            std::fprintf(stderr, "%s: missing call %s\n", name, calls[next].name.data());
            OA_CHECK(false);
        }
        *this = Replay{};
    }
};

Replay replay;

} // namespace

// In this test the direct calls go through these checks, then into the module as usual.
// Only the distance cases supply their own draw results.
#undef random_bounded
#undef order_destroy
#undef order_queue_at_head
#undef net_send_unit_activity
#undef sim_choose_order_script

namespace oa::base::game_math {
decltype(checked_draw) random_bounded;

uint32_t checked_draw(uint32_t& state, uint32_t bound) noexcept {
    if (replay.stub_draws)
        return replay.expect("minstd", {bound}).value;
    return random_bounded(state, bound);
}
} // namespace oa::base::game_math

namespace oa::kingdoms::sim::orders {
decltype(checked_destroy) order_destroy;
decltype(checked_queue) order_queue_at_head;
decltype(checked_activity) net_send_unit_activity;
decltype(checked_choice) sim_choose_order_script;

void checked_destroy(KingdomsOrder& order, OrderQueueEnv& env) noexcept {
    if (replay.name) {
        replay.constructed(order);
        replay.expect("destroy", {&order});
        replay.destroyed = true;
    }
    order_destroy(order, env);
}

void checked_queue(KingdomsUnit& unit, KingdomsOrder* order, OrderQueueEnv& env) noexcept {
    if (replay.name) {
        if (!replay.reserved)
            replay.reserve();
        replay.constructed(*order);
        replay.expect("queue", {&unit, order});
        replay.queued = true;
    }
    order_queue_at_head(unit, order, env);
}

void checked_activity(
    KingdomsUnit& unit, uint32_t mask, uint32_t value, const IssueOrderHooks& hooks
) {
    if (replay.name)
        replay.expect("activity", {&unit, mask, value});
    net_send_unit_activity(unit, mask, value, hooks);
}

uint8_t checked_choice(
    const OrderChoiceHooks& hooks,
    const KingdomsGame& match,
    const OrderChoiceView& view,
    uint8_t assist,
    uint32_t command,
    KingdomsUnit& unit,
    KingdomsUnit* subject,
    const OrderPoint* point,
    uint32_t skip_sight
) noexcept {
    if (replay.name) {
        const auto& order = *replay.order;
        OA_CHECK(
            point && point->x == order.pos_x && point->y == order.pos_y && point->z == order.pos_z
        );
        const Word result = replay.expect(
            "choose_script",
            {stack_arg,
             command,
             &unit,
             subject ? Word(subject) : Word{},
             Word(&order, offsetof(KingdomsOrder, pos_x)),
             skip_sight}
        );
        OA_CHECK(result == Word(&world().choice_index));
    }
    return sim_choose_order_script(
        hooks, match, view, assist, command, unit, subject, point, skip_sight
    );
}
} // namespace oa::kingdoms::sim::orders

namespace {

/// Check the allocation size from the extent of the cleared slot, including the first untouched byte.
void* goal_storage() {
    return world().goal_mem + goal_slot_bytes;
}

void check_storage(void* storage) {
    OA_CHECK(storage == goal_storage());
    OA_CHECK(world().goal_store.cursor == 1 && world().goal_used[1] == 1);
    const auto* bytes = static_cast<const uint8_t*>(storage);
    uint32_t count = 0;
    while (count < goal_slot_bytes && bytes[count] == 0)
        ++count;
    OA_CHECK(replay.expect("allocate", {count}) == Word(storage));
    for (; count < goal_slot_bytes; ++count)
        OA_CHECK(bytes[count] == 0xcd);
}

Word unit_position(KingdomsUnit& unit, const VtolVec3& point) {
    OA_CHECK(point.x == unit.pos_x && point.y == unit.pos_y && point.z == unit.pos_z);
    return {&unit, offsetof(KingdomsUnit, pos_x)};
}

/// Bind the hooks that correspond to recorded calls. Record accessors still use the fixture.
void record_hooks() {
    auto& w = world();
    std::memset(w.goal_mem, 0xcd, sizeof w.goal_mem);
    auto& h = w.hooks;
    h.within_span = [](void*, KingdomsUnit& unit, int32_t one, int32_t five) {
        return static_cast<int32_t>(replay.expect("within_span", {&unit, one, five}).value);
    };
    h.weapon_slot = [](void*, const KingdomsUnit& unit) {
        return static_cast<uint8_t>(replay.expect("weapon_slot", {&unit}).value);
    };
    h.begin_flight = [](void*, KingdomsUnit& unit, KingdomsOrder& order, int32_t a, int32_t b) {
        replay.expect("begin_flight", {&unit, &order, a, b});
    };
    h.init_goal = [](void*, void* storage, KingdomsOrder& order, const VtolVec3& point) {
        check_storage(storage);
        const Word pos =
            replay.points.empty() ? unit_position(target(), point) : replay.temporary(point);
        OA_CHECK(replay.expect("init_goal", {storage, &order, pos}) == Word(storage));
        return storage;
    };
    h.bind_area_goal = [](void*,
                          void* storage,
                          KingdomsOrder& order,
                          const VtolVec3& point,
                          const VtolVec3& zero) {
        check_storage(storage);
        OA_CHECK(
            replay.expect(
                "bind_area_goal", {storage, &order, replay.temporary(point), replay.temporary(zero)}
            ) == Word(storage)
        );
        return storage;
    };
    h.set_goal_limit = [](void*, void* goal, uint16_t limit) {
        replay.expect("set_limit", {goal, limit});
    };
    h.set_goal_heading = [](void*, void* goal, uint16_t heading) {
        replay.expect("set_goal_heading", {goal, heading});
    };
    h.aim_goal = [](void*, void* goal, uint16_t heading) {
        replay.expect("aim_goal", {goal, heading});
    };
    h.attach_goal = [](void*, KingdomsOrder& order, void* goal) {
        replay.expect("attach", {&order, goal});
    };
    h.search_area = [](void*,
                       KingdomsUnit& unit,
                       const VtolVec3& first,
                       const VtolVec3& last,
                       VtolVec3& result) {
        const auto& order = *replay.order;
        OA_CHECK(first.x == order.span_a && first.y == order.span_b && first.z == order.span_c);
        OA_CHECK(last.x == order.span_d && last.y == order.span_e && last.z == order.span_f);
        result = world().found;
        return static_cast<int32_t>(replay
                                        .expect(
                                            "search_area",
                                            {&unit,
                                             Word(&order, offsetof(KingdomsOrder, span_a)),
                                             Word(&order, offsetof(KingdomsOrder, span_d)),
                                             stack_arg}
                                        )
                                        .value);
    };
    h.find_named_index = [](void*, const char* name) -> uint8_t {
        if (replay.issuing) {
            OA_CHECK(std::strcmp(name, "MOBILEBUILD") == 0);
            replay.expect("named", {stack_arg, game_text});
            return 9;
        }
        if (replay.lookup) {
            OA_CHECK(std::strcmp(name, replay.lookup) == 0);
            replay.lookup = nullptr;
        } else
            OA_CHECK(std::strcmp(name, "VTOL_MobileBuild") == 0);
        if (std::strcmp(name, "VTOL_Move_Formation") == 0 ||
            std::strcmp(name, "VTOL_StepOutNoFormation") == 0)
            replay.reserve();
        replay.clear_due = std::strcmp(name, "VTOL_MobileBuild") == 0;
        replay.expect("find_named_index", {stack_arg, game_text});
        return replay.index;
    };
    h.chatter = [](void*, KingdomsUnit& unit, const char* text) {
        OA_CHECK(std::strcmp(text, "UNITCHATTER_CONSTRUCTIONTERMINATED") == 0);
        replay.expect("chatter", {&unit, game_text});
    };
    h.clear_subject = [](void*, KingdomsOrder& order, int32_t value) {
        OA_CHECK(replay.clear_due && &order == replay.order && value == 0);
        replay.clear_due = false;
        order.target = 0;
        order.link_next = 0;
    };
    h.heading_between = [](void*, const VtolVec3& from, const VtolVec3& to) {
        Word end = replay.points.size() == 2 ? replay.temporary(to) : unit_position(target(), to);
        return replay.expect("heading_between", {unit_position(self(), from), end}).value;
    };
    h.begin_query = [](void*, KingdomsUnit& unit, KingdomsUnit& other) {
        return static_cast<int32_t>(replay.expect("begin_query", {&unit, &other}).value);
    };
    h.run_script = [](void*, KingdomsUnit& unit, const char* text, int32_t a, int32_t b) {
        OA_CHECK(&unit == &self() && std::strcmp(text, "MaybeBuilding") == 0);
        replay.expect("run_script", {&replay.script, game_text, a, b});
    };
    h.notify_unit = [](void*, KingdomsUnit& unit, int32_t code) {
        replay.expect("notify_unit", {&unit, code});
    };
    h.turn_toward = [](void*, KingdomsUnit& unit, KingdomsOrder& order, uint32_t delta) {
        replay.expect("turn_toward", {&unit, &order, delta});
    };
    h.advance_build = [](void*, KingdomsUnit& unit, KingdomsUnit& other, float step) {
        return static_cast<int32_t>(
            replay.expect("advance_build", {&unit, &other, std::bit_cast<uint32_t>(step)}).value
        );
    };
    h.step_script = [](void*, KingdomsUnit& unit, int32_t a, int32_t b) {
        OA_CHECK(&unit == &self() || &unit == &target());
        replay.expect("step_script", {&replay.machines[&unit == &self() ? 0 : 1], a, b});
    };
    h.queue_park = [](void*, const ParkCall& call) {
        replay.expect(
            "queue_park",
            {call.index,
             call.one,
             call.target,
             call.gap_a,
             call.gap_b,
             call.distance,
             call.tail_0,
             call.tail_1,
             call.tail_2,
             call.tail_3,
             call.tail_4}
        );
    };
    h.release_follow = [](void*, KingdomsUnit& unit) { replay.expect("release_follow", {&unit}); };
    h.build_list_has = [](void*, KingdomsUnit& unit, uint16_t id) {
        return static_cast<int32_t>(replay.expect("build_list_has", {&unit, id}).value);
    };
    h.issue_mobile = [](void*, const IssueCall& call) {
        OA_CHECK(call.index == 9);
        return static_cast<uint8_t>(replay
                                        .expect(
                                            "issue",
                                            {stack_arg,
                                             call.select_wide,
                                             call.select_bit,
                                             call.unit,
                                             call.zero,
                                             replay.temporary(*call.position),
                                             call.order_def,
                                             call.priority,
                                             call.argument,
                                             call.one}
                                        )
                                        .value);
    };
    h.post_chat = [](void*, const char* text, int32_t a, int32_t b, int32_t c) {
        OA_CHECK(std::strcmp(text, "addbuild") == 0);
        replay.expect("chat", {game_text, a, b, c});
    };
    h.type_id = [](void*, const char* text) {
        return static_cast<uint16_t>(replay.expect("type_id", {text}).value);
    };
    h.yard_test = [](void*,
                     const KingdomsUnitDef& def,
                     uint32_t packed,
                     int32_t zero,
                     KingdomsPlayer& seat,
                     int32_t tail) {
        OA_CHECK(&seat == &game->players[0]);
        return replay
            .expect("yard", {&def, packed, zero, Word(game, offsetof(KingdomsGame, players)), tail})
            .value;
    };
    h.footprint_height = [](void*, const KingdomsUnitDef& def, uint32_t packed) {
        return static_cast<uint8_t>(replay.expect("height", {&def, packed}).value);
    };
    h.place_byte = [](void*) { return static_cast<uint8_t>(replay.expect("place", {}).value); };
}

struct LengthPin {
    int32_t bound{};
    uint32_t seed{};
    int32_t expect{};
    uint16_t range{};
};

// A bound one below the recorded bound answers the other result. Bound 5 never
// clears a range of 300, so that case uses a range of 3, where 5 and 4 diverge.
constexpr LengthPin k_length_pins[] = {
    {2174, 2798u, 0, 100},
    {2465, 1590u, 0, 100},
    {2837, 1966u, 0, 100},
    {5, 17u, 5, 3},
    {7044, 124020u, 0, 100},
};

const LengthPin* pin_for(int32_t bound) {
    for (const LengthPin& pin : k_length_pins) {
        if (pin.bound == bound)
            return &pin;
    }
    return nullptr;
}

void check_length_cases() {
    OA_CHECK(std::size(reclaim_area_length_cases) == 5u);
    for (const ReclaimAreaLengthCase& row : reclaim_area_length_cases) {
        const auto bound =
            static_cast<int32_t>(reclaim_area_length_calls[row.first_call + 2].arguments[0].offset);
        const LengthPin* pin = pin_for(bound);
        OA_CHECK(pin != nullptr);
        if (pin == nullptr)
            continue;
        fresh();
        arm();
        live_class();
        self().pos_x = row.unit_pos_x;
        self().pos_z = row.unit_pos_z;
        target().pos_x = row.target_pos_x;
        target().pos_z = row.target_pos_z;
        game->altitude_limit = static_cast<int32_t>(row.game_limit);
        KingdomsOrder order{};
        order.state = row.order_state;
        order.target = 1;
        order.extra = row.order_wait;
        order.count = row.order_phase;
        const KingdomsOrder saved = order;
        world().weapon.air_to_air_distance = row.weapon_range;
        record_hooks();
        replay.start(
            row,
            reclaim_area_length_calls,
            {&self(), &target(), &order},
            {"within_span", "minstd", "weapon_slot"}
        );
        replay.stub_draws = true;
        uint32_t state = pin->seed;
        OA_CHECK(
            run_area(order, row.bits, static_cast<int32_t>(row.unit_stamp), state) == row.result
        );
        OA_CHECK(std::memcmp(&order, &saved, sizeof order) == 0);
        replay.finish();
        bind(world());
        world().weapon.air_to_air_distance = pin->range;
        state = pin->seed;
        const int32_t got = run_area(order, row.bits, static_cast<int32_t>(row.unit_stamp), state);
        OA_CHECK(got == pin->expect);
        OA_CHECK(std::memcmp(&order, &saved, sizeof order) == 0);
        OA_CHECK(world().within_n == 1);
        OA_CHECK(world().within_one == 1);
        OA_CHECK(world().within_five == 5);
        OA_CHECK(world().slot_n == 1);
    }
}

void check_extent_cases() {
    OA_CHECK(std::size(vtol_piece_extent_cases) == 40u);
    for (const VtolPieceExtentCase& row : vtol_piece_extent_cases) {
        uint8_t out[4] = {0xee, 0xee, 0xee, 0xee};
        OA_CHECK(row.change_count == 4u);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const VtolPieceExtentChange& change = vtol_piece_extent_changes[row.first_change + i];
            OA_CHECK(change.buffer == vtol_piece_extent_out);
            OA_CHECK(change.offset < 4u);
            out[change.offset] = change.value;
        }
        int32_t expected = 0;
        std::memcpy(&expected, out, sizeof expected);
        KingdomsUnit unit{};
        KingdomsUnitDef def{};
        unit.speed_limit = static_cast<int32_t>(row.unit_speed);
        def.road_multiplier = static_cast<int32_t>(row.def_road);
        def.water_multiplier = static_cast<int32_t>(row.def_water);
        OA_CHECK(sim_vtol_piece_extent(unit, def, row.motion_word) == expected);
    }
}

/// Reclaim corners and subsequent choice share their input fields.
template <typename Case>
KingdomsOrder rectangle(const Case& row) {
    self().motion = row.unit_motion;
    world().defs[0].trait_flags = row.def_trait;
    world().defs[0].capability_flags = row.def_cap;
    KingdomsOrder order{};
    order.state = row.order_state;
    order.target = row.order_target;
    order.span_a = static_cast<int32_t>(row.order_c0x);
    order.span_b = static_cast<int32_t>(row.order_c0y);
    order.span_c = static_cast<int32_t>(row.order_c0z);
    order.span_d = static_cast<int32_t>(row.order_c1x);
    order.span_e = static_cast<int32_t>(row.order_c1y);
    order.span_f = static_cast<int32_t>(row.order_c1z);
    return order;
}

void check_gate_cases() {
    for (const auto& row : vtol_reclaim_gates_cases) {
        fresh();
        record_hooks();
        KingdomsOrder order = rectangle(row);
        const KingdomsOrder saved = order;
        replay.start(row, vtol_reclaim_gates_calls, {&self(), nullptr, &order}, {"begin_flight"});
        OA_CHECK(
            sim_order_vtol_reclaim(
                self(), order, row.bits, world().env, plot_span(), world().hooks
            ) == row.result
        );
        OA_CHECK(std::memcmp(&order, &saved, sizeof order) == 0);
        replay.finish();
    }
}

/// The point arguments below are the three words at each recorded temporary.
void check_corner_cases() {
    for (const auto& row : vtol_corners_cases) {
        fresh();
        record_hooks();
        use_choice();
        auto& w = world();
        KingdomsOrder order = rectangle(row);
        self().flags = row.unit_flags;
        self().pos_x = row.unit_pos_x;
        self().pos_z = row.unit_pos_z;
        order.pos_x = row.order_pos_x;
        order.pos_y = row.order_pos_y;
        order.pos_z = row.order_pos_z;
        game->sim_tick = row.game_sim_tick;
        game->map_tiles_x = row.game_map_tiles_x;
        game->map_tiles_y = row.game_map_tiles_y;
        w.choice_index = row.choice_index;
        w.found = {1048576, 9, 0};
        replay.start(
            row,
            vtol_corners_calls,
            {&self(),
             nullptr,
             &order,
             goal_storage(),
             &w.orders[1],
             game,
             w.plots,
             &w.choice_index},
            {"begin_flight",
             "allocate",
             "init_goal",
             "set_limit",
             "attach",
             "search_area",
             "choose_script",
             "queue"}
        );
        replay.changes(order, row, vtol_corners_changes, vtol_corners_order, vtol_corners_made);
        if (order.state == 1)
            replay.points = {{25, -6, 20}};
        OA_CHECK(
            sim_order_vtol_reclaim(self(), order, row.bits, w.env, plot_span(), w.hooks) ==
            row.result
        );
        replay.finish();
    }
}

void check_phase_cases() {
    for (const auto& row : phases_cases) {
        fresh();
        record_hooks();
        auto& w = world();
        self().motion = 1;
        self().flags = row.unit_flags;
        self().pos_x = row.unit_pos_x;
        self().pos_y = row.unit_pos_y;
        self().pos_z = row.unit_pos_z;
        self().heading = row.unit_heading;
        self().speed_limit = row.unit_speed;
        target().motion = 1;
        target().flags = row.target_flags;
        target().pos_x = row.target_pos_x;
        target().pos_z = row.target_pos_z;
        target().activity = row.target_activity;
        w.motion = row.motion_word;
        w.weapon.air_to_air_distance = row.weapon_range;
        w.split_defs = true;
        w.defs[0].max_velocity = row.def_max_velocity;
        w.defs[0].trait_flags = row.def_traits;
        w.defs[1].max_velocity = row.other_max_velocity;
        game->altitude_limit = row.game_limit;
        game->sim_tick = row.game_sim_tick;
        KingdomsOrder order{};
        order.state = row.order_state;
        order.target = 1;
        order.count = row.order_phase;
        order.extra = row.order_wait;
        order.limit = row.order_limit;
        order.marks = row.order_marks;
        replay.start(
            row,
            phases_calls,
            {&self(),
             &target(),
             &order,
             &w.weapon,
             w.defs,
             &w.motion,
             goal_storage(),
             game,
             &w.defs[1],
             &w.orders[1]},
            {"within_span",
             "weapon_slot",
             "allocate",
             "init_goal",
             "set_limit",
             "attach",
             "bind_area_goal",
             "aim_goal",
             "find_named_index",
             "queue",
             "destroy",
             "free"}
        );
        replay.changes(order, row, phases_changes, phases_order, phases_made);
        replay.lookup = "VTOL_Move_Formation";
        replay.index = std::strcmp(row.name, "destroy without limit") == 0 ? 0 : 17;
        if (std::strcmp(row.name, "wide below first wait") == 0)
            replay.points = {{24608572, 357, 77674001}};
        if (std::strcmp(row.name, "back at first wait") == 0)
            replay.points = {{-31276013, 357, -81086946}};
        if (std::strcmp(row.name, "scatter wide") == 0 ||
            std::strcmp(row.name, "scatter back") == 0)
            replay.points = {{1000, 357, 2099152}, {0, 0, 0}};
        if (std::strcmp(row.name, "hover wait between the two sums") == 0)
            replay.points = {{1000, 0, 2000}};
        uint32_t state = row.random_state;
        OA_CHECK(
            run_area(order, row.bits, static_cast<int32_t>(row.unit_stamp), state) == row.result
        );
        OA_CHECK(state == (row.random_state_written ? row.random_state_after : row.random_state));
        replay.finish();
    }
}

void check_mobile_cases() {
    for (const auto& row : flight_cases) {
        fresh();
        record_hooks();
        auto& w = world();
        self().motion = 1;
        self().flags = row.unit_flags;
        self().pos_x = row.unit_pos_x;
        self().pos_y = row.unit_pos_y;
        self().pos_z = row.unit_pos_z;
        self().footprint_x = row.unit_footprint_x;
        self().heading = row.unit_heading;
        self().stage = row.unit_stage;
        self().activity = row.unit_activity;
        target().flags = row.target_flags;
        target().pos_x = row.target_pos_x;
        target().pos_y = row.target_pos_y;
        target().pos_z = row.target_pos_z;
        target().build_remaining = std::bit_cast<float>(row.target_build_remaining);
        w.defs[0].trait_flags = row.def_trait_flags;
        w.defs[0].build_distance = row.def_build_distance;
        w.defs[0].worker_time = std::bit_cast<float>(row.def_worker_time);
        game->screen_div_x = row.game_screen_div_x;
        game->screen_div_y = row.game_screen_div_y;
        game->altitude_limit = row.game_altitude_limit;
        game->sim_tick = row.game_sim_tick;
        KingdomsOrder order{};
        order.state = row.order_state;
        order.pieces = row.order_pieces;
        order.target = row.order_targetp.buffer == flight_target ? 1 : 0;
        order.extra = row.order_extra;
        order.limit = row.order_limit;
        replay.start(
            row,
            flight_calls,
            {&self(),
             &target(),
             &order,
             w.defs,
             game,
             goal_storage(),
             &w.orders[1],
             &w.quiet,
             &w.motion,
             &w.script,
             &replay.script,
             &replay.machines[0],
             &replay.machines[1]},
            {"find_named_index",
             "chatter",
             "heading_between",
             "allocate",
             "init_goal",
             "set_limit",
             "set_goal_heading",
             "attach",
             "begin_query",
             "run_script",
             "begin_flight",
             "notify_unit",
             "turn_toward",
             "advance_build",
             "step_script",
             "queue_park",
             "queue",
             "destroy",
             "free",
             "activity"}
        );
        replay.changes(order, row, flight_changes, flight_order, flight_made, flight_unit);
        replay.index = 11;
        if (std::strcmp(row.name, "step out") == 0 || std::strcmp(row.name, "no step") == 0) {
            replay.lookup = "VTOL_StepOutNoFormation";
            replay.index = std::strcmp(row.name, "no step") == 0 ? 0 : 20;
        }
        if (std::strcmp(row.name, "park at") == 0)
            replay.lookup = "PARK";
        if (std::strcmp(row.name, "ceiling") == 0)
            replay.points = {{12582912, -9, 52953088}, {-37074089, -9, 51368911}};
        if (std::strcmp(row.name, "spread") == 0)
            replay.points = {{14450901, 37021, 49348967}};
        uint32_t state = row.random_state;
        OA_CHECK(run_mobile(order, row.bits, row.unit_stamp, state) == row.result);
        OA_CHECK(state == (row.random_state_written ? row.random_state_after : row.random_state));
        replay.finish();
    }
}

void check_probe_cases() {
    static KingdomsGame expected;
    for (const auto& row : probe_build_footprint_cases) {
        fresh();
        record_hooks();
        world().defs[0].footprint_x = row.defs_foot_x;
        world().defs[0].footprint_z = row.defs_foot_z;
        game->point_x = row.game_point_x;
        game->point_y = row.game_point_y;
        game->order_def = row.game_order_def;
        game->command_flags = row.game_command_flags;
        game->local_seat = row.game_local_seat;
        replay.start(
            row, probe_build_footprint_calls, {game, world().defs}, {"yard", "height", "place"}
        );
        expected = *game;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = probe_build_footprint_changes[row.first_change + i];
            OA_CHECK(change.buffer == probe_build_footprint_game);
            OA_CHECK(change.offset < sizeof expected);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        OA_CHECK(sim_probe_build_footprint(*game, world().defs, 1, world().hooks) == row.result);
        OA_CHECK(std::memcmp(&expected, game, sizeof expected) == 0);
        replay.finish();
    }
}

void check_issue_cases() {
    for (const auto& row : issue_mobile_build_cases) {
        fresh();
        record_hooks();
        auto& w = world();
        w.span.begin = &self();
        w.span.end = &self();
        self().flags = row.unit_flags;
        w.defs[0].trait_flags = row.defs_trait;
        w.defs[0].capability_flags = row.defs_cap;
        w.defs[0].footprint_x = row.defs_foot_x;
        w.defs[0].footprint_z = row.defs_foot_z;
        game->point_x = row.game_point_x;
        game->point_y = row.game_point_y;
        game->order_def = row.game_order_def;
        game->command_flags = row.game_command_flags;
        game->local_seat = row.game_local_seat;
        MobileBuildSource source{};
        source.select_bits = row.source_select_bits;
        replay.start(
            row, issue_mobile_build_calls, {&source, &self(), w.defs, game}, {"named", "issue"}
        );
        replay.issuing = true;
        if (row.call_count)
            replay.points = {{0, 0, 0}};
        OA_CHECK(
            sim_issue_mobile_build(source, row.argument, *game, w.defs, 1, w.env, w.hooks) ==
            static_cast<uint8_t>(row.result)
        );
        replay.finish();
    }
}

void check_byname_case() {
    for (const auto& row : issue_build_by_name_cases) {
        fresh();
        record_hooks();
        self().seat_byte = row.unit_seat;
        game->periodic_seat = row.game_periodic;
        const char name[] = "STONE";
        replay.start(row, issue_build_by_name_calls, {name, &self(), game}, {"chat", "type_id"});
        sim_issue_build_by_name(name, self(), row.amount, *game, world().pieces, world().hooks);
        OA_CHECK(world().built_n == 0);
        replay.finish();
    }
}

void check_piece_edges() {
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    unit.speed_limit = 0x8000;
    def.road_multiplier = 3;
    def.water_multiplier = -1;
    OA_CHECK(sim_vtol_piece_extent(unit, def, 0x800) == 1);
    OA_CHECK(sim_vtol_piece_extent(unit, def, 0x1800) == 1);
    unit.speed_limit = 1;
    OA_CHECK(sim_vtol_piece_extent(unit, def, 0x1000) == -1);
    unit.speed_limit = 7;
    OA_CHECK(sim_vtol_piece_extent(unit, def, 1) == 7);
}

void check_probe_edges() {
    fresh();
    world().defs[0].footprint_x = 0;
    world().defs[0].footprint_z = 0;
    game->point_x = 0x80000;
    game->point_y = 0x80000;
    game->point_z = 99;
    game->command_flags = 0x1ffu;
    world().yard = 1;
    world().place = 0xab;
    OA_CHECK(sim_probe_build_footprint(*game, world().defs, 1, world().hooks) == 1u);
    OA_CHECK(game->drag_x0 == 0x100000);
    OA_CHECK(game->drag_y0 == 0x100000);
    OA_CHECK(game->command_flags == 0x1ffu);
    OA_CHECK(game->drag_z0 == 0x00ab0000);
    OA_CHECK(game->drag_z1 == game->drag_z0);
    OA_CHECK(game->point_z == 99);
    fresh();
    game->command_flags = 0x1ffu;
    world().yard = 0;
    world().height = 5;
    OA_CHECK(sim_probe_build_footprint(*game, world().defs, 1, world().hooks) == 0u);
    OA_CHECK(game->command_flags == 0x17fu);
    OA_CHECK(game->drag_z0 == 0x00050000);
    OA_CHECK(world().place_n == 0);
    OA_CHECK(world().height_n == 1);
}

void check_names() {
    fresh();
    self().seat_byte = 1;
    game->periodic_seat = 0;
    sim_issue_build_by_name("MAKEWEAPON1", self(), 3, *game, world().pieces, world().hooks);
    OA_CHECK(world().chat_n == 0);
    OA_CHECK(world().built_n == 1);
    OA_CHECK(world().built_type == 22u);
    OA_CHECK(world().built_param == 0u);
    OA_CHECK(world().built_amount == 3);
    OA_CHECK(std::strcmp(world().found_name[0], "BUILDWEAPON") == 0);
    fresh();
    sim_issue_build_by_name("MAKEWEAPON2", self(), -1, *game, world().pieces, world().hooks);
    OA_CHECK(std::strcmp(world().chat, "subbuild") == 0);
    OA_CHECK(world().built_n == 0);
    fresh();
    self().seat_byte = 1;
    sim_issue_build_by_name("MAKEWEAPON2", self(), 2, *game, world().pieces, world().hooks);
    OA_CHECK(world().chat_n == 0);
    OA_CHECK(world().built_param == 1u);
    OA_CHECK(world().built_amount == 2);
    fresh();
    sim_issue_build_by_name("MAKEWEAPON3", self(), 1, *game, world().pieces, world().hooks);
    OA_CHECK(world().built_param == 2u);
    fresh();
    sim_issue_build_by_name("MAKEWEAPON", self(), 1, *game, world().pieces, world().hooks);
    OA_CHECK(world().built_n == 0);
    OA_CHECK(world().chat_n == 1);
    fresh();
    world().type = 9;
    sim_issue_build_by_name("STONE", self(), 1, *game, world().pieces, world().hooks);
    OA_CHECK(std::strcmp(world().found_name[0], "BUILDINGBUILD") == 0);
    OA_CHECK(world().built_param == 9u);
    OA_CHECK(world().def_calls == 0);
    fresh();
    self().motion = 1;
    world().defs[0].trait_flags = k_fly;
    world().type = 4;
    sim_issue_build_by_name("STONE", self(), 1, *game, world().pieces, world().hooks);
    OA_CHECK(std::strcmp(world().found_name[0], "VTOL_MobileBuild") == 0);
    fresh();
    self().motion = 1;
    world().type = 4;
    sim_issue_build_by_name("STONE", self(), 1, *game, world().pieces, world().hooks);
    OA_CHECK(std::strcmp(world().found_name[0], "MOBILEBUILD") == 0);
    fresh();
    world().type = 0;
    sim_issue_build_by_name("STONE", self(), 1, *game, world().pieces, world().hooks);
    OA_CHECK(world().built_n == 0);
}

void check_issue_edges() {
    fresh();
    world().span.begin = &self();
    world().span.end = &target();
    self().flags = k_alive | k_can_build;
    target().flags = k_alive | k_can_build;
    world().defs[0].trait_flags = k_builder;
    world().issue_seq[0] = 0;
    world().issue_seq[1] = 1;
    MobileBuildSource source{};
    OA_CHECK(
        sim_issue_mobile_build(source, 42, *game, world().defs, 1, world().env, world().hooks) == 1
    );
    OA_CHECK(world().issue_n == 2);
    OA_CHECK(world().issued.argument == 42);
    OA_CHECK(world().issued.priority == 1);
    OA_CHECK(world().def_calls == 2);
    fresh();
    world().span.begin = &self();
    world().span.end = &self();
    self().flags = k_alive | k_held | k_can_build;
    world().defs[0].trait_flags = k_builder;
    OA_CHECK(
        sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().env, world().hooks) == 0
    );
    OA_CHECK(world().issue_n == 0);
    OA_CHECK(world().def_calls == 0);
    fresh();
    world().span.begin = &self();
    world().span.end = &self();
    self().flags = k_alive | k_can_build;
    world().defs[0].trait_flags = k_builder | k_fly;
    world().defs[0].capability_flags = 0x02000000u;
    world().list_result = 0;
    game->order_def = 0;
    OA_CHECK(
        sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().env, world().hooks) == 0
    );
    OA_CHECK(world().list_n == 1);
    OA_CHECK(world().issue_n == 0);
    fresh();
    world().span.begin = &self();
    world().span.end = &self();
    self().flags = k_alive | k_can_build;
    world().defs[0].trait_flags = k_builder;
    source.select_bits = 0x4u;
    self().node_list = 1;
    world().order_used[1] = 1;
    world().orders[1].kind = 16;
    world().orders[1].extra = k_priority_high;
    world().orders[1].next = 0;
    OA_CHECK(
        sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().env, world().hooks) == 0
    );
    OA_CHECK(world().issue_n == 0);
    OA_CHECK(std::strcmp(world().found_name[0], "MOBILEBUILD") == 0);
    OA_CHECK(std::strcmp(world().found_name[1], "HelpBuild") == 0);
    fresh();
    world().span.begin = &self();
    world().span.end = &self();
    self().flags = k_alive | k_can_build;
    world().defs[0].trait_flags = k_builder | k_fly;
    source.select_bits = 0x8u;
    game->command_flags = 0x100u;
    OA_CHECK(
        sim_issue_mobile_build(source, 7, *game, world().defs, 1, world().env, world().hooks) == 0
    );
    OA_CHECK(world().issued.select_wide == 0);
    OA_CHECK(world().issued.select_bit == 0);
    OA_CHECK(world().issued.priority == k_priority_high);
    OA_CHECK(std::strcmp(world().found_name[0], "VTOL_MOBILEBUILD") == 0);
}

void check_reclaim_follow() {
    fresh();
    use_choice();
    self().flags = k_alive;
    world().defs[0].trait_flags = k_fly;
    world().defs[0].capability_flags = k_reclaim;
    world().found = {1 << 20, 9, 0};
    KingdomsOrder order{};
    order.state = 2;
    order.pos_x = 8;
    order.pos_y = 9;
    order.pos_z = 10;
    const int32_t got =
        sim_order_vtol_reclaim(self(), order, 0, world().env, plot_span(), world().hooks);
    OA_CHECK(got == 3);
    KingdomsOrder* queued = taken();
    OA_CHECK(queued != nullptr);
    if (queued != nullptr) {
        OA_CHECK(queued->kind == 6);
        OA_CHECK(queued->pos_x == world().found.x);
        OA_CHECK(queued->pos_y == world().found.y);
        OA_CHECK(queued->pos_z == world().found.z);
        OA_CHECK(queued->count == 0);
        OA_CHECK(queued->extra == 0);
        OA_CHECK(queued->limit == 0);
    }
    fresh();
    use_choice();
    self().flags = k_alive;
    world().defs[0].trait_flags = k_fly;
    world().defs[0].capability_flags = k_reclaim;
    world().found = {8, 9, 10};
    order = KingdomsOrder{};
    order.state = 2;
    order.pos_x = 8;
    order.pos_y = 9;
    order.pos_z = 10;
    OA_CHECK(
        sim_order_vtol_reclaim(self(), order, 0, world().env, plot_span(), world().hooks) == 8
    );
    OA_CHECK(self().node_list == 0);
    fresh();
    KingdomsOrder opened{};
    opened.state = 1;
    opened.span_a = 10;
    opened.span_b = 4;
    opened.span_c = 0;
    opened.span_d = 20;
    opened.span_e = 6;
    opened.span_f = 30;
    self().pos_x = 5;
    self().pos_z = 40;
    OA_CHECK(
        sim_order_vtol_reclaim(self(), opened, 9, world().env, plot_span(), world().hooks) == 1
    );
    OA_CHECK(world().init_point.x == 10);
    OA_CHECK(world().init_point.y == 5);
    OA_CHECK(world().init_point.z == 30);
    OA_CHECK(world().limit_word == 0x40);
    OA_CHECK(opened.pieces == 0x700u);
}

void check_area_paths() {
    fresh();
    arm();
    KingdomsOrder order{};
    uint32_t state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 5);
    order.target = 1;
    OA_CHECK(run_area(order, 0x28u, 0, state) == 5);
    live_class();
    target().activity = 4;
    OA_CHECK(run_area(order, 0, 0, state) == 5);
    target().activity = 0;
    target().flags = k_held | k_alive | 1u;
    OA_CHECK(run_area(order, 0, 0, state) == 5);
    live_class();
    world().between_value = 0x4000u;
    OA_CHECK(run_area(order, 0, 50, state) == 2);
    OA_CHECK(world().between_a.x == 0);
    OA_CHECK(world().between_b.x == 0x00c00000);
    OA_CHECK(world().limit_word == 0x80);
    OA_CHECK((order.pieces & 0x700u) == 0x700u);
    const uint16_t heading = static_cast<uint16_t>(world().between_value);
    const int32_t sine = -sine_scaled(heading, 0x3200000);
    const int32_t cosine = -cosine_scaled(heading, 0x3200000);
    OA_CHECK(sine != 0);
    OA_CHECK(world().init_point.x == sine);
    OA_CHECK(world().init_point.y == 0);
    OA_CHECK(world().init_point.z == cosine);
    fresh();
    arm();
    live_class();
    order = KingdomsOrder{};
    order.target = 1;
    order.extra = 100;
    order.limit = 1;
    world().within = 1;
    state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 0);
    OA_CHECK(world().within_one == 1);
    OA_CHECK(world().within_five == 5);
    KingdomsOrder* queued = taken();
    OA_CHECK(queued != nullptr);
    if (queued != nullptr) {
        OA_CHECK(queued->kind == 17);
        OA_CHECK(queued->extra == 1);
        OA_CHECK(queued->limit == -4);
        OA_CHECK(queued->span_a == 0);
        OA_CHECK(queued->span_b == 0);
    }
    OA_CHECK((order.marks & 0x08000000u) != 0);
    fresh();
    arm();
    live_class();
    order = KingdomsOrder{};
    order.target = 1;
    order.extra = 100;
    order.limit = 0;
    world().within = 1;
    state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 0);
    queued = taken();
    OA_CHECK(queued != nullptr && queued->extra == -1);
    fresh();
    arm();
    live_class();
    order = KingdomsOrder{};
    order.target = 1;
    order.extra = 3;
    world().within = 1;
    state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 0);
    queued = taken();
    OA_CHECK(queued != nullptr && queued->extra == 0);
}

void check_mobile_paths() {
    fresh();
    self().activity = 8;
    KingdomsOrder order{};
    uint32_t state = 1;
    OA_CHECK(run_mobile(order, 2u, 0, state) == 5);
    OA_CHECK(self().activity == 0);
    OA_CHECK(std::strcmp(world().started, "StopBuilding") == 0);
    fresh();
    arm();
    live_class();
    order.target = 1;
    order.extra = k_priority_high;
    world().defs[0].trait_flags = 0;
    target().flags = 0;
    state = 1;
    OA_CHECK(run_mobile(order, 0, 0, state) == 0);
    OA_CHECK(order.kind == 11);
    OA_CHECK(world().clear_arg == 0);
    OA_CHECK(order.wake_tick == game->sim_tick + 1u);
    OA_CHECK((order.pieces & 1u) == 1u);
    fresh();
    arm();
    live_class();
    order = KingdomsOrder{};
    order.target = 1;
    order.extra = 1;
    self().activity = 8;
    state = 1;
    OA_CHECK(run_mobile(order, 8u, 0, state) == 8);
    OA_CHECK(std::strcmp(world().chatter, "UNITCHATTER_CONSTRUCTIONTERMINATED") == 0);
    OA_CHECK(std::strcmp(world().started, "StopBuilding") == 0);
    fresh();
    arm();
    live_class();
    order = KingdomsOrder{};
    order.target = 1;
    world().defs[0].trait_flags = k_fly;
    world().query_result = 1;
    state = 1;
    OA_CHECK(run_mobile(order, 0, 0, state) == 1);
    OA_CHECK(std::strcmp(world().script_name, "MaybeBuilding") == 0);
    OA_CHECK(world().script_b == 1);
    OA_CHECK(world().flight_n == 1);
    fresh();
    arm();
    live_class();
    order = KingdomsOrder{};
    order.target = 1;
    order.state = 2;
    target().build_remaining = 0.f;
    state = 1;
    OA_CHECK(run_mobile(order, 0, 0, state) == 5);
    OA_CHECK(world().notify_n == 0);
    target().build_remaining = std::bit_cast<float>(uint32_t{0x7fc00000u});
    OA_CHECK(run_mobile(order, 0, 0, state) == 5);
    target().build_remaining = 1.f;
    self().heading = 0;
    world().between_value = 0x10005u;
    OA_CHECK(run_mobile(order, 0, 0, state) == 1);
    OA_CHECK(world().notify_code == 3);
    OA_CHECK(world().turn_n == 1);
    OA_CHECK((self().activity & 8u) != 0);
    fresh();
    arm();
    live_class();
    order = KingdomsOrder{};
    order.target = 1;
    order.state = 5;
    order.pieces = 0x10u;
    target().build_remaining = 1.f;
    world().defs[0].worker_time = 0.f;
    state = 1;
    OA_CHECK(run_mobile(order, 0, 0, state) == 4);
    OA_CHECK(order.pieces == 0x1bu);
    OA_CHECK(order.wake_tick == game->sim_tick + 1u);
    OA_CHECK(order.state == 4);
    OA_CHECK(world().advance_step == 0.f);
    target().build_remaining = std::bit_cast<float>(uint32_t{0x7fc00000u});
    order.state = 5;
    order.pieces = 0x10u;
    const uint32_t wake = order.wake_tick;
    OA_CHECK(run_mobile(order, 0, 0, state) == 5);
    OA_CHECK(order.state == 5);
    OA_CHECK(order.pieces == 0x10u);
    OA_CHECK(order.wake_tick == wake);
}

void check_pinned_edges() {
    fresh();
    arm();
    live_class();
    KingdomsOrder order{};
    order.target = 1;
    uint32_t rng = 1;
    OA_CHECK(run_area(order, 0x08u, 0, rng) == 5);
    OA_CHECK(run_area(order, 0x20u, 0, rng) == 5);
    fresh();
    arm();
    live_class();
    order = KingdomsOrder{};
    order.target = 1;
    world().within = 1;
    for (uint32_t slot = 1; slot < k_slots - 1; ++slot) {
        world().order_used[slot] = 1;
    }
    rng = 1;
    OA_CHECK(run_area(order, 0, 0, rng) == 0);
    OA_CHECK(self().node_list == k_slots - 1);
    OA_CHECK(world().order_used[k_slots - 1] == 1);
    fresh();
    for (uint32_t slot = 1; slot < k_slots; ++slot) {
        world().goal_used[slot] = 1;
    }
    order = KingdomsOrder{};
    order.state = 1;
    order.span_a = 10;
    order.span_d = 20;
    OA_CHECK(
        sim_order_vtol_reclaim(self(), order, 0, world().env, plot_span(), world().hooks) == 1
    );
    OA_CHECK(world().goal_used[0] == 1);
    OA_CHECK(world().init_storage == world().goal_mem);
    fresh();
    arm();
    live_class();
    order = KingdomsOrder{};
    order.target = 1;
    world().within = 1;
    world().zero_name = true;
    rng = 1;
    OA_CHECK(run_area(order, 0, 0, rng) == 7);
    OA_CHECK(world().order_used[1] == 0);
    OA_CHECK(self().node_list == 0);
    fresh();
    arm();
    live_class();
    self().pos_x = 100;
    self().pos_z = 1;
    target().pos_x = 100;
    target().pos_z = 1;
    order = KingdomsOrder{};
    order.target = 1;
    order.state = 1;
    order.extra = 16;
    rng = 1;
    OA_CHECK(run_area(order, 0, 0, rng) == 2);
    OA_CHECK(order.extra == -5);
    OA_CHECK(order.pieces == 0x29u);
    OA_CHECK(order.wake_tick == game->sim_tick + 21u);
    fresh();
    arm();
    live_class();
    constexpr int32_t scatter = 0x200000;
    constexpr uint16_t heading = 0x4000;
    self().heading = heading;
    self().pos_x = 100;
    self().pos_y = 7;
    self().pos_z = 1;
    target().pos_x = 100;
    target().pos_z = 1;
    const int32_t sine = sine_scaled(heading, scatter);
    const int32_t cosine = cosine_scaled(heading, scatter);
    OA_CHECK(sine != self().pos_x);
    OA_CHECK(cosine != self().pos_z);
    std::memset(world().goal_mem, 0xff, sizeof world().goal_mem);
    order = KingdomsOrder{};
    order.target = 1;
    order.state = 1;
    order.count = 4;
    order.extra = 12;
    rng = 1;
    OA_CHECK(run_area(order, 0, 0, rng) == 2);
    OA_CHECK(order.extra == 3);
    OA_CHECK(world().bind_n == 1);
    OA_CHECK(world().init_n == 0);
    const int32_t placed_x =
        static_cast<int32_t>(static_cast<uint32_t>(self().pos_x) - static_cast<uint32_t>(sine));
    const int32_t placed_z =
        static_cast<int32_t>(static_cast<uint32_t>(self().pos_z) - static_cast<uint32_t>(cosine));
    OA_CHECK(world().bind_point.x == placed_x);
    OA_CHECK(world().bind_point.y == self().pos_y);
    OA_CHECK(world().bind_point.z == placed_z);
    const uint8_t* goal = world().goal_mem + goal_slot_bytes;
    OA_CHECK(goal[0x2b] == 0);
    OA_CHECK(goal[0x2c] == 0xff);
    fresh();
    arm();
    live_class();
    target().motion = 1;
    world().defs[0].trait_flags = k_fly;
    order = KingdomsOrder{};
    order.target = 1;
    order.count = 4;
    rng = 4;
    OA_CHECK(run_area(order, 0, 0, rng) == 1);
    OA_CHECK(order.count == 5);
    fresh();
    arm();
    live_class();
    target().motion = 1;
    world().split_defs = true;
    world().defs[0].trait_flags = k_fly;
    world().defs[0].turn_rate = 2;
    world().defs[1].turn_rate = 0;
    order = KingdomsOrder{};
    order.target = 1;
    rng = 12;
    OA_CHECK(run_area(order, 0, 0, rng) == 1);
    OA_CHECK(order.count == 6);
    fresh();
    arm();
    live_class();
    target().motion = 1;
    world().defs[0].trait_flags = k_fly;
    order = KingdomsOrder{};
    order.target = 1;
    order.count = 4;
    rng = 1277;
    OA_CHECK(run_area(order, 0, 0, rng) == 1);
    OA_CHECK(order.extra == 10);
    fresh();
    world().span.begin = &self();
    world().span.end = &self();
    self().flags = k_alive;
    world().defs[0].trait_flags = k_builder;
    MobileBuildSource source{};
    OA_CHECK(
        sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().env, world().hooks) == 0
    );
    OA_CHECK(world().issue_n == 0);
    fresh();
    world().span.begin = &self();
    world().span.end = &self();
    self().flags = k_alive | k_can_build;
    world().defs[0].trait_flags = k_builder;
    source.select_bits = 0x4u;
    self().node_list = 1;
    world().orders[1].kind = 1;
    world().orders[1].extra = k_priority_high;
    world().orders[1].next = 0;
    OA_CHECK(
        sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().env, world().hooks) == 0
    );
    OA_CHECK(world().issue_n == 1);
    fresh();
    world().span.begin = &self();
    world().span.end = &self();
    self().flags = k_alive | k_can_build;
    world().defs[0].trait_flags = k_builder;
    source.select_bits = 0x4u;
    self().node_list = 1;
    world().orders[1].kind = 1;
    world().orders[1].extra = 0;
    world().orders[1].next = 2;
    world().orders[2].kind = 16;
    world().orders[2].extra = k_priority_high;
    world().orders[2].next = 0;
    OA_CHECK(
        sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().env, world().hooks) == 0
    );
    OA_CHECK(world().issue_n == 0);
    fresh();
    arm();
    live_class();
    world().defs[0].trait_flags = k_fly;
    world().query_result = 0;
    order = KingdomsOrder{};
    order.target = 1;
    order.extra = k_priority_high;
    uint32_t state = 1;
    OA_CHECK(run_mobile(order, 0, 0, state) == 0);
    OA_CHECK(order.kind == 11);
    fresh();
    use_choice();
    self().flags = k_alive;
    world().defs[0].trait_flags = k_fly;
    world().defs[0].capability_flags = k_reclaim;
    world().sight[0] = 0;
    world().found = {1 << 20, 9, 0};
    order = KingdomsOrder{};
    order.state = 2;
    order.pos_x = 8;
    order.pos_y = 9;
    order.pos_z = 10;
    OA_CHECK(
        sim_order_vtol_reclaim(self(), order, 0, world().env, plot_span(), world().hooks) == 8
    );
    OA_CHECK(self().node_list == 0);
}

/// Exercise the first, last and wrapping slots with other slots still free.
void check_stores() {
    for (uint32_t capacity : {2u, 7u}) {
        fresh();
        arm();
        live_class();
        world().within = 1;
        world().order_store.capacity = capacity;
        world().order_store.cursor = capacity - 1;
        KingdomsOrder order{};
        order.target = 1;
        uint32_t state = 1;
        OA_CHECK(run_area(order, 0, 0, state) == 0);
        OA_CHECK(world().order_store.cursor == 1);
        OA_CHECK(world().order_used[1] == 1 && self().node_list == 1);
    }
    fresh();
    world().goal_store.slot_count = 1;
    KingdomsOrder order{};
    order.state = 1;
    OA_CHECK(
        sim_order_vtol_reclaim(self(), order, 0, world().env, plot_span(), world().hooks) == 1
    );
    OA_CHECK(world().init_storage == world().goal_mem && world().goal_used[0] == 1);
    fresh();
    world().goal_used[1] = 1;
    OA_CHECK(
        sim_order_vtol_reclaim(self(), order, 0, world().env, plot_span(), world().hooks) == 1
    );
    OA_CHECK(world().goal_store.cursor == 2 && world().goal_used[2] == 1);
}

#ifndef _WIN32
void queue_formation() {
    arm();
    live_class();
    world().within = 1;
    KingdomsOrder order{};
    order.target = 1;
    uint32_t state = 1;
    (void)run_area(order, 0, 0, state);
}

void take_move_goal() {
    KingdomsOrder order{};
    order.state = 1;
    (void)sim_order_vtol_reclaim(self(), order, 0, world().env, plot_span(), world().hooks);
}
#endif

#ifndef _WIN32
void expect_end(const char* expected, void (*call)()) {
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
        _exit(0);
    }
    close(pipe_fds[1]);
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_unset_yard() {
    fresh();
    world().hooks.yard_test = nullptr;
    (void)sim_probe_build_footprint(*game, world().defs, 1, world().hooks);
}

void abort_missing_seat() {
    fresh();
    game->local_seat = 11;
    (void)sim_probe_build_footprint(*game, world().defs, 1, world().hooks);
}

void abort_missing_def() {
    fresh();
    game->order_def = 1;
    (void)sim_probe_build_footprint(*game, world().defs, 1, world().hooks);
}

void abort_null_name() {
    fresh();
    sim_issue_build_by_name(nullptr, self(), 1, *game, world().pieces, world().hooks);
}

void abort_null_span() {
    fresh();
    world().span.begin = nullptr;
    world().span.end = nullptr;
    MobileBuildSource source{};
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().env, world().hooks);
}

void abort_formation() {
    fresh();
    arm();
    live_class();
    world().within = 1;
    world().order_store.capacity = 1;
    KingdomsOrder order{};
    order.target = 1;
    uint32_t state = 1;
    (void)run_area(order, 0, 0, state);
}

void abort_fill() {
    fresh();
    arm();
    live_class();
    world().within = 1;
    world().null_script = true;
    KingdomsOrder order{};
    order.target = 1;
    uint32_t state = 1;
    (void)run_area(order, 0, 0, state);
}

void abort_script() {
    fresh();
    use_choice();
    world().env.choice_hooks = nullptr;
    self().flags = k_alive;
    world().found = {1 << 20, 9, 0};
    KingdomsOrder order{};
    order.state = 2;
    (void)sim_order_vtol_reclaim(self(), order, 0, world().env, plot_span(), world().hooks);
}

void abort_weapon() {
    fresh();
    arm();
    live_class();
    world().null_weapon = true;
    KingdomsOrder order{};
    order.target = 1;
    order.state = 1;
    uint32_t state = 1;
    (void)run_area(order, 0, 0, state);
}

void abort_motion() {
    fresh();
    arm();
    live_class();
    self().motion = 0;
    world().weapon.air_to_air_distance = 100;
    KingdomsOrder order{};
    order.target = 1;
    order.state = 1;
    order.count = 2;
    order.extra = 1;
    uint32_t state = 1;
    (void)run_area(order, 0, 0, state);
}

void abort_step() {
    fresh();
    arm();
    live_class();
    self().stage = 8;
    world().order_store.capacity = 1;
    KingdomsOrder order{};
    order.target = 1;
    uint32_t state = 1;
    (void)run_mobile(order, 0, 0, state);
}

void abort_order_list() {
    fresh();
    arm();
    live_class();
    world().within = 1;
    world().order_store.in_use = nullptr;
    KingdomsOrder order{};
    order.target = 1;
    uint32_t state = 1;
    (void)run_area(order, 0, 0, state);
}

void abort_goal_list() {
    fresh();
    world().goal_store.bytes = nullptr;
    KingdomsOrder order{};
    order.state = 1;
    (void)sim_order_vtol_reclaim(self(), order, 0, world().env, plot_span(), world().hooks);
}

void abort_order_slot() {
    fresh();
    world().span.begin = &self();
    world().span.end = &self();
    self().flags = k_alive | k_can_build;
    world().defs[0].trait_flags = k_builder;
    self().node_list = k_slots;
    MobileBuildSource source{};
    source.select_bits = 0x4u;
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().env, world().hooks);
}

void abort_order_rows() {
    fresh();
    world().span.begin = &self();
    world().span.end = &self();
    self().flags = k_alive | k_can_build;
    world().defs[0].trait_flags = k_builder;
    self().node_list = 1;
    world().order_store.orders = nullptr;
    MobileBuildSource source{};
    source.select_bits = 0x4u;
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().env, world().hooks);
}
#endif

} // namespace

int main() {
    static World storage;
    static KingdomsGame match;
    active = &storage;
    game = &match;
    OA_CHECK(vtol_build_not_implemented.size() == 0u);
    check_extent_cases();
    check_gate_cases();
    check_length_cases();
    check_phase_cases();
    check_corner_cases();
    check_probe_cases();
    check_issue_cases();
    check_mobile_cases();
    check_byname_case();
    check_piece_edges();
    check_probe_edges();
    check_names();
    check_issue_edges();
    check_reclaim_follow();
    check_area_paths();
    check_mobile_paths();
    check_pinned_edges();
    check_stores();
#ifndef _WIN32
    expect_end("not implemented: game\n", [] {
        fresh();
        world().env.game = nullptr;
        queue_formation();
    });
    expect_end("list full: order\n", [] {
        fresh();
        world().env.orders = nullptr;
        queue_formation();
    });
    expect_end("list full: order\n", [] {
        fresh();
        world().order_store.orders = nullptr;
        queue_formation();
    });
    expect_end("list full: order\n", [] {
        fresh();
        world().order_store.capacity = 3;
        world().order_used[1] = world().order_used[2] = 1;
        queue_formation();
    });
    expect_end("list full: goal\n", [] {
        fresh();
        world().goal_store.in_use = nullptr;
        take_move_goal();
    });
    expect_end("list full: goal\n", [] {
        fresh();
        world().goal_store.slot_count = 0;
        take_move_goal();
    });
    expect_end("list full: goal\n", [] {
        fresh();
        world().goal_store.slot_count = 3;
        std::memset(world().goal_used, 1, sizeof world().goal_used);
        take_move_goal();
    });
    expect_end("list full: goal\n", [] {
        fresh();
        world().env.goals = nullptr;
        take_move_goal();
    });
    expect_end("list full: order\n", [] {
        fresh();
        world().order_store.capacity = 0;
        queue_formation();
    });
    expect_end("not implemented: yard_test\n", abort_unset_yard);
    expect_end("missing: seat\n", abort_missing_seat);
    expect_end("missing: unit definition\n", abort_missing_def);
    expect_end("missing: name\n", abort_null_name);
    expect_end("missing: unit\n", abort_null_span);
    expect_end("list full: order\n", abort_formation);
    expect_end("not implemented: script_at\n", abort_fill);
    expect_end("not implemented: choice_hooks\n", abort_script);
    expect_end("missing: weapon\n", abort_weapon);
    expect_end("missing: motion\n", abort_motion);
    expect_end("list full: order\n", abort_step);
    expect_end("list full: order\n", abort_order_list);
    expect_end("list full: goal\n", abort_goal_list);
    expect_end("missing: order\n", abort_order_slot);
    expect_end("missing: order\n", abort_order_rows);
#endif
    return oa::test::check_exit_status();
}
