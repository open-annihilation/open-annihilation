// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat order slots, flyer build and repair, and the console commands that
// issue an order at a point or store a sound category.

#include "oa/kingdoms/sim/orders/seat_orders.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <new>

namespace oa::kingdoms::sim::orders {

namespace {

namespace game_math = oa::base::game_math;
using game_math::Extended;
using game_math::Precision;

constexpr uint16_t k_motion_road = 0x800;
constexpr uint16_t k_motion_water = 0x1000;
constexpr uint32_t k_reason_stop = 0x2;
constexpr uint32_t k_reason_cancel = 0x8;
constexpr uint32_t k_reason_refuse = 0x200;
constexpr uint32_t k_alive = OA_KINGDOMS_UNIT_ALIVE;
constexpr uint32_t k_unavailable = 0x1000;
constexpr uint32_t k_builder_mark = 0x20;
constexpr uint32_t k_stay_bits = 0xc;
constexpr uint32_t k_grounded = 1;
constexpr uint32_t k_hold_bits = 0x700;
constexpr uint32_t k_goal_mark = 0x80;
constexpr uint32_t k_flag_sleep_extra = 0xa;
constexpr int32_t k_map_edge = 0x00c00000;
constexpr uint32_t k_map_margin = 0xff40;
constexpr int32_t k_ceiling_reach = 0x03200000;
constexpr int32_t k_tag_limit = 10000000;
constexpr int32_t k_activity = 8;
constexpr uint32_t k_orbit_spread = 0x2492;
constexpr uint32_t k_orbit_radius = 8;
constexpr uint32_t k_stay_draw = 0x32;
constexpr uint32_t k_repair_stay = 5;
constexpr uint32_t k_step_draw = 0x0f;
constexpr uint32_t k_park_draw = 3;
constexpr int32_t k_step_shift = 4;
constexpr int32_t k_park_shift = 4;
constexpr int32_t k_fly_shift = 11;
constexpr int32_t k_blocked_chat = 6;
constexpr int32_t k_blocked_limit = 0x1e;
constexpr int32_t k_blocked_bump = 0x3e7;
constexpr uint32_t k_sleep_tick = 1;
constexpr uint32_t k_sleep_cell = 10;
constexpr int32_t k_follow_limit = 10;
constexpr int32_t k_weapon_clear = 3;
constexpr int32_t k_walked_seats = 10;
constexpr uint32_t k_mode_bit = 0x8;
constexpr uint32_t k_command_bit = 0x400;
constexpr int32_t k_turn_store = 2;
constexpr int32_t k_turn_divisor = 65536;
constexpr int32_t k_snap_bias = 0x80000;
constexpr int32_t k_snap_shift = 20;
constexpr int32_t k_foot_shift = 19;
constexpr uint64_t k_worker_scale_bits = 0x3fa11110f46efd39ull;
constexpr uint64_t k_income_bits = 0x3f847ae147ae147bull;
constexpr uint64_t k_ratio_bits = 0x3fe6666666666666ull;
constexpr float k_half = -0.5f;

constexpr uint8_t k_active_status = 2;

constexpr const char* k_terminated = "UNITCHATTER_CONSTRUCTIONTERMINATED";
constexpr const char* k_maybe = "MaybeBuilding";
constexpr const char* k_step_out = "VTOL_StepOutNoFormation";
constexpr const char* k_help = "VTOL_HelpBuild";
constexpr const char* k_wait_clear = "UNITCHATTER_WAITFORTARGETTOCLEAR";
constexpr const char* k_blocked = "UNITCHATTER_TARGETBLOCKED";
constexpr const char* k_no_more = "UNITCHATTER_NOMOREUNITS";
constexpr const char* k_get_built = "GETBUILT";
constexpr const char* k_park = "PARK";
constexpr const char* k_repair_failed = "UNITCHATTER_REPAIRSUNSUCCESSFULL";
constexpr const char* k_repair_refused = "UNITCHATTER_REPAIRMISSIONFAILED";

[[noreturn]] void missing(const char* name) {
    std::fprintf(stderr, "missing call: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

[[noreturn]] void list_full(const char* name) {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Function>
Function need(Function function, const char* name) {
    if (function == nullptr)
        missing(name);
    return function;
}

uint32_t draw(SeatEnv& env, uint32_t bound) {
    if (env.random_state == nullptr)
        missing("random state");
    return game_math::random_bounded(*env.random_state, bound);
}

/// Takes the signed whole part of a 16.16 coordinate.
int32_t high_word(int32_t fixed) noexcept {
    return static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(fixed) >> 16));
}

Extended square_of(int32_t value) {
    const Extended wide = game_math::to_extended(value);
    return game_math::multiply(wide, wide, Precision::bits_53);
}

int32_t planar_reach(int32_t dx, int32_t dz) {
    const Extended sum = game_math::add(square_of(dx), square_of(dz), Precision::bits_53);
    const Extended root = game_math::square_root(sum, Precision::bits_53);
    return game_math::truncate_low32(game_math::to_double(root));
}

/// Rounds the per-tick product to 53 bits before storing it as a float.
float worker_amount(float worker_time) {
    const double scale = std::bit_cast<double>(k_worker_scale_bits);
    const Extended product = game_math::multiply(
        game_math::to_extended(static_cast<double>(worker_time)),
        game_math::to_extended(scale),
        Precision::bits_53
    );
    // A scaled finite worker time fits in double, including subnormal inputs.
    return static_cast<float>(game_math::to_double(product));
}

/// Includes unordered values in the low-income and low-ratio branches.
bool below_double(float value, uint64_t bits) {
    return !(static_cast<double>(value) >= std::bit_cast<double>(bits));
}

int32_t turn_gate(const KingdomsUnitDef& definition, uint16_t mode) {
    const int32_t rate = static_cast<int32_t>(definition.turn_in_place_rate);
    int32_t factor;
    if ((mode & k_motion_road) != 0)
        factor = definition.road_multiplier;
    else if ((mode & k_motion_water) != 0)
        factor = definition.water_multiplier;
    else
        return rate;
    const Extended product = game_math::multiply(
        game_math::to_extended(rate), game_math::to_extended(factor), Precision::bits_53
    );
    const Extended scaled = game_math::multiply(
        product,
        game_math::to_extended(1.0 / static_cast<double>(k_turn_divisor)),
        Precision::bits_53
    );
    return game_math::truncate_low32(game_math::to_double(scaled));
}

/// Subtracts two world coordinates with 32-bit wrapping.
int32_t difference(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

/// Adds positions or blocked counts with 32-bit wrapping.
int32_t sum_of(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

KingdomsUnit* unit_from(SeatEnv& env, uint32_t ref) {
    if (ref == 0)
        return nullptr;
    KingdomsUnit* unit = need(env.hooks.unit_from, "unit_from")(env.hooks.context, ref);
    if (unit == nullptr)
        missing("unit_from");
    return unit;
}

const KingdomsUnitDef& definition_of(SeatEnv& env, const KingdomsUnit& unit) {
    if (unit.def == 0)
        missing("definition_of");
    const KingdomsUnitDef* definition =
        need(env.hooks.definition_of, "definition_of")(env.hooks.context, unit.def);
    if (definition == nullptr)
        missing("definition_of");
    return *definition;
}

const KingdomsUnitDef& definition_at(SeatEnv& env, const KingdomsGame& game, int32_t index) {
    const KingdomsUnitDef* definition =
        need(env.hooks.definition_at, "definition_at")(env.hooks.context, game.unit_defs, index);
    if (definition == nullptr)
        missing("definition_at");
    return *definition;
}

KingdomsPlayer& player_from(SeatEnv& env, uint32_t ref) {
    if (ref == 0)
        missing("player_from");
    KingdomsPlayer* player = need(env.hooks.player_from, "player_from")(env.hooks.context, ref);
    if (player == nullptr)
        missing("player_from");
    return *player;
}

const KingdomsPlayerPool& pool_from(SeatEnv& env, uint32_t ref) {
    if (ref == 0)
        missing("pool_from");
    const KingdomsPlayerPool* pool = need(env.hooks.pool_from, "pool_from")(env.hooks.context, ref);
    if (pool == nullptr)
        missing("pool_from");
    return *pool;
}

void say(SeatEnv& env, KingdomsUnit& unit, const char* text) {
    need(env.hooks.say, "say")(env.hooks.context, unit, text);
}

void activity(SeatEnv& env, KingdomsUnit& unit, uint32_t value) {
    net_send_unit_activity(
        unit, k_activity, value, *need(env.queue.activity_hooks, "activity_hooks")
    );
}

void emit_spark(SeatEnv& env, uint32_t machine, int32_t code) {
    need(env.hooks.emit_spark, "emit_spark")(env.hooks.context, machine, code, 0);
}

uint8_t script_of(SeatEnv& env, const char* name) {
    return need(env.hooks.script_id, "script_id")(env.hooks.context, name);
}

/// Finds the first unused slot after the cursor. Only orders reserve slot zero.
uint32_t
claim_slot(uint8_t* used, uint32_t& cursor, uint32_t first, uint32_t end, const char* list) {
    if (!used)
        list_full(list);
    uint32_t slot = cursor;
    for (uint32_t i = first; i < end; ++i) {
        if (++slot >= end)
            slot = first;
        if (!used[slot]) {
            used[slot] = 1;
            cursor = slot;
            return slot;
        }
    }
    list_full(list);
}

void plant(
    SeatEnv& env,
    KingdomsOrder& order,
    const map::CellPoint& pos,
    bool reach,
    uint32_t mark,
    bool push = false
) {
    static_assert(sizeof(movement::VtolGoal) <= goal_slot_bytes);
    GoalStore& goals = *need(env.queue.goals, "goals");
    const uint32_t slot = claim_slot(goals.in_use, goals.cursor, 0, goals.slot_count, "goal");
    auto* storage =
        need(goals.bytes, "goal storage") + static_cast<std::size_t>(slot) * goal_slot_bytes;
    auto& goal = *::new (storage) movement::VtolGoal{};
    movement::GoalNavigator navigator{};
    navigator.unit = order.bound;
    (void)movement::path_init_vtol_goal_at_point(goal, &navigator, pos, env.goal_hooks);
    if (reach)
        air_goal_set_arrival_radius(goal, static_cast<int16_t>(mark));
    else
        air_goal_set_bearing(goal, static_cast<uint16_t>(mark));
    if (push)
        order.pieces |= k_hold_bits;
    need(env.hooks.attach_goal, "attach_goal")(env.hooks.context, order, slot + 1u);
}

int32_t clamp_axis(int32_t pos, int32_t screen_div) {
    if (pos < k_map_edge)
        return k_map_edge;
    const int32_t limit =
        static_cast<int32_t>((static_cast<uint32_t>(screen_div) + k_map_margin) << 16);
    if (pos > limit)
        return limit;
    return pos;
}

int32_t
push_inside(KingdomsUnit& unit, KingdomsOrder& order, const KingdomsGame& game, SeatEnv& env) {
    const int32_t clamped_x = clamp_axis(unit.pos_x, game.screen_div_x);
    const int32_t clamped_z = clamp_axis(unit.pos_z, game.screen_div_y);
    const uint16_t heading =
        game_math::direction(difference(unit.pos_x, clamped_x), difference(unit.pos_z, clamped_z));
    const int32_t sine = game_math::sine_scaled(heading, k_ceiling_reach);
    const int32_t cosine = game_math::cosine_scaled(heading, k_ceiling_reach);
    const map::CellPoint pos{
        difference(unit.pos_x, sine), unit.pos_y, difference(unit.pos_z, cosine)
    };
    plant(env, order, pos, true, k_goal_mark, true);
    return 0;
}

int32_t step_out(KingdomsUnit& unit, KingdomsOrder& order, const KingdomsGame& game, SeatEnv& env) {
    OrderStore& store = *need(env.queue.orders, "orders");
    const uint32_t slot = claim_slot(store.in_use, store.cursor, 1, store.capacity, "order");
    KingdomsOrder& made = need(store.orders, "order storage")[slot];
    const int32_t sum =
        static_cast<int32_t>(draw(env, k_step_draw)) + static_cast<int32_t>(unit.footprint_x);
    const int32_t seed = static_cast<int32_t>(static_cast<uint32_t>(sum) << k_step_shift);
    order_construct(
        made, script_of(env, k_step_out), nullptr, nullptr, seed, 0, 0, 0, 0, 0, 0, 0, 0, env.queue
    );
    if (made.kind == 0) {
        order_destroy(made, env.queue);
        store.in_use[slot] = 0;
        return 8;
    }
    order_queue_at_head(unit, &made, env.queue);
    sim_sleep_piece(order, k_sleep_tick, game);
    activity(env, unit, 0);
    return 0;
}

int32_t snap_cell(int32_t goal, int16_t foot) {
    const auto wide = static_cast<int32_t>(foot);
    const auto scaled = static_cast<int32_t>(static_cast<uint32_t>(wide) << k_foot_shift);
    const auto adjusted = static_cast<int32_t>(
        (static_cast<uint32_t>(goal) - static_cast<uint32_t>(scaled)) +
        static_cast<uint32_t>(k_snap_bias)
    );
    const auto shifted = adjusted >> k_snap_shift;
    return static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(shifted)));
}

int32_t snap_coord(int32_t cell, int16_t foot) {
    const auto wide = static_cast<int32_t>(foot);
    const auto sum =
        static_cast<int32_t>(static_cast<uint32_t>(wide) + static_cast<uint32_t>(cell) * 2u);
    return static_cast<int32_t>(static_cast<uint32_t>(sum) << k_foot_shift);
}

uint32_t pack_cells(int32_t cell_x, int32_t cell_z) {
    return (static_cast<uint32_t>(cell_x) & 0xffffu) | (static_cast<uint32_t>(cell_z) << 16);
}

void start_maybe(SeatEnv& env, const KingdomsUnit& unit) {
    need(env.hooks.start_line, "start_line")(env.hooks.context, unit.script, k_maybe, 0, 1);
}

movement::Motion& motion_of(SeatEnv& env, const KingdomsUnit& unit) {
    return *need(
        need(env.hooks.motion_from, "motion_from")(env.hooks.context, unit.motion), "motion"
    );
}

void begin_flight(
    SeatEnv& env, KingdomsUnit& unit, const KingdomsOrder& order, const KingdomsGame& game
) {
    // The unused second argument carries the order's slot.
    movement::sim_begin_flight(
        unit,
        static_cast<int32_t>(order.self),
        0,
        0,
        &motion_of(env, unit),
        game,
        env.links,
        env.class_hooks,
        env.ground_hooks
    );
}

uint32_t orbit_magnitude(SeatEnv& env, uint16_t build_distance) {
    const uint32_t first = draw(env, k_orbit_radius);
    const uint32_t second = draw(env, k_orbit_radius);
    // The first draw subtracts whole units and the second adds them.
    return (build_distance + second - first) << 16;
}

uint32_t orbit_heading(SeatEnv& env, int32_t from_x, int32_t from_z, int32_t to_x, int32_t to_z) {
    uint32_t heading = game_math::direction(difference(from_x, to_x), difference(from_z, to_z));
    heading = static_cast<uint32_t>(
        static_cast<int32_t>(heading) - static_cast<int32_t>(draw(env, k_orbit_spread))
    );
    heading = static_cast<uint32_t>(
        static_cast<int32_t>(heading) + static_cast<int32_t>(draw(env, k_orbit_spread))
    );
    return heading;
}

int32_t
cancel_build(KingdomsUnit& unit, KingdomsOrder& order, const KingdomsGame& game, SeatEnv& env) {
    if (order.extra < k_tag_limit) {
        say(env, unit, k_terminated);
        activity(env, unit, 0);
        return 8;
    }
    need(env.hooks.rebind, "rebind")(env.hooks.context, order, 0);
    sim_sleep_piece(order, k_sleep_tick, game);
    return 0;
}

int32_t
build_phase_0(KingdomsUnit& unit, KingdomsOrder& order, const KingdomsGame& game, SeatEnv& env) {
    if (unit.motion == 0)
        return 7;
    if ((definition_of(env, unit).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
        return 7;
    start_maybe(env, unit);
    begin_flight(env, unit, order, game);
    return 1;
}

int32_t
build_phase_1(KingdomsUnit& unit, KingdomsOrder& order, const KingdomsGame& game, SeatEnv& env) {
    const KingdomsUnitDef& built = definition_at(env, game, order.count);
    order.limit = 0;
    const int32_t cell_x = snap_cell(order.pos_x, built.footprint_x);
    const int32_t cell_z = snap_cell(order.pos_z, built.footprint_z);
    order.pos_x = snap_coord(cell_x, built.footprint_x);
    order.pos_z = snap_coord(cell_z, built.footprint_z);
    const map::CellPoint pos{order.pos_x, order.pos_y, order.pos_z};
    const uint32_t reach = static_cast<uint32_t>(definition_of(env, unit).build_distance) << 1;
    plant(env, order, pos, true, reach);
    order.pieces = k_hold_bits;
    return 1;
}

int32_t
place_built(KingdomsUnit& unit, KingdomsOrder& order, const KingdomsUnitDef& built, SeatEnv& env) {
    map::CellPoint goal{order.pos_x, order.pos_y, order.pos_z};
    need(env.hooks.prepare_site, "prepare_site")(env.hooks.context, built, goal);
    order.pos_x = goal.x;
    order.pos_y = goal.y;
    order.pos_z = goal.z;
    const auto seat = static_cast<uint8_t>(unit.seat_byte);
    const auto type = static_cast<uint16_t>(static_cast<uint32_t>(order.count));
    const uint32_t placed = need(env.hooks.place_unit, "place_unit")(
        env.hooks.context, seat, type, goal.x, goal.y, goal.z, 0, 1, 0, 1, 0
    );
    need(env.hooks.rebind, "rebind")(env.hooks.context, order, placed);
    if (order.target == 0) {
        const uint32_t count =
            need(env.hooks.blocked_count, "blocked_count")(env.hooks.context, seat, type);
        const int32_t reported =
            need(env.hooks.report_blocked, "report_blocked")(env.hooks.context, seat, type, count);
        if (reported != 0)
            say(env, unit, k_no_more);
        activity(env, unit, 0);
        return 8;
    }
    KingdomsUnit* subject = unit_from(env, order.target);
    order_issue_built(
        script_of(env, k_get_built),
        1,
        *subject,
        &unit,
        nullptr,
        0,
        0,
        0,
        0,
        nullptr,
        nullptr,
        env.queue
    );
    const uint16_t heading = game_math::direction(
        difference(unit.pos_x, subject->pos_x), difference(unit.pos_z, subject->pos_z)
    );
    const auto delta = static_cast<uint16_t>(heading - unit.heading);
    sim_script_start_building(unit, order, delta, env.queue);
    return 1;
}

int32_t wait_for_cell(KingdomsOrder& order, const KingdomsGame& game) {
    order.limit = sum_of(order.limit, 1);
    sim_sleep_piece(order, k_sleep_cell, game);
    return 2;
}

int32_t build_phase_2(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t reason,
    const KingdomsGame& game,
    SeatEnv& env
) {
    KingdomsUnit* target = unit_from(env, order.target);
    if (target != nullptr && (target->flags & k_alive) != 0 &&
        (target->flags & k_unavailable) == 0) {
        if (target->build_remaining == 0.f || std::isnan(target->build_remaining))
            return 5;
        order_set_kind(order, script_of(env, k_help), env.queue);
        return 0;
    }
    if ((reason & k_reason_refuse) != 0)
        return 8;
    const KingdomsUnitDef& built = definition_at(env, game, order.count);
    const int32_t cell_x = snap_cell(order.pos_x, built.footprint_x);
    const int32_t cell_z = snap_cell(order.pos_z, built.footprint_z);
    const uint32_t cells = pack_cells(cell_x, cell_z);
    int32_t open = need(env.hooks.cell_open, "cell_open")(env.hooks.context, built, 0, cells, 1, 0);
    if (open == 0) {
        open = need(env.hooks.cell_open, "cell_open")(env.hooks.context, built, 0, cells, 1, 1);
        if (open == 0)
            order.limit = sum_of(order.limit, k_blocked_bump);
        if (order.limit == k_blocked_chat)
            say(env, unit, k_wait_clear);
        if (order.limit <= k_blocked_limit)
            return wait_for_cell(order, game);
        say(env, unit, k_blocked);
        return 8;
    }
    need(env.hooks.clear_weapons, "clear_weapons")(env.hooks.context, unit, k_weapon_clear);
    KingdomsPlayer& player = player_from(env, unit.seat);
    const bool seated =
        player.occupied != 0 && player.status == k_active_status && player.index < k_walked_seats &&
        game.players[player.index].units_live != 0 && (unit.flags & k_builder_mark) != 0 &&
        below_double(built.mogrium_income, k_income_bits);
    if (seated) {
        const KingdomsPlayerPool& pool = pool_from(env, player.float_object);
        if (below_double(pool.ratio, k_ratio_bits))
            return 8;
    }
    return place_built(unit, order, built, env);
}

int32_t build_phase_4(KingdomsUnit& unit, KingdomsOrder& order, SeatEnv& env) {
    KingdomsUnit* target = unit_from(env, order.target);
    if (target == nullptr)
        missing("unit_from");
    const uint32_t heading =
        orbit_heading(env, unit.pos_x, unit.pos_z, target->pos_x, target->pos_z);
    const uint32_t magnitude = orbit_magnitude(env, definition_of(env, unit).build_distance);
    const auto word = static_cast<uint16_t>(heading);
    const int32_t sine = game_math::sine_scaled(word, static_cast<int32_t>(magnitude));
    const int32_t cosine = game_math::cosine_scaled(word, static_cast<int32_t>(magnitude));
    const map::CellPoint pos{
        sum_of(target->pos_x, sine), target->pos_y, sum_of(target->pos_z, cosine)
    };
    plant(env, order, pos, false, word);
    order.state = 6;
    return 4;
}

int32_t
build_phase_6(KingdomsUnit& unit, KingdomsOrder& order, const KingdomsGame& game, SeatEnv& env) {
    KingdomsUnit* target = unit_from(env, order.target);
    if (target == nullptr)
        missing("unit_from");
    const float amount = worker_amount(definition_of(env, unit).worker_time);
    const int32_t advanced =
        need(env.hooks.advance_build, "advance_build")(env.hooks.context, unit, *target, amount);
    if (advanced != 0) {
        emit_spark(env, unit.script_machine, 0);
        emit_spark(env, target->script_machine, 1);
    }
    if (target->build_remaining == 0.f || std::isnan(target->build_remaining))
        return 1;
    sim_sleep_piece(order, k_sleep_tick, game);
    order.state = 5;
    order.pieces |= k_flag_sleep_extra;
    return 4;
}

int32_t
build_phase_7(KingdomsUnit& unit, KingdomsOrder& order, const KingdomsGame& game, SeatEnv& env) {
    activity(env, unit, 0);
    if (order.extra != k_tag_limit)
        return 5;
    KingdomsUnit* target = unit_from(env, order.target);
    int32_t summed = static_cast<int32_t>(draw(env, k_park_draw));
    summed += static_cast<int32_t>(draw(env, k_park_draw));
    summed += static_cast<int32_t>(draw(env, k_park_draw));
    const uint32_t trait = definition_of(env, unit).trait_flags;
    const int32_t kind = static_cast<int32_t>((((trait >> k_fly_shift) & 1u) << 2) | 1u);
    const int32_t span = (summed + kind) << k_park_shift;
    order_issue_built(
        script_of(env, k_park),
        1,
        *target,
        nullptr,
        nullptr,
        span,
        0,
        0,
        0,
        nullptr,
        nullptr,
        env.queue
    );
    need(env.hooks.rebind, "rebind")(env.hooks.context, order, 0);
    sim_sleep_piece(order, k_sleep_tick, game);
    return 0;
}

int32_t repair_fail(KingdomsUnit& unit, SeatEnv& env) {
    say(env, unit, k_repair_failed);
    activity(env, unit, 0);
    return 8;
}

int32_t
repair_phase_0(KingdomsUnit& unit, KingdomsOrder& order, const KingdomsGame& game, SeatEnv& env) {
    if (unit.motion == 0)
        return 7;
    if ((definition_of(env, unit).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
        return 7;
    KingdomsUnit* target = unit_from(env, order.target);
    if (target == nullptr)
        missing("unit_from");
    if (need(env.hooks.repair_allowed, "repair_allowed")(env.hooks.context, unit, *target) == 0) {
        say(env, unit, k_repair_refused);
        return 8;
    }
    start_maybe(env, unit);
    begin_flight(env, unit, order, game);
    return 1;
}

int32_t repair_phase_1(KingdomsUnit& unit, KingdomsOrder& order, SeatEnv& env) {
    const map::CellPoint pos{order.pos_x, order.pos_y, order.pos_z};
    const uint32_t reach = static_cast<uint32_t>(definition_of(env, unit).build_distance) << 1;
    plant(env, order, pos, true, reach);
    order.pieces = k_hold_bits;
    return 1;
}

int32_t repair_phase_3(KingdomsUnit& unit, KingdomsOrder& order, SeatEnv& env) {
    const uint32_t heading = orbit_heading(env, unit.pos_x, unit.pos_z, order.pos_x, order.pos_z);
    const uint32_t magnitude = orbit_magnitude(env, definition_of(env, unit).build_distance);
    const auto word = static_cast<uint16_t>(heading);
    const int32_t sine = game_math::sine_scaled(word, static_cast<int32_t>(magnitude));
    const int32_t cosine = game_math::cosine_scaled(word, static_cast<int32_t>(magnitude));
    const map::CellPoint pos{sum_of(order.pos_x, sine), order.pos_y, sum_of(order.pos_z, cosine)};
    plant(env, order, pos, false, word);
    order.state = 5;
    return 4;
}

int32_t repair_phase_4(KingdomsUnit& unit, KingdomsOrder& order, SeatEnv& env) {
    if ((unit.flags & k_stay_bits) != 0) {
        KingdomsUnit* target = unit_from(env, order.target);
        if (target == nullptr)
            missing("unit_from");
        if ((target->flags & k_stay_bits) == 0 && draw(env, k_repair_stay) == 0) {
            order.state = 3;
            return 4;
        }
        if (draw(env, k_stay_draw) == 0) {
            order.state = 3;
            return 4;
        }
        return 1;
    }
    order.state = 3;
    return 4;
}

int32_t
repair_phase_5(KingdomsUnit& unit, KingdomsOrder& order, const KingdomsGame& game, SeatEnv& env) {
    KingdomsUnit* target = unit_from(env, order.target);
    if (target == nullptr)
        missing("unit_from");
    if ((target->flags & 3u) != k_grounded) {
        activity(env, unit, 0);
        return 8;
    }
    const auto health = static_cast<int32_t>(target->health);
    if (static_cast<uint32_t>(health) >= definition_of(env, *target).max_damage)
        return 1;
    const int32_t reach = planar_reach(
        high_word(unit.pos_x) - high_word(target->pos_x),
        high_word(unit.pos_z) - high_word(target->pos_z)
    );
    const int32_t limit = static_cast<int32_t>(definition_of(env, unit).build_distance) << 1;
    if (reach > limit) {
        activity(env, unit, 0);
        return 0;
    }
    const float amount = worker_amount(definition_of(env, unit).worker_time);
    need(env.hooks.apply_repair, "apply_repair")(env.hooks.context, unit, *target, amount, 1);
    emit_spark(env, unit.script_machine, 0);
    emit_spark(env, target->script_machine, 1);
    sim_sleep_piece(order, k_sleep_tick, game);
    order.pieces |= k_flag_sleep_extra;
    order.state = 4;
    return 4;
}

} // namespace

int32_t sim_order_turn(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t reason,
    const KingdomsGame& game,
    SeatEnv& env
) {
    if (unit.motion == 0)
        return 7;
    const uint16_t mode = motion_of(env, unit).flags;
    const int32_t step = turn_gate(definition_of(env, unit), mode);
    if (static_cast<uint16_t>(step) == 0)
        return 7;
    if ((reason & k_reason_stop) != 0) {
        need(env.hooks.clear_heading, "clear_heading")(env.hooks.context, unit.motion);
        return 5;
    }
    if (order.state != 0)
        return 7;
    const auto wanted = static_cast<uint16_t>(static_cast<uint32_t>(order.count));
    if (unit.heading == wanted) {
        need(env.hooks.clear_heading, "clear_heading")(env.hooks.context, unit.motion);
        return 5;
    }
    need(env.hooks.set_heading, "set_heading")(env.hooks.context, unit.motion, wanted);
    order.pieces = static_cast<uint32_t>(k_turn_store);
    sim_sleep_piece(order, k_sleep_tick, game);
    return 2;
}

BuildSquadTable& sim_init_seat_orders(
    BuildSquadTable& table,
    oa_ref32 seat,
    const KingdomsPlayer& player,
    SeatSquadStore& store,
    KingdomsGame& game,
    uint32_t& random_state,
    const SeatSquadBindings& bindings
) {
    constexpr uint32_t pace = 30;
    constexpr int32_t first_threshold = 200000;
    constexpr int32_t second_threshold = 500000;
    constexpr int32_t last_threshold = 1000000;
    constexpr int32_t helper_slot = 96;
    constexpr int32_t last_pair = 97;

    table.seat = seat;
    table.seat_index = player.index;
    oa::base::bytes::store_le32(table.carried_after_seat_index + sizeof(uint32_t), 0);
    oa::base::bytes::store_le32(table.carried_after_seat_index, pace);
    table.ready_tick = 0;
    table.cursor = player.units_end;
    for (int32_t slot = 0; slot < squad_table_slot_count; ++slot)
        table.squads[slot] = 0;
    table.after_squads = 0;

    BuilderTickHooks builders{};
    builders.build.links = bindings.links;
    BuildQueueHooks queue{};
    queue.sites.links = bindings.links;
    const auto state = [&](int32_t slot) {
        return player.squads +
               static_cast<uint32_t>(slot) * static_cast<uint32_t>(sizeof(SquadState));
    };
    const auto take = [&]() -> BuildSquad& {
        if (store.count >= store.helpers.size())
            list_full("seat squad helpers");
        return store.helpers[store.count++];
    };
    const auto put = [&](int32_t slot, const BuildSquad& node) {
        table.squads[slot] = store.first + static_cast<uint32_t>(&node - store.helpers.data());
    };
    for (int32_t slot = 1; slot < builder_slot_first; ++slot) {
        auto& node = take();
        node.operations = bindings.builder;
        put(
            slot,
            sim_init_builder_squad(node, bindings.table, state(slot), game, random_state, builders)
        );
    }
    const auto pair = [&](int32_t slot, int32_t threshold) {
        auto& strike = take();
        put(slot,
            sim_make_strike_squad(
                strike, bindings.table, state(slot), bindings.strike, slot + 1, threshold, queue
            ));
        auto& backup = take();
        put(slot + 1,
            sim_make_backup_squad(
                backup, bindings.table, state(slot + 1), bindings.backup, slot, queue
            ));
    };
    for (int32_t slot = builder_slot_first; slot <= builder_slot_last; slot += 2)
        pair(slot, first_threshold);
    for (int32_t slot = high_slot_first; slot <= high_slot_last; slot += 2)
        pair(slot, second_threshold);
    for (int32_t slot = k_high_slot_first; slot <= k_high_slot_last; ++slot) {
        auto& node = take();
        put(slot, sim_make_vtol_squad(node, bindings.table, state(slot), bindings.vtol, queue));
    }
    auto& helper = take();
    put(helper_slot,
        sim_init_squad_helper(
            helper, bindings.table, state(helper_slot), bindings.helper, bindings.links
        ));
    pair(last_pair, last_threshold);

    table.gate_fallback = player.occupied != 0 && player.status == k_active_status ? 1 : 0;
    table.opening_done = 0;
    return table;
}

void sim_free_seat_orders(
    BuildSquadTable& table, SeatSquadStore& store, const SeatSquadBindings& bindings
) {
    const auto release = [&](oa_ref32 ref) {
        if (ref == 0)
            return;
        const auto& links = bindings.links;
        auto* helper = need(links.squad_at, "squad_at")(links.context, ref);
        if (helper == nullptr)
            missing("squad helper");
        helper->operations = bindings.helper;
    };
    for (int32_t slot = 0; slot < squad_table_slot_count; ++slot) {
        release(table.squads[slot]);
        table.squads[slot] = 0;
    }
    release(table.after_squads);
    table.after_squads = 0;
    store.count = 0;
}

void sim_call_order_zero(const BuildSquad& helper, int32_t out[3], const BuilderSquadHooks& hooks) {
    (void)sim_average_squad_position(helper, out, 0, hooks);
}

oa_ref32 sim_order_dword_slot(const BuildSquad& helper, int32_t index) noexcept {
    if (index < 0 || index >= squad_value_count)
        index = 0;
    constexpr uint32_t values = offsetof(SquadState, values);
    constexpr uint32_t stride = sizeof(int32_t);
    return helper.state + values + static_cast<uint32_t>(index) * stride;
}

int32_t sim_order_vtol_build(
    KingdomsUnit& unit, KingdomsOrder& order, uint32_t reason, KingdomsGame& game, SeatEnv& env
) {
    if ((reason & k_reason_stop) != 0) {
        activity(env, unit, 0);
        return 5;
    }
    if ((reason & k_reason_cancel) != 0 || (order.state > 2 && order.target == 0))
        return cancel_build(unit, order, game, env);
    if (order.target != 0) {
        KingdomsUnit* subject = unit_from(env, order.target);
        const bool feature =
            (definition_of(env, *subject).trait_flags & OA_KINGDOMS_TRAIT_FEATURE) != 0;
        if (!feature && ((subject->flags & k_alive) == 0 || (subject->flags & k_unavailable) != 0))
            return cancel_build(unit, order, game, env);
    }
    if (unit.held_altitude == game.altitude_limit)
        return push_inside(unit, order, game, env);
    if (unit.stage >= 8)
        return step_out(unit, order, game, env);
    switch (order.state) {
    case 0:
        return build_phase_0(unit, order, game, env);
    case 1:
        return build_phase_1(unit, order, game, env);
    case 2:
        return build_phase_2(unit, order, reason, game, env);
    case 3: {
        const int32_t result = need(env.hooks.follow_near, "follow_near")(
            env.hooks.context, unit, order, k_follow_limit
        );
        if (result == 1)
            activity(env, unit, 1);
        return result;
    }
    case 4:
        return build_phase_4(unit, order, env);
    case 5:
        if ((unit.flags & k_stay_bits) != 0 && draw(env, k_stay_draw) != 0)
            return 1;
        order.state = 4;
        return 4;
    case 6:
        return build_phase_6(unit, order, game, env);
    case 7:
        return build_phase_7(unit, order, game, env);
    default:
        return 7;
    }
}

int32_t sim_order_vtol_repair(
    KingdomsUnit& unit, KingdomsOrder& order, uint32_t reason, KingdomsGame& game, SeatEnv& env
) {
    if ((reason & k_reason_stop) != 0) {
        activity(env, unit, 0);
        return 5;
    }
    KingdomsUnit* target = unit_from(env, order.target);
    if (target == nullptr || (target->flags & k_alive) == 0 || (target->flags & k_unavailable) != 0)
        return repair_fail(unit, env);
    if (order.limit != 0) {
        const int32_t reach = planar_reach(
            high_word(unit.pos_x) - static_cast<int32_t>(order.mark_x),
            high_word(unit.pos_z) - static_cast<int32_t>(order.mark_z)
        );
        if (reach >= order.limit) {
            activity(env, unit, 0);
            return 5;
        }
    }
    if ((target->flags & 3u) != k_grounded) {
        say(env, unit, k_repair_failed);
        activity(env, unit, 0);
        return 5;
    }
    order.pos_x = target->pos_x;
    order.pos_y = target->pos_y;
    order.pos_z = target->pos_z;
    if (unit.held_altitude == game.altitude_limit)
        return push_inside(unit, order, game, env);
    if (unit.stage >= 8)
        return step_out(unit, order, game, env);
    switch (order.state) {
    case 0:
        return repair_phase_0(unit, order, game, env);
    case 1:
        return repair_phase_1(unit, order, env);
    case 2:
        if ((reason & k_reason_refuse) != 0)
            return 8;
        need(env.hooks.clear_weapons, "clear_weapons")(env.hooks.context, unit, k_weapon_clear);
        activity(env, unit, 1);
        return 1;
    case 3:
        return repair_phase_3(unit, order, env);
    case 4:
        return repair_phase_4(unit, order, env);
    case 5:
        return repair_phase_5(unit, order, game, env);
    case 6:
        activity(env, unit, 0);
        return 5;
    default:
        return 7;
    }
}

void sim_command_order_at(void* console, KingdomsGame& game, SeatEnv& env, CommandIssue& issue) {
    const char* token = need(env.hooks.token_text, "token_text")(env.hooks.context, console, 1, "");
    const uint8_t script = script_of(env, token);
    if (script == 0)
        return;
    const int32_t coord_a =
        need(env.hooks.token_int, "token_int")(env.hooks.context, console, 1, 0);
    const int32_t coord_b =
        need(env.hooks.token_int, "token_int")(env.hooks.context, console, 2, 0);
    OrderGesture gesture{};
    gesture.flags = game.mouse_keys;
    sim_issue_build_or_move(
        game,
        issue.tables,
        gesture,
        0,
        script,
        nullptr,
        coord_a,
        coord_b,
        0,
        issue.collected,
        issue.local_units,
        *need(env.random_state, "random state"),
        issue.crt_seed,
        issue.hooks
    );
}

void sim_command_order_token(void* console, SeatEnv& env) {
    const int32_t count = need(env.hooks.token_count, "token_count")(env.hooks.context, console);
    if (count <= 1) {
        need(env.hooks.store_category, "store_category")(env.hooks.context, nullptr);
        return;
    }
    const char* token = need(env.hooks.token_text, "token_text")(env.hooks.context, console, 1, "");
    need(env.hooks.store_category, "store_category")(env.hooks.context, token);
}

void sim_set_order_mode(KingdomsGame& game, uint8_t mode) noexcept {
    game.order_mode = mode;
    game.command_flags &= ~k_mode_bit;
    game.command_flags &= ~k_command_bit;
}

void sim_scale_build_progress(KingdomsUnit& unit, int32_t amount, SeatEnv& env) {
    const float scaled = static_cast<float>(amount) * k_half;
    need(env.hooks.advance_build, "advance_build")(env.hooks.context, unit, unit, scaled);
}

} // namespace oa::kingdoms::sim::orders
