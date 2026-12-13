// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Standing, cloak, park, and ground move orders.

#include "oa/kingdoms/sim/orders/ground_orders.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::orders::AreaKind;
using oa::kingdoms::sim::orders::AreaSpan;
using oa::kingdoms::sim::orders::IssuedCall;
using oa::kingdoms::sim::orders::ListEnds;
using oa::kingdoms::sim::orders::KingdomsOrder;
using oa::kingdoms::sim::orders::OrderEnv;
using oa::kingdoms::sim::orders::OrderSpec;
using oa::kingdoms::sim::orders::order_bytes;

constexpr uint32_t order_held_bit = 0x1000u;
constexpr uint32_t selectable_bit = 0x20u;
constexpr uint32_t carried_hold_bit = 0x2000u;
constexpr uint32_t repeat_mark = 0x08000000u;
constexpr uint32_t move_order_one = 0x10000u;
constexpr uint32_t fire_keep_mode_0 = 0xffc0ffffu;
constexpr uint32_t fire_mode_1 = 0x180000u;
constexpr uint32_t fire_keep_mode_1 = 0xffd8ffffu;
constexpr uint32_t fire_keep_mode_2 = 0xffe9ffffu;
constexpr uint32_t fire_mode_2 = 0x290000u;
constexpr uint32_t attached_bit = 0x4u;
constexpr uint32_t occupy_water = 2u;

struct World {
    OrderEnv env{};
    uint32_t random_state = 1;
    bool force_clear = false;
    uint8_t choose_byte = 1;
    uint8_t piece_byte = 0;
    int32_t reach_value = 0;
    int32_t planar = 0;
    int32_t within_values[2] = {0, 0};
    int within_n = 0;
    int32_t span_stored[3] = {};
    int32_t span_flag = -1;
    int32_t span_mode = -1;
    int32_t within_mode = -1;
    int32_t within_limit = -1;
    ListEnds ends{};
    AreaSpan area{};
    int32_t visit_radius = -1;
    AreaKind visit_kind = AreaKind::park;
    KingdomsUnit* listed[4] = {};
    uint32_t listed_seen = 99;
    int releases = 0;
    uint32_t released = 1;
    int queued = 0;
    int destroyed = 0;
    int chooses = 0;
    uint32_t choose_code = 0;
    int aims = 0;
    int32_t aim_bound = -1;
    int replaces = 0;
    int hits = 0;
    int32_t hit_damage = 0;
    int32_t hit_kind = 0;
    int activities = 0;
    uint8_t activity_bits = 0;
    uint32_t activity_mode = 99;
    std::string script;
    std::vector<int32_t> sleeps;
    std::vector<uint32_t> clears;
    std::vector<uint32_t> methods;
    std::vector<IssuedCall> issued;
    OrderSpec spec{};
    int readies = 1;
    int chosen_result = 0;
    KingdomsUnit* subject = nullptr;
    const KingdomsUnitDef* other_def = nullptr;
    KingdomsPlayer* player = nullptr;
    KingdomsUnit* by_ref[8] = {};
    KingdomsOrder* order_ref[8] = {};
    int assigns = 0;
    int32_t assigned = -1;
    int engages = 0;
    int audios = 0;
    int detaches = 0;
    int drops = 0;
    int scales = 0;
    int prepares = 0;
    int busies = 0;
    int plans = 0;
};

World* world = nullptr;

uint8_t named_kind(void*, const char* name) {
    if (std::strcmp(name, "VTOL_LANDIFCAN") == 0)
        return 3;
    if (std::strcmp(name, "Move_Ground_Formation") == 0)
        return 4;
    if (std::strcmp(name, "Ground_Pickup") == 0)
        return 5;
    if (std::strcmp(name, "VTOL_Pickup") == 0)
        return 6;
    if (std::strcmp(name, "QMove") == 0)
        return 7;
    if (std::strcmp(name, "QPatrol") == 0)
        return 8;
    if (std::strcmp(name, "PARK") == 0)
        return 9;
    return 1;
}

void construct_order(void*, KingdomsOrder& order, const OrderSpec& spec) {
    world->spec = spec;
    order.kind = world->force_clear ? 0 : spec.kind;
    order.count = spec.count;
    order.extra = spec.extra;
    order.limit = spec.limit;
}

void destroy_order(void*, KingdomsOrder&) {
    world->destroyed += 1;
}

void queue_order(void*, KingdomsUnit&, KingdomsOrder&) {
    world->queued += 1;
}

void issue_order(void*, const IssuedCall& call) {
    world->issued.push_back(call);
}

void sleep_order(void*, KingdomsOrder&, int32_t ticks) {
    world->sleeps.push_back(ticks);
}

void aim_order(void*, KingdomsOrder&, const int32_t*, int32_t bound) {
    world->aims += 1;
    world->aim_bound = bound;
}

void replace_bound(void*, KingdomsOrder&, int32_t) {
    world->replaces += 1;
}

void apply_kind(void*, KingdomsOrder& order, uint8_t kind) {
    order.kind = kind;
}

void prepare_park(void*, KingdomsUnit&, KingdomsOrder&) {
    world->prepares += 1;
}

KingdomsUnit* find_subject(void*, KingdomsUnit&) {
    return world->subject;
}

int32_t within_span(void*, KingdomsUnit&, int32_t mode, int32_t limit) {
    world->within_mode = mode;
    world->within_limit = limit;
    const int index = world->within_n < 2 ? world->within_n : 1;
    world->within_n += 1;
    return world->within_values[index];
}

const int32_t* span_point(void*, int32_t* out, KingdomsUnit&, int32_t flag, int32_t mode) {
    world->span_flag = flag;
    world->span_mode = mode;
    out[0] = world->span_stored[0];
    out[1] = world->span_stored[1];
    out[2] = world->span_stored[2];
    return out;
}

uint8_t
choose_script(void*, uint32_t code, KingdomsUnit&, KingdomsUnit*, const int32_t*, uint32_t) {
    world->chooses += 1;
    world->choose_code = code;
    return world->choose_byte;
}

void start_script(void*, uint32_t, const char* name) {
    world->script = name;
}

void send_activity(void*, KingdomsUnit&, uint8_t bits, uint32_t mode) {
    world->activities += 1;
    world->activity_bits = bits;
    world->activity_mode = mode;
}

void clear_weapon_target(void*, KingdomsUnit&, uint32_t slot) {
    world->clears.push_back(slot);
}

void clear_weapon_busy(void*, KingdomsUnit&, uint8_t) {
}

void set_weapon_busy(void*, KingdomsUnit&, uint8_t) {
    world->busies += 1;
}

void rewrite_fire_order(void*, KingdomsUnit& unit, int32_t mode) {
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return;
    if (mode == 2)
        unit.flags = (unit.flags & fire_keep_mode_2) | fire_mode_2;
    else if (mode == 1)
        unit.flags = (unit.flags & fire_keep_mode_1) | fire_mode_1;
    else
        unit.flags &= fire_keep_mode_0;
}

void weapon_hit(void*, KingdomsUnit&, KingdomsUnit&, int32_t damage, int32_t kind, int32_t) {
    world->hits += 1;
    world->hit_damage = damage;
    world->hit_kind = kind;
}

uint8_t piece_query(void*, KingdomsUnit&) {
    return world->piece_byte;
}

void engage(void*, KingdomsUnit&, KingdomsUnit&, uint32_t) {
    world->engages += 1;
}

int32_t reach_slot(void*, KingdomsUnit&, KingdomsUnit&, uint32_t) {
    return world->reach_value;
}

int32_t reach_other(void*, KingdomsUnit&, KingdomsUnit&, uint32_t) {
    return world->reach_value;
}

uint8_t weapon_method(void*, uint32_t, uint32_t method) {
    world->methods.push_back(method);
    return 0;
}

int32_t weapon_reach_addend(void*, uint32_t) {
    return 0;
}

uint32_t weapon_limit_bits(void*, uint32_t) {
    return 0;
}

int32_t weapon_accepts(void*, uint32_t, KingdomsUnit&) {
    return 1;
}

oa::kingdoms::sim::orders::CategoryTable category_table(void*, uint32_t) {
    static const uint32_t words[4] = {};
    return {words, 4};
}

void scale_build(void*, KingdomsUnit&, int32_t) {
    world->scales += 1;
}

void assign_squad(void*, KingdomsUnit&, int32_t squad) {
    world->assigns += 1;
    world->assigned = squad;
}

void drop_pieces(void*, KingdomsUnit&, int32_t) {
    world->drops += 1;
}

void detach_unit(void*, KingdomsUnit&) {
    world->detaches += 1;
}

void stop_audio(void*, KingdomsUnit&) {
    world->audios += 1;
}

int32_t ground_ready(void*, KingdomsUnit&) {
    return world->readies;
}

int32_t
queue_chosen(void*, KingdomsUnit&, KingdomsUnit*, uint32_t, const int32_t*, int32_t, int32_t) {
    return world->chosen_result;
}

void insert_sorted(void*, uint32_t, const int32_t*, int32_t, uint32_t, uint8_t, ListEnds& out) {
    out = world->ends;
}

void visit_area(
    void*,
    AreaKind kind,
    KingdomsPlayer&,
    uint8_t,
    KingdomsUnit&,
    int32_t radius,
    const int32_t*,
    AreaSpan& out
) {
    world->visit_kind = kind;
    world->visit_radius = radius;
    out = world->area;
}

KingdomsUnit* listed_unit(void*, uint32_t, uint32_t index) {
    world->listed_seen = index;
    return index < 4 ? world->listed[index] : nullptr;
}

void release_list(void*, uint32_t token) {
    world->releases += 1;
    world->released = token;
}

const KingdomsUnitDef* unit_definition(void*, const KingdomsUnit&) {
    return world->other_def;
}

KingdomsPlayer* player_of(void*, uint32_t) {
    return world->player;
}

KingdomsUnit* unit_at(void*, uint32_t ref) {
    return ref < 8 ? world->by_ref[ref] : nullptr;
}

KingdomsOrder* order_at(void*, uint32_t ref) {
    return ref < 8 ? world->order_ref[ref] : nullptr;
}

int32_t squad_index(void*, const KingdomsUnit&) {
    return 0;
}

uint32_t held_dword(void*, const KingdomsUnit&) {
    return 0;
}

int32_t planar_reach(void*, int32_t, int32_t) {
    world->plans += 1;
    return world->planar;
}

void bind(World& item) {
    world = &item;
    item.env.random_state = &item.random_state;
    item.env.hooks.named_kind = named_kind;
    item.env.hooks.construct_order = construct_order;
    item.env.hooks.destroy_order = destroy_order;
    item.env.hooks.queue_order = queue_order;
    item.env.hooks.issue_order = issue_order;
    item.env.hooks.sleep_order = sleep_order;
    item.env.hooks.aim_order = aim_order;
    item.env.hooks.replace_bound = replace_bound;
    item.env.hooks.apply_kind = apply_kind;
    item.env.hooks.prepare_park = prepare_park;
    item.env.hooks.find_subject = find_subject;
    item.env.hooks.within_span = within_span;
    item.env.hooks.span_point = span_point;
    item.env.hooks.choose_script = choose_script;
    item.env.hooks.start_script = start_script;
    item.env.hooks.send_activity = send_activity;
    item.env.hooks.clear_weapon_target = clear_weapon_target;
    item.env.hooks.clear_weapon_busy = clear_weapon_busy;
    item.env.hooks.set_weapon_busy = set_weapon_busy;
    item.env.hooks.rewrite_fire_order = rewrite_fire_order;
    item.env.hooks.weapon_hit = weapon_hit;
    item.env.hooks.piece_query = piece_query;
    item.env.hooks.engage = engage;
    item.env.hooks.reach_slot = reach_slot;
    item.env.hooks.reach_other = reach_other;
    item.env.hooks.weapon_method = weapon_method;
    item.env.hooks.weapon_reach_addend = weapon_reach_addend;
    item.env.hooks.weapon_limit_bits = weapon_limit_bits;
    item.env.hooks.weapon_accepts = weapon_accepts;
    item.env.hooks.category_table = category_table;
    item.env.hooks.scale_build = scale_build;
    item.env.hooks.assign_squad = assign_squad;
    item.env.hooks.drop_pieces = drop_pieces;
    item.env.hooks.detach_unit = detach_unit;
    item.env.hooks.stop_audio = stop_audio;
    item.env.hooks.ground_ready = ground_ready;
    item.env.hooks.queue_chosen = queue_chosen;
    item.env.hooks.insert_sorted = insert_sorted;
    item.env.hooks.visit_area = visit_area;
    item.env.hooks.listed_unit = listed_unit;
    item.env.hooks.release_list = release_list;
    item.env.hooks.unit_definition = unit_definition;
    item.env.hooks.player_of = player_of;
    item.env.hooks.unit_at = unit_at;
    item.env.hooks.order_at = order_at;
    item.env.hooks.squad_index = squad_index;
    item.env.hooks.held_dword = held_dword;
    item.env.hooks.planar_reach = planar_reach;
}

#ifndef _WIN32
void expect_abort(const char* name, void (*call)()) {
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
    char text[160] = {};
    const ssize_t got = read(pipe_fds[0], text, sizeof text - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(got > 0);
    OA_CHECK(std::strcmp(text, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

void land_without_kind() {
    World item{};
    bind(item);
    item.env.hooks.named_kind = nullptr;
    KingdomsUnit unit{};
    unit.flags = occupy_water;
    KingdomsUnitDef definition{};
    definition.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    KingdomsOrder order{};
    oa::kingdoms::sim::orders::sim_try_vtol_land_if_can(item.env, unit, definition, order, 0);
}

void check_record() {
    OA_CHECK(oa::kingdoms::sim::orders::ground_orders_not_implemented.size() == 0);
    OA_CHECK(sizeof(KingdomsOrder) == 0x72);
    OA_CHECK(order_bytes == 0x72);
}

void check_leaves() {
    World item{};
    bind(item);
    KingdomsUnit unit{};
    KingdomsOrder order{};
    KingdomsUnitDef definition{};
    unit.flags = carried_hold_bit;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_be_carried(item.env, unit, order, 0) == 5);
    OA_CHECK((unit.flags & carried_hold_bit) == 0);
    OA_CHECK((unit.flags & selectable_bit) != 0);

    order.target = 0;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_wait(item.env, unit, order, 0) == 5);
    order.target = 1;
    order.state = 0;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_wait(item.env, unit, order, 0) == 1);
    OA_CHECK(order.pieces == 0x18u);
    order.state = 1;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_wait(item.env, unit, order, 0) == 5);
    order.state = 2;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_wait(item.env, unit, order, 0) == 7);

    order.count = 2;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_cloak_off(item.env, unit, order, 0) == 5);
    OA_CHECK((unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == 0x20000u);

    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    unit.weapons[0].flags = static_cast<uint16_t>(attached_bit);
    order.count = 0;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_standing_move_order(item.env, unit, order, 0) == 5
    );
    OA_CHECK(item.clears.size() == 1);
    item.clears.clear();
    order.count = 2;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_standing_move_order(item.env, unit, order, 0) == 5
    );
    OA_CHECK((unit.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) == 0x80000u);
    OA_CHECK(item.clears.empty());

    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    unit.weapons[0].flags = static_cast<uint16_t>(attached_bit);
    order.count = 0;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_standing_fire_order(item.env, unit, order, 0) == 5
    );
    OA_CHECK(!item.clears.empty());
    item.clears.clear();
    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    unit.weapons[0].flags = static_cast<uint16_t>(attached_bit);
    order.count = 1;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_standing_fire_order(item.env, unit, order, 0) == 5
    );
    OA_CHECK(item.clears.empty());
    OA_CHECK((unit.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) == 0x80000u);

    definition.capability_flags = OA_KINGDOMS_CAP_ON_OFF;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_activate(item.env, unit, definition, order, 0) == 5
    );
    OA_CHECK(item.activity_bits == 1 && item.activity_mode == 0);
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_attack_no_move(item.env, unit, definition, order, 0) ==
        5
    );
    OA_CHECK(item.activity_mode == 1);

    definition.cloak_cost = 0.f;
    unit.flags = 0;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_deactivate(item.env, unit, definition, order, 0) == 5
    );
    OA_CHECK((unit.flags & OA_KINGDOMS_UNIT_CLOAKED) == 0);
    definition.cloak_cost = std::numeric_limits<float>::quiet_NaN();
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_deactivate(item.env, unit, definition, order, 0) == 5
    );
    OA_CHECK(item.script.empty());
    definition.cloak_cost = 1.f;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_deactivate(item.env, unit, definition, order, 0) == 5
    );
    OA_CHECK((unit.flags & OA_KINGDOMS_UNIT_CLOAKED) != 0);
    OA_CHECK(item.script == "StartCloaking");
    item.script.clear();
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_deactivate(item.env, unit, definition, order, 0) == 5
    );
    OA_CHECK(item.script.empty());
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_cloak_on(item.env, unit, definition, order, 0) == 5
    );
    OA_CHECK((unit.flags & OA_KINGDOMS_UNIT_CLOAKED) == 0);
    OA_CHECK(item.script == "StopCloaking");

    unit.carrier = 4;
    order.state = 1;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_get_built(item.env, unit, order, 0) == 2);
    OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 10);
}

void check_countdown() {
    World item{};
    bind(item);
    KingdomsUnit unit{};
    KingdomsOrder order{};
    KingdomsUnitDef definition{};
    definition.capability_flags = OA_KINGDOMS_CAP_SELF_DESTRUCT;
    order.extra = 0;
    order.count = 0;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_build_weapon_and_self_destruct(
            item.env, unit, definition, order, 0
        ) == 1
    );
    OA_CHECK(order.count == 1);
    OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 7);
    OA_CHECK((order.pieces & 2u) != 0);
    OA_CHECK(item.hits == 0);

    item = {};
    bind(item);
    order = {};
    order.extra = 1;
    order.count = 0;
    definition.capability_flags = OA_KINGDOMS_CAP_SELF_DESTRUCT;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_build_weapon_and_self_destruct(
            item.env, unit, definition, order, 0
        ) == 1
    );
    OA_CHECK(item.hits == 0);
    OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 0x1e);
    OA_CHECK((static_cast<uint32_t>(order.extra) & 0xf0000000u) == 0xf0000000u);

    item = {};
    bind(item);
    order = {};
    order.count = 1;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_build_weapon_and_self_destruct(
            item.env, unit, definition, order, 0
        ) == 5
    );
    OA_CHECK(item.hits == 1);
    OA_CHECK(item.hit_damage == 30000);
    OA_CHECK(item.hit_kind == 5);

    item = {};
    bind(item);
    order = {};
    order.extra = 1;
    order.count = 0;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_build_weapon_and_self_destruct(
            item.env, unit, definition, order, 2
        ) == 5
    );
    OA_CHECK(item.hits == 0);

    item = {};
    bind(item);
    order = {};
    order.count = 0;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_self_destruct_fg(item.env, unit, order, 0) == 5);
    OA_CHECK(item.activity_bits == 0x10 && item.activity_mode == 0);
    order.count = 100;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_self_destruct_fg(item.env, unit, order, 0) == 1);
    OA_CHECK(order.count == 70);
    OA_CHECK(item.sleeps.back() == 0x1e);
    order.count = 0x800;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_self_destruct_fg(item.env, unit, order, 0) == 1);
    OA_CHECK(order.count == 0x708 - 0x1e);
}

void check_selectable_and_land() {
    World item{};
    bind(item);
    KingdomsUnit unit{};
    KingdomsOrder order{};
    KingdomsUnitDef definition{};
    order.extra = 0;
    order.state = 0;
    order.count = 9;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_make_selectable(item.env, unit, order, 0) == 1);
    OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 9);

    item = {};
    bind(item);
    order = {};
    order.extra = 3;
    order.count = 20;
    item.random_state = 1;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_make_selectable(item.env, unit, order, 0) == 2);
    OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 7);
    OA_CHECK(order.count == 13);
    OA_CHECK(item.releases == 1);

    item.ends.begin = 4;
    item.ends.end = 6;
    order.extra = 3;
    order.count = 20;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_make_selectable(item.env, unit, order, 0) == 5);

    unit.flags = 0;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_try_vtol_land_if_can(item.env, unit, definition, order, 0) ==
        5
    );
    OA_CHECK(item.clears.size() == 3);
    OA_CHECK(item.queued == 0);

    item.clears.clear();
    unit.flags = occupy_water;
    definition.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_try_vtol_land_if_can(item.env, unit, definition, order, 0) ==
        5
    );
    OA_CHECK(item.queued == 1);
    OA_CHECK(item.spec.kind == 3);

    item.queued = 0;
    item.force_clear = true;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_try_vtol_land_if_can(item.env, unit, definition, order, 0) ==
        5
    );
    OA_CHECK(item.destroyed == 1);
    OA_CHECK(item.queued == 0);
}

void check_attack_and_stop() {
    World item{};
    bind(item);
    KingdomsUnit unit{};
    KingdomsUnit units[3] = {};
    KingdomsOrder order{};
    KingdomsUnitDef definition{};
    definition.capability_flags = 0;
    order.state = 0;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_wait_for_attack(
            item.env, unit, definition, order, 0
        ) == 7
    );
    definition.capability_flags = OA_KINGDOMS_CAP_WEAPON1;
    item.random_state = 1;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_wait_for_attack(
            item.env, unit, definition, order, 0
        ) == 1
    );
    OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 68);

    unit.seat = 1;
    unit.pos_x = 0;
    unit.pos_z = 0;
    units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    units[0].type_index = 4;
    units[0].seat = 2;
    units[0].pos_x = 0;
    units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    units[1].type_index = 4;
    units[1].seat = 1;
    units[2].flags = OA_KINGDOMS_UNIT_ALIVE;
    units[2].type_index = 4;
    units[2].seat = 3;
    units[2].pos_x = 100000;
    order.state = 1;
    order.count = 4;
    item.env.units_begin = units;
    item.env.units_end = units + 2;
    item.random_state = 1;
    item.chooses = 0;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_wait_for_attack(
            item.env, unit, definition, order, 0
        ) == 0
    );
    OA_CHECK(item.spec.target == &units[2]);
    OA_CHECK(item.chooses == 2);
    OA_CHECK(item.queued == 1);

    order.target = 0;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_stop(item.env, unit, definition, order, 0) == 5);
    KingdomsUnit target{};
    target.flags = OA_KINGDOMS_UNIT_ALIVE;
    item.by_ref[1] = &target;
    order.target = 1;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_stop(item.env, unit, definition, order, 0x8u) == 5
    );
    unit.flags = 0;
    order.state = 0;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_stop(item.env, unit, definition, order, 0) == 7);
    order.state = 2;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_stop(item.env, unit, definition, order, 0x40u) == 0
    );
    OA_CHECK(item.sleeps.back() == 1);
    order.next = 1;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_stop(item.env, unit, definition, order, 0) == 9);
    order.next = 0;
    item.random_state = 1;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_stop(item.env, unit, definition, order, 0) == 4);
    OA_CHECK(order.state == 0);
    OA_CHECK(item.audios == 1);
    OA_CHECK(item.sleeps.back() == 14);

    definition.trait_flags = 0;
    order.target = 1;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_attack_kamikaze(
            item.env, unit, definition, order, 0
        ) == 2
    );
    OA_CHECK(order.count == 2);
    OA_CHECK(item.choose_code == 3);
}

void check_motion() {
    World item{};
    bind(item);
    KingdomsUnit unit{};
    KingdomsOrder order{};
    KingdomsUnitDef definition{};
    unit.carrier = 1;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_standby_wander_and_move_ground_formation(
            item.env, unit, definition, order, 0
        ) == 7
    );
    unit.carrier = 0;
    order.limit = 4;
    order.state = 0;
    item.within_values[0] = 1;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_standby_wander_and_move_ground_formation(
            item.env, unit, definition, order, 0
        ) == 1
    );
    OA_CHECK(item.within_mode == 0 && item.within_limit == 4);
    OA_CHECK(item.replaces == 1);

    order.limit = -4;
    item.within_n = 0;
    item.within_values[0] = 0;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_standby_wander_and_move_ground_formation(
            item.env, unit, definition, order, 0
        ) == 5
    );
    OA_CHECK(item.within_mode == 1 && item.within_limit == 4);

    item = {};
    bind(item);
    unit = {};
    order = {};
    order.state = 1;
    item.random_state = 1;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_move_ground_formation_standby(
            item.env, unit, definition, order, 0
        ) == 1
    );
    OA_CHECK(order.pieces == 0x2700u);
    OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 7);

    item = {};
    bind(item);
    unit = {};
    order = {};
    order.state = 0;
    order.count = 6;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_move_ground_formation_standby(
            item.env, unit, definition, order, 0
        ) == 1
    );
    OA_CHECK(item.aim_bound == 10);

    item = {};
    bind(item);
    unit = {};
    order = {};
    unit.carrier = 9;
    order.target = 9;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_move_ground(item.env, unit, order, 0) == 5);
    unit.carrier = 3;
    order.target = 1;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_move_ground(item.env, unit, order, 0) == 8);
    unit.carrier = 0;
    order.target = 0;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_move_ground(item.env, unit, order, 0) == 8);

    KingdomsUnit target{};
    target.pos_x = 10;
    KingdomsOrder node{};
    node.kind = 5;
    item.by_ref[1] = &target;
    item.order_ref[2] = &node;
    target.node_list = 2;
    item.other_def = &definition;
    definition.transport_distance = 0x20;
    order.target = 1;
    order.state = 0;
    unit.carrier = 0;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_move_ground(item.env, unit, order, 0) == 1);
    OA_CHECK(order.pieces == 0x788u);
    OA_CHECK(item.aim_bound == 0x10);
    OA_CHECK(item.sleeps.back() == 0x1e);

    order.state = 2;
    order.count = 5;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_move_ground(item.env, unit, order, 0) == 8);
    OA_CHECK(order.count == 6);
    order.count = 4;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_move_ground(item.env, unit, order, 0) == 2);
    OA_CHECK(order.count == 5);
    OA_CHECK(item.sleeps.back() == 0x1e);

    unit.motion = 0;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_park(item.env, unit, definition, order, 0) == 7);
    OA_CHECK(item.within_n == 0);
    unit.motion = 1;
    order.state = 1;
    item.within_n = 0;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_park(item.env, unit, definition, order, 0) == 1);
    OA_CHECK(order.count == 0);
}

void check_span_bit() {
    World item{};
    bind(item);
    KingdomsUnit unit{};
    KingdomsOrder order{};
    KingdomsUnitDef definition{};
    unit.motion = 1;
    order.pos_x = 0;
    order.pos_y = 0;
    order.pos_z = 0;
    unit.pos_x = 0;
    unit.pos_y = 0;
    unit.pos_z = 0;
    item.span_stored[0] = 100000;
    item.within_values[0] = 1;
    item.random_state = 1;
    order.marks = 0;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_move_ground_formation_standby(
            item.env, unit, definition, order, 0
        ) == 0
    );
    OA_CHECK((order.marks & repeat_mark) != 0);
    OA_CHECK(item.spec.limit == -2);
    OA_CHECK(item.queued == 1);

    item = {};
    bind(item);
    unit.motion = 1;
    item.span_stored[0] = 100000;
    item.within_values[0] = 1;
    item.random_state = 1;
    order = {};
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_park(item.env, unit, definition, order, 0) == 0);
    OA_CHECK((order.marks & repeat_mark) != 0);
}

void arm_credit(
    KingdomsUnit& unit, KingdomsUnit& credit, KingdomsUnitDef& definition, KingdomsPlayer& seat
) {
    unit.flags = OA_KINGDOMS_UNIT_ALIVE | selectable_bit;
    unit.credit_unit = 1;
    unit.seat = 2;
    unit.build_remaining = 0.f;
    credit.flags = OA_KINGDOMS_UNIT_ALIVE;
    credit.build_remaining = 0.f;
    credit.seat = 3;
    credit.type_index = 1;
    definition.capability_flags = OA_KINGDOMS_CAP_WEAPON1;
    definition.weapon_1 = 8;
    definition.maneuver_leash = 10;
    seat.occupied = 0;
    seat.status = 0;
    seat.index = 1;
    seat.allied[1] = 0;
}

void check_leash_and_cross() {
    World item{};
    bind(item);
    KingdomsUnit unit{};
    KingdomsUnit credit{};
    KingdomsOrder order{};
    KingdomsUnitDef definition{};
    KingdomsPlayer seat{};
    arm_credit(unit, credit, definition, seat);
    item.by_ref[1] = &credit;
    item.player = &seat;
    item.other_def = &definition;
    order.extra = -1;
    order.state = 2;
    item.planar = 8;
    item.choose_byte = 4;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_move_ground_formation_standby(
            item.env, unit, definition, order, 0
        ) == 4
    );
    OA_CHECK(item.plans == 1);
    OA_CHECK(item.chooses == 1);
    OA_CHECK(item.queued == 1);

    item = {};
    bind(item);
    arm_credit(unit, credit, definition, seat);
    item.by_ref[1] = &credit;
    item.player = &seat;
    item.other_def = &definition;
    order = {};
    order.extra = -1;
    order.state = 2;
    item.planar = 9;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_move_ground_formation_standby(
            item.env, unit, definition, order, 0
        ) == 4
    );
    OA_CHECK(item.plans == 1);
    OA_CHECK(item.chooses == 0);
    OA_CHECK(item.queued == 0);
    OA_CHECK(order.state == 1);

    item = {};
    bind(item);
    unit = {};
    order = {};
    definition = {};
    definition.maneuver_leash = 3;
    order.state = 3;
    order.mark_x = 0;
    order.mark_z = 0;
    unit.pos_x = 1 << 16;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_move_ground_formation_standby(
            item.env, unit, definition, order, 0
        ) == 4
    );
    OA_CHECK(item.queued == 0);
    OA_CHECK(order.state == 0);

    item = {};
    bind(item);
    unit = {};
    order = {};
    definition = {};
    definition.maneuver_leash = 0;
    order.state = 3;
    order.mark_x = 0;
    order.mark_z = 4;
    unit.pos_x = 3 << 16;
    item.choose_byte = 2;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_move_ground_formation_standby(
            item.env, unit, definition, order, 0
        ) == 4
    );
    OA_CHECK(item.queued == 1);
    OA_CHECK(item.choose_code == 2);

    item = {};
    bind(item);
    unit = {};
    order = {};
    definition = {};
    definition.maneuver_leash = 8;
    order.state = 3;
    order.mark_x = 0;
    order.mark_z = 0;
    unit.pos_x = 5 << 16;
    item.choose_byte = 2;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_move_ground_formation_standby(
            item.env, unit, definition, order, 0
        ) == 4
    );
    OA_CHECK(item.spec.count == 2);
}

void check_paralyze_and_park() {
    World item{};
    bind(item);
    KingdomsUnit unit{};
    KingdomsOrder order{};
    KingdomsUnitDef definition{};
    unit.build_remaining = 1.f;
    order.state = 0;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_paralyze(item.env, unit, definition, order, 0) == 1
    );
    OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 300);
    OA_CHECK((order.pieces & 0x10000000u) != 0);

    item = {};
    bind(item);
    unit = {};
    unit.build_remaining = 0.f;
    unit.flags = 0;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_paralyze(item.env, unit, definition, order, 0) == 5
    );

    item = {};
    bind(item);
    unit = {};
    order = {};
    definition = {};
    unit.motion = 1;
    definition.sight_distance = 2;
    definition.capability_flags = OA_KINGDOMS_CAP_BUILDER;
    order.state = 3;
    KingdomsPlayer seat{};
    seat.index = 1;
    seat.allied[1] = 1;
    seat.occupied = 0;
    item.player = &seat;
    unit.seat = 2;
    KingdomsUnit picked{};
    picked.seat = 2;
    item.area.begin = 10;
    item.area.end = 18;
    item.listed[1] = &picked;
    item.random_state = 1;
    item.choose_byte = 9;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_park(item.env, unit, definition, order, 0) == 3);
    OA_CHECK(item.visit_radius == (2 << 16));
    OA_CHECK(item.visit_kind == AreaKind::park);
    OA_CHECK(item.listed_seen == 1);
    OA_CHECK(item.spec.limit == 2);
    OA_CHECK(item.queued == 1);
    OA_CHECK(order.state == 1);
    OA_CHECK(order.pieces == 0);

    item = {};
    bind(item);
    unit.motion = 1;
    order = {};
    order.state = 3;
    definition.capability_flags = 0;
    definition.trait_flags = 0;
    item.random_state = 1;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_park(item.env, unit, definition, order, 0) == 2);
    OA_CHECK(order.pieces == 0x2700u);
    OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 12);
    OA_CHECK(item.releases == 0);
}

} // namespace

int main() {
    check_record();
    check_leaves();
    check_countdown();
    check_selectable_and_land();
    check_attack_and_stop();
    check_motion();
    check_span_bit();
    check_leash_and_cross();
    check_paralyze_and_park();
#ifndef _WIN32
    expect_abort("named_kind", land_without_kind);
#endif
    return oa::test::check_exit_status();
}
