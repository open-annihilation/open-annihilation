// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL follow, landing, pickup, and the landing pad.

#include "oa/kingdoms/sim/orders/landing_orders.hpp"

#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/kingdoms/sim/orders/seat_grids.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/game_math/extended.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <span>

namespace oa::kingdoms::sim::orders {
namespace {

namespace game_math = oa::base::game_math;

constexpr int32_t map_edge = 0x00c00000;
constexpr int32_t map_margin = 0xff40;
constexpr int32_t pull_reach = 0x03200000;
constexpr uint32_t hold_bits = 0x700;
constexpr uint32_t seek_mark = 8;
constexpr uint32_t seek_bits = 0x728;
constexpr uint32_t far_bit = 0x08000000;
constexpr uint32_t withheld_bit = 0x1000;
constexpr uint32_t ready_bit = 0x20;
constexpr uint32_t load_bit = 0x80;
constexpr int32_t velocity_split = 0x30000;
constexpr int32_t radius_slow = 0x0a;
constexpr int32_t radius_fast = 0x0f;
constexpr int32_t radius_floor = 0x50;
constexpr int32_t close_bias = 0x190;
constexpr int32_t close_shift = 17;
constexpr int32_t arrival_close = 0x10;
constexpr int32_t arrival_pull = 0x80;
constexpr int32_t transport_min = 0x10;
constexpr int32_t seek_gap = 0x22;
constexpr int32_t div3_magic = static_cast<int32_t>(0x55555556);
/// The pad query writes four pieces. The count is those four out-pointers.
constexpr int pad_slots = 4;
constexpr int32_t child_cap = 6;
constexpr int32_t approach_limit = 4;
constexpr int32_t surface_retry_limit = 10;
constexpr uint16_t surface_min_distance = 51;
constexpr int32_t boarding_gap = 16;
constexpr uint32_t surface_wait = 15;
constexpr uint32_t approach_failed = 0x200;
constexpr int32_t hover_limit = 0x0f;
constexpr int32_t pickup_limit = 6;
constexpr int phase_landing_last = 3;
constexpr int phase_pickup_last = 4;
constexpr int stage_step = 5;
constexpr uint32_t caller_hold = 0x700;
constexpr uint32_t caller_abort = 8;
constexpr uint32_t unit_stride = 0x138;

[[noreturn]] void not_implemented(const char* name) noexcept {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (fn == nullptr)
        not_implemented(name);
    return fn;
}

int32_t wrap_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

/// First minus second. The subtraction wraps at 32 bits.
int32_t difference(int32_t first, int32_t second) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(first) - static_cast<uint32_t>(second));
}

int32_t draw(uint32_t& state, uint32_t bound) noexcept {
    return static_cast<int32_t>(game_math::random_bounded(state, bound));
}

/// The low word of a value cut toward zero. The lengths converted here stay below 2^63.
int32_t chop_low(game_math::Extended value) noexcept {
    if (value.significand == 0 || value.exponent < 0)
        return 0;
    uint32_t low = static_cast<uint32_t>(value.significand >> (63 - value.exponent));
    if (value.negative)
        low = 0u - low;
    return static_cast<int32_t>(low);
}

int32_t planar_length(int32_t dx, int32_t dz) noexcept {
    const game_math::Extended east = game_math::multiply(
        game_math::to_extended(dx), game_math::to_extended(dx), game_math::Precision::bits_53
    );
    const game_math::Extended north = game_math::multiply(
        game_math::to_extended(dz), game_math::to_extended(dz), game_math::Precision::bits_53
    );
    const game_math::Extended sum = game_math::add(east, north, game_math::Precision::bits_53);
    return chop_low(game_math::square_root(sum, game_math::Precision::bits_53));
}

/// Half the footprint diagonal, widened the way the scale of 16 is cut.
int32_t footprint_half(int16_t footprint_z, int16_t footprint_x) noexcept {
    const game_math::Extended depth = game_math::to_extended(static_cast<int32_t>(footprint_z));
    const game_math::Extended width = game_math::to_extended(static_cast<int32_t>(footprint_x));
    const game_math::Extended depth_square =
        game_math::multiply(depth, depth, game_math::Precision::bits_53);
    const game_math::Extended width_square =
        game_math::multiply(width, width, game_math::Precision::bits_53);
    const game_math::Extended sum =
        game_math::add(depth_square, width_square, game_math::Precision::bits_53);
    const game_math::Extended root = game_math::square_root(sum, game_math::Precision::bits_53);
    const game_math::Extended scaled =
        game_math::multiply(root, game_math::to_extended(16), game_math::Precision::bits_53);
    return chop_low(scaled) / 2;
}

bool zero_or_unordered(float value) noexcept {
    return !(value < 0.f) && !(value > 0.f);
}

int32_t map_limit(int32_t screen_div) noexcept {
    const uint32_t sum = static_cast<uint32_t>(screen_div) + static_cast<uint32_t>(map_margin);
    return static_cast<int32_t>(sum << 16);
}

int32_t clamp_axis(int32_t value, int32_t screen_div) noexcept {
    if (value < map_edge)
        return map_edge;
    const int32_t limit = map_limit(screen_div);
    if (value > limit)
        return limit;
    return value;
}

int32_t square_high(int32_t value) noexcept {
    const int64_t product = static_cast<int64_t>(value) * value;
    return static_cast<int32_t>(static_cast<uint64_t>(product) >> 32);
}

int32_t high_of(int32_t dx, int32_t dy, int32_t dz) noexcept {
    uint32_t sum = static_cast<uint32_t>(square_high(dx));
    sum += static_cast<uint32_t>(square_high(dz));
    sum += static_cast<uint32_t>(square_high(dy));
    return static_cast<int32_t>(sum);
}

int32_t high_horizontal(int32_t dx, int32_t dz) noexcept {
    const uint32_t sum =
        static_cast<uint32_t>(square_high(dx)) + static_cast<uint32_t>(square_high(dz));
    return static_cast<int32_t>(sum);
}

int32_t transport_square(uint16_t distance) noexcept {
    const uint32_t wide = distance;
    return static_cast<int32_t>(wide * wide);
}

int32_t divide_by_three(int32_t value) noexcept {
    const int64_t product = static_cast<int64_t>(value) * div3_magic;
    const int32_t high = static_cast<int32_t>(static_cast<uint64_t>(product) >> 32);
    const uint32_t adjust = static_cast<uint32_t>(high) >> 31;
    return high + static_cast<int32_t>(adjust);
}

int32_t shifted(int32_t value, int bits) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(value) << bits);
}

map::CellPoint unit_point(const KingdomsUnit& unit) noexcept {
    return map::CellPoint{unit.pos_x, unit.pos_y, unit.pos_z};
}

map::CellPoint order_point(const KingdomsOrder& order) noexcept {
    return map::CellPoint{order.pos_x, order.pos_y, order.pos_z};
}

const KingdomsGame& game_of(const OrderQueueEnv& env) {
    if (env.game == nullptr)
        not_implemented("game");
    return *env.game;
}

const KingdomsUnitDef& definition_of(const KingdomsUnit& unit, const OrderQueueEnv& env) {
    const KingdomsUnitDef* def =
        need(env.hooks.unit_definition, "unit_definition")(env.hooks.context, unit.def);
    if (def == nullptr)
        not_implemented("unit definition");
    return *def;
}

KingdomsUnit* unit_from_token(const OrderQueueEnv& env, uint32_t token) noexcept {
    if (token == 0 || env.units == nullptr || env.game == nullptr ||
        env.game->unit_array_begin == 0)
        return nullptr;
    if (token < env.game->unit_array_begin)
        return nullptr;
    const uint32_t delta = token - env.game->unit_array_begin;
    if (delta % unit_stride != 0)
        return nullptr;
    const uint32_t index = delta / unit_stride;
    if (index >= env.unit_count)
        return nullptr;
    return env.units + index;
}

KingdomsUnit& unit_of(uint32_t token, const OrderQueueEnv& env) {
    KingdomsUnit* unit = unit_from_token(env, token);
    if (unit == nullptr)
        not_implemented("unit");
    return *unit;
}

uint32_t token_of(const KingdomsUnit& unit, const OrderQueueEnv& env) {
    if (env.game == nullptr)
        not_implemented("game");
    if (env.units == nullptr)
        not_implemented("unit");
    const auto index = static_cast<uint32_t>(&unit - env.units);
    if (index >= env.unit_count)
        not_implemented("unit");
    return env.game->unit_array_begin + index * unit_stride;
}

KingdomsPlayer& player_of(uint32_t ref, const OrderQueueEnv& env) {
    KingdomsPlayer* seat =
        need(env.hooks.player_from_ref, "player_from_ref")(env.hooks.context, ref);
    if (seat == nullptr)
        not_implemented("seat");
    return *seat;
}

uint8_t kind_of(const char* name, const OrderQueueEnv& env) {
    return need(env.hooks.kind_for_name, "kind_for_name")(env.hooks.context, name);
}

bool alive_unit(const KingdomsUnit& unit) noexcept {
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
}

bool withheld_unit(const KingdomsUnit& unit) noexcept {
    return (unit.flags & withheld_bit) != 0;
}

/// First free order after the cursor. Slot 0 is never handed out.
KingdomsOrder& take_order(OrderQueueEnv& env) {
    OrderStore* store = env.orders;
    if (store == nullptr || store->orders == nullptr || store->in_use == nullptr ||
        store->capacity < 2)
        end_list_full("order");
    const uint32_t slots = store->capacity - 1u;
    for (uint32_t step = 1; step <= slots; ++step) {
        const uint32_t slot = (store->cursor + step - 1u) % slots + 1u;
        if (store->in_use[slot] == 0) {
            store->in_use[slot] = 1;
            store->cursor = slot;
            store->orders[slot] = KingdomsOrder{};
            return store->orders[slot];
        }
    }
    end_list_full("order");
}

void release_order(OrderQueueEnv& env, KingdomsOrder& order) {
    order_destroy(order, env);
    env.orders->in_use[&order - env.orders->orders] = 0;
}

/// Goal hooks can update the store, so resolve the token again after each call.
AirGoal* flying_goal(OrderQueueEnv& env, uint32_t token) {
    if (env.goals == nullptr || token == 0 || token > env.goals->slot_count)
        not_implemented("goal");
    auto* bytes = env.goals->bytes + static_cast<std::size_t>(token - 1u) * goal_slot_bytes;
    return std::launder(reinterpret_cast<AirGoal*>(bytes));
}

void sleep_order(KingdomsOrder& order, uint32_t delay, const OrderQueueEnv& env) {
    sim_sleep_piece(order, delay, game_of(env));
}

KingdomsOrder& make_order(
    uint8_t kind,
    KingdomsUnit* link,
    int32_t count,
    int32_t extra,
    int32_t limit,
    OrderQueueEnv& env
) {
    KingdomsOrder& made = take_order(env);
    order_construct(made, kind, link, nullptr, count, extra, limit, 0, 0, 0, 0, 0, 0, env);
    return made;
}

/// Queues an order whose kind is set. A zero kind is destroyed and its slot given back.
bool queue_live(KingdomsUnit& unit, KingdomsOrder& made, OrderQueueEnv& env) {
    if (made.kind == 0) {
        release_order(env, made);
        return false;
    }
    order_queue_at_head(unit, &made, env);
    return true;
}

const KingdomsOrder* queued_node(uint32_t slot, const OrderQueueEnv& env) {
    if (slot == 0)
        return nullptr;
    if (env.orders == nullptr || env.orders->orders == nullptr || slot >= env.orders->capacity)
        not_implemented("order");
    return &env.orders->orders[slot];
}

void attach_goal(
    KingdomsOrder& order,
    uint32_t token,
    int32_t radius,
    OrderQueueEnv& env,
    const LandingHooks& hooks
) {
    need(hooks.set_arrival, "set_arrival")(hooks.context, flying_goal(env, token), radius);
    need(env.hooks.replace_goal, "replace_goal")(env.hooks.context, order, token);
}

uint32_t point_goal(
    KingdomsOrder& order,
    const map::CellPoint& position,
    OrderQueueEnv& env,
    const LandingHooks& hooks
) {
    const auto token = take_flying_goal(env.goals).token;
    need(hooks.goal_at_point, "goal_at_point")(
        hooks.context, flying_goal(env, token), order, position
    );
    return token;
}

int32_t pull_inside(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t& /*random_state*/,
    OrderQueueEnv& env,
    const LandingHooks& hooks
) {
    const KingdomsGame& game = game_of(env);
    const int32_t altitude = need(hooks.held_altitude, "held_altitude")(hooks.context, unit);
    if (altitude != game.altitude_limit)
        return 0;
    const map::CellPoint origin = unit_point(unit);
    map::CellPoint clamped = origin;
    clamped.x = clamp_axis(origin.x, game.screen_div_x);
    clamped.z = clamp_axis(origin.z, game.screen_div_y);
    const uint16_t heading = static_cast<uint16_t>(
        need(hooks.heading_between, "heading_between")(hooks.context, origin, clamped)
    );
    const map::CellPoint sum{
        wrap_add(origin.x, -game_math::sine_scaled(heading, pull_reach)),
        origin.y,
        wrap_add(origin.z, -game_math::cosine_scaled(heading, pull_reach))
    };
    const uint32_t token = point_goal(order, sum, env, hooks);
    need(hooks.set_arrival, "set_arrival")(hooks.context, flying_goal(env, token), arrival_pull);
    order.pieces |= hold_bits;
    need(env.hooks.replace_goal, "replace_goal")(env.hooks.context, order, token);
    return 2;
}

bool queue_step_out(
    KingdomsUnit& unit, KingdomsOrder& order, uint32_t& random_state, OrderQueueEnv& env
) {
    KingdomsOrder& made = take_order(env);
    const int32_t count =
        shifted(draw(random_state, 15) + static_cast<int32_t>(unit.footprint_x), 4);
    const uint8_t kind = kind_of("VTOL_StepOut", env);
    order_construct(made, kind, nullptr, nullptr, count, 0, 0, 0, 0, 0, 0, 0, 0, env);
    if (made.kind == 0) {
        release_order(env, made);
        return false;
    }
    order_queue_at_head(unit, &made, env);
    order.state = 1;
    sleep_order(order, 1, env);
    return true;
}

int32_t queue_formation(KingdomsUnit& unit, int32_t limit, OrderQueueEnv& env) {
    // The program takes the order, then asks for the script.
    KingdomsOrder& made = take_order(env);
    const uint8_t kind = kind_of("VTOL_Move_Formation", env);
    order_construct(made, kind, nullptr, nullptr, 0, 0, limit, 0, 0, 0, 0, 0, 0, env);
    if (!queue_live(unit, made, env))
        return 7;
    return 0;
}

int32_t roll_radius(int32_t base, uint32_t& random_state) noexcept {
    return shifted(draw(random_state, 10) + base, 4);
}

int32_t orbit_radius(int32_t third, int32_t base, uint32_t& random_state) noexcept {
    int32_t radius = roll_radius(base, random_state);
    if (third >= radius)
        radius = roll_radius(base, random_state);
    else
        radius = third;
    if (radius < radius_floor)
        return radius_floor;
    radius = roll_radius(base, random_state);
    if (third < radius)
        return third;
    return roll_radius(base, random_state);
}

void write_marks(KingdomsOrder& piece, const KingdomsUnit& unit) noexcept {
    piece.mark_x = static_cast<int16_t>(static_cast<uint32_t>(unit.pos_x) >> 16);
    piece.mark_z = static_cast<int16_t>(static_cast<uint32_t>(unit.pos_z) >> 16);
}

/// Units a visit named, in the routine's own array of `k_nearby_unit_limit` references:
/// a visit can name any unit of the pool. Only the first `count` are set.
struct VisitList {
    uint32_t* refs{};
    int count{};
};

void keep_visit(void* context, uint32_t unit_ref) {
    auto* list = static_cast<VisitList*>(context);
    if (list->count == k_nearby_unit_limit)
        end_list_full("visited units");
    list->refs[list->count++] = unit_ref;
}

bool keep_visited(const KingdomsUnit& picked) noexcept {
    if (!alive_unit(picked) || withheld_unit(picked))
        return false;
    if (!zero_or_unordered(picked.build_remaining))
        return false;
    return (picked.flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0;
}

map::CellPoint offset_point(const KingdomsUnit& unit, int32_t magnitude) noexcept {
    const uint16_t heading = unit.heading;
    return map::CellPoint{
        wrap_add(unit.pos_x, -game_math::sine_scaled(heading, magnitude)),
        unit.pos_y,
        wrap_add(unit.pos_z, -game_math::cosine_scaled(heading, magnitude))
    };
}

int32_t close_magnitude(uint16_t distance) noexcept {
    return static_cast<int32_t>(
        (static_cast<uint32_t>(distance) + static_cast<uint32_t>(close_bias)) << close_shift
    );
}

uint32_t pack_cells(int32_t x, int32_t z) noexcept {
    const uint16_t cell_x = static_cast<uint16_t>(static_cast<uint32_t>(x) >> 20);
    const uint16_t cell_z = static_cast<uint16_t>(static_cast<uint32_t>(z) >> 20);
    return static_cast<uint32_t>(cell_x) | (static_cast<uint32_t>(cell_z) << 16);
}

std::span<const KingdomsUnit> unit_span(const OrderQueueEnv& env) {
    if (env.units == nullptr && env.unit_count != 0)
        not_implemented("unit");
    return std::span<const KingdomsUnit>(env.units, env.unit_count);
}

int32_t
scaled_children(const KingdomsUnit& unit, const KingdomsUnit& child, const OrderQueueEnv& env) {
    const KingdomsUnitDef& def = definition_of(child, env);
    const int32_t half = footprint_half(def.footprint_z, def.footprint_x);
    const auto units = unit_span(env);
    const oa_ref32 first = game_of(env).unit_array_begin;
    int32_t count = util_count_children(unit, units, first);
    if (count > child_cap)
        count = child_cap;
    else
        count = util_count_children(unit, units, first);
    return static_cast<int32_t>(static_cast<uint32_t>(count) * static_cast<uint32_t>(half));
}

} // namespace

int32_t sim_order_vtol_follow(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t events,
    uint32_t& random_state,
    OrderQueueEnv& env,
    OrderPieceEnv& pieces,
    const LandingHooks& hooks
) noexcept {
    const int32_t pulled = pull_inside(unit, order, random_state, env, hooks);
    if (pulled != 0)
        return pulled;
    if (order.state != 0 && unit.stage >= stage_step) {
        if (!queue_step_out(unit, order, random_state, env))
            return 8;
        return 2;
    }
    if (need(hooks.within_span, "within_span")(hooks.context, unit, 1, 3) != 0) {
        map::CellPoint slot{};
        map::CellPoint* got = need(hooks.span_point, "span_point")(hooks.context, slot, unit, 0, 1);
        if (got == nullptr)
            not_implemented("span point");
        const map::CellPoint goal = order_point(order);
        const map::CellPoint at = unit_point(unit);
        const int32_t slot_sum = high_of(
            difference(goal.x, got->x), difference(goal.y, got->y), difference(goal.z, got->z)
        );
        const int32_t here_sum =
            high_of(difference(goal.x, at.x), difference(goal.y, at.y), difference(goal.z, at.z));
        if (slot_sum > here_sum) {
            if ((order.marks & far_bit) != 0 && draw(random_state, 4) == 0) {
                need(hooks.release_formation, "release_formation")(hooks.context, unit);
                if (pieces.queue == nullptr || pieces.queue->orders == nullptr)
                    not_implemented("order pieces");
                sim_drop_order_pieces(unit, 0, pieces);
                return 2;
            }
            order.marks |= far_bit;
        }
        return queue_formation(unit, -2, env);
    }
    if (need(hooks.within_span, "within_span")(hooks.context, unit, 0, 4) != 0)
        return queue_formation(unit, 4, env);
    if ((order.marks & far_bit) != 0 && draw(random_state, 10) == 0)
        order.marks &= ~far_bit;
    if (order.state == 0) {
        if (unit.motion == 0)
            return 7;
        if ((definition_of(unit, env).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
            return 7;
        order_ensure_parked(unit, order, env);
        need(hooks.begin_flight, "begin_flight")(hooks.context, unit, order, 0, 0);
        order.tail_a &= ~hold_bits;
        need(hooks.signal_weapons, "signal_weapons")(hooks.context, unit, 3);
        return 1;
    }
    if (order.state == 1) {
        const map::CellPoint goal = order_point(order);
        const map::CellPoint at = unit_point(unit);
        const uint32_t heading =
            need(hooks.heading_between, "heading_between")(hooks.context, at, goal);
        const int32_t length = planar_length(difference(at.x, goal.x), difference(at.z, goal.z));
        const auto high = static_cast<int16_t>(static_cast<uint32_t>(length) >> 16);
        int32_t lateral = shifted(draw(random_state, 5) + 8, 4);
        int32_t radial = shifted(draw(random_state, 5), 4);
        if (radial + lateral > 3 * static_cast<int32_t>(high)) {
            lateral = 0;
            radial = 0;
        }
        const int32_t radial_mag = shifted(radial, 16);
        const int32_t lateral_mag = shifted(lateral, 16);
        const auto angle = static_cast<uint16_t>(draw(random_state, 0x10000));
        const int32_t spin_x = -game_math::sine_scaled(angle, radial_mag);
        const int32_t spin_z = -game_math::cosine_scaled(angle, radial_mag);
        const auto face = static_cast<uint16_t>(heading);
        const int32_t face_x = -game_math::sine_scaled(face, lateral_mag);
        const int32_t face_z = -game_math::cosine_scaled(face, lateral_mag);
        const map::CellPoint point{
            wrap_add(wrap_add(goal.x, face_x), spin_x),
            goal.y,
            wrap_add(wrap_add(goal.z, face_z), spin_z)
        };
        const uint32_t token = point_goal(order, point, env, hooks);
        const KingdomsUnitDef& def = definition_of(unit, env);
        const int32_t base = def.max_velocity > velocity_split ? radius_fast : radius_slow;
        const int32_t third = divide_by_three(high);
        const int32_t radius = orbit_radius(third, base, random_state);
        attach_goal(order, token, radius, env, hooks);
        sleep_order(order, 1, env);
        return 1;
    }
    if (order.state != 2)
        return 7;
    if ((events & caller_hold) != 0) {
        order.state = 1;
        return 6;
    }
    const uint32_t subject = order_pick_nearby_builder(unit, env);
    if (subject != 0) {
        KingdomsUnit& picked = unit_of(subject, env);
        if (sim_queue_chosen_order(unit, picked, 0, nullptr, 1, 1, env) != 0) {
            order.pieces = 0;
            return 3;
        }
    }
    const KingdomsUnitDef& def = definition_of(unit, env);
    const bool builder = (def.capability_flags & OA_KINGDOMS_CAP_BUILDER) != 0 ||
                         (def.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) != 0;
    if (builder) {
        KingdomsPlayer& seat = player_of(unit.seat, env);
        const int32_t sight = shifted(def.sight_distance, 16);
        uint32_t named[k_nearby_unit_limit];
        VisitList visited{named};
        need(hooks.visit_area, "visit_area")(
            hooks.context, unit_point(unit), sight, unit, seat, keep_visit, &visited
        );
        if (visited.count != 0) {
            const int32_t index = draw(random_state, static_cast<uint32_t>(visited.count));
            KingdomsUnit* picked = &unit_of(visited.refs[index], env);
            if (seat.occupied != 0 && seat.status == 2 && !keep_visited(*picked))
                picked = &unit;
            KingdomsPlayer& picked_seat = player_of(picked->seat, env);
            if (seat.allied[picked_seat.index] != 0) {
                if (env.choice_hooks == nullptr)
                    not_implemented("choice_hooks");
                if (env.choice_view == nullptr)
                    not_implemented("choice_view");
                const uint8_t script = sim_choose_order_script(
                    *env.choice_hooks,
                    game_of(env),
                    *env.choice_view,
                    env.assist_mode,
                    8,
                    unit,
                    picked,
                    nullptr,
                    0
                );
                if (script != 0) {
                    KingdomsOrder& piece =
                        make_order(script, picked, 0, 0, def.sight_distance, env);
                    if (piece.kind != 0) {
                        write_marks(piece, unit);
                        order_queue_at_head(unit, &piece, env);
                        order.pieces = 0;
                        order.state = 1;
                        return 3;
                    }
                    release_order(env, piece);
                    return 8;
                }
            }
        }
    }
    const int32_t delay = draw(random_state, 10) + 5;
    sleep_order(order, static_cast<uint32_t>(delay), env);
    order.pieces |= hold_bits;
    return 2;
}

int32_t sim_order_vtol_landing(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t events,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const LandingHooks& hooks,
    DropApproach approach
) noexcept {
    const bool flying = approach == DropApproach::flight;
    const auto refuse = [&]() -> int32_t {
        need(hooks.send_chat, "send_chat")(hooks.context, unit, "UNITCHATTER_TRANSPORTFAILED");
        return 8;
    };
    if (order.target == 0)
        return refuse();
    KingdomsUnit& cargo = unit_of(order.target, env);
    if (!alive_unit(cargo) || withheld_unit(cargo) || (events & caller_abort) != 0)
        return refuse();
    const KingdomsGame& game = game_of(env);
    if (flying) {
        const int32_t sea = static_cast<int32_t>(static_cast<uint32_t>(game.sea_level) << 16);
        const int32_t height = wrap_add(definition_of(cargo, env).extent_or_model, cargo.pos_y);
        if (height <= sea)
            return refuse();
        const int32_t pulled = pull_inside(unit, order, random_state, env, hooks);
        if (pulled != 0)
            return pulled;
    }
    const uint32_t self = token_of(unit, env);
    if (cargo.carrier == self)
        return 5;
    if (cargo.carrier != 0)
        return 8;
    const uint8_t seek_id = kind_of("Move_Seek_Pickup", env);
    if (cargo.node_list == 0)
        return 8;
    const KingdomsOrder* node = queued_node(cargo.node_list, env);
    if (node == nullptr || node->kind != seek_id || node->target != self)
        return 8;
    if (need(hooks.can_carry, "can_carry")(hooks.context, unit, cargo) == 0) {
        need(hooks.send_chat, "send_chat")(
            hooks.context, unit, "UNITCHATTER_CANNOTTRANSPORTTARGET"
        );
        return 8;
    }
    if (order.state > phase_landing_last)
        return 7;
    if (order.state == 0) {
        if (!flying) {
            if (definition_of(unit, env).transport_distance < surface_min_distance)
                return 8;
            sleep_order(order, 1, env);
            return 1;
        }
        if (unit.motion == 0)
            return 7;
        const KingdomsUnitDef& def = definition_of(unit, env);
        if ((def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
            return 7;
        if (def.transport_distance < transport_min)
            return 8;
        need(hooks.begin_flight, "begin_flight")(hooks.context, unit, order, 0, 0);
        sleep_order(order, 1, env);
        return 1;
    }
    if (order.state == 1) {
        if (flying && unit.stage >= stage_step) {
            if (!queue_step_out(unit, order, random_state, env))
                return 8;
            return 2;
        }
        const KingdomsUnitDef& def = definition_of(unit, env);
        const int32_t apart = high_horizontal(
            difference(unit.pos_x, cargo.pos_x), difference(unit.pos_z, cargo.pos_z)
        );
        if (apart > transport_square(def.transport_distance)) {
            if (!flying && ((events & approach_failed) != 0 || unit.motion == 0) &&
                need(hooks.motion_word, "motion_word")(hooks.context, cargo.motion) == 0)
                return 8;
            // The seat owns a window of slots. Passenger links are packed unit addresses.
            uint32_t candidates[k_nearby_unit_limit];
            int count = 0;
            KingdomsPlayer& seat = player_of(unit.seat, env);
            if (seat.units_begin <= seat.units_end) {
                map::UnitWindow window = hooks.seat_units
                                             ? hooks.seat_units(hooks.context, seat)
                                             : map::UnitWindow{
                                                   unit_from_token(env, seat.units_begin),
                                                   unit_from_token(env, seat.units_end),
                                               };
                if (window.begin == nullptr || window.end == nullptr)
                    not_implemented("unit");
                for (KingdomsUnit* cursor = window.begin;;) {
                    const uint32_t addr = token_of(*cursor, env);
                    const bool self_row = addr == self;
                    bool take = alive_unit(*cursor) && !withheld_unit(*cursor) && !self_row &&
                                cursor->node_list != 0;
                    if (take) {
                        const KingdomsOrder* row = queued_node(cursor->node_list, env);
                        take =
                            row != nullptr && row->kind == seek_id && row->target == self &&
                            need(hooks.can_carry, "can_carry")(hooks.context, unit, *cursor) != 0;
                    }
                    if (take) {
                        const int32_t gap = high_horizontal(
                            difference(cursor->pos_x, unit.pos_x),
                            difference(cursor->pos_z, unit.pos_z)
                        );
                        if (gap <= transport_square(definition_of(unit, env).transport_distance)) {
                            if (count == k_nearby_unit_limit)
                                end_list_full("landing candidates");
                            candidates[count++] = addr;
                        }
                    }
                    KingdomsPlayer& now = player_of(unit.seat, env);
                    if (now.units_begin > now.units_end)
                        break;
                    window.end = hooks.seat_units ? hooks.seat_units(hooks.context, now).end
                                                  : unit_from_token(env, now.units_end);
                    if (window.end == nullptr || cursor >= window.end)
                        break;
                    ++cursor;
                }
            }
            if (count != 0) {
                const int32_t index = draw(random_state, static_cast<uint32_t>(count));
                KingdomsUnit& chosen = unit_of(candidates[index], env);
                // A rejected pickup stays live. The queue is not asked, and the slot is kept.
                // The program takes the order, then asks for the script. A rejected
                // pickup stays live: the slot is kept and the queue is not asked.
                KingdomsOrder& piece = take_order(env);
                const uint8_t pickup = kind_of(flying ? "VTOL_PICKUP" : "GROUND_PICKUP", env);
                order_construct(piece, pickup, &chosen, nullptr, 0, 0, 0, 0, 0, 0, 0, 0, 0, env);
                if (piece.kind != 0) {
                    order_queue_at_head(unit, &piece, env);
                    return 0;
                }
            }
            order.pieces = seek_mark;
            if (!flying) {
                if (unit.motion != 0) {
                    const int32_t point[] = {cargo.pos_x, cargo.pos_y, cargo.pos_z};
                    const int32_t radius =
                        static_cast<int32_t>(def.transport_distance) - boarding_gap;
                    order_attach_circle(order, point, static_cast<uint32_t>(radius), env);
                    order.pieces |= hold_bits;
                }
                sleep_order(order, surface_wait, env);
                return 2;
            }
            const auto token = take_flying_goal(env.goals).token;
            need(hooks.goal_seek, "goal_seek")(
                hooks.context, flying_goal(env, token), order, order.target
            );
            const int32_t radius =
                static_cast<int32_t>(definition_of(unit, env).transport_distance) - 1;
            attach_goal(order, token, radius, env, hooks);
            order.pieces |= seek_bits;
            sleep_order(order, static_cast<uint32_t>(draw(random_state, 6) + 6), env);
            return 2;
        }
        cargo.dirty_bits |= load_bit;
        if (flying) {
            const map::CellPoint point =
                offset_point(unit, close_magnitude(def.transport_distance));
            const uint32_t token = point_goal(order, point, env, hooks);
            attach_goal(order, token, arrival_close, env, hooks);
        } else {
            need(env.hooks.replace_goal, "replace_goal")(env.hooks.context, order, 0);
        }
        sleep_order(order, 1, env);
        order.count = 0;
        order.extra = 0;
        return 1;
    }
    if (order.state == 2) {
        if (order.count >= (flying ? approach_limit : surface_retry_limit))
            return 8;
        const int32_t word = need(hooks.motion_word, "motion_word")(hooks.context, cargo.motion);
        if (word > 0) {
            order.count += 1;
            order.extra = 0;
            sleep_order(order, 6, env);
            return 2;
        }
        if (order.extra >= hover_limit)
            return 1;
        if (order.extra == 0) {
            const map::CellPoint cargo_pos = unit_point(cargo);
            need(hooks.signal_cob, "signal_cob")(hooks.context, "load", 4, cargo_pos);
            need(hooks.spawn_effect, "spawn_effect")(hooks.context, cargo_pos, game.fx_mindspin);
            need(hooks.spawn_effect, "spawn_effect")(
                hooks.context, unit_point(unit), game.fx_transswirl
            );
        }
        order.extra += 1;
        sleep_order(order, 1, env);
        return 2;
    }
    if (cargo.carrier != 0)
        return 8;
    need(hooks.send_carry_link, "send_carry_link")(hooks.carry, cargo, &unit, -1, 0, 1);
    return 5;
}

int32_t sim_order_vtol_pickup(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t events,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const LandingHooks& hooks,
    DropApproach approach
) noexcept {
    const bool flying = approach == DropApproach::flight;
    if (flying) {
        const int32_t pulled = pull_inside(unit, order, random_state, env, hooks);
        if (pulled != 0)
            return pulled;
    }
    const KingdomsUnitDef& def = definition_of(unit, env);
    if ((def.capability_flags & OA_KINGDOMS_CAP_CAN_TRANSPORT) == 0)
        return 7;
    if (flying && unit.chain == 0)
        return 5;
    if (order.state > phase_pickup_last)
        return 7;
    if (order.state == 0) {
        if (flying && (unit.motion == 0 || (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0))
            return 7;
        order.count = 0;
        order.extra = 0;
        if (!flying)
            return 1;
        need(hooks.begin_flight, "begin_flight")(hooks.context, unit, order, 0, 0);
        sleep_order(order, 1, env);
        return 1;
    }
    if (order.state == 1) {
        if (flying && unit.stage >= stage_step) {
            if (!queue_step_out(unit, order, random_state, env))
                return 8;
            return 2;
        }
        need(hooks.rebind_subject, "rebind_subject")(hooks.context, order, unit.chain);
        if (order.target == 0)
            return 5;
        KingdomsUnit& cargo = unit_of(order.target, env);
        if (!alive_unit(cargo) || withheld_unit(cargo)) {
            sleep_order(order, 1, env);
            return 0;
        }
        const map::CellPoint goal = order_point(order);
        const int32_t apart =
            high_horizontal(difference(unit.pos_x, goal.x), difference(unit.pos_z, goal.z));
        if (apart > transport_square(def.transport_distance)) {
            const int32_t radius = static_cast<int32_t>(def.transport_distance) - seek_gap;
            if (!flying) {
                if ((events & approach_failed) || !unit.motion)
                    return 8;
                order.pieces = hold_bits;
                const int32_t point[] = {goal.x, goal.y, goal.z};
                order_attach_circle(order, point, static_cast<uint32_t>(radius), env);
                sleep_order(order, surface_wait, env);
                return 2;
            }
            const uint32_t token = point_goal(order, goal, env, hooks);
            attach_goal(order, token, radius, env, hooks);
            order.pieces = hold_bits;
            sleep_order(order, static_cast<uint32_t>(draw(random_state, 6) + 6), env);
            return 2;
        }
        if (flying) {
            const map::CellPoint point =
                offset_point(unit, close_magnitude(def.transport_distance));
            const uint32_t token = point_goal(order, point, env, hooks);
            attach_goal(order, token, arrival_close, env, hooks);
        }
        order.count = wrap_add(order.count, 1);
        sleep_order(order, 1, env);
        return 1;
    }
    if (order.state == 2) {
        if (order.target == 0) {
            sleep_order(order, 1, env);
            return 0;
        }
        KingdomsUnit& cargo = unit_of(order.target, env);
        if (!alive_unit(cargo) || withheld_unit(cargo) || cargo.carrier != token_of(unit, env)) {
            sleep_order(order, 1, env);
            return 0;
        }
        const uint32_t packed = pack_cells(order.pos_x, order.pos_z);
        if (need(hooks.test_cells, "test_cells")(
                hooks.context, &definition_of(cargo, env), cargo.slot_index, packed, 1, 0
            ) != 0) {
            if (order.extra >= hover_limit) {
                order.state = 4;
                return 4;
            }
            if (order.extra == 0) {
                const map::CellPoint goal = order_point(order);
                need(hooks.signal_cob, "signal_cob")(hooks.context, "unload", 4, goal);
                need(hooks.spawn_effect, "spawn_effect")(
                    hooks.context, goal, game_of(env).fx_mindspin
                );
                need(hooks.spawn_effect, "spawn_effect")(
                    hooks.context, unit_point(unit), game_of(env).fx_transswirl
                );
            }
            order.extra += 1;
            sleep_order(order, 1, env);
            return 2;
        }
        if (need(hooks.test_cells, "test_cells")(
                hooks.context, &definition_of(cargo, env), cargo.slot_index, packed, 1, 1
            ) != 0) {
            sleep_order(order, 1, env);
            return 1;
        }
        need(hooks.send_chat, "send_chat")(hooks.context, unit, "UNITCHATTER_TARGETBLOCKED");
        return 8;
    }
    if (order.state == 3) {
        if (order.count >= pickup_limit)
            return 9;
        order.extra = 0;
        sleep_order(order, 10, env);
        order.state = 1;
        return 4;
    }
    int ready = 0;
    if (alive_unit(unit) && !withheld_unit(unit) && (unit.flags & ready_bit) != 0 &&
        zero_or_unordered(unit.build_remaining) && unit.occupy_follow == 0) {
        if (unit.carrier == 0)
            ready = 1;
        else if ((unit_of(unit.carrier, env).flags & OA_KINGDOMS_UNIT_AIRBASE) != 0)
            ready = 1;
    }
    const int32_t ready_byte = ready == 0 ? 1 : 0;
    const map::CellPoint goal = order_point(order);
    need(hooks.send_position, "send_position")(hooks.context, order.target, goal);
    need(hooks.send_carry_link, "send_carry_link")(
        hooks.carry, unit_of(order.target, env), nullptr, -1, 1, 1
    );
    if (unit_of(order.target, env).carrier == token_of(unit, env))
        return 7;
    const int32_t first = draw(random_state, 3);
    const int32_t second = draw(random_state, 3);
    int32_t delay = shifted(first + second + 1, 4);
    if (unit.chain != 0) {
        KingdomsUnit& child = unit_of(unit.chain, env);
        if (alive_unit(child) && !withheld_unit(child))
            delay = wrap_add(delay, scaled_children(unit, child, env));
    }
    KingdomsUnit& parked = unit_of(order.target, env);
    order_issue_built(
        kind_of("PARK", env),
        1,
        parked,
        nullptr,
        nullptr,
        delay,
        0,
        ready_byte,
        0,
        nullptr,
        nullptr,
        env
    );
    sleep_order(order, 1, env);
    return 0;
}

int32_t sim_query_landing_pad(
    KingdomsUnit& unit, int32_t piece, const OrderQueueEnv& env, const LandingHooks& hooks
) noexcept {
    const std::span<const KingdomsUnit> units = unit_span(env);
    if (piece != -1 && sim_chain_misses_mark(unit, piece, units) != 0)
        return piece;
    int32_t pad_0 = -1;
    int32_t pad_1 = -1;
    int32_t pad_2 = -1;
    int32_t pad_3 = -1;
    need(hooks.query_pads, "query_pads")(
        hooks.context, unit.script, "QueryLandingPad", &pad_0, &pad_1, &pad_2, &pad_3
    );
    const int32_t pads[pad_slots] = {pad_0, pad_1, pad_2, pad_3};
    for (const int32_t pad : pads) {
        if (pad != -1 && sim_chain_misses_mark(unit, pad, units) != 0)
            return pad;
    }
    return -1;
}

} // namespace oa::kingdoms::sim::orders
