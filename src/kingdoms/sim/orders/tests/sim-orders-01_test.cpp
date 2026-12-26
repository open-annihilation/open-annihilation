// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Standing, cloak, park, and ground move orders.

#include "oa/kingdoms/sim/orders/ground_orders.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"

#include "oa/test/check.hpp"

#include <array>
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
using oa::kingdoms::sim::orders::IssuedOrder;
using oa::kingdoms::sim::orders::KingdomsOrder;
using oa::kingdoms::sim::orders::NearbyUnitList;
using oa::kingdoms::sim::orders::OrderEnv;
using oa::kingdoms::sim::orders::OrderSpec;
using oa::kingdoms::sim::orders::OrderStore;
using oa::kingdoms::sim::orders::SeatPicture;
using oa::kingdoms::sim::orders::order_bytes;

constexpr uint32_t selectable_bit = 0x20u;
constexpr uint32_t carried_hold_bit = 0x2000u;
constexpr uint32_t repeat_mark = 0x08000000u;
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
    int store_after = 0;
    uint8_t choose_byte = 1;
    uint8_t piece_byte = 0;
    int32_t reach_value = 0;
    uint32_t limit_bits = 0;
    int32_t within_values[2] = {0, 0};
    int within_n = 0;
    int32_t span_stored[3] = {};
    int32_t span_flag = -1;
    int32_t span_mode = -1;
    int32_t within_mode = -1;
    int32_t within_limit = -1;
    std::vector<int32_t> within_modes;
    std::vector<int32_t> within_limits;
    std::vector<int32_t> rewrite_modes;
    std::vector<uint8_t> applied_kinds;
    bool write_kind = true;
    int32_t visit_radius = -1;
    AreaKind visit_kind = AreaKind::park;
    int32_t park_count = 0;
    bool park_null_units = false;
    KingdomsUnit* park_listed[4] = {};
    KingdomsOrder slots[4]{};
    uint8_t slot_used[4]{};
    OrderStore store{};
    KingdomsUnit* gathered_store[8]{};
    SeatPicture* seat_row[10]{};
    SeatPicture picture{};
    KingdomsUnit* picture_units[4]{};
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
    std::vector<uint8_t> method_answers;
    int method_answer_n = 0;
    std::vector<IssuedOrder> issued;
    std::vector<uint32_t> engage_slots;
    std::vector<int32_t> replace_values;
    std::vector<uint8_t> busy_cleared;
    std::vector<uint8_t> busy_set;
    std::vector<int32_t> drop_flags;
    std::vector<int32_t> scale_steps;
    std::vector<uint32_t> chosen_zero;
    std::vector<std::array<int32_t, 3>> chosen_pos;
    std::array<int32_t, 3> order_position{};
    std::vector<int32_t> chosen_first;
    std::vector<int32_t> chosen_second;
    std::vector<uint8_t> choose_codes;
    std::vector<uint8_t> choose_answers;
    int choose_answer_n = 0;
    OrderSpec spec{};
    int load_answer = 1;
    std::vector<const KingdomsUnit*> load_arguments;
    int chosen_result = 0;
    KingdomsUnit* subject = nullptr;
    const KingdomsUnitDef* other_def = nullptr;
    KingdomsPlayer* player = nullptr;
    KingdomsUnit* by_ref[8] = {};
    KingdomsOrder* order_ref[8] = {};
    int assigns = 0;
    int32_t assigned = -1;
    int engages = 0;
    int refreshes = 0;
    int detaches = 0;
    int drops = 0;
    int scales = 0;
    int prepares = 0;
    int busies = 0;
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
    if (spec.position) {
        world->order_position = {spec.position[0], spec.position[1], spec.position[2]};
        world->spec.position = world->order_position.data();
    }
    order.kind = world->force_clear ? 0 : spec.kind;
    order.count = spec.count;
    order.extra = spec.extra;
    order.limit = spec.limit;
    if (world->store_after == 1)
        world->env.orders = nullptr;
    else if (world->store_after == 2)
        world->store.orders = nullptr;
    else if (world->store_after == 3) {
        world->store.orders = &world->slots[1];
        world->slot_used[0] = 1;
    } else if (world->store_after == 4)
        world->store.capacity = 1;
}

void destroy_order(void*, KingdomsOrder&) {
    world->destroyed += 1;
}

void queue_order(void*, KingdomsUnit&, KingdomsOrder&) {
    world->queued += 1;
}

void issue_order(void*, const IssuedOrder& call) {
    world->issued.push_back(call);
    world->issued.back().point = nullptr;
}

void sleep_order(void*, KingdomsOrder&, int32_t ticks) {
    world->sleeps.push_back(ticks);
}

void aim_order(void*, KingdomsOrder& order, const int32_t* point, int32_t bound) {
    OA_CHECK(point[0] == order.pos_x);
    OA_CHECK(point[1] == order.pos_y);
    OA_CHECK(point[2] == order.pos_z);
    world->aims += 1;
    world->aim_bound = bound;
}

void replace_bound(void*, KingdomsOrder&, int32_t value) {
    world->replaces += 1;
    world->replace_values.push_back(value);
}

void apply_kind(void*, KingdomsOrder& order, uint8_t kind) {
    world->applied_kinds.push_back(kind);
    if (world->write_kind)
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
    world->within_modes.push_back(mode);
    world->within_limits.push_back(limit);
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
    world->choose_codes.push_back(static_cast<uint8_t>(code));
    if (world->choose_answer_n < static_cast<int>(world->choose_answers.size()))
        return world->choose_answers[static_cast<std::size_t>(world->choose_answer_n++)];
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

void clear_weapon_busy(void*, KingdomsUnit&, uint8_t which) {
    world->busy_cleared.push_back(which);
}

void set_weapon_busy(void*, KingdomsUnit&, uint8_t which) {
    world->busies += 1;
    world->busy_set.push_back(which);
}

void rewrite_fire_order(void*, KingdomsUnit& unit, int32_t mode) {
    world->rewrite_modes.push_back(mode);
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

void engage(void*, KingdomsUnit&, KingdomsUnit&, uint32_t slot) {
    world->engages += 1;
    world->engage_slots.push_back(slot);
}

int32_t reach_slot(void*, KingdomsUnit&, KingdomsUnit&, uint32_t) {
    return world->reach_value;
}

int32_t reach_other(void*, KingdomsUnit&, KingdomsUnit&, uint32_t) {
    return world->reach_value;
}

uint8_t weapon_method(void*, uint32_t, uint32_t method) {
    world->methods.push_back(method);
    if (world->method_answer_n < static_cast<int>(world->method_answers.size()))
        return world->method_answers[static_cast<std::size_t>(world->method_answer_n++)];
    return 0;
}

int32_t weapon_reach_addend(void*, uint32_t) {
    return 0;
}

uint32_t weapon_limit_bits(void*, uint32_t) {
    return world->limit_bits;
}

int32_t weapon_accepts(void*, uint32_t, KingdomsUnit&) {
    return 1;
}

oa::kingdoms::sim::orders::CategoryTable category_table(void*, uint32_t) {
    static const uint32_t words[4] = {};
    return {words, 4};
}

void scale_build(void*, KingdomsUnit&, int32_t step) {
    world->scales += 1;
    world->scale_steps.push_back(step);
}

void assign_squad(void*, KingdomsUnit&, int32_t squad) {
    world->assigns += 1;
    world->assigned = squad;
}

void drop_pieces(void*, KingdomsUnit&, int32_t which) {
    world->drops += 1;
    world->drop_flags.push_back(which);
}

void detach_unit(void*, KingdomsUnit&) {
    world->detaches += 1;
}

void refresh_weapon_slots(void*, KingdomsUnit&) {
    world->refreshes += 1;
}

int32_t can_load(void*, const KingdomsUnit& carrier, const KingdomsUnit& passenger) {
    world->load_arguments.push_back(&carrier);
    world->load_arguments.push_back(&passenger);
    return world->load_answer;
}

int32_t queue_chosen(
    void*,
    KingdomsUnit&,
    KingdomsUnit*,
    uint32_t zero,
    const int32_t* position,
    int32_t first,
    int32_t second
) {
    world->chosen_zero.push_back(zero);
    world->chosen_pos.push_back({position[0], position[1], position[2]});
    world->chosen_first.push_back(first);
    world->chosen_second.push_back(second);
    return world->chosen_result;
}

void visit_area(
    void*,
    AreaKind kind,
    KingdomsPlayer&,
    KingdomsUnit&,
    int32_t radius,
    const int32_t*,
    NearbyUnitList& out
) {
    world->visit_kind = kind;
    world->visit_radius = radius;
    if (world->park_null_units) {
        out.units = nullptr;
        out.count = world->park_count;
        return;
    }
    const int32_t count = world->park_count < out.capacity ? world->park_count : out.capacity;
    for (int32_t index = 0; index < count; ++index)
        out.units[index] = world->park_listed[index];
    out.count = count;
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

void bind(World& item) {
    world = &item;
    item.store = OrderStore{item.slots, item.slot_used, 4, 0};
    item.env.orders = &item.store;
    item.env.gathered = item.gathered_store;
    item.env.gathered_capacity = 8;
    item.env.seats = item.seat_row;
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
    item.env.hooks.refresh_weapon_slots = refresh_weapon_slots;
    item.env.hooks.can_load = can_load;
    item.env.hooks.queue_chosen = queue_chosen;
    item.env.hooks.visit_area = visit_area;
    item.env.hooks.unit_definition = unit_definition;
    item.env.hooks.player_of = player_of;
    item.env.hooks.unit_at = unit_at;
    item.env.hooks.credit_at = unit_at;
    item.env.hooks.order_at = order_at;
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
        _exit(1);
    }
    close(pipe_fds[1]);
    char text[160] = {};
    const ssize_t got = read(pipe_fds[0], text, sizeof text - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(got > 0);
    OA_CHECK(std::strcmp(text, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void expect_abort(const char* name, void (*call)()) {
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    expect_end(expected, call);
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
    using oa::kingdoms::sim::orders::self_destruct_remaining;
    // Seven steps before the count starts, and the first of them still runs after it.
    OA_CHECK(self_destruct_remaining(definition, order) == 7);
    // A unit that goes off without counting has no count.
    OA_CHECK(self_destruct_remaining({}, order) == 0);
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_build_weapon_and_self_destruct(
            item.env, unit, definition, order, 0
        ) == 1
    );
    OA_CHECK(self_destruct_remaining(definition, order) == 7);
    for (int32_t left = 6; left > 0; --left) {
        KingdomsOrder next = order;
        next.extra = static_cast<int32_t>(0xf0000000u | static_cast<uint32_t>(left - 1));
        OA_CHECK(self_destruct_remaining(definition, next) == left);
    }
    OA_CHECK(order.count == 0);
    OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 30);
    OA_CHECK(static_cast<uint32_t>(order.extra) == 0xf0000006u);
    OA_CHECK((order.pieces & 2u) != 0);
    OA_CHECK(item.hits == 0);

    item = {};
    bind(item);
    order = {};
    order.extra = static_cast<int32_t>(0xf0000000u);
    order.count = 0;
    item.random_state = 1;
    definition.capability_flags = OA_KINGDOMS_CAP_SELF_DESTRUCT;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_build_weapon_and_self_destruct(
            item.env, unit, definition, order, 0
        ) == 1
    );
    OA_CHECK(order.count == 1);
    OA_CHECK(self_destruct_remaining(definition, order) == 0);
    OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 7);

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

    KingdomsUnit neighbor{};
    neighbor.flags = OA_KINGDOMS_UNIT_ALIVE;
    item.picture_units[0] = &neighbor;
    item.picture.primary = NearbyUnitList{item.picture_units, 1, 4};
    item.seat_row[0] = &item.picture;
    unit.seat_byte = 0;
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
    OA_CHECK(item.refreshes == 1);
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
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_move_ground(item.env, unit, order, 0) == 5);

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
    credit.pos_x = 8 << 16;
    item.choose_byte = 4;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_move_ground_formation_standby(
            item.env, unit, definition, order, 0
        ) == 4
    );
    OA_CHECK(item.chooses == 1);
    OA_CHECK(item.queued == 1);
    OA_CHECK(order.state == 3);
    OA_CHECK(item.spec.extra == 1);

    item = {};
    bind(item);
    arm_credit(unit, credit, definition, seat);
    item.by_ref[1] = &credit;
    item.player = &seat;
    item.other_def = &definition;
    order = {};
    order.extra = -1;
    order.state = 2;
    credit.pos_x = 9 << 16;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_move_ground_formation_standby(
            item.env, unit, definition, order, 0
        ) == 4
    );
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
    OA_CHECK(item.queued == 0);
    OA_CHECK(order.state == 0);

    item = {};
    bind(item);
    unit = {};
    order = {};
    definition = {};
    definition.maneuver_leash = 0;
    order.state = 3;
    unit.pos_x = 3 << 16;
    unit.pos_z = 4 << 16;
    item.choose_byte = 2;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_move_ground_formation_standby(
            item.env, unit, definition, order, 0
        ) == 4
    );
    OA_CHECK(item.queued == 1);
    OA_CHECK(item.choose_code == 2);
    OA_CHECK(item.spec.count == 0);
    OA_CHECK(item.spec.extra == 1);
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
    unit.pos_z = 4 << 16;
    item.choose_byte = 2;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_move_ground_formation_standby(
            item.env, unit, definition, order, 0
        ) == 4
    );
    OA_CHECK(item.queued == 1);
    OA_CHECK(order.state == 0);

    item = {};
    bind(item);
    unit = {};
    order = {};
    definition = {};
    definition.maneuver_leash = 3;
    order.state = 3;
    order.mark_x = 0;
    order.mark_z = 4;
    unit.pos_x = 3 << 16;
    unit.pos_z = 4 << 16;
    item.choose_byte = 2;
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
    definition.maneuver_leash = 2;
    order.state = 3;
    order.mark_x = 0;
    order.mark_z = 4;
    unit.pos_x = 3 << 16;
    unit.pos_z = 4 << 16;
    item.choose_byte = 2;
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_order_move_ground_formation_standby(
            item.env, unit, definition, order, 0
        ) == 4
    );
    OA_CHECK(item.queued == 1);
    OA_CHECK(order.state == 0);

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
    item.park_count = 2;
    item.park_listed[1] = &picked;
    item.random_state = 1;
    item.choose_byte = 9;
    OA_CHECK(oa::kingdoms::sim::orders::sim_order_park(item.env, unit, definition, order, 0) == 3);
    OA_CHECK(item.choose_code == 8);
    OA_CHECK(item.visit_radius == (2 << 16));
    OA_CHECK(item.visit_kind == AreaKind::park);
    OA_CHECK(item.spec.target == &picked);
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
}

// clang-format off
// Reference cases, generated: set kgkrmxktxz, 1 case. Do not edit by hand.
enum LandBuffer : int8_t { land_unit, land_order, land_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LandRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LandCase {
    const char* name{};
    LandRef unit_ptr{};
    LandRef order_ptr{};
    uint32_t command{};
    uint32_t unit_flags{};
    int32_t result{};
    /// Index into land_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr LandCase land_cases[] = {
    {"not water", {land_unit, 0}, {land_order, 0}, 0u, 0u, 5, 0, 3},
};
enum LandCalled : uint8_t { land_calls_clear_target, land_calls_alloc, land_calls_named, land_calls_ctor, land_calls_queue, land_calls_destroy, land_calls_free, land_calls_insert, land_calls_random, land_calls_sleep, land_calls_choose, land_calls_hit, land_calls_piece, land_calls_reach_other, land_calls_reach_slot, land_calls_engage, land_calls_clear_busy, land_calls_set_busy, land_calls_stop_audio, land_calls_activity, land_calls_replace_bound, land_calls_issue, land_calls_assign, land_calls_scale, land_calls_script, land_calls_rewrite, land_calls_apply_kind, land_calls_within, land_calls_span_point, land_calls_aim, land_calls_find, land_calls_detach, land_calls_drop, land_calls_reach, land_calls_m14, land_calls_m1c, land_calls_m20, land_calls_accepts, land_calls_ready, land_calls_prepare, land_calls_queue_chosen, land_calls_visit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LandCall {
    LandCalled called{};
    uint8_t argument_count{};
    LandRef arguments[2]{};
    LandRef result{};
};
inline constexpr LandCall land_calls[] = {
    {land_calls_clear_target, 2, {{land_unit, 0}, {-1, 0}}, {-1, 0}},
    {land_calls_clear_target, 2, {{land_unit, 0}, {-1, 1}}, {-1, 0}},
    {land_calls_clear_target, 2, {{land_unit, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases kgkrmxktxz.

// Reference cases, generated: set rjqmhjvvxt, 1 case. Do not edit by hand.
enum CarriedBuffer : int8_t { carried_unit, carried_order, carried_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CarriedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CarriedCase {
    const char* name{};
    CarriedRef unit_ptr{};
    CarriedRef order_ptr{};
    uint32_t command{};
    uint32_t unit_flags{};
    int32_t result{};
    /// Index into carried_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr CarriedCase carried_cases[] = {
    {"clear carried hold", {carried_unit, 0}, {carried_order, 0}, 0u, 0u, 5, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CarriedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CarriedChange carried_changes[] = {
    {carried_unit, 304, 0x20},
};
// End of reference cases rjqmhjvvxt.

// Reference cases, generated: set zgnttvmvkq, 1 case. Do not edit by hand.
enum SelectableBuffer : int8_t { selectable_unit, selectable_order, selectable_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectableRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SelectableCase {
    const char* name{};
    SelectableRef unit_ptr{};
    SelectableRef order_ptr{};
    uint32_t command{};
    uint8_t order_state{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t result{};
    /// Index into selectable_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SelectableCase selectable_cases[] = {
    {"sleep the count", {selectable_unit, 0}, {selectable_order, 0}, 0u, 0u, 9, 0, 1, 0, 1},
};
enum SelectableCalled : uint8_t { selectable_calls_clear_target, selectable_calls_alloc, selectable_calls_named, selectable_calls_ctor, selectable_calls_queue, selectable_calls_destroy, selectable_calls_free, selectable_calls_insert, selectable_calls_random, selectable_calls_sleep, selectable_calls_choose, selectable_calls_hit, selectable_calls_piece, selectable_calls_reach_other, selectable_calls_reach_slot, selectable_calls_engage, selectable_calls_clear_busy, selectable_calls_set_busy, selectable_calls_stop_audio, selectable_calls_activity, selectable_calls_replace_bound, selectable_calls_issue, selectable_calls_assign, selectable_calls_scale, selectable_calls_script, selectable_calls_rewrite, selectable_calls_apply_kind, selectable_calls_within, selectable_calls_span_point, selectable_calls_aim, selectable_calls_find, selectable_calls_detach, selectable_calls_drop, selectable_calls_reach, selectable_calls_m14, selectable_calls_m1c, selectable_calls_m20, selectable_calls_accepts, selectable_calls_ready, selectable_calls_prepare, selectable_calls_queue_chosen, selectable_calls_visit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectableCall {
    SelectableCalled called{};
    uint8_t argument_count{};
    SelectableRef arguments[2]{};
    SelectableRef result{};
};
inline constexpr SelectableCall selectable_calls[] = {
    {selectable_calls_sleep, 2, {{selectable_order, 0}, {-1, 9}}, {-1, 0}},
};
// End of reference cases zgnttvmvkq.

// Reference cases, generated: set xspvgnwzgs, 1 case. Do not edit by hand.
enum WaitAttackBuffer : int8_t { wait_attack_unit, wait_attack_order, wait_attack_definition, wait_attack_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WaitAttackRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WaitAttackCase {
    const char* name{};
    WaitAttackRef unit_ptr{};
    WaitAttackRef order_ptr{};
    uint32_t command{};
    WaitAttackRef unit_definition{};
    uint8_t order_state{};
    uint32_t definition_capability{};
    int32_t result{};
};
inline constexpr WaitAttackCase wait_attack_cases[] = {
    {"no weapon", {wait_attack_unit, 0}, {wait_attack_order, 0}, 0u, {wait_attack_definition, 0}, 0u, 0u, 7},
};
// End of reference cases xspvgnwzgs.

// Reference cases, generated: set htqwtqgrqw, 1 case. Do not edit by hand.
enum WaitBuffer : int8_t { wait_unit, wait_order, wait_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WaitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WaitCase {
    const char* name{};
    WaitRef unit_ptr{};
    WaitRef order_ptr{};
    uint32_t command{};
    uint8_t order_state{};
    WaitRef order_target{};
    int32_t result{};
    /// Index into wait_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr WaitCase wait_cases[] = {
    {"armed target", {wait_unit, 0}, {wait_order, 0}, 0u, 0u, {wait_unit, 0}, 1, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WaitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr WaitChange wait_changes[] = {
    {wait_order, 6, 0x18},
};
// End of reference cases htqwtqgrqw.

// Reference cases, generated: set njjnkxwhjs, 1 case. Do not edit by hand.
enum BuildDestructBuffer : int8_t { build_destruct_unit, build_destruct_order, build_destruct_definition, build_destruct_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildDestructRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BuildDestructCase {
    const char* name{};
    BuildDestructRef unit_ptr{};
    BuildDestructRef order_ptr{};
    uint32_t command{};
    BuildDestructRef unit_definition{};
    int32_t order_count{};
    int32_t order_extra{};
    uint32_t definition_capability{};
    int32_t result{};
    /// Index into build_destruct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_destruct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BuildDestructCase build_destruct_cases[] = {
    {"countdown", {build_destruct_unit, 0}, {build_destruct_order, 0}, 0u, {build_destruct_definition, 0}, 0, 0, 14680064u, 1, 0, 3, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildDestructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BuildDestructChange build_destruct_changes[] = {
    {build_destruct_order, 6, 0x02},
    {build_destruct_order, 82, 0x06},
    {build_destruct_order, 85, 0xf0},
};
enum BuildDestructCalled : uint8_t { build_destruct_calls_clear_target, build_destruct_calls_alloc, build_destruct_calls_named, build_destruct_calls_ctor, build_destruct_calls_queue, build_destruct_calls_destroy, build_destruct_calls_free, build_destruct_calls_insert, build_destruct_calls_random, build_destruct_calls_sleep, build_destruct_calls_choose, build_destruct_calls_hit, build_destruct_calls_piece, build_destruct_calls_reach_other, build_destruct_calls_reach_slot, build_destruct_calls_engage, build_destruct_calls_clear_busy, build_destruct_calls_set_busy, build_destruct_calls_stop_audio, build_destruct_calls_activity, build_destruct_calls_replace_bound, build_destruct_calls_issue, build_destruct_calls_assign, build_destruct_calls_scale, build_destruct_calls_script, build_destruct_calls_rewrite, build_destruct_calls_apply_kind, build_destruct_calls_within, build_destruct_calls_span_point, build_destruct_calls_aim, build_destruct_calls_find, build_destruct_calls_detach, build_destruct_calls_drop, build_destruct_calls_reach, build_destruct_calls_m14, build_destruct_calls_m1c, build_destruct_calls_m20, build_destruct_calls_accepts, build_destruct_calls_ready, build_destruct_calls_prepare, build_destruct_calls_queue_chosen, build_destruct_calls_visit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildDestructCall {
    BuildDestructCalled called{};
    uint8_t argument_count{};
    BuildDestructRef arguments[2]{};
    BuildDestructRef result{};
};
inline constexpr BuildDestructCall build_destruct_calls[] = {
    {build_destruct_calls_sleep, 2, {{build_destruct_order, 0}, {-1, 30}}, {-1, 0}},
};
// End of reference cases njjnkxwhjs.

// Reference cases, generated: set qpzsjvpjnr, 1 case. Do not edit by hand.
enum StopBuffer : int8_t { stop_unit, stop_order, stop_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StopRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StopCase {
    const char* name{};
    StopRef unit_ptr{};
    StopRef order_ptr{};
    uint32_t command{};
    StopRef order_target{};
    int32_t result{};
};
inline constexpr StopCase stop_cases[] = {
    {"no target", {stop_unit, 0}, {stop_order, 0}, 0u, {-1, 0}, 5},
};
// End of reference cases qpzsjvpjnr.

// Reference cases, generated: set mtjzrwjqnq, 1 case. Do not edit by hand.
enum DestructFgBuffer : int8_t { destruct_fg_unit, destruct_fg_order, destruct_fg_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DestructFgRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DestructFgCase {
    const char* name{};
    DestructFgRef unit_ptr{};
    DestructFgRef order_ptr{};
    uint32_t command{};
    int32_t order_count{};
    int32_t result{};
    /// Index into destruct_fg_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DestructFgCase destruct_fg_cases[] = {
    {"count spent", {destruct_fg_unit, 0}, {destruct_fg_order, 0}, 0u, 0, 5, 0, 1},
};
enum DestructFgCalled : uint8_t { destruct_fg_calls_clear_target, destruct_fg_calls_alloc, destruct_fg_calls_named, destruct_fg_calls_ctor, destruct_fg_calls_queue, destruct_fg_calls_destroy, destruct_fg_calls_free, destruct_fg_calls_insert, destruct_fg_calls_random, destruct_fg_calls_sleep, destruct_fg_calls_choose, destruct_fg_calls_hit, destruct_fg_calls_piece, destruct_fg_calls_reach_other, destruct_fg_calls_reach_slot, destruct_fg_calls_engage, destruct_fg_calls_clear_busy, destruct_fg_calls_set_busy, destruct_fg_calls_stop_audio, destruct_fg_calls_activity, destruct_fg_calls_replace_bound, destruct_fg_calls_issue, destruct_fg_calls_assign, destruct_fg_calls_scale, destruct_fg_calls_script, destruct_fg_calls_rewrite, destruct_fg_calls_apply_kind, destruct_fg_calls_within, destruct_fg_calls_span_point, destruct_fg_calls_aim, destruct_fg_calls_find, destruct_fg_calls_detach, destruct_fg_calls_drop, destruct_fg_calls_reach, destruct_fg_calls_m14, destruct_fg_calls_m1c, destruct_fg_calls_m20, destruct_fg_calls_accepts, destruct_fg_calls_ready, destruct_fg_calls_prepare, destruct_fg_calls_queue_chosen, destruct_fg_calls_visit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DestructFgCall {
    DestructFgCalled called{};
    uint8_t argument_count{};
    DestructFgRef arguments[3]{};
    DestructFgRef result{};
};
inline constexpr DestructFgCall destruct_fg_calls[] = {
    {destruct_fg_calls_activity, 3, {{destruct_fg_unit, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
};
// End of reference cases mtjzrwjqnq.

// Reference cases, generated: set yrkrynyvvn, 1 case. Do not edit by hand.
enum ParalyzeBuffer : int8_t { paralyze_unit, paralyze_order, paralyze_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ParalyzeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ParalyzeCase {
    const char* name{};
    ParalyzeRef unit_ptr{};
    ParalyzeRef order_ptr{};
    uint32_t command{};
    /// Bit pattern.
    uint32_t unit_build{};
    uint32_t unit_flags{};
    int32_t result{};
};
inline constexpr ParalyzeCase paralyze_cases[] = {
    {"not alive", {paralyze_unit, 0}, {paralyze_order, 0}, 0u, 0x00000000u, 0u, 5},
};
// End of reference cases yrkrynyvvn.

// Reference cases, generated: set nqgsgyxxkh, 1 case. Do not edit by hand.
enum GetBuiltBuffer : int8_t { get_built_unit, get_built_order, get_built_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GetBuiltRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GetBuiltCase {
    const char* name{};
    GetBuiltRef unit_ptr{};
    GetBuiltRef order_ptr{};
    uint32_t command{};
    uint32_t unit_carrier{};
    int32_t result{};
};
inline constexpr GetBuiltCase get_built_cases[] = {
    {"no carrier", {get_built_unit, 0}, {get_built_order, 0}, 0u, 0u, 5},
};
// End of reference cases nqgsgyxxkh.

// Reference cases, generated: set ntygmvqqzq, 1 case. Do not edit by hand.
enum AttackNoMoveBuffer : int8_t { attack_no_move_unit, attack_no_move_order, attack_no_move_definition, attack_no_move_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AttackNoMoveRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AttackNoMoveCase {
    const char* name{};
    AttackNoMoveRef unit_ptr{};
    AttackNoMoveRef order_ptr{};
    uint32_t command{};
    AttackNoMoveRef unit_definition{};
    uint32_t definition_capability{};
    int32_t result{};
};
inline constexpr AttackNoMoveCase attack_no_move_cases[] = {
    {"capability off", {attack_no_move_unit, 0}, {attack_no_move_order, 0}, 0u, {attack_no_move_definition, 0}, 0u, 5},
};
// End of reference cases ntygmvqqzq.

// Reference cases, generated: set twhxxsskkv, 1 case. Do not edit by hand.
enum ActivateBuffer : int8_t { activate_unit, activate_order, activate_definition, activate_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ActivateRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ActivateCase {
    const char* name{};
    ActivateRef unit_ptr{};
    ActivateRef order_ptr{};
    uint32_t command{};
    ActivateRef unit_definition{};
    uint32_t definition_capability{};
    int32_t result{};
};
inline constexpr ActivateCase activate_cases[] = {
    {"capability off", {activate_unit, 0}, {activate_order, 0}, 0u, {activate_definition, 0}, 0u, 5},
};
// End of reference cases twhxxsskkv.

// Reference cases, generated: set tgwhhyksqt, 1 case. Do not edit by hand.
enum DeactivateBuffer : int8_t { deactivate_unit, deactivate_order, deactivate_definition, deactivate_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DeactivateRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DeactivateCase {
    const char* name{};
    DeactivateRef unit_ptr{};
    DeactivateRef order_ptr{};
    uint32_t command{};
    DeactivateRef unit_definition{};
    uint32_t unit_flags{};
    /// Bit pattern.
    uint32_t definition_cloak_cost{};
    int32_t result{};
};
inline constexpr DeactivateCase deactivate_cases[] = {
    {"no cloak cost", {deactivate_unit, 0}, {deactivate_order, 0}, 0u, {deactivate_definition, 0}, 0u, 0x00000000u, 5},
};
// End of reference cases tgwhhyksqt.

// Reference cases, generated: set yyzkhznvgj, 1 case. Do not edit by hand.
enum CloakOnBuffer : int8_t { cloak_on_unit, cloak_on_order, cloak_on_definition, cloak_on_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloakOnRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CloakOnCase {
    const char* name{};
    CloakOnRef unit_ptr{};
    CloakOnRef order_ptr{};
    uint32_t command{};
    CloakOnRef unit_definition{};
    uint32_t unit_flags{};
    /// Bit pattern.
    uint32_t definition_cloak_cost{};
    int32_t result{};
};
inline constexpr CloakOnCase cloak_on_cases[] = {
    {"no cloak cost", {cloak_on_unit, 0}, {cloak_on_order, 0}, 0u, {cloak_on_definition, 0}, 0u, 0x00000000u, 5},
};
// End of reference cases yyzkhznvgj.

// Reference cases, generated: set qtqymtrjjy, 1 case. Do not edit by hand.
enum CloakOffBuffer : int8_t { cloak_off_unit, cloak_off_order, cloak_off_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloakOffRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CloakOffCase {
    const char* name{};
    CloakOffRef unit_ptr{};
    CloakOffRef order_ptr{};
    uint32_t command{};
    uint32_t unit_flags{};
    int32_t order_count{};
    int32_t result{};
    /// Index into cloak_off_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr CloakOffCase cloak_off_cases[] = {
    {"move order one", {cloak_off_unit, 0}, {cloak_off_order, 0}, 0u, 0u, 1, 5, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloakOffChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CloakOffChange cloak_off_changes[] = {
    {cloak_off_unit, 306, 0x01},
};
// End of reference cases qtqymtrjjy.

// Reference cases, generated: set mvkjxmwxvy, 1 case. Do not edit by hand.
enum StandingMoveBuffer : int8_t { standing_move_unit, standing_move_order, standing_move_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StandingMoveRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StandingMoveCase {
    const char* name{};
    StandingMoveRef unit_ptr{};
    StandingMoveRef order_ptr{};
    uint32_t command{};
    uint32_t unit_flags{};
    int32_t order_count{};
    int32_t result{};
    /// Index into standing_move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr StandingMoveCase standing_move_cases[] = {
    {"fire order two", {standing_move_unit, 0}, {standing_move_order, 0}, 0u, 0u, 2, 5, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StandingMoveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr StandingMoveChange standing_move_changes[] = {
    {standing_move_unit, 306, 0x08},
};
// End of reference cases mvkjxmwxvy.

// Reference cases, generated: set xhptjtkjxg, 1 case. Do not edit by hand.
enum StandingFireBuffer : int8_t { standing_fire_unit, standing_fire_order, standing_fire_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StandingFireRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StandingFireCase {
    const char* name{};
    StandingFireRef unit_ptr{};
    StandingFireRef order_ptr{};
    uint32_t command{};
    uint32_t unit_flags{};
    int32_t order_count{};
    int32_t result{};
    /// Index into standing_fire_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr StandingFireCase standing_fire_cases[] = {
    {"rewrite leaves hold clear", {standing_fire_unit, 0}, {standing_fire_order, 0}, 0u, 0u, 0, 5, 0, 1},
};
enum StandingFireCalled : uint8_t { standing_fire_calls_clear_target, standing_fire_calls_alloc, standing_fire_calls_named, standing_fire_calls_ctor, standing_fire_calls_queue, standing_fire_calls_destroy, standing_fire_calls_free, standing_fire_calls_insert, standing_fire_calls_random, standing_fire_calls_sleep, standing_fire_calls_choose, standing_fire_calls_hit, standing_fire_calls_piece, standing_fire_calls_reach_other, standing_fire_calls_reach_slot, standing_fire_calls_engage, standing_fire_calls_clear_busy, standing_fire_calls_set_busy, standing_fire_calls_stop_audio, standing_fire_calls_activity, standing_fire_calls_replace_bound, standing_fire_calls_issue, standing_fire_calls_assign, standing_fire_calls_scale, standing_fire_calls_script, standing_fire_calls_rewrite, standing_fire_calls_apply_kind, standing_fire_calls_within, standing_fire_calls_span_point, standing_fire_calls_aim, standing_fire_calls_find, standing_fire_calls_detach, standing_fire_calls_drop, standing_fire_calls_reach, standing_fire_calls_m14, standing_fire_calls_m1c, standing_fire_calls_m20, standing_fire_calls_accepts, standing_fire_calls_ready, standing_fire_calls_prepare, standing_fire_calls_queue_chosen, standing_fire_calls_visit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StandingFireCall {
    StandingFireCalled called{};
    uint8_t argument_count{};
    StandingFireRef arguments[2]{};
    StandingFireRef result{};
};
inline constexpr StandingFireCall standing_fire_calls[] = {
    {standing_fire_calls_rewrite, 2, {{standing_fire_unit, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases xhptjtkjxg.

// Reference cases, generated: set ntzwmrzjkk, 1 case. Do not edit by hand.
enum KamikazeBuffer : int8_t { kamikaze_unit, kamikaze_order, kamikaze_definition, kamikaze_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KamikazeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct KamikazeCase {
    const char* name{};
    KamikazeRef unit_ptr{};
    KamikazeRef order_ptr{};
    uint32_t command{};
    uint32_t ecx{};
    KamikazeRef unit_definition{};
    uint32_t unit_flags{};
    KamikazeRef order_target{};
    int32_t order_count{};
    uint32_t definition_trait{};
    int32_t result{};
    /// Index into kamikaze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into kamikaze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr KamikazeCase kamikaze_cases[] = {
    {"no weapons", {kamikaze_unit, 0}, {kamikaze_order, 0}, 0u, 0u, {kamikaze_definition, 0}, 0u, {-1, 0}, 0, 0u, 2, 0, 1, 0, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct KamikazeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr KamikazeChange kamikaze_changes[] = {
    {kamikaze_order, 78, 0x02},
};
enum KamikazeCalled : uint8_t { kamikaze_calls_clear_target, kamikaze_calls_alloc, kamikaze_calls_named, kamikaze_calls_ctor, kamikaze_calls_queue, kamikaze_calls_destroy, kamikaze_calls_free, kamikaze_calls_insert, kamikaze_calls_random, kamikaze_calls_sleep, kamikaze_calls_choose, kamikaze_calls_hit, kamikaze_calls_piece, kamikaze_calls_reach_other, kamikaze_calls_reach_slot, kamikaze_calls_engage, kamikaze_calls_clear_busy, kamikaze_calls_set_busy, kamikaze_calls_stop_audio, kamikaze_calls_activity, kamikaze_calls_replace_bound, kamikaze_calls_issue, kamikaze_calls_assign, kamikaze_calls_scale, kamikaze_calls_script, kamikaze_calls_rewrite, kamikaze_calls_apply_kind, kamikaze_calls_within, kamikaze_calls_span_point, kamikaze_calls_aim, kamikaze_calls_find, kamikaze_calls_detach, kamikaze_calls_drop, kamikaze_calls_reach, kamikaze_calls_m14, kamikaze_calls_m1c, kamikaze_calls_m20, kamikaze_calls_accepts, kamikaze_calls_ready, kamikaze_calls_prepare, kamikaze_calls_queue_chosen, kamikaze_calls_visit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct KamikazeCall {
    KamikazeCalled called{};
    uint8_t argument_count{};
    KamikazeRef arguments[6]{};
    KamikazeRef result{};
};
inline constexpr KamikazeCall kamikaze_calls[] = {
    {kamikaze_calls_choose, 6, {{-2, 0}, {-1, 3}, {kamikaze_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 3141627}},
    {kamikaze_calls_apply_kind, 2, {{kamikaze_order, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases ntzwmrzjkk.

// Reference cases, generated: set pvkyjgnyjk, 1 case. Do not edit by hand.
enum WanderBuffer : int8_t { wander_unit, wander_order, wander_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WanderRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WanderCase {
    const char* name{};
    WanderRef unit_ptr{};
    WanderRef order_ptr{};
    uint32_t command{};
    uint32_t unit_carrier{};
    int32_t result{};
};
inline constexpr WanderCase wander_cases[] = {
    {"already carried", {wander_unit, 0}, {wander_order, 0}, 0u, 1u, 7},
};
// End of reference cases pvkyjgnyjk.

// Reference cases, generated: set rnhqxpzzxm, 1 case. Do not edit by hand.
enum FormationBuffer : int8_t { formation_unit, formation_order, formation_definition, formation_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FormationRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FormationCase {
    const char* name{};
    FormationRef unit_ptr{};
    FormationRef order_ptr{};
    uint32_t command{};
    FormationRef unit_definition{};
    uint32_t unit_pos_x{};
    uint32_t unit_pos_z{};
    uint8_t order_state{};
    uint32_t order_point_x{};
    uint32_t order_point_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    uint16_t definition_leash{};
    int32_t result{};
    /// Index into formation_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into formation_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FormationCase formation_cases[] = {
    {"state 3 inside the leash", {formation_unit, 0}, {formation_order, 0}, 0u, {formation_definition, 0}, 196608u, 0u, 3u, 0u, 0u, 0, 4, 0u, 4, 0, 1, 0, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FormationChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FormationChange formation_changes[] = {
    {formation_order, 5, 0x00},
};
enum FormationCalled : uint8_t { formation_calls_clear_target, formation_calls_alloc, formation_calls_named, formation_calls_ctor, formation_calls_queue, formation_calls_destroy, formation_calls_free, formation_calls_insert, formation_calls_random, formation_calls_sleep, formation_calls_choose, formation_calls_hit, formation_calls_piece, formation_calls_reach_other, formation_calls_reach_slot, formation_calls_engage, formation_calls_clear_busy, formation_calls_set_busy, formation_calls_stop_audio, formation_calls_activity, formation_calls_replace_bound, formation_calls_issue, formation_calls_assign, formation_calls_scale, formation_calls_script, formation_calls_rewrite, formation_calls_apply_kind, formation_calls_within, formation_calls_span_point, formation_calls_aim, formation_calls_find, formation_calls_detach, formation_calls_drop, formation_calls_reach, formation_calls_m14, formation_calls_m1c, formation_calls_m20, formation_calls_accepts, formation_calls_ready, formation_calls_prepare, formation_calls_queue_chosen, formation_calls_visit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FormationCall {
    FormationCalled called{};
    uint8_t argument_count{};
    FormationRef arguments[3]{};
    FormationRef result{};
};
inline constexpr FormationCall formation_calls[] = {
    {formation_calls_within, 3, {{formation_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {formation_calls_within, 3, {{formation_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
};
// End of reference cases rnhqxpzzxm.

// Reference cases, generated: set sngvsjtrzx, 1 case. Do not edit by hand.
enum MoveGroundBuffer : int8_t { move_ground_unit, move_ground_order, move_ground_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MoveGroundRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MoveGroundCase {
    const char* name{};
    MoveGroundRef unit_ptr{};
    MoveGroundRef order_ptr{};
    uint32_t command{};
    uint32_t unit_carrier{};
    MoveGroundRef order_target{};
    int32_t result{};
};
inline constexpr MoveGroundCase move_ground_cases[] = {
    {"carrier is the target", {move_ground_unit, 0}, {move_ground_order, 0}, 0u, 0u, {-1, 0}, 5},
};
// End of reference cases sngvsjtrzx.

// Reference cases, generated: set mvsxvpppsm, 1 case. Do not edit by hand.
enum ParkBuffer : int8_t { park_unit, park_order, park_made };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ParkRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ParkCase {
    const char* name{};
    ParkRef unit_ptr{};
    ParkRef order_ptr{};
    uint32_t command{};
    uint32_t unit_head{};
    int32_t result{};
};
inline constexpr ParkCase park_cases[] = {
    {"no head word", {park_unit, 0}, {park_order, 0}, 0u, 0u, 7},
};
// End of reference cases mvsxvpppsm.
// Reference cases, generated: set rrryrmwqjv, 2 cases. Do not edit by hand.
enum PassengerCheckBuffer : int8_t { passenger_check_unit, passenger_check_order, passenger_check_ship };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PassengerCheckRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PassengerCheckCase {
    const char* name{};
    PassengerCheckRef unit_ptr{};
    PassengerCheckRef order_ptr{};
    uint32_t command{};
    uint32_t unit_carrier{};
    PassengerCheckRef order_target{};
    int32_t ship_pos_x{};
    int32_t ship_pos_y{};
    int32_t ship_pos_z{};
    int32_t result{};
    /// Index into passenger_check_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into passenger_check_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PassengerCheckCase passenger_check_cases[] = {
    {"carrier rejects passenger", {passenger_check_unit, 0}, {passenger_check_order, 0}, 0u, 0u, {passenger_check_ship, 0}, 13631488, 2883584, 85983232, 8, 0, 0, 0, 1},
    {"carrier accepts passenger but has no pickup order", {passenger_check_unit, 0}, {passenger_check_order, 0}, 0u, 0u, {passenger_check_ship, 0}, 13631488, 2883584, 85983232, 8, 0, 4, 1, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PassengerCheckChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PassengerCheckChange passenger_check_changes[] = {
    {passenger_check_order, 36, 0xd0},
    {passenger_check_order, 40, 0x2c},
    {passenger_check_order, 44, 0x20},
    {passenger_check_order, 45, 0x05},
};
enum PassengerCheckCalled : uint8_t { passenger_check_calls_can_load };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PassengerCheckCall {
    PassengerCheckCalled called{};
    uint8_t argument_count{};
    PassengerCheckRef arguments[2]{};
    PassengerCheckRef result{};
};
inline constexpr PassengerCheckCall passenger_check_calls[] = {
    {passenger_check_calls_can_load, 2, {{passenger_check_ship, 0}, {passenger_check_unit, 0}}, {-1, 0}},
    {passenger_check_calls_can_load, 2, {{passenger_check_ship, 0}, {passenger_check_unit, 0}}, {-1, 1}},
};
// End of reference cases rrryrmwqjv.
// clang-format on

namespace orders = oa::kingdoms::sim::orders;

template <typename Change>
void expect_bytes(
    const void* before,
    const void* after,
    uint32_t size,
    int8_t buffer,
    const Change* rows,
    uint32_t first,
    uint32_t count
) {
    const auto* oldb = static_cast<const uint8_t*>(before);
    const auto* newb = static_cast<const uint8_t*>(after);
    for (uint32_t offset = 0; offset < size; ++offset) {
        if (oldb[offset] == newb[offset])
            continue;
        bool found = false;
        for (uint32_t index = 0; index < count; ++index) {
            const Change& row = rows[first + index];
            if (row.buffer != buffer || row.offset != offset)
                continue;
            OA_CHECK(newb[offset] == row.value);
            found = true;
        }
        OA_CHECK(found);
    }
    for (uint32_t index = 0; index < count; ++index) {
        const Change& row = rows[first + index];
        if (row.buffer != buffer)
            continue;
        OA_CHECK(row.offset < size);
        OA_CHECK(newb[row.offset] == row.value);
    }
}

void expect_unchanged(const void* before, const void* after, uint32_t size) {
    OA_CHECK(std::memcmp(before, after, size) == 0);
}

void snap(const void* object, uint8_t* out, uint32_t size) {
    std::memcpy(out, object, size);
}

void check_recorded() {
    {
        const LandCase& recorded = land_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.flags = recorded.unit_flags;
        uint8_t unit_before[sizeof unit];
        uint8_t order_before[sizeof order];
        snap(&unit, unit_before, sizeof unit);
        snap(&order, order_before, sizeof order);
        const int32_t result =
            orders::sim_try_vtol_land_if_can(item.env, unit, definition, order, recorded.command);
        OA_CHECK(result == recorded.result);
        expect_unchanged(unit_before, &unit, sizeof unit);
        expect_unchanged(order_before, &order, sizeof order);
        OA_CHECK(item.clears.size() == recorded.call_count);
        for (uint32_t index = 0; index < recorded.call_count; ++index) {
            const LandCall& call = land_calls[recorded.first_call + index];
            OA_CHECK(call.called == land_calls_clear_target);
            OA_CHECK(item.clears[index] == static_cast<uint32_t>(call.arguments[1].offset));
        }
    }
    {
        const CarriedCase& recorded = carried_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        unit.flags = recorded.unit_flags;
        uint8_t unit_before[sizeof unit];
        uint8_t order_before[sizeof order];
        snap(&unit, unit_before, sizeof unit);
        snap(&order, order_before, sizeof order);
        OA_CHECK(
            orders::sim_order_be_carried(item.env, unit, order, recorded.command) == recorded.result
        );
        expect_bytes(
            unit_before,
            &unit,
            sizeof unit,
            carried_unit,
            carried_changes,
            recorded.first_change,
            recorded.change_count
        );
        expect_unchanged(order_before, &order, sizeof order);
    }
    {
        const SelectableCase& recorded = selectable_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        order.state = recorded.order_state;
        order.count = recorded.order_count;
        order.extra = recorded.order_extra;
        uint8_t order_before[sizeof order];
        snap(&order, order_before, sizeof order);
        OA_CHECK(
            orders::sim_order_make_selectable(item.env, unit, order, recorded.command) ==
            recorded.result
        );
        expect_unchanged(order_before, &order, sizeof order);
        OA_CHECK(item.sleeps.size() == recorded.call_count);
        OA_CHECK(selectable_calls[0].called == selectable_calls_sleep);
        OA_CHECK(item.sleeps[0] == selectable_calls[0].arguments[1].offset);
    }
    {
        const WaitAttackCase& recorded = wait_attack_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        order.state = recorded.order_state;
        definition.capability_flags = recorded.definition_capability;
        uint8_t unit_before[sizeof unit];
        uint8_t order_before[sizeof order];
        snap(&unit, unit_before, sizeof unit);
        snap(&order, order_before, sizeof order);
        OA_CHECK(
            orders::sim_order_wait_for_attack(
                item.env, unit, definition, order, recorded.command
            ) == recorded.result
        );
        expect_unchanged(unit_before, &unit, sizeof unit);
        expect_unchanged(order_before, &order, sizeof order);
        OA_CHECK(item.chooses == 0);
    }
    {
        const WaitCase& recorded = wait_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        order.state = recorded.order_state;
        order.target = 1;
        item.by_ref[1] = &unit;
        uint8_t order_before[sizeof order];
        snap(&order, order_before, sizeof order);
        OA_CHECK(
            orders::sim_order_wait(item.env, unit, order, recorded.command) == recorded.result
        );
        expect_bytes(
            order_before,
            &order,
            sizeof order,
            wait_order,
            wait_changes,
            recorded.first_change,
            recorded.change_count
        );
    }
    {
        const BuildDestructCase& recorded = build_destruct_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        order.count = recorded.order_count;
        order.extra = recorded.order_extra;
        definition.capability_flags = recorded.definition_capability;
        uint8_t order_before[sizeof order];
        snap(&order, order_before, sizeof order);
        OA_CHECK(
            orders::sim_order_build_weapon_and_self_destruct(
                item.env, unit, definition, order, recorded.command
            ) == recorded.result
        );
        expect_bytes(
            order_before,
            &order,
            sizeof order,
            build_destruct_order,
            build_destruct_changes,
            recorded.first_change,
            recorded.change_count
        );
        OA_CHECK(item.sleeps.size() == recorded.call_count);
        OA_CHECK(build_destruct_calls[0].called == build_destruct_calls_sleep);
        OA_CHECK(item.sleeps[0] == build_destruct_calls[0].arguments[1].offset);
    }
    {
        const StopCase& recorded = stop_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        order.target = static_cast<uint32_t>(recorded.order_target.offset);
        uint8_t unit_before[sizeof unit];
        uint8_t order_before[sizeof order];
        snap(&unit, unit_before, sizeof unit);
        snap(&order, order_before, sizeof order);
        OA_CHECK(
            orders::sim_order_stop(item.env, unit, definition, order, recorded.command) ==
            recorded.result
        );
        expect_unchanged(unit_before, &unit, sizeof unit);
        expect_unchanged(order_before, &order, sizeof order);
    }
    {
        const DestructFgCase& recorded = destruct_fg_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        order.count = recorded.order_count;
        uint8_t unit_before[sizeof unit];
        uint8_t order_before[sizeof order];
        snap(&unit, unit_before, sizeof unit);
        snap(&order, order_before, sizeof order);
        OA_CHECK(
            orders::sim_order_self_destruct_fg(item.env, unit, order, recorded.command) ==
            recorded.result
        );
        expect_unchanged(unit_before, &unit, sizeof unit);
        expect_unchanged(order_before, &order, sizeof order);
        OA_CHECK(item.activities == static_cast<int>(recorded.call_count));
        OA_CHECK(destruct_fg_calls[0].called == destruct_fg_calls_activity);
        OA_CHECK(
            item.activity_bits == static_cast<uint8_t>(destruct_fg_calls[0].arguments[1].offset)
        );
        OA_CHECK(
            item.activity_mode == static_cast<uint32_t>(destruct_fg_calls[0].arguments[2].offset)
        );
    }
    {
        const ParalyzeCase& recorded = paralyze_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        std::memcpy(&unit.build_remaining, &recorded.unit_build, sizeof recorded.unit_build);
        unit.flags = recorded.unit_flags;
        uint8_t unit_before[sizeof unit];
        uint8_t order_before[sizeof order];
        snap(&unit, unit_before, sizeof unit);
        snap(&order, order_before, sizeof order);
        OA_CHECK(
            orders::sim_order_paralyze(item.env, unit, definition, order, recorded.command) ==
            recorded.result
        );
        expect_unchanged(unit_before, &unit, sizeof unit);
        expect_unchanged(order_before, &order, sizeof order);
        OA_CHECK(item.issued.empty());
    }
    {
        const GetBuiltCase& recorded = get_built_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        unit.carrier = recorded.unit_carrier;
        uint8_t unit_before[sizeof unit];
        uint8_t order_before[sizeof order];
        snap(&unit, unit_before, sizeof unit);
        snap(&order, order_before, sizeof order);
        OA_CHECK(
            orders::sim_order_get_built(item.env, unit, order, recorded.command) == recorded.result
        );
        expect_unchanged(unit_before, &unit, sizeof unit);
        expect_unchanged(order_before, &order, sizeof order);
    }
    {
        const AttackNoMoveCase& recorded = attack_no_move_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        definition.capability_flags = recorded.definition_capability;
        OA_CHECK(
            orders::sim_order_attack_no_move(item.env, unit, definition, order, recorded.command) ==
            recorded.result
        );
        OA_CHECK(item.activities == 0);
    }
    {
        const ActivateCase& recorded = activate_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        definition.capability_flags = recorded.definition_capability;
        OA_CHECK(
            orders::sim_order_activate(item.env, unit, definition, order, recorded.command) ==
            recorded.result
        );
        OA_CHECK(item.activities == 0);
    }
    {
        const DeactivateCase& recorded = deactivate_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.flags = recorded.unit_flags;
        std::memcpy(
            &definition.cloak_cost, &recorded.definition_cloak_cost, sizeof definition.cloak_cost
        );
        uint8_t unit_before[sizeof unit];
        snap(&unit, unit_before, sizeof unit);
        OA_CHECK(
            orders::sim_order_deactivate(item.env, unit, definition, order, recorded.command) ==
            recorded.result
        );
        expect_unchanged(unit_before, &unit, sizeof unit);
        OA_CHECK(item.script.empty());
    }
    {
        const CloakOnCase& recorded = cloak_on_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.flags = recorded.unit_flags;
        std::memcpy(
            &definition.cloak_cost, &recorded.definition_cloak_cost, sizeof definition.cloak_cost
        );
        uint8_t unit_before[sizeof unit];
        snap(&unit, unit_before, sizeof unit);
        OA_CHECK(
            orders::sim_order_cloak_on(item.env, unit, definition, order, recorded.command) ==
            recorded.result
        );
        expect_unchanged(unit_before, &unit, sizeof unit);
        OA_CHECK(item.script.empty());
    }
    {
        const CloakOffCase& recorded = cloak_off_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        unit.flags = recorded.unit_flags;
        order.count = recorded.order_count;
        uint8_t unit_before[sizeof unit];
        snap(&unit, unit_before, sizeof unit);
        OA_CHECK(
            orders::sim_order_cloak_off(item.env, unit, order, recorded.command) == recorded.result
        );
        expect_bytes(
            unit_before,
            &unit,
            sizeof unit,
            cloak_off_unit,
            cloak_off_changes,
            recorded.first_change,
            recorded.change_count
        );
    }
    {
        const StandingMoveCase& recorded = standing_move_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        unit.flags = recorded.unit_flags;
        order.count = recorded.order_count;
        uint8_t unit_before[sizeof unit];
        snap(&unit, unit_before, sizeof unit);
        OA_CHECK(
            orders::sim_order_standing_move_order(item.env, unit, order, recorded.command) ==
            recorded.result
        );
        expect_bytes(
            unit_before,
            &unit,
            sizeof unit,
            standing_move_unit,
            standing_move_changes,
            recorded.first_change,
            recorded.change_count
        );
    }
    {
        const StandingFireCase& recorded = standing_fire_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        unit.flags = recorded.unit_flags;
        order.count = recorded.order_count;
        uint8_t unit_before[sizeof unit];
        snap(&unit, unit_before, sizeof unit);
        OA_CHECK(
            orders::sim_order_standing_fire_order(item.env, unit, order, recorded.command) ==
            recorded.result
        );
        expect_unchanged(unit_before, &unit, sizeof unit);
        OA_CHECK(item.rewrite_modes.size() == recorded.call_count);
        OA_CHECK(standing_fire_calls[0].called == standing_fire_calls_rewrite);
        OA_CHECK(item.rewrite_modes[0] == standing_fire_calls[0].arguments[1].offset);
    }
    {
        const KamikazeCase& recorded = kamikaze_cases[0];
        World item{};
        bind(item);
        item.write_kind = false;
        item.choose_byte = 1;
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.flags = recorded.unit_flags;
        order.count = recorded.order_count;
        order.target = 0;
        definition.trait_flags = recorded.definition_trait;
        uint8_t order_before[sizeof order];
        snap(&order, order_before, sizeof order);
        OA_CHECK(
            orders::sim_order_attack_kamikaze(
                item.env, unit, definition, order, recorded.command
            ) == recorded.result
        );
        expect_bytes(
            order_before,
            &order,
            sizeof order,
            kamikaze_order,
            kamikaze_changes,
            recorded.first_change,
            recorded.change_count
        );
        OA_CHECK(item.choose_codes.size() == 1);
        OA_CHECK(kamikaze_calls[0].called == kamikaze_calls_choose);
        OA_CHECK(
            item.choose_codes[0] == static_cast<uint8_t>(kamikaze_calls[0].arguments[1].offset)
        );
        OA_CHECK(kamikaze_calls[0].result.buffer == -1);
        OA_CHECK(kamikaze_calls[1].called == kamikaze_calls_apply_kind);
        OA_CHECK(item.applied_kinds.size() == 1);
        OA_CHECK(
            item.applied_kinds[0] == static_cast<uint8_t>(kamikaze_calls[1].arguments[1].offset)
        );
    }
    {
        const WanderCase& recorded = wander_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.carrier = recorded.unit_carrier;
        uint8_t unit_before[sizeof unit];
        uint8_t order_before[sizeof order];
        snap(&unit, unit_before, sizeof unit);
        snap(&order, order_before, sizeof order);
        OA_CHECK(
            orders::sim_order_standby_wander_and_move_ground_formation(
                item.env, unit, definition, order, recorded.command
            ) == recorded.result
        );
        expect_unchanged(unit_before, &unit, sizeof unit);
        expect_unchanged(order_before, &order, sizeof order);
    }
    {
        const FormationCase& recorded = formation_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.pos_x = static_cast<int32_t>(recorded.unit_pos_x);
        unit.pos_z = static_cast<int32_t>(recorded.unit_pos_z);
        order.state = recorded.order_state;
        order.pos_x = static_cast<int32_t>(recorded.order_point_x);
        order.pos_z = static_cast<int32_t>(recorded.order_point_z);
        order.mark_x = recorded.order_mark_x;
        order.mark_z = recorded.order_mark_z;
        definition.maneuver_leash = recorded.definition_leash;
        uint8_t order_before[sizeof order];
        snap(&order, order_before, sizeof order);
        OA_CHECK(
            orders::sim_order_move_ground_formation_standby(
                item.env, unit, definition, order, recorded.command
            ) == recorded.result
        );
        expect_bytes(
            order_before,
            &order,
            sizeof order,
            formation_order,
            formation_changes,
            recorded.first_change,
            recorded.change_count
        );
        OA_CHECK(item.within_modes.size() == recorded.call_count);
        OA_CHECK(item.queued == 0);
        for (uint32_t index = 0; index < recorded.call_count; ++index) {
            const FormationCall& call = formation_calls[recorded.first_call + index];
            OA_CHECK(call.called == formation_calls_within);
            OA_CHECK(item.within_modes[index] == static_cast<int32_t>(call.arguments[1].offset));
            OA_CHECK(item.within_limits[index] == static_cast<int32_t>(call.arguments[2].offset));
            OA_CHECK(call.result.offset == 0);
        }
    }
    {
        const MoveGroundCase& recorded = move_ground_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        unit.carrier = recorded.unit_carrier;
        order.target = static_cast<uint32_t>(recorded.order_target.offset);
        uint8_t unit_before[sizeof unit];
        uint8_t order_before[sizeof order];
        snap(&unit, unit_before, sizeof unit);
        snap(&order, order_before, sizeof order);
        OA_CHECK(
            orders::sim_order_move_ground(item.env, unit, order, recorded.command) ==
            recorded.result
        );
        expect_unchanged(unit_before, &unit, sizeof unit);
        expect_unchanged(order_before, &order, sizeof order);
    }
    for (const auto& recorded : passenger_check_cases) {
        World item{};
        bind(item);
        KingdomsUnit passenger{};
        KingdomsUnit ship{};
        KingdomsOrder order{};
        passenger.carrier = recorded.unit_carrier;
        ship.pos_x = recorded.ship_pos_x;
        ship.pos_y = recorded.ship_pos_y;
        ship.pos_z = recorded.ship_pos_z;
        item.by_ref[1] = &ship;
        order.target = 1;
        const auto& call = passenger_check_calls[recorded.first_call];
        item.load_answer = static_cast<int32_t>(call.result.offset);
        const auto before = order;
        const auto ship_before = ship;
        const auto passenger_before = passenger;
        OA_CHECK(
            orders::sim_order_move_ground(item.env, passenger, order, recorded.command) ==
            recorded.result
        );
        OA_CHECK(call.called == passenger_check_calls_can_load);
        OA_CHECK(item.load_arguments.size() == recorded.call_count * call.argument_count);
        for (size_t i = 0; i < item.load_arguments.size() && i < call.argument_count; ++i) {
            const auto buffer = call.arguments[i].buffer;
            OA_CHECK(buffer == passenger_check_ship || buffer == passenger_check_unit);
            OA_CHECK(
                item.load_arguments[i] == (buffer == passenger_check_ship ? &ship : &passenger)
            );
        }
        expect_unchanged(&ship_before, &ship, sizeof ship);
        expect_unchanged(&passenger_before, &passenger, sizeof passenger);
        expect_bytes(
            &before,
            &order,
            sizeof order,
            passenger_check_order,
            passenger_check_changes,
            recorded.first_change,
            recorded.change_count
        );
    }
    {
        const ParkCase& recorded = park_cases[0];
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.motion = recorded.unit_head;
        uint8_t unit_before[sizeof unit];
        uint8_t order_before[sizeof order];
        snap(&unit, unit_before, sizeof unit);
        snap(&order, order_before, sizeof order);
        OA_CHECK(
            orders::sim_order_park(item.env, unit, definition, order, recorded.command) ==
            recorded.result
        );
        expect_unchanged(unit_before, &unit, sizeof unit);
        expect_unchanged(order_before, &order, sizeof order);
        OA_CHECK(item.within_n == 0);
    }
}

void prepare_credit(
    World& item,
    KingdomsUnit& unit,
    KingdomsUnit& credit,
    KingdomsUnitDef& definition,
    KingdomsPlayer& seat,
    KingdomsOrder& order
) {
    arm_credit(unit, credit, definition, seat);
    item.by_ref[1] = &credit;
    item.player = &seat;
    item.other_def = &definition;
    order.extra = -1;
    order.state = 2;
}

void ready_ground(
    World& item,
    KingdomsUnit& unit,
    KingdomsUnit& target,
    KingdomsOrder& node,
    KingdomsOrder& order,
    const KingdomsUnitDef& definition
) {
    unit.carrier = 0;
    target.pos_x = 10;
    node.kind = 5;
    item.by_ref[1] = &target;
    item.order_ref[2] = &node;
    target.node_list = 2;
    item.other_def = &definition;
    order.target = 1;
    order.state = 1;
}

void check_pins() {
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        unit.pos_x = 123;
        unit.pos_y = 456;
        unit.pos_z = -789;
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.flags = occupy_water;
        definition.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
        OA_CHECK(orders::sim_try_vtol_land_if_can(item.env, unit, definition, order, 0) == 5);
        OA_CHECK(item.spec.position != nullptr);
        OA_CHECK((item.order_position == std::array<int32_t, 3>{123, 456, -789}));
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        order.extra = 3;
        order.count = 0;
        OA_CHECK(orders::sim_order_make_selectable(item.env, unit, order, 0) == 5);
        OA_CHECK(item.sleeps.empty());
        order.extra = 0;
        order.state = 1;
        OA_CHECK(orders::sim_order_make_selectable(item.env, unit, order, 0) == 5);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit units[3] = {};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        definition.capability_flags = OA_KINGDOMS_CAP_WEAPON1;
        unit.seat = 1;
        units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
        units[1].type_index = 4;
        units[1].seat = 2;
        units[1].pos_x = 10500000;
        units[2].flags = OA_KINGDOMS_UNIT_ALIVE;
        units[2].type_index = 4;
        units[2].seat = 3;
        units[2].pos_x = 11000000;
        order.state = 1;
        order.count = 4;
        item.env.units_begin = units;
        item.env.units_end = units + 2;
        item.random_state = 1;
        item.choose_byte = 1;
        OA_CHECK(orders::sim_order_wait_for_attack(item.env, unit, definition, order, 0) == 0);
        OA_CHECK(item.spec.target == &units[2]);
        OA_CHECK(item.choose_codes[0] == 3);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit units[3] = {};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        definition.capability_flags = OA_KINGDOMS_CAP_WEAPON1;
        unit.seat = 1;
        units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
        units[1].type_index = 4;
        units[1].seat = 2;
        units[2].flags = OA_KINGDOMS_UNIT_ALIVE;
        units[2].type_index = 4;
        units[2].seat = 3;
        order.state = 1;
        order.count = 4;
        item.env.units_begin = units;
        item.env.units_end = units + 2;
        item.choose_byte = 1;
        OA_CHECK(orders::sim_order_wait_for_attack(item.env, unit, definition, order, 0) == 0);
        OA_CHECK(item.spec.target == &units[2]);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        definition.capability_flags = OA_KINGDOMS_CAP_SELF_DESTRUCT;
        order.extra = static_cast<int32_t>(0xf0000000u);
        order.count = 0;
        item.random_state = 16807;
        OA_CHECK(
            orders::sim_order_build_weapon_and_self_destruct(
                item.env, unit, definition, order, 0
            ) == 1
        );
        OA_CHECK(order.count == 1);
        OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 4);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit target{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        target.flags = OA_KINGDOMS_UNIT_ALIVE;
        item.by_ref[1] = &target;
        order.target = 1;
        order.state = 1;
        item.piece_byte = 0;
        unit.weapons[1].weapon = 1;
        unit.weapons[2].weapon = 1;
        OA_CHECK(orders::sim_order_stop(item.env, unit, definition, order, 0) == 1);
        OA_CHECK(item.busy_cleared.size() == 1 && item.busy_cleared[0] == 3);
        OA_CHECK(order.pieces == 0x140068u);
        OA_CHECK(item.engage_slots.size() == 3);
        OA_CHECK(
            item.engage_slots[0] == 0 && item.engage_slots[1] == 1 && item.engage_slots[2] == 2
        );
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit target{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        target.flags = OA_KINGDOMS_UNIT_ALIVE;
        item.by_ref[1] = &target;
        order.target = 1;
        order.state = 2;
        order.next = 0;
        item.random_state = 16807;
        OA_CHECK(orders::sim_order_stop(item.env, unit, definition, order, 0) == 4);
        OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 11);
        OA_CHECK(item.refreshes == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        order.count = 1;
        OA_CHECK(orders::sim_order_self_destruct_fg(item.env, unit, order, 0) == 1);
        OA_CHECK(item.activity_bits == 0x10 && item.activity_mode == 1);
        OA_CHECK(item.busy_cleared.size() == 1 && item.busy_cleared[0] == 3);
        OA_CHECK(item.replace_values.size() == 1 && item.replace_values[0] == 0);
        OA_CHECK(order.count == 0);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit target{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        KingdomsPlayer seat{};
        unit.flags = OA_KINGDOMS_UNIT_ALIVE;
        unit.motion = 1;
        unit.build_remaining = 0.f;
        unit.seat = 1;
        target.flags = OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_STRUCTURE;
        target.seat = 1;
        order.target = 1;
        item.by_ref[1] = &target;
        item.player = &seat;
        seat.index = 1;
        seat.occupied = 0;
        item.random_state = 1;
        OA_CHECK(orders::sim_order_paralyze(item.env, unit, definition, order, 0) == 5);
        OA_CHECK(item.issued.size() == 1);
        OA_CHECK(item.issued[0].number == 1);
        OA_CHECK(item.issued[0].first == 80);
        OA_CHECK(item.issued[0].second == 1);
        OA_CHECK(item.issued[0].kind == 9);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit target{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        KingdomsPlayer seat{};
        unit.flags = OA_KINGDOMS_UNIT_ALIVE;
        unit.motion = 1;
        unit.build_remaining = 0.f;
        unit.seat = 1;
        target.flags = OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_STRUCTURE;
        order.target = 1;
        item.by_ref[1] = &target;
        item.player = &seat;
        seat.index = 1;
        item.random_state = 16807;
        OA_CHECK(orders::sim_order_paralyze(item.env, unit, definition, order, 0) == 5);
        OA_CHECK(item.issued.size() == 1 && item.issued[0].first == 96);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit target{};
        KingdomsOrder order{};
        KingdomsOrder node{};
        KingdomsUnitDef definition{};
        KingdomsPlayer seat{};
        unit.flags = OA_KINGDOMS_UNIT_ALIVE;
        unit.motion = 1;
        unit.build_remaining = 0.f;
        unit.seat = 1;
        target.flags = OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_STRUCTURE;
        target.seat = 1;
        target.node_list = 2;
        target.squad_index = 5;
        node.kind = 7;
        node.extra = -1;
        order.target = 1;
        item.by_ref[1] = &target;
        item.order_ref[2] = &node;
        item.player = &seat;
        seat.index = 1;
        seat.occupied = 1;
        seat.status = 1;
        item.choose_byte = 1;
        OA_CHECK(orders::sim_order_paralyze(item.env, unit, definition, order, 0) == 5);
        OA_CHECK(item.choose_codes[0] == 2);
        OA_CHECK(item.issued.size() == 1);
        OA_CHECK(item.issued[0].number == 1);
        OA_CHECK(item.issued[0].second == -1);
        OA_CHECK(item.issued[0].first == 0);
        OA_CHECK(item.assigns == 1 && item.assigned == 5);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit target{};
        KingdomsOrder order{};
        KingdomsOrder node{};
        KingdomsUnitDef definition{};
        KingdomsPlayer seat{};
        unit.flags = OA_KINGDOMS_UNIT_ALIVE;
        unit.motion = 1;
        unit.build_remaining = 0.f;
        unit.seat = 1;
        target.flags = OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_STRUCTURE;
        target.node_list = 2;
        node.kind = 8;
        order.target = 1;
        item.by_ref[1] = &target;
        item.order_ref[2] = &node;
        item.player = &seat;
        seat.index = 1;
        seat.occupied = 0;
        OA_CHECK(orders::sim_order_paralyze(item.env, unit, definition, order, 0) == 5);
        OA_CHECK(item.choose_codes[0] == 9);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.build_remaining = 1.f;
        order.state = 2;
        OA_CHECK(orders::sim_order_paralyze(item.env, unit, definition, order, 1) == 2);
        OA_CHECK(item.scale_steps.size() == 1 && item.scale_steps[0] == 1);
        OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.build_remaining = 1.f;
        order.state = 1;
        OA_CHECK(orders::sim_order_paralyze(item.env, unit, definition, order, 0) == 1);
        OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 0x1e);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        unit.carrier = 4;
        order.state = 0;
        OA_CHECK(orders::sim_order_get_built(item.env, unit, order, 0) == 1);
        OA_CHECK(item.busy_cleared.size() == 1 && item.busy_cleared[0] == 3);
        OA_CHECK(item.sleeps.empty());
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        unit.flags = OA_KINGDOMS_UNIT_MOVE_ORDER | OA_KINGDOMS_UNIT_FIRE_ORDER;
        order.count = 1;
        OA_CHECK(orders::sim_order_cloak_off(item.env, unit, order, 0) == 5);
        OA_CHECK((unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == 0x10000u);
        OA_CHECK((unit.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) == OA_KINGDOMS_UNIT_FIRE_ORDER);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        unit.flags =
            OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_MOVE_ORDER | OA_KINGDOMS_UNIT_FIRE_ORDER;
        order.count = 1;
        OA_CHECK(orders::sim_order_standing_move_order(item.env, unit, order, 0) == 5);
        OA_CHECK((unit.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) == 0x40000u);
        OA_CHECK((unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == OA_KINGDOMS_UNIT_MOVE_ORDER);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        definition.trait_flags = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
        item.piece_byte = 9;
        order.target = 1;
        KingdomsUnit target{};
        item.by_ref[1] = &target;
        OA_CHECK(orders::sim_order_attack_kamikaze(item.env, unit, definition, order, 0) == 2);
        OA_CHECK(order.count == 9);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        order.limit = -4;
        order.state = 1;
        order.marks = 1u << 26;
        item.within_values[0] = 1;
        OA_CHECK(
            orders::sim_order_standby_wander_and_move_ground_formation(
                item.env, unit, definition, order, 0
            ) == 1
        );
        OA_CHECK(item.aim_bound == 4);
        OA_CHECK(item.span_flag == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        order.limit = 0;
        order.state = 1;
        item.within_values[0] = 1;
        OA_CHECK(
            orders::sim_order_standby_wander_and_move_ground_formation(
                item.env, unit, definition, order, 0
            ) == 1
        );
        OA_CHECK(item.span_mode == 1);
        OA_CHECK(item.aims == 0);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        order.limit = 4;
        order.state = 2;
        item.within_values[0] = 1;
        item.random_state = 1;
        OA_CHECK(
            orders::sim_order_standby_wander_and_move_ground_formation(
                item.env, unit, definition, order, 0
            ) == 1
        );
        OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 7);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit candidate{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        order.limit = 4;
        order.state = 3;
        order.extra = -1;
        unit.flags = OA_KINGDOMS_UNIT_MOVE_ORDER;
        item.within_values[0] = 1;
        item.subject = &candidate;
        item.choose_byte = 1;
        OA_CHECK(
            orders::sim_order_standby_wander_and_move_ground_formation(
                item.env, unit, definition, order, 0
            ) == 4
        );
        OA_CHECK(item.queued == 1);
        OA_CHECK(item.spec.extra == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit candidate{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        order.limit = 4;
        order.state = 3;
        order.extra = 1;
        unit.flags = 0x10000u;
        definition.maneuver_leash = 5;
        candidate.pos_x = 5 << 16;
        item.within_values[0] = 1;
        item.subject = &candidate;
        OA_CHECK(
            orders::sim_order_standby_wander_and_move_ground_formation(
                item.env, unit, definition, order, 0
            ) == 4
        );
        OA_CHECK(item.queued == 0);
        OA_CHECK(order.state == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        item.within_values[0] = 1;
        item.span_stored[0] = 100000;
        item.random_state = 1144108930;
        order.marks = repeat_mark;
        OA_CHECK(
            orders::sim_order_move_ground_formation_standby(item.env, unit, definition, order, 0) ==
            2
        );
        OA_CHECK(item.within_mode == 1 && item.within_limit == 3);
        OA_CHECK(item.detaches == 1);
        OA_CHECK(item.drop_flags.size() == 1 && item.drop_flags[0] == 0);
        OA_CHECK(item.queued == 0);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        item.within_values[0] = 1;
        item.random_state = 1144108930;
        order.marks = repeat_mark;
        OA_CHECK(
            orders::sim_order_move_ground_formation_standby(item.env, unit, definition, order, 0) ==
            0
        );
        OA_CHECK(item.detaches == 0);
        OA_CHECK(item.queued == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        item.within_values[0] = 0;
        item.within_values[1] = 1;
        OA_CHECK(
            orders::sim_order_move_ground_formation_standby(item.env, unit, definition, order, 0) ==
            0
        );
        OA_CHECK(item.within_mode == 0 && item.within_limit == 4);
        OA_CHECK(item.spec.limit == 4);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        order.marks = repeat_mark;
        order.state = 0;
        item.random_state = 984943658;
        OA_CHECK(
            orders::sim_order_move_ground_formation_standby(item.env, unit, definition, order, 0) ==
            1
        );
        OA_CHECK((order.marks & repeat_mark) == 0);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        order.state = 2;
        OA_CHECK(
            orders::sim_order_move_ground_formation_standby(
                item.env, unit, definition, order, 0x100u
            ) == 5
        );
        unit.footprint_x = 1;
        order.count = 0;
        OA_CHECK(
            orders::sim_order_move_ground_formation_standby(
                item.env, unit, definition, order, 0x200u
            ) == 0
        );
        OA_CHECK(order.count == 32);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit credit{};
        KingdomsUnit carrier{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        KingdomsPlayer seat{};
        prepare_credit(item, unit, credit, definition, seat, order);
        carrier.flags = OA_KINGDOMS_UNIT_AIRBASE;
        unit.carrier = 2;
        item.by_ref[2] = &carrier;
        OA_CHECK(
            orders::sim_order_move_ground_formation_standby(item.env, unit, definition, order, 0) ==
            4
        );
        OA_CHECK(item.queued == 1);
        OA_CHECK(order.state == 3);
        OA_CHECK(item.spec.extra == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit credit{};
        KingdomsUnit carrier{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        KingdomsPlayer seat{};
        prepare_credit(item, unit, credit, definition, seat, order);
        carrier.flags = OA_KINGDOMS_UNIT_STRUCTURE;
        unit.carrier = 2;
        item.by_ref[2] = &carrier;
        OA_CHECK(
            orders::sim_order_move_ground_formation_standby(item.env, unit, definition, order, 0) ==
            4
        );
        OA_CHECK(item.queued == 0);
        OA_CHECK(order.state == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit credit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        KingdomsPlayer seat{};
        prepare_credit(item, unit, credit, definition, seat, order);
        item.reach_value = 1;
        OA_CHECK(
            orders::sim_order_move_ground_formation_standby(item.env, unit, definition, order, 0) ==
            4
        );
        OA_CHECK(item.methods.size() == 3);
        OA_CHECK(item.methods[0] == 0x1cu && item.methods[1] == 0x20u && item.methods[2] == 0x14u);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit credit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        KingdomsPlayer seat{};
        prepare_credit(item, unit, credit, definition, seat, order);
        item.reach_value = 1;
        item.limit_bits = 0x4000u;
        credit.flags = OA_KINGDOMS_UNIT_ALIVE | 1u;
        OA_CHECK(
            orders::sim_order_move_ground_formation_standby(item.env, unit, definition, order, 0) ==
            4
        );
        OA_CHECK(item.queued == 0);
        OA_CHECK(order.state == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit credit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        KingdomsPlayer seat{};
        prepare_credit(item, unit, credit, definition, seat, order);
        item.reach_value = 1;
        item.limit_bits = 0x8000u;
        credit.flags = OA_KINGDOMS_UNIT_ALIVE | occupy_water;
        OA_CHECK(
            orders::sim_order_move_ground_formation_standby(item.env, unit, definition, order, 0) ==
            4
        );
        OA_CHECK(item.queued == 0);
        OA_CHECK(order.state == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit target{};
        KingdomsOrder node{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        ready_ground(item, unit, target, node, order, definition);
        OA_CHECK(orders::sim_order_move_ground(item.env, unit, order, 0) == 4);
        OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 5);
        OA_CHECK(order.state == 0);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit target{};
        KingdomsOrder node{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        ready_ground(item, unit, target, node, order, definition);
        order.count = 9;
        OA_CHECK(orders::sim_order_move_ground(item.env, unit, order, 0x80u) == 1);
        OA_CHECK(order.count == 0);
        OA_CHECK(item.replace_values.size() == 1 && item.replace_values[0] == 0);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit target{};
        KingdomsOrder node{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        ready_ground(item, unit, target, node, order, definition);
        OA_CHECK(orders::sim_order_move_ground(item.env, unit, order, 0x100u) == 2);
        OA_CHECK(order.pieces == 0x88u);
        OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 0x1e);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.motion = 1;
        order.state = 0;
        OA_CHECK(orders::sim_order_park(item.env, unit, definition, order, 0) == 1);
        OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 1);
        OA_CHECK(item.prepares == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.motion = 1;
        order.state = 2;
        order.count = 6;
        OA_CHECK(orders::sim_order_park(item.env, unit, definition, order, 0) == 1);
        OA_CHECK(item.busy_set.size() == 1 && item.busy_set[0] == 3);
        OA_CHECK(item.aim_bound == 10);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.motion = 1;
        order.state = 3;
        OA_CHECK(orders::sim_order_park(item.env, unit, definition, order, 0x100u) == 6);
        OA_CHECK(order.state == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.motion = 1;
        unit.footprint_x = 1;
        order.state = 3;
        order.count = 0;
        OA_CHECK(orders::sim_order_park(item.env, unit, definition, order, 0x2000u) == 4);
        OA_CHECK(order.count == 32);
        OA_CHECK(order.state == 2);
        OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        unit.pos_x = 123;
        unit.pos_y = 456;
        unit.pos_z = -789;
        KingdomsUnit subject{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.motion = 1;
        order.state = 3;
        item.subject = &subject;
        item.chosen_result = 1;
        OA_CHECK(orders::sim_order_park(item.env, unit, definition, order, 0) == 3);
        OA_CHECK(item.chosen_zero.size() == 1 && item.chosen_zero[0] == 0);
        OA_CHECK(item.chosen_pos.size() == 1);
        OA_CHECK((item.chosen_pos.at(0) == std::array<int32_t, 3>{123, 456, -789}));
        OA_CHECK(item.chosen_first.size() == 1 && item.chosen_first[0] == 1);
        OA_CHECK(item.chosen_second.size() == 1 && item.chosen_second[0] == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit picked{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        KingdomsPlayer seat{};
        unit.motion = 1;
        unit.seat = 1;
        order.state = 3;
        definition.capability_flags = OA_KINGDOMS_CAP_BUILDER;
        seat.index = 1;
        seat.occupied = 1;
        seat.status = 2;
        seat.allied[1] = 1;
        item.player = &seat;
        item.park_count = 1;
        item.park_listed[0] = &picked;
        item.choose_byte = 1;
        OA_CHECK(orders::sim_order_park(item.env, unit, definition, order, 0) == 3);
        OA_CHECK(item.spec.target == &unit);
        OA_CHECK(item.choose_code == 8);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit picked{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        KingdomsPlayer seat{};
        unit.motion = 1;
        unit.seat = 1;
        picked.seat = 1;
        order.state = 3;
        definition.capability_flags = OA_KINGDOMS_CAP_BUILDER;
        seat.index = 1;
        seat.occupied = 0;
        seat.allied[1] = 1;
        item.player = &seat;
        item.park_count = 1;
        item.park_listed[0] = &picked;
        item.choose_byte = 1;
        item.force_clear = true;
        OA_CHECK(orders::sim_order_park(item.env, unit, definition, order, 0) == 8);
        OA_CHECK(item.destroyed == 1);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        order.extra = 3;
        order.count = 1;
        item.random_state = 1;
        OA_CHECK(orders::sim_order_make_selectable(item.env, unit, order, 0) == 2);
        OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 7);
        OA_CHECK(order.count == 1 - 7);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        order.extra = 3;
        order.count = 20;
        item.random_state = 1;
        item.env.gathered_capacity = 1;
        OA_CHECK(orders::sim_order_make_selectable(item.env, unit, order, 0) == 2);
        OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 7);
        OA_CHECK(order.count == 13);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        unit.pos_z = 3 << 16;
        order.pos_z = 3 << 16;
        order.mark_z = 3;
        order.state = 3;
        OA_CHECK(
            orders::sim_order_move_ground_formation_standby(item.env, unit, definition, order, 0) ==
            4
        );
        OA_CHECK(item.queued == 0);
        OA_CHECK(order.state == 0);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        KingdomsPlayer seat{};
        unit.motion = 1;
        unit.seat = 1;
        order.state = 3;
        definition.capability_flags = OA_KINGDOMS_CAP_BUILDER;
        seat.index = 1;
        item.player = &seat;
        item.random_state = 1;
        OA_CHECK(orders::sim_order_park(item.env, unit, definition, order, 0) == 2);
        OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 12);
        OA_CHECK(order.pieces == 0x2700u);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit picked{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        KingdomsPlayer seat{};
        unit.motion = 1;
        unit.seat = 1;
        picked.seat = 1;
        order.state = 3;
        definition.capability_flags = OA_KINGDOMS_CAP_BUILDER;
        seat.index = 1;
        seat.allied[1] = 0;
        item.player = &seat;
        item.park_count = 1;
        item.park_listed[0] = &picked;
        item.random_state = 1;
        OA_CHECK(orders::sim_order_park(item.env, unit, definition, order, 0) == 2);
        OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 12);
        OA_CHECK(item.chooses == 0);
    }
    {
        World item{};
        bind(item);
        KingdomsUnit unit{};
        KingdomsUnit picked{};
        KingdomsOrder order{};
        KingdomsUnitDef definition{};
        KingdomsPlayer seat{};
        unit.motion = 1;
        unit.seat = 1;
        picked.seat = 1;
        order.state = 3;
        definition.capability_flags = OA_KINGDOMS_CAP_BUILDER;
        seat.index = 1;
        seat.allied[1] = 1;
        item.player = &seat;
        item.park_count = 1;
        item.park_listed[0] = &picked;
        item.choose_byte = 0;
        item.random_state = 1;
        OA_CHECK(orders::sim_order_park(item.env, unit, definition, order, 0) == 2);
        OA_CHECK(item.sleeps.size() == 1 && item.sleeps[0] == 12);
        OA_CHECK(item.choose_code == 8);
    }
}

void fly_onto_water(World& item) {
    KingdomsUnit unit{};
    unit.flags = occupy_water;
    KingdomsUnitDef definition{};
    definition.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    KingdomsOrder order{};
    OA_CHECK(
        oa::kingdoms::sim::orders::sim_try_vtol_land_if_can(item.env, unit, definition, order, 0) ==
        5
    );
}

void check_order_store() {
    {
        World item{};
        bind(item);
        fly_onto_water(item);
        OA_CHECK(item.slot_used[1] == 1);
        OA_CHECK(item.slot_used[2] == 0);
        OA_CHECK(item.slot_used[3] == 0);
        OA_CHECK(item.queued == 1);
        OA_CHECK(item.store.cursor == 1);
    }
    {
        World item{};
        bind(item);
        item.store.capacity = 2;
        fly_onto_water(item);
        OA_CHECK(item.slot_used[1] == 1);
        OA_CHECK(item.queued == 1);
    }
    {
        World item{};
        bind(item);
        item.slot_used[1] = 1;
        item.slot_used[2] = 1;
        fly_onto_water(item);
        OA_CHECK(item.slot_used[3] == 1);
        OA_CHECK(item.queued == 1);
        OA_CHECK(item.store.cursor == 3);
    }
    {
        World item{};
        bind(item);
        item.force_clear = true;
        fly_onto_water(item);
        OA_CHECK(item.queued == 0);
        OA_CHECK(item.destroyed == 1);
        OA_CHECK(item.slot_used[1] == 0);
    }
}

#ifndef _WIN32
void orders_null_store() {
    World item{};
    bind(item);
    item.env.orders = nullptr;
    fly_onto_water(item);
}

void orders_null_rows() {
    World item{};
    bind(item);
    item.store.orders = nullptr;
    fly_onto_water(item);
}

void orders_full() {
    World item{};
    bind(item);
    item.slot_used[1] = 1;
    item.slot_used[2] = 1;
    item.slot_used[3] = 1;
    fly_onto_water(item);
}

void reject_null_store() {
    World item{};
    bind(item);
    item.force_clear = true;
    item.store_after = 1;
    fly_onto_water(item);
}

void reject_null_orders() {
    World item{};
    bind(item);
    item.force_clear = true;
    item.store_after = 2;
    fly_onto_water(item);
}

void reject_slot_zero() {
    World item{};
    bind(item);
    item.force_clear = true;
    item.store_after = 3;
    fly_onto_water(item);
}

void reject_past_end() {
    World item{};
    bind(item);
    item.force_clear = true;
    item.store_after = 4;
    fly_onto_water(item);
}

void gather_missing() {
    World item{};
    bind(item);
    item.env.gathered = nullptr;
    KingdomsUnit unit{};
    KingdomsOrder order{};
    order.extra = 3;
    order.count = 20;
    oa::kingdoms::sim::orders::sim_order_make_selectable(item.env, unit, order, 0);
}

void gather_capacity_zero() {
    World item{};
    bind(item);
    item.env.gathered_capacity = 0;
    KingdomsUnit unit{};
    KingdomsOrder order{};
    order.extra = 3;
    order.count = 20;
    oa::kingdoms::sim::orders::sim_order_make_selectable(item.env, unit, order, 0);
}

void park_null_list() {
    World item{};
    bind(item);
    KingdomsUnit unit{};
    KingdomsOrder order{};
    KingdomsUnitDef definition{};
    KingdomsPlayer seat{};
    unit.motion = 1;
    unit.seat = 1;
    order.state = 3;
    definition.capability_flags = OA_KINGDOMS_CAP_BUILDER;
    seat.index = 1;
    item.player = &seat;
    item.park_count = 1;
    item.park_null_units = true;
    oa::kingdoms::sim::orders::sim_order_park(item.env, unit, definition, order, 0);
}
#endif

// clang-format off
// Reference cases, generated: set qgmjkynmnt, 41 cases. Do not edit by hand.
enum RefreshSlotsBuffer : int8_t { refresh_slots_unit, refresh_slots_defs, refresh_slots_target };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RefreshSlotsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RefreshSlotsCase {
    RefreshSlotsRef actor{};
    uint32_t unit_first{};
    uint32_t unit_second{};
    uint32_t unit_third{};
    RefreshSlotsRef unit_def{};
    uint32_t unit_dirty{};
    uint32_t unit_flags{};
    uint32_t defs_traits{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into refresh_slots_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into refresh_slots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RefreshSlotsCase refresh_slots_cases[] = {
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 0u, 0u, 0u, 7u, false, 0, 0, 0, 0, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 4294967295u, 0u, 0u, 0u, true, 2147483647u, 0, 1, 0, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 4294967295u, 0u, 0u, 1u, true, 16807u, 1, 1, 0, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 4294967295u, 0u, 0u, 7u, true, 117649u, 2, 1, 0, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 4294967295u, 0u, 0u, 42u, true, 705894u, 3, 1, 0, 6},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 4294967295u, 0u, 0u, 100u, true, 1680700u, 4, 1, 6, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 4294967295u, 0u, 0u, 12345678u, true, 1335380034u, 5, 1, 6, 6},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 4294967295u, 0u, 0u, 4294967295u, true, 16807u, 6, 1, 12, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 3211273u, 0u, 0u, 0u, true, 2147483647u, 7, 1, 12, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 3211273u, 0u, 0u, 1u, true, 16807u, 8, 1, 12, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 3211273u, 0u, 0u, 7u, true, 117649u, 9, 1, 12, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 3211273u, 0u, 0u, 42u, true, 705894u, 10, 1, 12, 2},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 5308425u, 0u, 0u, 0u, true, 2147483647u, 11, 1, 14, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 5308425u, 0u, 0u, 1u, true, 16807u, 12, 1, 14, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 5308425u, 0u, 0u, 7u, true, 117649u, 13, 1, 14, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 5308425u, 0u, 0u, 42u, true, 705894u, 14, 1, 14, 2},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 9502729u, 0u, 0u, 0u, true, 2147483647u, 15, 1, 16, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 9502729u, 0u, 0u, 1u, true, 16807u, 16, 1, 16, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 9502729u, 0u, 0u, 7u, true, 117649u, 17, 1, 16, 0},
    {{refresh_slots_unit, 0}, 0u, 0u, 0u, {refresh_slots_defs, 0}, 9502729u, 0u, 0u, 42u, true, 705894u, 18, 1, 16, 2},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 0u, 65536u, 7u, false, 0, 19, 0, 18, 3},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 0u, 65535u, 7u, false, 0, 19, 0, 21, 9},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 0u, 65536u, 7u, false, 0, 19, 0, 30, 4},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 0u, 65536u, 7u, false, 0, 19, 0, 34, 5},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 1073741824u, 65536u, 7u, false, 0, 19, 0, 39, 3},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 1073741824u, 65535u, 7u, false, 0, 19, 0, 42, 9},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 1073741824u, 65536u, 7u, false, 0, 19, 0, 51, 4},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 1073741824u, 65536u, 7u, false, 0, 19, 0, 55, 5},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 2147483648u, 65536u, 7u, false, 0, 19, 0, 60, 3},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 2147483648u, 65535u, 7u, false, 0, 19, 0, 63, 9},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 2147483648u, 65536u, 7u, false, 0, 19, 0, 72, 4},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 2147483648u, 65536u, 7u, false, 0, 19, 0, 76, 5},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 3221225472u, 65536u, 7u, false, 0, 19, 0, 81, 9},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 3221225472u, 65535u, 7u, false, 0, 19, 0, 90, 9},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 3221225472u, 65536u, 7u, false, 0, 19, 0, 99, 12},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 0u, 3221225472u, 65536u, 7u, false, 0, 19, 0, 111, 15},
    {{refresh_slots_unit, 0}, 1u, 0u, 0u, {refresh_slots_defs, 0}, 14680064u, 1073741824u, 0u, 1u, true, 16807u, 19, 1, 126, 5},
    {{refresh_slots_unit, 0}, 0u, 2u, 0u, {refresh_slots_defs, 0}, 14680064u, 1073741824u, 0u, 1u, true, 16807u, 20, 1, 131, 5},
    {{refresh_slots_unit, 0}, 0u, 0u, 4u, {refresh_slots_defs, 0}, 14680064u, 1073741824u, 0u, 1u, true, 16807u, 21, 1, 136, 5},
    {{refresh_slots_unit, 0}, 1u, 0u, 4u, {refresh_slots_defs, 0}, 14680064u, 1073741824u, 0u, 1u, true, 16807u, 22, 1, 141, 10},
    {{refresh_slots_unit, 0}, 1u, 2u, 4u, {refresh_slots_defs, 0}, 14680064u, 1073741824u, 0u, 1u, true, 16807u, 23, 1, 151, 15},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RefreshSlotsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RefreshSlotsChange refresh_slots_changes[] = {
    {refresh_slots_unit, 210, 0x1f},
    {refresh_slots_unit, 210, 0x1f},
    {refresh_slots_unit, 210, 0x1f},
    {refresh_slots_unit, 210, 0x1f},
    {refresh_slots_unit, 210, 0x1f},
    {refresh_slots_unit, 210, 0x1f},
    {refresh_slots_unit, 210, 0x1f},
    {refresh_slots_unit, 210, 0x11},
    {refresh_slots_unit, 210, 0x11},
    {refresh_slots_unit, 210, 0x11},
    {refresh_slots_unit, 210, 0x11},
    {refresh_slots_unit, 210, 0x11},
    {refresh_slots_unit, 210, 0x11},
    {refresh_slots_unit, 210, 0x11},
    {refresh_slots_unit, 210, 0x11},
    {refresh_slots_unit, 210, 0x11},
    {refresh_slots_unit, 210, 0x11},
    {refresh_slots_unit, 210, 0x11},
    {refresh_slots_unit, 210, 0x11},
    {refresh_slots_unit, 210, 0x00},
    {refresh_slots_unit, 210, 0x00},
    {refresh_slots_unit, 210, 0x00},
    {refresh_slots_unit, 210, 0x00},
    {refresh_slots_unit, 210, 0x00},
};
enum RefreshSlotsCalled : uint8_t { refresh_slots_calls_clear, refresh_slots_calls_set, refresh_slots_calls_target_of, refresh_slots_calls_inside, refresh_slots_calls_reach };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RefreshSlotsCall {
    RefreshSlotsCalled called{};
    uint8_t argument_count{};
    RefreshSlotsRef arguments[3]{};
    RefreshSlotsRef result{};
};
inline constexpr RefreshSlotsCall refresh_slots_calls[] = {
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 1}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 1}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 1}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 4294967295}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 1}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 1}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 1}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 4294967295}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 1}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 1}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 1}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 4294967295}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 1}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 1}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 1}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 4294967295}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 4294967295}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 4294967295}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 0}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 1}}, {-1, 0}},
    {refresh_slots_calls_target_of, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {refresh_slots_target, 0}},
    {refresh_slots_calls_inside, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_reach, 3, {{refresh_slots_unit, 0}, {refresh_slots_target, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_clear, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
    {refresh_slots_calls_set, 2, {{refresh_slots_unit, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases qgmjkynmnt.

// Reference cases, generated: set qjppjrrknx, 10 cases. Do not edit by hand.
enum BuildingGuardBuffer : int8_t { building_guard_unit, building_guard_order };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildingGuardRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BuildingGuardCase {
    BuildingGuardRef actor{};
    BuildingGuardRef job{};
    uint32_t events{};
    uint32_t unit_flags{};
    uint8_t order_state{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into building_guard_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into building_guard_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BuildingGuardCase building_guard_cases[] = {
    {{building_guard_unit, 0}, {building_guard_order, 0}, 65535u, 0u, 17u, 0u, 8, false, 0, 0, 0, 0, 0},
    {{building_guard_unit, 0}, {building_guard_order, 0}, 65535u, 134217728u, 17u, 7u, 8, false, 0, 0, 0, 0, 0},
    {{building_guard_unit, 0}, {building_guard_order, 0}, 65535u, 33554432u, 17u, 1u, 2, false, 0, 0, 1, 0, 1},
    {{building_guard_unit, 0}, {building_guard_order, 0}, 65535u, 50331648u, 17u, 42u, 2, false, 0, 1, 1, 1, 1},
    {{building_guard_unit, 0}, {building_guard_order, 0}, 65535u, 167772160u, 17u, 0u, 2, true, 2147483647u, 2, 1, 2, 2},
    {{building_guard_unit, 0}, {building_guard_order, 0}, 65535u, 167772160u, 17u, 1u, 2, true, 16807u, 3, 1, 4, 2},
    {{building_guard_unit, 0}, {building_guard_order, 0}, 65535u, 167772160u, 17u, 7u, 2, true, 117649u, 4, 1, 6, 2},
    {{building_guard_unit, 0}, {building_guard_order, 0}, 65535u, 167772160u, 17u, 42u, 2, true, 705894u, 5, 1, 8, 2},
    {{building_guard_unit, 0}, {building_guard_order, 0}, 65535u, 167772160u, 17u, 4242u, 2, true, 71295294u, 6, 1, 10, 2},
    {{building_guard_unit, 0}, {building_guard_order, 0}, 65535u, 167772160u, 17u, 4294967295u, 2, true, 16807u, 7, 1, 12, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildingGuardChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BuildingGuardChange building_guard_changes[] = {
    {building_guard_order, 5, 0x00},
    {building_guard_order, 5, 0x00},
    {building_guard_order, 5, 0x00},
    {building_guard_order, 5, 0x00},
    {building_guard_order, 5, 0x00},
    {building_guard_order, 5, 0x00},
    {building_guard_order, 5, 0x00},
    {building_guard_order, 5, 0x00},
};
enum BuildingGuardCalled : uint8_t { building_guard_calls_refresh, building_guard_calls_sleep };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildingGuardCall {
    BuildingGuardCalled called{};
    uint8_t argument_count{};
    BuildingGuardRef arguments[2]{};
    BuildingGuardRef result{};
};
inline constexpr BuildingGuardCall building_guard_calls[] = {
    {building_guard_calls_sleep, 2, {{building_guard_order, 0}, {-1, 150}}, {-1, 0}},
    {building_guard_calls_sleep, 2, {{building_guard_order, 0}, {-1, 150}}, {-1, 0}},
    {building_guard_calls_refresh, 1, {{building_guard_unit, 0}}, {-1, 0}},
    {building_guard_calls_sleep, 2, {{building_guard_order, 0}, {-1, 14}}, {-1, 0}},
    {building_guard_calls_refresh, 1, {{building_guard_unit, 0}}, {-1, 0}},
    {building_guard_calls_sleep, 2, {{building_guard_order, 0}, {-1, 14}}, {-1, 0}},
    {building_guard_calls_refresh, 1, {{building_guard_unit, 0}}, {-1, 0}},
    {building_guard_calls_sleep, 2, {{building_guard_order, 0}, {-1, 11}}, {-1, 0}},
    {building_guard_calls_refresh, 1, {{building_guard_unit, 0}}, {-1, 0}},
    {building_guard_calls_sleep, 2, {{building_guard_order, 0}, {-1, 16}}, {-1, 0}},
    {building_guard_calls_refresh, 1, {{building_guard_unit, 0}}, {-1, 0}},
    {building_guard_calls_sleep, 2, {{building_guard_order, 0}, {-1, 16}}, {-1, 0}},
    {building_guard_calls_refresh, 1, {{building_guard_unit, 0}}, {-1, 0}},
    {building_guard_calls_sleep, 2, {{building_guard_order, 0}, {-1, 14}}, {-1, 0}},
};
// End of reference cases qjppjrrknx.

// clang-format on

struct SlotChecks {
    KingdomsUnit unit{};
    KingdomsUnit target{};
    uint32_t next{};
    uint32_t end{};

    RefreshSlotsRef check(
        RefreshSlotsCalled kind, KingdomsUnit& actor, uint32_t slot, KingdomsUnit* other = nullptr
    ) {
        OA_CHECK(next < end);
        if (next >= end)
            return {-1, 0};
        const auto& call = refresh_slots_calls[next++];
        OA_CHECK(call.called == kind);
        OA_CHECK(call.argument_count == (other ? 3 : 2));
        OA_CHECK(
            &actor == &unit && call.arguments[0].buffer == refresh_slots_unit &&
            !call.arguments[0].offset
        );
        if (other)
            OA_CHECK(
                other == &target && call.arguments[1].buffer == refresh_slots_target &&
                !call.arguments[1].offset
            );
        const auto& number = call.arguments[other ? 2 : 1];
        OA_CHECK(number.buffer == -1 && number.offset == slot);
        return call.result;
    }
};

void check_building_slots() {
    for (const auto& c : refresh_slots_cases) {
        SlotChecks run{};
        auto& unit = run.unit;
        unit.weapons[0].weapon = c.unit_first;
        unit.weapons[1].weapon = c.unit_second;
        unit.weapons[2].weapon = c.unit_third;
        unit.flags = c.unit_flags;
        unit.dirty_bits = c.unit_dirty;
        KingdomsUnitDef def{};
        def.trait_flags = c.defs_traits;
        auto expected = unit;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = refresh_slots_changes[c.first_change + i];
            OA_CHECK(change.buffer == refresh_slots_unit && change.offset < sizeof expected);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        run.next = c.first_call;
        run.end = run.next + c.call_count;
        uint32_t seed = c.seed;
        OrderEnv env{};
        env.random_state = &seed;
        auto& hooks = env.hooks;
        hooks.context = &run;
        hooks.clear_weapon_busy = [](void* context, KingdomsUnit& actor, uint8_t slot) {
            static_cast<SlotChecks*>(context)->check(refresh_slots_calls_clear, actor, slot);
        };
        hooks.set_weapon_busy = [](void* context, KingdomsUnit& actor, uint8_t slot) {
            static_cast<SlotChecks*>(context)->check(refresh_slots_calls_set, actor, slot);
        };
        hooks.current_target = [](void* context, KingdomsUnit& actor, uint32_t slot) {
            auto& state = *static_cast<SlotChecks*>(context);
            const auto result = state.check(refresh_slots_calls_target_of, actor, slot);
            OA_CHECK(
                !result.offset && (result.buffer == -1 || result.buffer == refresh_slots_target)
            );
            return result.buffer == refresh_slots_target ? &state.target : nullptr;
        };
        hooks.reach_other =
            [](void* context, KingdomsUnit& actor, KingdomsUnit& target, uint32_t slot) {
                return static_cast<int32_t>(
                    static_cast<SlotChecks*>(context)
                        ->check(refresh_slots_calls_inside, actor, slot, &target)
                        .offset
                );
            };
        hooks.reach_slot = [](void* context,
                              KingdomsUnit& actor,
                              KingdomsUnit& target,
                              uint32_t slot) {
            return static_cast<int32_t>(static_cast<SlotChecks*>(context)
                                            ->check(refresh_slots_calls_reach, actor, slot, &target)
                                            .offset);
        };
        orders::sim_refresh_building_weapons(env, unit, def);
        OA_CHECK(run.next == run.end);
        OA_CHECK(seed == (c.seed_written ? c.seed_after : c.seed));
        OA_CHECK(std::memcmp(&expected, &unit, sizeof unit) == 0);
    }
}

void check_building_guard() {
    for (const auto& c : building_guard_cases) {
        struct Guard {
            KingdomsUnit unit{};
            KingdomsOrder job{};
            uint32_t calls{};
            int32_t delay{};
        } run;

        run.unit.flags = c.unit_flags;
        run.job.state = c.order_state;
        auto expected = run.job;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = building_guard_changes[c.first_change + i];
            OA_CHECK(change.buffer == building_guard_order && change.offset < sizeof expected);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        uint32_t seed = c.seed;
        OrderEnv env{};
        env.random_state = &seed;
        env.hooks.context = &run;
        env.hooks.refresh_weapon_slots = [](void* context, KingdomsUnit& actor) {
            auto& state = *static_cast<Guard*>(context);
            OA_CHECK(&actor == &state.unit && state.calls == 0);
            ++state.calls;
        };
        env.hooks.sleep_order = [](void* context, KingdomsOrder& order, int32_t ticks) {
            auto& state = *static_cast<Guard*>(context);
            OA_CHECK(&order == &state.job && order.state == 17);
            state.delay = ticks;
            ++state.calls;
        };
        OA_CHECK(orders::sim_order_guard_no_move(env, run.unit, run.job) == c.result);
        OA_CHECK(seed == (c.seed_written ? c.seed_after : c.seed));
        OA_CHECK(std::memcmp(&run.job, &expected, sizeof expected) == 0);
        OA_CHECK(run.calls == c.call_count);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = building_guard_calls[c.first_call + i];
            if (i + 1 == c.call_count) {
                OA_CHECK(
                    call.called == building_guard_calls_sleep &&
                    call.arguments[0].buffer == building_guard_order
                );
                OA_CHECK(run.delay == call.arguments[1].offset);
            } else {
                OA_CHECK(
                    call.called == building_guard_calls_refresh &&
                    call.arguments[0].buffer == building_guard_unit
                );
            }
        }
    }
}

} // namespace

int main() {
    check_building_slots();
    check_building_guard();
    check_record();
    check_leaves();
    check_countdown();
    check_selectable_and_land();
    check_attack_and_stop();
    check_motion();
    check_span_bit();
    check_leash_and_cross();
    check_paralyze_and_park();
    check_recorded();
    check_pins();
    check_order_store();
#ifndef _WIN32
    expect_abort("named_kind", land_without_kind);
    expect_end("list full: order\n", orders_null_store);
    expect_end("list full: order\n", orders_null_rows);
    expect_end("list full: order\n", orders_full);
    expect_end("list full: order\n", reject_null_store);
    expect_end("list full: order\n", reject_null_orders);
    expect_abort("order slot", reject_slot_zero);
    expect_abort("order slot", reject_past_end);
    expect_abort("gathered", gather_missing);
    expect_abort("gathered", gather_capacity_zero);
    expect_abort("gathered", park_null_list);
#endif
    return oa::test::check_exit_status();
}
