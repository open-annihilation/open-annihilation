// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL reclaim, mobile build, the piece extent, and the build footprint.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#endif

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

using oa::base::game_math::cosine_scaled;
using oa::base::game_math::random_bounded;
using oa::base::game_math::sine_scaled;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::orders::FillWords;
using oa::kingdoms::sim::orders::IssueCall;
using oa::kingdoms::sim::orders::MobileBuildSource;
using oa::kingdoms::sim::orders::ParkCall;
using oa::kingdoms::sim::orders::VtolBuildHooks;
using oa::kingdoms::sim::orders::VtolBuildOrder;
using oa::kingdoms::sim::orders::VtolUnitSpan;
using oa::kingdoms::sim::orders::VtolVec3;
using oa::kingdoms::sim::orders::sim_issue_build_by_name;
using oa::kingdoms::sim::orders::sim_issue_mobile_build;
using oa::kingdoms::sim::orders::sim_order_vtol_mobile_build;
using oa::kingdoms::sim::orders::sim_order_vtol_reclaim;
using oa::kingdoms::sim::orders::sim_order_vtol_reclaim_area;
using oa::kingdoms::sim::orders::sim_probe_build_footprint;
using oa::kingdoms::sim::orders::sim_vtol_piece_extent;
using oa::kingdoms::sim::orders::vtol_build_not_implemented;

namespace {

struct World {
    VtolBuildHooks hooks{};
    KingdomsUnitDef defs[2]{};
    KingdomsUnit units[4]{};
    KingdomsWeapon weapon{};
    VtolBuildOrder chain[4]{};
    VtolBuildOrder order_mem{};
    int goal_tag = 0;
    int motion_calls = 0;
    int def_calls = 0;
    uint16_t motion = 0;
    bool null_def = false;
    bool null_weapon = false;
    bool null_unit = false;
    bool null_order = false;
    bool null_alloc = false;
    bool null_fill = false;
    bool null_script = false;
    bool null_add = false;
    bool split_defs = false;
    int order_n = 0;
    int alloc_n = 0;
    uint32_t alloc_bytes = 0;
    int fill_n = 0;
    uint8_t fill_kind = 1;
    FillWords filled{};
    bool fill_point_set = false;
    VtolVec3 fill_point{};
    int queue_n = 0;
    bool queued_null = false;
    VtolBuildOrder* queued = nullptr;
    int discard_n = 0;
    int free_n = 0;
    int init_n = 0;
    VtolVec3 init_point{};
    void* init_storage = nullptr;
    int limit_n = 0;
    void* limit_goal = nullptr;
    uint16_t limit_word = 0;
    int heading_n = 0;
    void* heading_goal = nullptr;
    uint16_t heading_word = 0;
    int bind_n = 0;
    VtolVec3 bind_point{};
    VtolVec3 bind_zero{1, 1, 1};
    int aim_n = 0;
    void* aim_goal = nullptr;
    uint16_t aim_word = 0;
    int attach_n = 0;
    void* attached = nullptr;
    int order_state_n = 0;
    int32_t order_state_arg = -1;
    int retarget_n = 0;
    uint8_t retarget_index = 0;
    int clear_n = 0;
    int32_t clear_arg = -1;
    int query_n = 0;
    int32_t query_result = 1;
    int notify_n = 0;
    int32_t notify_code = -1;
    int activity_n = 0;
    int32_t activity_a = -1;
    int32_t activity_b = -1;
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
    int plot_n = 0;
    int32_t plot_answer[2]{1, 2};
    int pick_n = 0;
    int32_t pick_code = -1;
    VtolVec3 pick_point{};
    uint8_t script_byte = 1;
    int between_n = 0;
    uint32_t between_value = 0;
    VtolVec3 between_a{};
    VtolVec3 between_b{};
    int within_n = 0;
    int32_t within = 0;
    int32_t within_one = -1;
    int32_t within_five = -1;
    int release_n = 0;
    int add_n = 0;
    VtolVec3 add_base{};
    VtolVec3 add_delta{};
    int find_n = 0;
    const char* found_name[6]{};
    int adjust_n = 0;
    uint8_t adjust_index = 0;
    uint32_t adjust_id = 0;
    int32_t adjust_amount = 0;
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
    KingdomsPlayer* yard_seat = nullptr;
    uint32_t yard_packed = 0;
    const KingdomsUnitDef* yard_def = nullptr;
    int place_n = 0;
    uint8_t place = 0;
    int height_n = 0;
    uint8_t height = 0;
    int lookup_n = 0;
    VtolUnitSpan span{};
    KingdomsPlayer* span_seat = nullptr;
};

World* active = nullptr;
KingdomsGame* game = nullptr;

World& world() {
    return *active;
}

uint32_t take(uint32_t& state, uint32_t bound) {
    return random_bounded(state, bound);
}

uint32_t seed_where(uint32_t bound, uint32_t want) {
    for (uint32_t seed = 1; seed < 200000; ++seed) {
        uint32_t state = seed;
        if (take(state, bound) == want)
            return seed;
    }
    return 1;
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
    return 0;
}

uint16_t on_motion(void*, const KingdomsUnit&) {
    world().motion_calls += 1;
    return world().motion;
}

KingdomsUnit* on_unit(void*, uint32_t ref) {
    world().lookup_n += 1;
    if (ref == 0 || world().null_unit)
        return nullptr;
    return &world().units[1];
}

VtolBuildOrder* on_order(void*, uint32_t ref) {
    world().order_n += 1;
    if (world().null_order || ref == 0 || ref > 4)
        return nullptr;
    return &world().chain[ref - 1];
}

VtolUnitSpan on_span(void*, const KingdomsPlayer& seat) {
    world().span_seat = const_cast<KingdomsPlayer*>(&seat);
    return world().span;
}

uint8_t on_find(void*, const char* name) {
    World& w = world();
    if (w.find_n < 6)
        w.found_name[w.find_n] = name;
    w.find_n += 1;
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
    return 1;
}

void on_adjust(void*, uint8_t index, KingdomsUnit&, uint32_t id, int32_t amount) {
    World& w = world();
    w.adjust_n += 1;
    w.adjust_index = index;
    w.adjust_id = id;
    w.adjust_amount = amount;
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

void* on_alloc(void*, uint32_t bytes) {
    World& w = world();
    w.alloc_n += 1;
    w.alloc_bytes = bytes;
    if (w.null_alloc)
        return nullptr;
    return &w.order_mem;
}

VtolBuildOrder* on_fill(void*, VtolBuildOrder& storage, const FillWords& words) {
    World& w = world();
    w.fill_n += 1;
    w.filled = words;
    w.fill_point_set = words.point != nullptr;
    if (words.point != nullptr)
        w.fill_point = *words.point;
    if (w.null_fill)
        return nullptr;
    storage.kind = w.fill_kind;
    return &storage;
}

void on_queue(void*, KingdomsUnit&, VtolBuildOrder* order) {
    World& w = world();
    w.queue_n += 1;
    w.queued = order;
    w.queued_null = order == nullptr;
}

void on_discard(void*, VtolBuildOrder&) {
    world().discard_n += 1;
}

void on_free(void*, VtolBuildOrder*) {
    world().free_n += 1;
}

void* on_init(void*, void* storage, VtolBuildOrder&, const VtolVec3& point) {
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
    w.heading_goal = goal;
    w.heading_word = heading;
}

void* on_bind(void*, void*, VtolBuildOrder&, const VtolVec3& point, const VtolVec3& zero) {
    World& w = world();
    w.bind_n += 1;
    w.bind_point = point;
    w.bind_zero = zero;
    return &w.goal_tag;
}

void on_aim(void*, void* goal, uint16_t heading) {
    World& w = world();
    w.aim_n += 1;
    w.aim_goal = goal;
    w.aim_word = heading;
}

void on_attach(void*, VtolBuildOrder&, void* goal) {
    World& w = world();
    w.attach_n += 1;
    w.attached = goal;
}

void on_state(void*, VtolBuildOrder&, int32_t state) {
    World& w = world();
    w.order_state_n += 1;
    w.order_state_arg = state;
}

void on_retarget(void*, VtolBuildOrder&, uint8_t index) {
    world().retarget_n += 1;
    world().retarget_index = index;
}

void on_clear(void*, VtolBuildOrder& order, int32_t value) {
    world().clear_n += 1;
    world().clear_arg = value;
    order.target = 0;
    order.gap = 0;
}

int32_t on_query(void*, KingdomsUnit&, KingdomsUnit&) {
    world().query_n += 1;
    return world().query_result;
}

void on_notify(void*, KingdomsUnit&, int32_t code) {
    world().notify_n += 1;
    world().notify_code = code;
}

void on_activity(void*, KingdomsUnit&, int32_t first, int32_t second) {
    World& w = world();
    w.activity_n += 1;
    w.activity_a = first;
    w.activity_b = second;
}

void on_turn(void*, KingdomsUnit&, VtolBuildOrder&, uint32_t delta) {
    world().turn_n += 1;
    world().turn_delta = delta;
}

void on_flight(void*, KingdomsUnit&, VtolBuildOrder&, int32_t first, int32_t second) {
    World& w = world();
    w.flight_n += 1;
    w.flight_a = first;
    w.flight_b = second;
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
    out = world().found;
    world().search_n += 1;
    return world().search_result;
}

int32_t on_plot(void*, const VtolVec3&) {
    World& w = world();
    const int32_t answer = w.plot_answer[w.plot_n < 2 ? w.plot_n : 0];
    w.plot_n += 1;
    return answer;
}

const uint8_t*
on_pick(void*, uint8_t*, int32_t code, KingdomsUnit&, int32_t, const VtolVec3& point, int32_t) {
    World& w = world();
    w.pick_n += 1;
    w.pick_code = code;
    w.pick_point = point;
    if (w.null_script)
        return nullptr;
    return &w.script_byte;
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

const VtolVec3* on_add(void*, VtolVec3& out, const VtolVec3& base, const VtolVec3& delta) {
    World& w = world();
    w.add_n += 1;
    w.add_base = base;
    w.add_delta = delta;
    if (w.null_add)
        return nullptr;
    out.x = base.x + delta.x;
    out.y = base.y + delta.y;
    out.z = base.z + delta.z;
    return &out;
}

void bind(World& w) {
    w.hooks.context = &w;
    w.hooks.unit_definition = on_def;
    w.hooks.slot_weapon = on_weapon;
    w.hooks.weapon_slot = on_slot;
    w.hooks.motion_word = on_motion;
    w.hooks.unit_from_ref = on_unit;
    w.hooks.order_from_ref = on_order;
    w.hooks.seat_units = on_span;
    w.hooks.find_named_index = on_find;
    w.hooks.adjust_piece_count = on_adjust;
    w.hooks.issue_mobile = on_issue;
    w.hooks.build_list_has = on_list;
    w.hooks.type_id = on_type;
    w.hooks.post_chat = on_chat;
    w.hooks.place_byte = on_place;
    w.hooks.yard_test = on_yard;
    w.hooks.footprint_height = on_height;
    w.hooks.allocate = on_alloc;
    w.hooks.fill_order = on_fill;
    w.hooks.queue_order = on_queue;
    w.hooks.discard_order = on_discard;
    w.hooks.free_order = on_free;
    w.hooks.init_goal = on_init;
    w.hooks.set_goal_limit = on_limit;
    w.hooks.set_goal_heading = on_goal_heading;
    w.hooks.bind_area_goal = on_bind;
    w.hooks.aim_goal = on_aim;
    w.hooks.attach_goal = on_attach;
    w.hooks.set_order_state = on_state;
    w.hooks.retarget = on_retarget;
    w.hooks.clear_subject = on_clear;
    w.hooks.begin_query = on_query;
    w.hooks.notify_unit = on_notify;
    w.hooks.set_activity = on_activity;
    w.hooks.turn_toward = on_turn;
    w.hooks.begin_flight = on_flight;
    w.hooks.run_script = on_script;
    w.hooks.advance_build = on_advance;
    w.hooks.step_script = on_step;
    w.hooks.queue_park = on_park;
    w.hooks.chatter = on_chatter;
    w.hooks.search_area = on_search;
    w.hooks.plot_cell = on_plot;
    w.hooks.pick_script = on_pick;
    w.hooks.heading_between = on_between;
    w.hooks.within_span = on_within;
    w.hooks.release_follow = on_release;
    w.hooks.add_offset = on_add;
}

void fresh() {
    *active = World{};
    bind(*active);
    active->fill_kind = 1;
    active->script_byte = 1;
    active->query_result = 1;
    active->search_result = 1;
    active->list_result = 1;
    active->type = 1;
    active->plot_answer[0] = 1;
    active->plot_answer[1] = 2;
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
}

KingdomsUnit& self() {
    return world().units[0];
}

KingdomsUnit& target() {
    return world().units[1];
}

void arm() {
    self().flags = 0x08000000u;
    self().motion = 1;
}

void live_class() {
    target().flags = 0x01000001u;
}

int32_t run_area(VtolBuildOrder& order, uint32_t bits, int32_t stamp, uint32_t& state) {
    return sim_order_vtol_reclaim_area(self(), order, bits, stamp, *game, state, world().hooks);
}

int32_t run_mobile(VtolBuildOrder& order, uint32_t bits, int32_t stamp, uint32_t& state) {
    return sim_order_vtol_mobile_build(self(), order, bits, stamp, *game, state, world().hooks);
}

void check_piece() {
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
    def.road_multiplier = 3;
    def.water_multiplier = 9;
    OA_CHECK(sim_vtol_piece_extent(unit, def, 1) == 7);
    unit.speed_limit = 4;
    OA_CHECK(sim_vtol_piece_extent(unit, def, 0) == 4);
}

void check_probe() {
    fresh();
    world().defs[0].footprint_x = 0;
    world().defs[0].footprint_z = 0;
    game->point_x = 0x80000;
    game->point_y = 0x80000;
    game->command_flags = 0x1ffu;
    world().yard = 1;
    world().place = 0xab;
    const uint32_t accept = sim_probe_build_footprint(*game, world().defs, 1, world().hooks);
    OA_CHECK(accept == 1u);
    OA_CHECK(game->drag_x0 == 0x100000);
    OA_CHECK(game->drag_y0 == 0x100000);
    OA_CHECK(game->drag_x1 == 0x100000);
    OA_CHECK(game->drag_y1 == 0x100000);
    OA_CHECK(game->command_flags == 0x1ffu);
    OA_CHECK(game->drag_z0 == 0x00ab0000);
    OA_CHECK(game->drag_z1 == 0x00ab0000);
    OA_CHECK(world().place_n == 1);
    OA_CHECK(world().height_n == 0);
    OA_CHECK(game->point_z == 99);

    fresh();
    game->point_x = 0x80000;
    game->point_y = 0;
    game->command_flags = 0x1ffu;
    world().yard = 0;
    world().height = 0x05;
    OA_CHECK(sim_probe_build_footprint(*game, world().defs, 1, world().hooks) == 0u);
    OA_CHECK(game->command_flags == 0x17fu);
    OA_CHECK(game->drag_z0 == 0x00050000);
    OA_CHECK(world().place_n == 0);
    OA_CHECK(world().height_n == 1);

    fresh();
    game->command_flags = 0x180u;
    world().yard = 0;
    OA_CHECK(sim_probe_build_footprint(*game, world().defs, 1, world().hooks) == 0u);
    OA_CHECK(game->command_flags == 0x100u);

    fresh();
    game->command_flags = 0x180u;
    world().yard = 3;
    OA_CHECK(sim_probe_build_footprint(*game, world().defs, 1, world().hooks) == 1u);
    OA_CHECK(game->command_flags == 0x180u);

    fresh();
    game->point_x = 0x7ffff;
    game->point_y = 0x7ffff;
    OA_CHECK(sim_probe_build_footprint(*game, world().defs, 1, world().hooks) == 0u);
    OA_CHECK(game->drag_x0 == 0);
    OA_CHECK(game->drag_y0 == 0);

    fresh();
    world().defs[0].footprint_x = 1;
    world().defs[0].footprint_z = 1;
    game->point_x = 0x100000;
    game->point_y = 0x100000;
    OA_CHECK(sim_probe_build_footprint(*game, world().defs, 2, world().hooks) == 0u);
    OA_CHECK(game->drag_x0 == 0x100000);
    OA_CHECK(game->drag_x1 == 0x200000);
    OA_CHECK(game->drag_y0 == 0x100000);
    OA_CHECK(game->drag_y1 == 0x200000);

    fresh();
    world().defs[0].footprint_x = -1;
    world().defs[0].footprint_z = -1;
    game->point_x = 0;
    game->point_y = 0;
    (void)sim_probe_build_footprint(*game, world().defs, 1, world().hooks);
    OA_CHECK(game->drag_x0 == 0x100000);
    OA_CHECK(game->drag_x1 == 0);
    OA_CHECK(game->drag_y0 == 0x100000);
    OA_CHECK(game->drag_y1 == 0);

    fresh();
    world().defs[0].footprint_x = 0;
    world().defs[1].footprint_x = 1;
    world().defs[1].footprint_z = 1;
    game->order_def = 1;
    game->point_x = 0x80000;
    game->point_y = 0x80000;
    game->local_seat = 1;
    (void)sim_probe_build_footprint(*game, world().defs, 2, world().hooks);
    OA_CHECK(game->drag_x0 == 0);
    OA_CHECK(game->drag_x1 == 0x100000);
    OA_CHECK(world().yard_def == &world().defs[1]);
    OA_CHECK(world().yard_seat == &game->players[1]);
    OA_CHECK(game->drag_z0 == game->drag_z1);
}

void check_names() {
    fresh();
    self().seat_byte = 2;
    game->periodic_seat = 3;
    game->local_seat = 2;
    sim_issue_build_by_name("MAKEWEAPON2", self(), 1, *game, world().hooks);
    OA_CHECK(world().chat_n == 0);
    OA_CHECK(world().adjust_n == 1);
    OA_CHECK(world().adjust_index == 22);
    OA_CHECK(world().adjust_id == 1u);

    fresh();
    self().seat_byte = 3;
    game->periodic_seat = 3;
    sim_issue_build_by_name("xxMAKEWEAPON2yy", self(), 1, *game, world().hooks);
    OA_CHECK(world().chat_n == 1);
    OA_CHECK(std::strcmp(world().chat, "addbuild") == 0);
    OA_CHECK(world().chat_a == 7);
    OA_CHECK(world().chat_b == 0);
    OA_CHECK(world().chat_c == 0x7f);
    OA_CHECK(world().adjust_n == 1);
    OA_CHECK(world().adjust_index == 22);
    OA_CHECK(world().adjust_id == 1u);
    OA_CHECK(std::strcmp(world().found_name[0], "BUILDWEAPON") == 0);

    fresh();
    self().seat_byte = 3;
    game->periodic_seat = 3;
    sim_issue_build_by_name("MAKEWEAPON2", self(), 0, *game, world().hooks);
    OA_CHECK(std::strcmp(world().chat, "subbuild") == 0);
    fresh();
    self().seat_byte = 3;
    game->periodic_seat = 3;
    sim_issue_build_by_name("MAKEWEAPON2", self(), -1, *game, world().hooks);
    OA_CHECK(std::strcmp(world().chat, "subbuild") == 0);

    fresh();
    self().seat_byte = 1;
    game->periodic_seat = 1;
    sim_issue_build_by_name("MAKEWEAPON", self(), 4, *game, world().hooks);
    OA_CHECK(world().adjust_n == 0);
    OA_CHECK(world().chat_n == 1);

    fresh();
    self().seat_byte = 1;
    game->periodic_seat = 1;
    sim_issue_build_by_name("MAKEWEAPON1MAKEWEAPON2", self(), 4, *game, world().hooks);
    OA_CHECK(world().adjust_id == 0u);
    fresh();
    self().seat_byte = 1;
    game->periodic_seat = 1;
    sim_issue_build_by_name("MAKEWEAPON3", self(), 4, *game, world().hooks);
    OA_CHECK(world().adjust_id == 2u);

    fresh();
    self().motion = 0;
    world().defs[0].trait_flags = 0x800u;
    world().type = 9;
    sim_issue_build_by_name("Yard", self(), 4, *game, world().hooks);
    OA_CHECK(std::strcmp(world().found_name[0], "BUILDINGBUILD") == 0);
    OA_CHECK(world().adjust_id == 9u);
    OA_CHECK(world().def_calls == 0);

    fresh();
    self().motion = 1;
    world().defs[0].trait_flags = 0x800u;
    world().type = 9;
    sim_issue_build_by_name("Yard", self(), 4, *game, world().hooks);
    OA_CHECK(std::strcmp(world().found_name[0], "VTOL_MobileBuild") == 0);

    fresh();
    self().motion = 1;
    world().defs[0].trait_flags = 0;
    sim_issue_build_by_name("Yard", self(), 4, *game, world().hooks);
    OA_CHECK(std::strcmp(world().found_name[0], "MOBILEBUILD") == 0);

    fresh();
    self().motion = 1;
    world().type = 0;
    sim_issue_build_by_name("Yard", self(), 4, *game, world().hooks);
    OA_CHECK(world().adjust_n == 0);
}

void builder(KingdomsUnit& unit) {
    unit.flags = 0x01000010u;
    world().defs[0].trait_flags = 0x100u;
}

void check_issue() {
    fresh();
    builder(self());
    builder(target());
    world().span.begin = &self();
    world().span.end = &target();
    MobileBuildSource source{};
    source.select_bits = 0;
    game->drag_z0 = 0x00ab0000;
    game->point_x = 0x80000;
    game->point_y = 0x80000;
    OA_CHECK(sim_issue_mobile_build(source, 42, *game, world().defs, 1, world().hooks) == 0);
    OA_CHECK(world().issue_n == 2);
    OA_CHECK(world().issued_pos.y == 0x00ab0000);
    OA_CHECK(world().issued_pos.x == 0x100000);
    OA_CHECK(world().issued.argument == 42);
    OA_CHECK(world().issued.priority == 1);
    OA_CHECK(world().issued.one == 1);
    OA_CHECK(world().issued.zero == 0);
    OA_CHECK(std::strcmp(world().found_name[0], "MOBILEBUILD") == 0);
    OA_CHECK(world().def_calls == 2);

    fresh();
    self().flags = 0;
    world().span.begin = &self();
    world().span.end = &self();
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().def_calls == 0);
    OA_CHECK(world().issue_n == 0);

    fresh();
    self().flags = 0x01000001u;
    world().span.begin = &self();
    world().span.end = &self();
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().def_calls == 0);

    fresh();
    self().flags = 0x01001010u;
    world().span.begin = &self();
    world().span.end = &self();
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().def_calls == 0);

    fresh();
    self().flags = 0x01000010u;
    world().defs[0].trait_flags = 0;
    world().span.begin = &self();
    world().span.end = &self();
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().def_calls == 1);
    OA_CHECK(world().issue_n == 0);
    OA_CHECK(world().list_n == 0);

    fresh();
    builder(self());
    world().defs[0].capability_flags = 0x02000000u;
    world().list_result = 0;
    world().span.begin = &self();
    world().span.end = &self();
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().list_n == 1);
    OA_CHECK(world().issue_n == 0);

    fresh();
    builder(self());
    world().span.begin = &self();
    world().span.end = &self();
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().list_n == 0);
    OA_CHECK(world().issue_n == 1);

    fresh();
    builder(self());
    self().node_list = 1;
    world().chain[0].kind = 12;
    world().chain[0].wait = 0x98967f;
    world().span.begin = &self();
    world().span.end = &self();
    source.select_bits = 0x4;
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().order_n == 1);
    OA_CHECK(world().issue_n == 1);

    fresh();
    builder(self());
    self().node_list = 1;
    world().chain[0].kind = 12;
    world().chain[0].wait = 0x989680;
    world().span.begin = &self();
    world().span.end = &self();
    source.select_bits = 0x4;
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().issue_n == 0);

    fresh();
    builder(self());
    self().node_list = 1;
    world().chain[0].kind = 99;
    world().chain[0].wait = 0x989680;
    world().span.begin = &self();
    world().span.end = &self();
    source.select_bits = 0x4;
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().issue_n == 1);

    fresh();
    builder(self());
    self().node_list = 0;
    world().span.begin = &self();
    world().span.end = &self();
    source.select_bits = 0x4;
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().order_n == 0);
    OA_CHECK(world().issue_n == 1);

    fresh();
    builder(self());
    self().node_list = 1;
    world().span.begin = &self();
    world().span.end = &self();
    source.select_bits = 0x8;
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().order_n == 0);
    OA_CHECK(world().issued.select_wide == 1);
    OA_CHECK(world().issued.select_bit == 1);

    fresh();
    builder(self());
    self().node_list = 1;
    world().span.begin = &self();
    world().span.end = &self();
    source.select_bits = 0x1;
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().order_n == 0);
    OA_CHECK(world().issued.select_wide == 0);

    fresh();
    builder(self());
    self().node_list = 1;
    world().span.begin = &self();
    world().span.end = &self();
    source.select_bits = 0x8;
    game->command_flags = 0x100u;
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().order_n == 0);
    OA_CHECK(world().issued.select_wide == 0);
    OA_CHECK(world().issued.select_bit == 0);
    OA_CHECK(world().issued.priority == 0x989680);

    fresh();
    builder(self());
    world().span.begin = &self();
    world().span.end = &self();
    source.select_bits = 0;
    game->command_flags = 1u;
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().issued.priority == 1);

    fresh();
    builder(self());
    builder(target());
    world().span.begin = &self();
    world().span.end = &target();
    world().issue_seq[0] = 5;
    world().issue_seq[1] = 0;
    source.select_bits = 0;
    OA_CHECK(sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks) == 1);

    fresh();
    world().defs[0].trait_flags = 0x900u;
    self().flags = 0x01000010u;
    self().node_list = 1;
    world().chain[0].kind = 15;
    world().chain[0].wait = 0x989680;
    world().span.begin = &self();
    world().span.end = &self();
    source.select_bits = 0x4;
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().issue_n == 0);
    OA_CHECK(std::strcmp(world().found_name[0], "VTOL_MobileBuild") == 0);
    OA_CHECK(std::strcmp(world().found_name[1], "VTOL_HelpBuild") == 0);

    fresh();
    world().defs[0].trait_flags = 0x900u;
    self().flags = 0x01000010u;
    world().span.begin = &self();
    world().span.end = &self();
    source.select_bits = 0;
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().issue_n == 1);
    OA_CHECK(world().issued.index == 13);
    OA_CHECK(std::strcmp(world().found_name[0], "VTOL_MOBILEBUILD") == 0);

    fresh();
    builder(self());
    self().node_list = 1;
    world().chain[0].kind = 16;
    world().chain[0].wait = 0x989680;
    world().span.begin = &self();
    world().span.end = &self();
    source.select_bits = 0x4;
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
    OA_CHECK(world().issue_n == 0);
    OA_CHECK(std::strcmp(world().found_name[0], "MOBILEBUILD") == 0);
    OA_CHECK(std::strcmp(world().found_name[1], "HelpBuild") == 0);

    fresh();
    world().span.begin = &target();
    world().span.end = &self();
    OA_CHECK(sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks) == 0);
    OA_CHECK(world().issue_n == 0);
}

void ready_reclaim(VtolBuildOrder& order) {
    self().motion = 1;
    world().defs[0].trait_flags = 0x800u;
    world().defs[0].capability_flags = 0x800u;
    order.target = 0;
    order.state = 0;
    order.corner0_x = 1;
    order.corner0_z = 1;
    order.corner1_x = 2;
    order.corner1_z = 2;
}

void check_reclaim() {
    fresh();
    OA_CHECK(sizeof(world().filled.word) / sizeof(world().filled.word[0]) == 12u);
    VtolBuildOrder order{};
    ready_reclaim(order);
    order.target = 4;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0xffffffffu, world().hooks) == 7);
    OA_CHECK(world().flight_n == 0);

    fresh();
    ready_reclaim(order);
    self().motion = 0;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0xffffffffu, world().hooks) == 7);
    fresh();
    ready_reclaim(order);
    world().defs[0].trait_flags = 0;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 7);
    fresh();
    ready_reclaim(order);
    world().defs[0].capability_flags = 0;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 7);
    fresh();
    ready_reclaim(order);
    order.corner0_x = 0;
    order.corner0_y = 0;
    order.corner0_z = 0;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 7);
    fresh();
    ready_reclaim(order);
    order.corner1_x = 0;
    order.corner1_y = 0;
    order.corner1_z = 0;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 7);
    fresh();
    ready_reclaim(order);
    order.corner0_x = 5;
    order.corner1_x = 1;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 7);
    fresh();
    ready_reclaim(order);
    order.corner0_z = 5;
    order.corner1_z = 1;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 7);

    fresh();
    ready_reclaim(order);
    order.corner0_y = 0;
    order.corner0_z = 0;
    order.corner0_x = 1;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 1);

    fresh();
    ready_reclaim(order);
    order.corner0_x = 1;
    order.corner1_x = 2;
    order.corner0_z = 4;
    order.corner1_z = 4;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 1);

    fresh();
    ready_reclaim(order);
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0xffffffffu, world().hooks) == 1);
    OA_CHECK(world().flight_n == 1);
    OA_CHECK(world().flight_a == 0);
    OA_CHECK(world().flight_b == 0);

    fresh();
    order = VtolBuildOrder{};
    order.state = 1;
    order.corner0_x = 10;
    order.corner1_x = 30;
    order.corner0_z = 10;
    order.corner1_z = 30;
    order.corner0_y = 0x7fffffff;
    order.corner1_y = 1;
    order.pieces = 0x80000000u;
    self().pos_x = 5;
    self().pos_z = 40;
    self().pos_y = 7;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 9, world().hooks) == 1);
    OA_CHECK(world().init_point.x == 10);
    OA_CHECK(world().init_point.z == 30);
    OA_CHECK(world().init_point.y == static_cast<int32_t>(0xc0000000u));
    OA_CHECK(world().alloc_bytes == 0x36u);
    OA_CHECK(world().limit_word == 0x40);
    OA_CHECK(world().limit_goal == &world().goal_tag);
    OA_CHECK(order.pieces == 0x700u);
    OA_CHECK(world().attach_n == 1);

    fresh();
    order.state = 1;
    world().null_alloc = true;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 1);
    OA_CHECK(world().init_n == 0);
    OA_CHECK(world().limit_n == 1);
    OA_CHECK(world().limit_goal == nullptr);
    OA_CHECK(world().attach_n == 1);

    fresh();
    order = VtolBuildOrder{};
    order.state = 2;
    world().search_result = 0;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 5);
    fresh();
    order.state = 2;
    world().found = {8, 9, 10};
    world().plot_answer[0] = 4;
    world().plot_answer[1] = 4;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 8);
    fresh();
    order.state = 2;
    order.pos_x = 1;
    world().found = {8, 9, 10};
    world().plot_answer[0] = 4;
    world().plot_answer[1] = 5;
    world().script_byte = 0;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 8);
    OA_CHECK(order.pos_x == 8);
    OA_CHECK(world().pick_code == 0xc);
    OA_CHECK(world().pick_point.x == 8);
    OA_CHECK(world().queue_n == 0);

    fresh();
    order.state = 2;
    world().found = {8, 9, 10};
    world().script_byte = 6;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 3);
    OA_CHECK(world().alloc_bytes == 0x72u);
    OA_CHECK(world().filled.word[0] == 6u);
    OA_CHECK(world().filled.word[1] == 0u);
    OA_CHECK(world().filled.word[2] == 0u);
    OA_CHECK(world().filled.word[3] == 0u);
    OA_CHECK(world().fill_point_set);
    OA_CHECK(world().fill_point.x == 8);
    OA_CHECK(world().fill_point.y == 9);
    OA_CHECK(world().fill_point.z == 10);
    OA_CHECK(world().queue_n == 1);
    OA_CHECK(world().queued != nullptr);

    fresh();
    order.state = 2;
    world().found = {8, 9, 10};
    world().null_alloc = true;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 3);
    OA_CHECK(world().queued_null);
    OA_CHECK(world().fill_n == 0);

    fresh();
    order.state = 2;
    world().found = {8, 9, 10};
    world().null_fill = true;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 3);
    OA_CHECK(world().queued_null);

    fresh();
    order.state = 9;
    OA_CHECK(sim_order_vtol_reclaim(self(), order, 0, world().hooks) == 7);
}

VtolBuildOrder opened_area() {
    VtolBuildOrder order{};
    order.target = 1;
    order.state = 9;
    live_class();
    arm();
    return order;
}

void check_area_gates() {
    fresh();
    VtolBuildOrder order = opened_area();
    self().flags = 0;
    uint32_t state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 7);

    fresh();
    order = opened_area();
    order.target = 0;
    OA_CHECK(run_area(order, 0, 0, state) == 5);
    fresh();
    order = opened_area();
    OA_CHECK(run_area(order, 0x28u, 0, state) == 5);
    fresh();
    order = opened_area();
    target().activity = 4;
    OA_CHECK(run_area(order, 0, 0, state) == 5);
    fresh();
    order = opened_area();
    target().flags = 0x01000000u;
    OA_CHECK(run_area(order, 0, 0, state) == 5);
    fresh();
    order = opened_area();
    target().flags = 1u;
    OA_CHECK(run_area(order, 0, 0, state) == 5);
    fresh();
    order = opened_area();
    target().flags = 0x01001001u;
    OA_CHECK(run_area(order, 0, 0, state) == 5);

    fresh();
    order = opened_area();
    target().activity = 1;
    OA_CHECK(run_area(order, 1u, 0, state) == 7);
    OA_CHECK(world().within_one == 1);
    OA_CHECK(world().within_five == 5);

    fresh();
    order = opened_area();
    self().pos_x = 0;
    self().pos_y = 42;
    self().pos_z = 0;
    order.pieces = 1;
    OA_CHECK(run_area(order, 0, 50, state) == 2);
    OA_CHECK(world().between_a.x == 0);
    OA_CHECK(world().between_b.x == 0x00c00000);
    OA_CHECK(world().between_b.y == 42);
    OA_CHECK(world().between_b.z == 0x00c00000);
    OA_CHECK(world().add_base.x == 0);
    OA_CHECK(world().add_base.y == 42);
    const int32_t sine = sine_scaled(0, 0x3200000);
    const int32_t cosine = cosine_scaled(0, 0x3200000);
    OA_CHECK(world().add_delta.x == -sine);
    OA_CHECK(world().add_delta.y == 0);
    OA_CHECK(world().add_delta.z == -cosine);
    OA_CHECK(world().limit_word == 0x80);
    OA_CHECK(world().alloc_bytes == 0x36u);
    OA_CHECK(order.pieces == 0x701u);
    OA_CHECK(world().init_point.x == -sine);
    OA_CHECK(world().init_point.y == 42);

    fresh();
    order = opened_area();
    self().pos_x = 0x7fffffff;
    self().pos_z = 0x7fffffff;
    game->screen_div_x = 0;
    game->screen_div_y = 0;
    OA_CHECK(run_area(order, 0, 50, state) == 2);
    OA_CHECK(world().between_b.x == static_cast<int32_t>(0xff400000u));
    OA_CHECK(world().between_b.z == static_cast<int32_t>(0xff400000u));

    fresh();
    order = opened_area();
    world().null_alloc = true;
    OA_CHECK(run_area(order, 0, 50, state) == 2);
    OA_CHECK(world().init_n == 0);
    OA_CHECK(world().limit_goal == nullptr);
    OA_CHECK(world().attach_n == 1);
}

void check_formation() {
    fresh();
    VtolBuildOrder order = opened_area();
    order.wait = 10;
    order.extra = 0;
    world().within = 1;
    uint32_t state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 0);
    OA_CHECK(order.marks == 0x08000000u);
    OA_CHECK(world().alloc_bytes == 0x72u);
    OA_CHECK(world().filled.word[0] == 17u);
    OA_CHECK(world().filled.word[4] == 0u);
    OA_CHECK(static_cast<intptr_t>(world().filled.word[5]) == -4);
    OA_CHECK(std::strcmp(world().found_name[0], "VTOL_Move_Formation") == 0);

    fresh();
    order = opened_area();
    order.wait = 0x64;
    order.extra = 0;
    world().within = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 0);
    OA_CHECK(static_cast<intptr_t>(world().filled.word[4]) == -1);

    fresh();
    order = opened_area();
    order.wait = 0x64;
    order.extra = 7;
    world().within = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 0);
    OA_CHECK(static_cast<intptr_t>(world().filled.word[4]) == 1);

    fresh();
    order = opened_area();
    order.wait = 0x63;
    order.extra = 7;
    world().within = 1;
    run_area(order, 0, 0, state);
    OA_CHECK(world().filled.word[4] == 0u);

    fresh();
    order = opened_area();
    world().within = 1;
    world().fill_kind = 0;
    OA_CHECK(run_area(order, 0, 0, state) == 7);
    OA_CHECK(world().discard_n == 1);
    OA_CHECK(world().free_n == 1);
    OA_CHECK(world().queue_n == 0);

    uint32_t release_seed = 1;
    for (uint32_t seed = 1; seed < 200000; ++seed) {
        uint32_t kept = seed;
        uint32_t moved = seed;
        if (take(kept, 2) == 0 && take(moved, 3) != 0) {
            release_seed = seed;
            break;
        }
    }
    fresh();
    order = opened_area();
    order.marks = 0x08000000u;
    order.next = 0;
    world().within = 1;
    state = release_seed;
    OA_CHECK(run_area(order, 0, 0, state) == 8);
    OA_CHECK(world().release_n == 1);

    fresh();
    order = opened_area();
    order.marks = 0x08000000u;
    order.next = 1;
    world().chain[0].marks = 0x01000000u;
    world().within = 1;
    state = release_seed;
    OA_CHECK(run_area(order, 0, 0, state) == 8);
    OA_CHECK(world().release_n == 0);

    fresh();
    order = opened_area();
    order.marks = 0x08000000u;
    order.next = 1;
    world().chain[0].marks = 1u;
    world().within = 1;
    state = release_seed;
    OA_CHECK(run_area(order, 0, 0, state) == 8);
    OA_CHECK(world().release_n == 1);

    fresh();
    order = opened_area();
    order.marks = 0x08000000u;
    order.next = 1;
    world().chain[0].marks = 0x01000001u;
    world().within = 1;
    state = release_seed;
    OA_CHECK(run_area(order, 0, 0, state) == 8);
    OA_CHECK(world().release_n == 0);

    fresh();
    order = opened_area();
    order.marks = 1u;
    world().within = 1;
    state = release_seed;
    OA_CHECK(run_area(order, 0, 0, state) == 0);
    OA_CHECK(world().release_n == 0);
    OA_CHECK(world().fill_n == 1);

    uint32_t clear_seed = 1;
    for (uint32_t seed = 1; seed < 200000; ++seed) {
        uint32_t kept = seed;
        uint32_t moved = seed;
        if (take(kept, 0x19) == 0 && take(moved, 0x1a) != 0) {
            clear_seed = seed;
            break;
        }
    }
    fresh();
    order = opened_area();
    order.marks = 0x08000001u;
    order.state = 9;
    world().within = 0;
    state = clear_seed;
    OA_CHECK(run_area(order, 0, 0, state) == 7);
    OA_CHECK(order.marks == 1u);
}

int32_t predict_wait(uint32_t& state, bool subtract) {
    int32_t wait = static_cast<int32_t>(
        take(state, 0x1e) + take(state, 0x1e) + take(state, 0xf) + take(state, 0xf) + 5
    );
    if (subtract)
        wait -= static_cast<int32_t>(take(state, 0x1e) + take(state, 0xf));
    if (wait < 10)
        wait = static_cast<int32_t>(take(state, 0xa) + 3);
    return wait;
}

void check_phase_choice() {
    fresh();
    VtolBuildOrder order = opened_area();
    order.state = 0;
    order.phase = 0;
    world().split_defs = true;
    world().defs[0].max_velocity = 5;
    world().defs[1].max_velocity = 3;
    world().defs[0].trait_flags = 0x800u;
    world().motion = 0;
    target().motion = 1;
    uint32_t state = 1;
    uint32_t preview = 1;
    const uint32_t coin = take(preview, 2);
    const int32_t phase = static_cast<int32_t>(take(preview, coin == 0 ? 6 : 3) + 1);
    const int32_t wait = predict_wait(preview, false);
    OA_CHECK(run_area(order, 0, 0, state) == 1);
    OA_CHECK(order.phase == phase);
    OA_CHECK(order.wait == wait);

    fresh();
    order = opened_area();
    order.state = 0;
    world().split_defs = true;
    world().defs[0].max_velocity = 0x10000;
    world().defs[1].max_velocity = 32768;
    world().defs[0].trait_flags = 0x800u;
    target().motion = 1;
    world().motion = 0;
    state = 1;
    preview = 1;
    const uint32_t fast = take(preview, 5);
    const int32_t fast_phase = static_cast<int32_t>(take(preview, fast == 0 ? 6 : 3) + 1);
    const int32_t fast_wait = predict_wait(preview, false);
    OA_CHECK(run_area(order, 0, 0, state) == 1);
    OA_CHECK(order.phase == fast_phase);
    OA_CHECK(order.wait == fast_wait);

    fresh();
    order = opened_area();
    order.state = 0;
    world().split_defs = true;
    self().motion = 1;
    world().motion = 0x800;
    world().defs[0].max_velocity = 1;
    world().defs[0].road_multiplier = 65536;
    world().defs[0].turn_rate = 2;
    world().defs[0].trait_flags = 0x800u;
    world().defs[1].max_velocity = 0;
    world().defs[1].turn_rate = 0;
    target().motion = 1;
    uint32_t roll_seed = 1;
    for (; roll_seed < 100000; ++roll_seed) {
        uint32_t sample = roll_seed;
        const uint32_t first = take(sample, 6) + 1;
        if (first % 3 == 1 && take(sample, 6) + 1 != first)
            break;
    }
    state = roll_seed;
    preview = roll_seed;
    int32_t turned = static_cast<int32_t>(take(preview, 6) + 1);
    if (turned % 3 == 1)
        turned = static_cast<int32_t>(take(preview, 6) + 1);
    const int32_t turned_wait = predict_wait(preview, false);
    OA_CHECK(run_area(order, 0, 0, state) == 1);
    OA_CHECK(order.phase == turned);
    OA_CHECK(order.wait == turned_wait);

    fresh();
    order = opened_area();
    order.state = 0;
    order.phase = 0;
    world().split_defs = true;
    world().defs[0].max_velocity = 0x10000;
    world().defs[1].max_velocity = 0xcccc;
    world().defs[0].turn_rate = 0xffff;
    world().defs[1].turn_rate = 0;
    world().defs[0].trait_flags = 0x800u;
    target().motion = 1;
    world().motion = 0;
    state = 1;
    preview = 1;
    int32_t edge = static_cast<int32_t>(take(preview, 6) + 1);
    if (edge % 3 == 1)
        edge = static_cast<int32_t>(take(preview, 6) + 1);
    const int32_t edge_wait = predict_wait(preview, false);
    OA_CHECK(run_area(order, 0, 0, state) == 1);
    OA_CHECK(order.phase == edge);
    OA_CHECK(order.wait == edge_wait);

    fresh();
    order = opened_area();
    order.state = 0;
    order.phase = 0;
    world().split_defs = true;
    world().defs[0].max_velocity = 0;
    world().defs[1].max_velocity = 0;
    world().defs[0].road_multiplier = 65536;
    world().defs[1].road_multiplier = 0;
    world().defs[0].turn_rate = 2;
    world().defs[1].turn_rate = 0;
    world().defs[0].trait_flags = 0x800u;
    target().motion = 1;
    world().motion = 0x800;
    state = 1;
    preview = 1;
    int32_t rated = static_cast<int32_t>(take(preview, 6) + 1);
    if (rated % 3 == 1)
        rated = static_cast<int32_t>(take(preview, 6) + 1);
    const int32_t rated_wait = predict_wait(preview, false);
    OA_CHECK(run_area(order, 0, 0, state) == 1);
    OA_CHECK(order.phase == rated);
    OA_CHECK(order.wait == rated_wait);

    uint32_t floor_seed = 1;
    for (uint32_t seed = 1; seed < 400000; ++seed) {
        uint32_t sample = seed;
        if (take(sample, 4) != 0)
            (void)take(sample, 3);
        const int32_t raw = static_cast<int32_t>(
            take(sample, 0x1e) + take(sample, 0x1e) + take(sample, 0xf) + take(sample, 0xf) + 5
        );
        if (raw == 10 && take(sample, 0xa) + 3 != 10) {
            floor_seed = seed;
            break;
        }
    }
    fresh();
    order = opened_area();
    order.state = 0;
    order.phase = 5;
    world().defs[0].trait_flags = 0x800u;
    target().motion = 1;
    world().motion = 0;
    state = floor_seed;
    preview = floor_seed;
    int32_t held = 5;
    if (take(preview, 4) != 0)
        held = static_cast<int32_t>(take(preview, 3) + 1);
    const int32_t held_wait = predict_wait(preview, false);
    OA_CHECK(run_area(order, 0, 0, state) == 1);
    OA_CHECK(order.phase == held);
    OA_CHECK(order.wait == held_wait);

    uint32_t small_seed = 1;
    for (uint32_t seed = 1; seed < 400000; ++seed) {
        uint32_t sample = seed;
        if (take(sample, 4) != 0)
            (void)take(sample, 3);
        const int32_t raw = static_cast<int32_t>(
            take(sample, 0x1e) + take(sample, 0x1e) + take(sample, 0xf) + take(sample, 0xf) + 5
        );
        if (raw < 10) {
            uint32_t moved = sample;
            const uint32_t now = take(sample, 0xa) + 3;
            const uint32_t next = take(moved, 0xb) + 3;
            if (now != next) {
                small_seed = seed;
                break;
            }
        }
    }
    fresh();
    order = opened_area();
    order.state = 0;
    order.phase = 5;
    world().defs[0].trait_flags = 0x800u;
    target().motion = 1;
    world().motion = 0;
    state = small_seed;
    preview = small_seed;
    int32_t bumped = 5;
    if (take(preview, 4) != 0)
        bumped = static_cast<int32_t>(take(preview, 3) + 1);
    const int32_t bumped_wait = predict_wait(preview, false);
    OA_CHECK(run_area(order, 0, 0, state) == 1);
    OA_CHECK(order.phase == bumped);
    OA_CHECK(order.wait == bumped_wait);

    uint32_t fast_seed = 1;
    for (uint32_t seed = 1; seed < 200000; ++seed) {
        uint32_t bound5 = seed;
        uint32_t bound6 = seed;
        if (take(bound5, 5) == 0 && take(bound6, 6) != 0) {
            fast_seed = seed;
            break;
        }
    }
    fresh();
    order = opened_area();
    order.state = 0;
    order.phase = 0;
    world().split_defs = true;
    world().defs[0].max_velocity = 0x10000;
    world().defs[1].max_velocity = 32768;
    world().defs[0].trait_flags = 0x800u;
    target().motion = 1;
    world().motion = 0;
    state = fast_seed;
    preview = fast_seed;
    OA_CHECK(take(preview, 5) == 0u);
    const int32_t wide_phase = static_cast<int32_t>(take(preview, 6) + 1);
    const int32_t wide_wait = predict_wait(preview, false);
    OA_CHECK(run_area(order, 0, 0, state) == 1);
    OA_CHECK(order.phase == wide_phase);
    OA_CHECK(order.wait == wide_wait);

    uint32_t narrow_seed = 1;
    for (uint32_t seed = 1; seed < 200000; ++seed) {
        uint32_t sample = seed;
        if (take(sample, 5) == 0)
            continue;
        uint32_t other = sample;
        if (take(sample, 3) != take(other, 4)) {
            narrow_seed = seed;
            break;
        }
    }
    fresh();
    order = opened_area();
    order.state = 0;
    order.phase = 0;
    world().split_defs = true;
    world().defs[0].max_velocity = 0x10000;
    world().defs[1].max_velocity = 32768;
    world().defs[0].trait_flags = 0x800u;
    target().motion = 1;
    world().motion = 0;
    state = narrow_seed;
    preview = narrow_seed;
    OA_CHECK(take(preview, 5) != 0u);
    const int32_t narrow_phase = static_cast<int32_t>(take(preview, 3) + 1);
    const int32_t narrow_wait = predict_wait(preview, false);
    OA_CHECK(run_area(order, 0, 0, state) == 1);
    OA_CHECK(order.phase == narrow_phase);
    OA_CHECK(order.wait == narrow_wait);

    uint32_t mod_seed = 1;
    for (uint32_t seed = 1; seed < 200000; ++seed) {
        uint32_t sample = seed;
        const int32_t opened = static_cast<int32_t>(take(sample, 6) + 1);
        if (opened % 3 == 1 && opened % 4 != 1) {
            mod_seed = seed;
            break;
        }
    }
    fresh();
    order = opened_area();
    order.state = 0;
    order.phase = 0;
    world().split_defs = true;
    world().defs[0].max_velocity = 1;
    world().defs[0].road_multiplier = 65536;
    world().defs[0].turn_rate = 2;
    world().defs[0].trait_flags = 0x800u;
    world().defs[1].max_velocity = 0;
    world().defs[1].turn_rate = 0;
    world().motion = 0x800;
    target().motion = 1;
    state = mod_seed;
    preview = mod_seed;
    int32_t mod_phase = static_cast<int32_t>(take(preview, 6) + 1);
    if (mod_phase % 3 == 1)
        mod_phase = static_cast<int32_t>(take(preview, 6) + 1);
    const int32_t mod_wait = predict_wait(preview, false);
    OA_CHECK(run_area(order, 0, 0, state) == 1);
    OA_CHECK(order.phase == mod_phase);
    OA_CHECK(order.wait == mod_wait);
}

void check_hover() {
    fresh();
    VtolBuildOrder order = opened_area();
    order.state = 1;
    order.phase = 2;
    order.wait = 1;
    self().speed_limit = 0x10000;
    self().pos_x = 1000;
    self().pos_y = 7;
    self().pos_z = 2000;
    self().heading = 0x3000;
    world().defs[0].max_velocity = 0;
    world().motion = 1;
    world().weapon.air_to_air_distance = 100;
    uint32_t state = 1;
    uint32_t preview = 1;
    take(preview, 0xf);
    take(preview, 0xf);
    const uint32_t roll = take(preview, 0x5555);
    const auto mixed = static_cast<uint16_t>(self().heading - static_cast<uint16_t>(roll));
    const auto heading = static_cast<uint16_t>(mixed - static_cast<uint16_t>(0x2000));
    const int32_t scale = static_cast<int32_t>((1u * 25u) << 18);
    const int32_t magnitude = static_cast<int32_t>((static_cast<int64_t>(0x10000) * scale) >> 16);
    OA_CHECK(run_area(order, 0, 0, state) == 2);
    OA_CHECK(world().motion_calls == 1);
    OA_CHECK(world().def_calls == 0);
    OA_CHECK(world().init_point.x == 1000 - sine_scaled(heading, magnitude));
    OA_CHECK(world().init_point.y == 7);
    OA_CHECK(world().init_point.z == 2000 - cosine_scaled(heading, magnitude));
    OA_CHECK(world().limit_word == 0x10);
    OA_CHECK(world().alloc_bytes == 0x36u);
    OA_CHECK(order.pieces == 0x28u);
    OA_CHECK(order.wait == 0);
    OA_CHECK(world().order_state_arg == 1);

    fresh();
    order = opened_area();
    order.state = 1;
    order.phase = 2;
    order.wait = 1;
    self().speed_limit = 0x8000;
    world().motion = 0x800;
    world().defs[0].road_multiplier = 3;
    world().defs[0].max_velocity = 99;
    world().weapon.air_to_air_distance = 100;
    state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 2);
    OA_CHECK(world().def_calls == 1);
    OA_CHECK(world().motion_calls == 1);
    const int32_t extent = static_cast<int32_t>((static_cast<int64_t>(3) * 0x8000) >> 16);
    const int32_t scaled = static_cast<int32_t>((static_cast<int64_t>(extent) * scale) >> 16);
    preview = 1;
    take(preview, 0xf);
    take(preview, 0xf);
    const uint32_t back = take(preview, 0x5555);
    const auto back_word = static_cast<uint16_t>(
        static_cast<uint16_t>(self().heading - static_cast<uint16_t>(back)) -
        static_cast<uint16_t>(0x2000)
    );
    OA_CHECK(world().init_point.x == self().pos_x - sine_scaled(back_word, scaled));

    fresh();
    order = opened_area();
    order.state = 1;
    order.phase = 1;
    order.wait = 1;
    self().speed_limit = 0x8000;
    world().motion = 0x1000;
    world().defs[0].water_multiplier = -1;
    world().weapon.air_to_air_distance = 100;
    state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 2);
    OA_CHECK(world().motion_calls == 1);
    OA_CHECK(
        world().init_point.x ==
        self().pos_x -
            sine_scaled(
                static_cast<uint16_t>(
                    take((preview = 1, take(preview, 0xf), take(preview, 0xf), preview), 0x4000) +
                    static_cast<uint16_t>(self().heading - 0x2000)
                ),
                static_cast<int32_t>((static_cast<int64_t>(-1) * scale) >> 16)
            )
    );

    fresh();
    order = opened_area();
    order.state = 1;
    order.phase = 4;
    order.wait = 1;
    self().heading = 0x1000;
    self().pos_x = 30;
    self().pos_z = 40;
    world().weapon.air_to_air_distance = 100;
    state = 1;
    preview = 1;
    take(preview, 0xf);
    const uint32_t wide = take(preview, 0x4000);
    const auto aim = static_cast<uint16_t>(wide + static_cast<uint16_t>(0x1000 - 0x2000));
    OA_CHECK(run_area(order, 0, 0, state) == 2);
    OA_CHECK(world().alloc_bytes == 0x2cu);
    OA_CHECK(world().aim_word == aim);
    OA_CHECK(world().bind_point.x == 30 - sine_scaled(0x1000, 0x200000));
    OA_CHECK(world().bind_point.z == 40 - cosine_scaled(0x1000, 0x200000));
    OA_CHECK(world().bind_zero.x == 0);
    OA_CHECK(world().bind_zero.y == 0);
    OA_CHECK(world().bind_zero.z == 0);
    OA_CHECK(order.pieces == 0x28u);
    OA_CHECK(world().limit_n == 0);

    fresh();
    order = opened_area();
    order.state = 1;
    order.phase = 5;
    order.wait = 1;
    self().heading = 0;
    world().weapon.air_to_air_distance = 100;
    state = 1;
    preview = 1;
    take(preview, 0xf);
    const uint32_t narrow = take(preview, 0x5555);
    const auto backed = static_cast<uint16_t>(
        static_cast<uint16_t>(static_cast<uint16_t>(0) - static_cast<uint16_t>(narrow)) -
        static_cast<uint16_t>(0x2000)
    );
    OA_CHECK(run_area(order, 0, 0, state) == 2);
    OA_CHECK(world().aim_word == backed);

    fresh();
    order = opened_area();
    order.state = 1;
    order.phase = 4;
    order.wait = 1;
    world().weapon.air_to_air_distance = 100;
    world().null_alloc = true;
    state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 2);
    OA_CHECK(world().bind_n == 0);
    OA_CHECK(world().aim_n == 1);
    OA_CHECK(world().aim_goal == nullptr);
    OA_CHECK(world().attach_n == 1);

    fresh();
    order = opened_area();
    order.state = 1;
    order.wait = 0;
    self().pos_x = target().pos_x;
    self().pos_z = target().pos_z;
    world().weapon.air_to_air_distance = 100;
    state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 0);

    uint32_t zero_roll = 1;
    for (uint32_t seed = 1; seed < 200000; ++seed) {
        uint32_t kept = seed;
        uint32_t moved = seed;
        if (take(kept, 2) == 0 && take(moved, 3) != 0) {
            zero_roll = seed;
            break;
        }
    }
    fresh();
    order = opened_area();
    order.state = 1;
    order.wait = 0;
    world().weapon.air_to_air_distance = 100;
    state = zero_roll;
    OA_CHECK(run_area(order, 0, 0, state) == 5);

    fresh();
    order = opened_area();
    order.state = 1;
    order.wait = 1;
    self().pos_x = 3 << 16;
    self().pos_z = 4 << 16;
    world().weapon.air_to_air_distance = 3;
    state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 2);

    fresh();
    order = opened_area();
    order.state = 1;
    self().pos_x = 3 << 16;
    self().pos_z = 4 << 16;
    world().weapon.air_to_air_distance = 1;
    state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 5);

    // Three draws of bound 5 from seed 5 sum to 4, just past a range of 1.
    fresh();
    order = opened_area();
    order.state = 1;
    order.phase = 0;
    order.wait = 1;
    self().pos_x = 3 << 16;
    self().pos_z = 4 << 16;
    world().weapon.air_to_air_distance = 1;
    state = 5;
    OA_CHECK(run_area(order, 0, 0, state) == 5);

    fresh();
    order = opened_area();
    order.state = 1;
    order.phase = 3;
    order.wait = 1;
    self().speed_limit = 0x10000;
    self().pos_x = 1000;
    self().pos_y = 7;
    self().pos_z = 2000;
    self().heading = 0x3000;
    world().weapon.air_to_air_distance = 100;
    state = 1;
    preview = 1;
    take(preview, 0xf);
    take(preview, 0xf);
    const auto forward = static_cast<uint16_t>(
        static_cast<uint16_t>(take(preview, 0x5555) + self().heading) +
        static_cast<uint16_t>(0x2000)
    );
    const int32_t hover_scale = static_cast<int32_t>((1u * 25u) << 18);
    const int32_t forward_magnitude =
        static_cast<int32_t>((static_cast<int64_t>(0x10000) * hover_scale) >> 16);
    OA_CHECK(run_area(order, 0, 0, state) == 2);
    OA_CHECK(world().init_point.x == 1000 - sine_scaled(forward, forward_magnitude));

    fresh();
    order = opened_area();
    order.state = 1;
    order.phase = 3;
    order.wait = 16;
    world().weapon.air_to_air_distance = 100;
    state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 2);
    OA_CHECK(world().order_state_arg == 21);

    fresh();
    order = opened_area();
    order.state = 1;
    order.phase = 6;
    order.wait = 12;
    world().weapon.air_to_air_distance = 100;
    state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 2);
    OA_CHECK(world().order_state_arg == 9);

    fresh();
    order = opened_area();
    order.state = 1;
    order.phase = 6;
    order.wait = 3;
    world().weapon.air_to_air_distance = 100;
    state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 2);
    OA_CHECK(world().order_state_arg == 3);

    fresh();
    order = opened_area();
    order.state = 1;
    order.phase = 0;
    order.wait = 1;
    self().pos_x = 0x20000;
    target().pos_x = 0;
    self().pos_z = 0;
    target().pos_z = 0;
    world().weapon.air_to_air_distance = 0;
    world().defs[0].air_to_air_distance = 0;
    state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 5);

    fresh();
    order = opened_area();
    order.state = 1;
    order.phase = 0;
    order.wait = 1;
    self().pos_x = 0x7fffffff;
    target().pos_x = 0;
    self().pos_z = 0;
    target().pos_z = 0;
    world().weapon.air_to_air_distance = 0;
    world().defs[0].air_to_air_distance = 0;
    state = 1;
    OA_CHECK(run_area(order, 0, 0, state) == 5);

    fresh();
    order = opened_area();
    order.state = 1;
    order.phase = 0;
    order.wait = 1;
    self().pos_x = 3 << 16;
    self().pos_z = 4 << 16;
    world().weapon.air_to_air_distance = 1;
    world().defs[0].air_to_air_distance = 100;
    state = 5;
    OA_CHECK(run_area(order, 0, 0, state) == 5);

    fresh();
    order = opened_area();
    order.state = 1;
    order.wait = 0;
    self().pos_x = static_cast<int32_t>(0x80000000u);
    self().pos_z = static_cast<int32_t>(0x80000000u);
    world().weapon.air_to_air_distance = 1;
    state = 1;
    uint32_t once = 1;
    const uint32_t rolled = take(once, 2);
    const int32_t expect = rolled == 0 ? 5 : 0;
    OA_CHECK(run_area(order, 0, 0, state) == expect);
    OA_CHECK(state == once);
}

void check_mobile() {
    fresh();
    VtolBuildOrder order{};
    order.target = 1;
    uint32_t state = 1;
    OA_CHECK(run_mobile(order, 2u, 0, state) == 5);
    OA_CHECK(world().activity_a == 8);
    OA_CHECK(world().activity_b == 0);
    OA_CHECK(world().lookup_n == 0);

    fresh();
    order.target = 0;
    order.wait = 0x989680;
    OA_CHECK(run_mobile(order, 1u, 0, state) == 0);
    OA_CHECK(world().chatter_n == 0);
    OA_CHECK(world().retarget_n == 1);

    fresh();
    order.target = 0;
    order.wait = 0x98967f;
    OA_CHECK(run_mobile(order, 0, 0, state) == 8);
    OA_CHECK(std::strcmp(world().chatter, "UNITCHATTER_CONSTRUCTIONTERMINATED") == 0);
    OA_CHECK(world().activity_n == 1);

    fresh();
    order.target = 0;
    order.wait = 0x989680;
    order.target = 0;
    order.subject = 5;
    order.gap = 6;
    OA_CHECK(run_mobile(order, 0, 0, state) == 0);
    OA_CHECK(world().retarget_index == 11);
    OA_CHECK(std::strcmp(world().found_name[0], "VTOL_MobileBuild") == 0);
    OA_CHECK(world().clear_arg == 0);
    OA_CHECK(order.target == 0);
    OA_CHECK(order.gap == 0);
    OA_CHECK(order.subject == 5u);
    OA_CHECK(world().order_state_arg == 1);

    fresh();
    order.target = 1;
    order.wait = 1;
    target().flags = 0;
    world().defs[0].trait_flags = 0;
    OA_CHECK(run_mobile(order, 0, 0, state) == 8);
    OA_CHECK(world().lookup_n == 1);

    fresh();
    order.target = 1;
    order.wait = 1;
    target().flags = 0;
    world().defs[0].trait_flags = 0x01000000u;
    self().pos_y = 1;
    OA_CHECK(run_mobile(order, 8u, 0, state) == 8);
    OA_CHECK(world().lookup_n == 0);

    fresh();
    order.target = 1;
    live_class();
    world().defs[0].trait_flags = 0x800u;
    self().motion = 1;
    self().stage = 7;
    order.state = 0;
    world().query_result = 1;
    OA_CHECK(run_mobile(order, 0, 0, state) == 1);
    OA_CHECK(std::strcmp(world().script_name, "MaybeBuilding") == 0);
    OA_CHECK(world().script_a == 0);
    OA_CHECK(world().script_b == 1);
    OA_CHECK(world().flight_a == 0);
    OA_CHECK(world().flight_b == 0);

    fresh();
    order.target = 1;
    live_class();
    world().defs[0].trait_flags = 0x800u;
    self().motion = 1;
    self().stage = -1;
    order.state = 0;
    order.wait = 1;
    world().query_result = 0;
    OA_CHECK(run_mobile(order, 0, 0, state) == 8);
    OA_CHECK(world().script_n == 0);

    fresh();
    order.target = 1;
    live_class();
    world().defs[0].trait_flags = 0x800u;
    self().motion = 1;
    order.state = 0;
    order.wait = 0x989680;
    world().query_result = 0;
    OA_CHECK(run_mobile(order, 0, 0, state) == 0);
    OA_CHECK(world().retarget_n == 1);

    fresh();
    order.target = 1;
    live_class();
    order.state = 1;
    order.extra = 9;
    order.pieces = 1;
    target().pos_x = 3;
    target().pos_y = 4;
    target().pos_z = 5;
    world().defs[0].build_distance = 6;
    OA_CHECK(run_mobile(order, 0, 0, state) == 1);
    OA_CHECK(order.extra == 0);
    OA_CHECK(world().init_point.x == 3);
    OA_CHECK(world().init_point.y == 4);
    OA_CHECK(world().init_point.z == 5);
    OA_CHECK(world().limit_word == 12);
    OA_CHECK(order.pieces == 0x700u);

    fresh();
    order.target = 1;
    live_class();
    order.state = 2;
    target().build_remaining = 0.0f;
    OA_CHECK(run_mobile(order, 0, 0, state) == 5);
    target().build_remaining = -0.0f;
    OA_CHECK(run_mobile(order, 0, 0, state) == 5);
    target().build_remaining = 1e-20f;
    world().between_value = 0x12345678u;
    self().heading = 0x10;
    OA_CHECK(run_mobile(order, 1u, 0, state) == 1);
    OA_CHECK(world().notify_code == 3);
    OA_CHECK(world().turn_delta == 0x12345668u);
    OA_CHECK(world().activity_b == 1);
    OA_CHECK(run_mobile(order, 0x200u, 0, state) == 8);

    fresh();
    order.target = 1;
    live_class();
    order.state = 3;
    target().pos_x = 100;
    target().pos_y = 8;
    target().pos_z = 200;
    self().pos_x = 0;
    self().pos_z = 0;
    world().defs[0].build_distance = 4;
    world().between_value = 0x1000;
    state = 1;
    uint32_t preview = 1;
    uint32_t heading = 0x1000;
    heading = static_cast<uint32_t>(
        static_cast<int32_t>(heading) - static_cast<int32_t>(take(preview, 0x2492))
    );
    heading = static_cast<uint32_t>(
        static_cast<int32_t>(heading) + static_cast<int32_t>(take(preview, 0x2492))
    );
    const uint32_t first = take(preview, 8);
    uint32_t magnitude = (first << 16) - first;
    magnitude += take(preview, 8);
    magnitude += 4;
    magnitude <<= 16;
    const auto word = static_cast<uint16_t>(heading);
    OA_CHECK(run_mobile(order, 0, 0, state) == 4);
    OA_CHECK(order.state == 5);
    OA_CHECK(world().heading_word == word);
    OA_CHECK(world().init_point.x == 100 + sine_scaled(word, static_cast<int32_t>(magnitude)));
    OA_CHECK(world().init_point.y == 8);
    OA_CHECK(world().init_point.z == 200 + cosine_scaled(word, static_cast<int32_t>(magnitude)));

    fresh();
    order.target = 1;
    live_class();
    order.state = 3;
    world().null_alloc = true;
    state = 1;
    OA_CHECK(run_mobile(order, 0, 0, state) == 4);
    OA_CHECK(world().heading_n == 1);
    OA_CHECK(world().heading_goal == nullptr);

    fresh();
    order.target = 1;
    live_class();
    order.state = 4;
    self().flags = 0x0100000cu;
    state = 1;
    OA_CHECK(run_mobile(order, 0, 0, state) == 1);
    OA_CHECK(order.state == 4);
    state = seed_where(0x32, 0);
    OA_CHECK(run_mobile(order, 0, 0, state) == 4);
    OA_CHECK(order.state == 3);
    fresh();
    order.target = 1;
    live_class();
    order.state = 4;
    self().flags = 1u;
    state = 1;
    OA_CHECK(run_mobile(order, 0, 0, state) == 4);
    OA_CHECK(order.state == 3);

    fresh();
    order.target = 1;
    live_class();
    order.state = 5;
    order.pieces = 0x10;
    order.wait = 1;
    target().build_remaining = 2.0f;
    const float worker = std::bit_cast<float>(uint32_t{0x3fd693a4u});
    world().defs[0].worker_time = worker;
    world().advance_result = 1;
    state = 1;
    OA_CHECK(run_mobile(order, 0, 0, state) == 4);
    const float expect = static_cast<float>(
        static_cast<double>(worker) * std::bit_cast<double>(uint64_t{0x3fa11110f46efd39ull})
    );
    OA_CHECK(std::bit_cast<uint32_t>(world().advance_step) == std::bit_cast<uint32_t>(expect));
    OA_CHECK(world().step_n == 2);
    OA_CHECK(world().step_unit[0] == &self());
    OA_CHECK(world().step_a[0] == 0);
    OA_CHECK(world().step_b[0] == 0);
    OA_CHECK(world().step_unit[1] == &target());
    OA_CHECK(world().step_a[1] == 1);
    OA_CHECK(world().step_b[1] == 0);
    OA_CHECK(world().order_state_arg == 1);
    OA_CHECK(order.pieces == 0x1au);
    OA_CHECK(order.state == 4);

    fresh();
    order.target = 1;
    live_class();
    order.state = 5;
    order.wait = 1;
    target().build_remaining = 0.0f;
    world().advance_result = 0;
    OA_CHECK(run_mobile(order, 0, 0, state) == 5);
    OA_CHECK(world().activity_n == 1);
    OA_CHECK(world().retarget_n == 0);

    fresh();
    order.target = 1;
    live_class();
    order.state = 5;
    order.wait = 0x989680;
    target().build_remaining = 0.0f;
    world().defs[0].trait_flags = 0x800u;
    state = 1;
    preview = 1;
    const int32_t sum =
        static_cast<int32_t>(take(preview, 3) + take(preview, 3) + take(preview, 3));
    OA_CHECK(run_mobile(order, 0, 0, state) == 0);
    OA_CHECK(world().park.index == 21);
    OA_CHECK(world().park.one == 1);
    OA_CHECK(world().park.target == &target());
    OA_CHECK(world().park.distance == (sum + 5) << 4);
    OA_CHECK(world().park.tail_0 == 0);
    OA_CHECK(world().park.tail_4 == 0);
    OA_CHECK(std::strcmp(world().found_name[0], "PARK") == 0);
    OA_CHECK(std::strcmp(world().found_name[1], "VTOL_MobileBuild") == 0);

    fresh();
    order.target = 1;
    live_class();
    order.state = 5;
    order.wait = 0x989680;
    target().build_remaining = 0.0f;
    world().defs[0].trait_flags = 0;
    state = 1;
    preview = 1;
    const int32_t ground =
        static_cast<int32_t>(take(preview, 3) + take(preview, 3) + take(preview, 3));
    OA_CHECK(run_mobile(order, 0, 0, state) == 0);
    OA_CHECK(world().park.distance == (ground + 1) << 4);

    fresh();
    order.target = 1;
    live_class();
    self().stage = 8;
    self().footprint_x = 2;
    order.wait = 1;
    state = 1;
    preview = 1;
    const int32_t stepped = static_cast<int32_t>(take(preview, 0xf) + 2) << 4;
    OA_CHECK(run_mobile(order, 0, 0, state) == 0);
    OA_CHECK(world().alloc_bytes == 0x72u);
    OA_CHECK(world().filled.word[0] == 20u);
    OA_CHECK(static_cast<intptr_t>(world().filled.word[3]) == stepped);
    OA_CHECK(world().order_state_arg == 1);
    OA_CHECK(world().activity_b == 0);
    OA_CHECK(std::strcmp(world().found_name[0], "VTOL_StepOutNoFormation") == 0);

    fresh();
    order.target = 1;
    live_class();
    self().stage = 127;
    state = 1;
    world().fill_kind = 0;
    OA_CHECK(run_mobile(order, 0, 0, state) == 8);
    OA_CHECK(world().discard_n == 1);
    OA_CHECK(world().queue_n == 0);

    fresh();
    order.target = 1;
    live_class();
    self().stage = -1;
    order.state = 6;
    OA_CHECK(run_mobile(order, 0, 0, state) == 7);

    fresh();
    order.target = 1;
    live_class();
    self().pos_x = 0;
    order.pieces = 1;
    OA_CHECK(run_mobile(order, 0, 50, state) == 0);
    OA_CHECK(world().limit_word == 0x80);
    OA_CHECK(order.pieces == 0x701u);
}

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

void abort_null_definitions() {
    fresh();
    (void)sim_probe_build_footprint(*game, nullptr, 1, world().hooks);
}

void abort_null_name() {
    fresh();
    sim_issue_build_by_name(nullptr, self(), 1, *game, world().hooks);
}

void abort_null_span() {
    fresh();
    world().span.begin = nullptr;
    world().span.end = nullptr;
    MobileBuildSource source{};
    (void)sim_issue_mobile_build(source, 0, *game, world().defs, 1, world().hooks);
}

void abort_formation() {
    fresh();
    VtolBuildOrder order = opened_area();
    world().within = 1;
    world().null_alloc = true;
    uint32_t state = 1;
    run_area(order, 0, 0, state);
}

void abort_fill() {
    fresh();
    VtolBuildOrder order = opened_area();
    world().within = 1;
    world().null_fill = true;
    uint32_t state = 1;
    run_area(order, 0, 0, state);
}

void abort_script() {
    fresh();
    VtolBuildOrder order{};
    order.state = 2;
    world().found = {1, 2, 3};
    world().null_script = true;
    (void)sim_order_vtol_reclaim(self(), order, 0, world().hooks);
}

void abort_weapon() {
    fresh();
    VtolBuildOrder order = opened_area();
    order.state = 1;
    world().null_weapon = true;
    uint32_t state = 1;
    run_area(order, 0, 0, state);
}

void abort_motion() {
    fresh();
    VtolBuildOrder order = opened_area();
    order.state = 1;
    order.phase = 2;
    order.wait = 1;
    self().motion = 0;
    world().weapon.air_to_air_distance = 100;
    uint32_t state = 1;
    run_area(order, 0, 0, state);
}

void abort_step() {
    fresh();
    VtolBuildOrder order{};
    order.target = 1;
    live_class();
    self().stage = 8;
    world().null_alloc = true;
    uint32_t state = 1;
    run_mobile(order, 0, 0, state);
}
#endif

} // namespace

int main() {
    static World storage;
    static KingdomsGame match;
    active = &storage;
    game = &match;
    std::printf("not implemented %zu\n", vtol_build_not_implemented.size());
    OA_CHECK(vtol_build_not_implemented.size() == 0u);
    check_piece();
    check_probe();
    check_names();
    check_issue();
    check_reclaim();
    check_area_gates();
    check_formation();
    check_phase_choice();
    check_hover();
    check_mobile();
#ifndef _WIN32
    expect_end("not implemented: yard_test\n", abort_unset_yard);
    expect_end("missing: seat\n", abort_missing_seat);
    expect_end("missing: unit definition\n", abort_missing_def);
    expect_end("missing: unit definition\n", abort_null_definitions);
    expect_end("missing: name\n", abort_null_name);
    expect_end("missing: unit\n", abort_null_span);
    expect_end("missing: order\n", abort_formation);
    expect_end("missing: order\n", abort_fill);
    expect_end("missing: script\n", abort_script);
    expect_end("missing: weapon\n", abort_weapon);
    expect_end("missing: motion\n", abort_motion);
    expect_end("missing: order\n", abort_step);
#endif
    return oa::test::check_exit_status();
}
