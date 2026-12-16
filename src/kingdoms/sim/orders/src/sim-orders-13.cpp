// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Air strike and air-to-ground orders.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::orders {
namespace {

/// Held unit. The unit record does not name this flag yet.
constexpr uint32_t k_unit_held = 0x1000u;

/// Low two flag bits. A target with neither set is not struck.
constexpr uint32_t k_unit_class_mask = 0x3u;

/// Target flag bits 2 and 3. A hover step waits while the target has no motion or either is clear.
constexpr uint32_t k_unit_flags_move_gate = 0xcu;

/// Activity bit set while the target is searching.
constexpr uint8_t k_activity_search = 0x4u;

/// Mark that replaces a lost target with a seek.
constexpr uint32_t k_mark_seek = 0x200u;

/// Mark set while a formation order is outstanding.
constexpr uint32_t k_mark_formation = 0x8000000u;

/// Next-order mark that keeps the current formation.
constexpr uint32_t k_mark_keep = 0x1000000u;

/// Next-order mark that still rewrites the squad.
constexpr uint32_t k_mark_rewrite = 0x4000000u;

/// Flag bits that finish the strike and seek again.
constexpr uint32_t k_flags_seek = 0x28u;

/// Flag bit that sleeps the order for one tick.
constexpr uint32_t k_flags_pause = 0x40u;

/// Flag bits that let a hover step wait on a grounded target.
constexpr uint32_t k_flags_wait = 0xe00000u;

/// Weapon flag that sends a hover unit back to a seek.
constexpr uint32_t k_weapon_seek = 0x20u;

/// Busy value stored before an aim.
constexpr uint32_t k_busy_aim = 3u;

/// Extra at or above this builds a signed formation word.
constexpr int32_t k_extra_threshold = 100;

/// Limit word of a formation order.
constexpr int32_t k_formation_limit = -4;

/// Stage at or above this steps out of the strike.
constexpr int32_t k_stage_step = 5;

/// Shift applied to a step-out count.
constexpr int32_t k_count_shift = 4;

/// Low edge of a cruise clamp, in world units.
constexpr int32_t k_cruise_low = 0xc00000;

/// Added to a screen divisor before the high cruise edge.
constexpr uint32_t k_cruise_pad = 0xff40u;

/// Shift of that sum into a world coordinate.
constexpr int32_t k_cruise_shift = 16;

/// Sine magnitude of a cruise step.
constexpr int32_t k_cruise_magnitude = 0x3200000;

/// Radius word stored on a cruise move.
constexpr int32_t k_cruise_radius = 0x80;

/// Pieces set when a cruise move is issued.
constexpr uint32_t k_pieces_cruise = 0x700u;

/// Low byte merged into pieces after an attack run.
constexpr uint32_t k_pieces_attack = 0x68u;

/// Pieces stored for a hover approach and a random wander.
constexpr uint32_t k_pieces_hover = 0x768u;

/// Pieces stored for a hover wander around the target.
constexpr uint32_t k_pieces_wander = 0xe70768u;

/// Arguments of the chosen order's queueing: it does not force an engagement,
/// takes no position, counts the order and does not force the maneuver.
constexpr int32_t k_chosen_engage = 0;
constexpr int32_t k_chosen_counted = 1;
constexpr int32_t k_chosen_force = 0;

/// Bytes of a flight goal.
constexpr uint32_t k_goal_bytes = sizeof(AirGoal);

/// Bytes of an attack run's goal.
constexpr uint32_t k_attack_goal_bytes = sizeof(AirGoal::Seek);

/// One tick.
constexpr int32_t k_sleep_one = 1;

/// Ticks a hover approach sleeps.
constexpr int32_t k_sleep_approach = 0xf;

/// Arguments of the span test.
constexpr int32_t k_span_mode = 1;
constexpr int32_t k_span_limit = 5;

/// Sine magnitude of the bearing test.
constexpr int32_t k_bearing_magnitude = 0x140000;

/// Bias added before the offset is shifted down by 3.
constexpr int32_t k_face_bias = 7;

/// Sine magnitude added when a motion word is past its cap.
constexpr int32_t k_surge_magnitude = 0x200000;

/// Scale of a motion word, shifted down by 16 afterwards.
constexpr int32_t k_surge_scale = 0x20000;
constexpr int32_t k_surge_shift = 16;

/// Surface bit that selects the road multiplier.
constexpr uint16_t k_surface_road = 0x800u;

/// Surface bit that selects the water multiplier.
constexpr uint16_t k_surface_water = 0x1000u;

/// Added to a hover distance when the approach is still far.
constexpr int32_t k_hover_far = 0xa0;

/// Added to a hover distance for the approach radius.
constexpr int32_t k_hover_radius = 0x90;

/// A hover step inside this distance of the weapon range stays close.
constexpr int32_t k_hover_close = 0x10;

/// Subtracted from a random hover magnitude.
constexpr int32_t k_hover_bias = 3;

/// Radius word of a hover wander.
constexpr int32_t k_wander_radius = 4;

/// Draws.
constexpr uint32_t k_draw_coin = 2u;
constexpr uint32_t k_draw_formation = 0x19u;
constexpr uint32_t k_draw_delay = 0xfu;
constexpr int32_t k_delay_add = 7;
constexpr uint32_t k_draw_count = 0x3cu;
constexpr uint32_t k_draw_ahead = 3u;
constexpr uint32_t k_draw_break = 0x1eu;
constexpr uint32_t k_draw_five = 5u;
constexpr uint32_t k_draw_heading = 0x8000u;
constexpr int32_t k_heading_center = 0x4000;
constexpr uint32_t k_draw_turn = 0x800u;
constexpr uint32_t k_draw_percent = 0x64u;
constexpr uint32_t k_draw_eight = 8u;
constexpr uint32_t k_draw_ten = 10u;
constexpr uint32_t k_draw_circle = 0x10000u;

constexpr const char* k_script_seek = "VTOL_SEEKATTACK";
constexpr const char* k_script_formation = "VTOL_Move_Formation";
constexpr const char* k_script_step = "VTOL_StepOut";
constexpr const char* k_script_evade = "VTOL_EVADE";

[[noreturn]] void end_named(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (fn == nullptr) {
        not_implemented(name);
    }
    return fn;
}

[[nodiscard]] int32_t neg32(int32_t value) noexcept {
    return static_cast<int32_t>(0u - static_cast<uint32_t>(value));
}

[[nodiscard]] int32_t add32(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t high_half(int32_t packed) noexcept {
    return static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(packed) >> 16));
}

[[nodiscard]] int32_t draw(uint32_t& state, uint32_t bound) noexcept {
    return static_cast<int32_t>(oa::base::game_math::random_bounded(state, bound));
}

[[nodiscard]] int32_t sub32(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

/// Length in the plane, as the shared tier works it.
[[nodiscard]] int32_t planar_length(int32_t dx, int32_t dz) noexcept {
    return oa::base::game_math::truncated_length(dx, 0, dz);
}

[[nodiscard]] int32_t scaled_product(int32_t left, int32_t right) noexcept {
    const int64_t product = static_cast<int64_t>(left) * static_cast<int64_t>(right);
    return static_cast<int32_t>(product >> k_surge_shift);
}

[[nodiscard]] uint16_t face_heading(int32_t offset, uint16_t heading) noexcept {
    int32_t shifted = static_cast<int32_t>(static_cast<uint32_t>(offset) << 16);
    const int32_t bias = (shifted >> 31) & k_face_bias;
    shifted = (shifted + bias) >> 3;
    return static_cast<uint16_t>(static_cast<uint16_t>(shifted) + heading);
}

[[nodiscard]] int16_t product16(int16_t left, int16_t right) noexcept {
    return static_cast<int16_t>(static_cast<int32_t>(left) * static_cast<int32_t>(right));
}

[[nodiscard]] KingdomsUnit* resolve_unit(const AirHooks& hooks, uint32_t ref) {
    if (ref == 0) {
        return nullptr;
    }
    KingdomsUnit* unit = need(hooks.unit_from_ref, "unit_from_ref")(hooks.context, ref);
    if (unit == nullptr) {
        not_implemented("unit");
    }
    return unit;
}

[[nodiscard]] KingdomsOrder* resolve_order(const AirHooks& hooks, uint32_t ref) {
    if (ref == 0) {
        return nullptr;
    }
    KingdomsOrder* order = need(hooks.order_from_ref, "order_from_ref")(hooks.context, ref);
    if (order == nullptr) {
        not_implemented("order");
    }
    return order;
}

[[nodiscard]] const KingdomsUnitDef*
definition_of(const AirHooks& hooks, const KingdomsUnit& unit) {
    if (unit.def == 0) {
        not_implemented("definition");
    }
    const KingdomsUnitDef* def = need(hooks.definition_of, "definition_of")(hooks.context, unit);
    if (def == nullptr) {
        not_implemented("definition");
    }
    return def;
}

[[nodiscard]] const KingdomsWeapon* weapon_of(const AirHooks& hooks, uint32_t ref) {
    if (ref == 0) {
        not_implemented("weapon");
    }
    const KingdomsWeapon* weapon =
        need(hooks.weapon_from_ref, "weapon_from_ref")(hooks.context, ref);
    if (weapon == nullptr) {
        not_implemented("weapon");
    }
    return weapon;
}

[[nodiscard]] uint32_t def_weapon_ref(const KingdomsUnitDef& def, uint32_t slot) {
    if (slot == 0) {
        return def.weapon_1;
    }
    if (slot == 1) {
        return def.weapon_2;
    }
    if (slot == 2) {
        return def.weapon_3;
    }
    not_implemented("weapon slot");
}

[[nodiscard]] const KingdomsWeapon*
slot_weapon(const AirHooks& hooks, const KingdomsUnit& unit, uint32_t slot) {
    if (slot > 2) {
        not_implemented("weapon slot");
    }
    return weapon_of(hooks, unit.weapons[slot].weapon);
}

[[nodiscard]] AirMotion motion_of(const AirHooks& hooks, const KingdomsUnit& unit) {
    if (unit.motion == 0) {
        not_implemented("unit motion");
    }
    return need(hooks.motion_of, "motion_of")(hooks.context, unit);
}

/// The match record the order queue was given.
[[nodiscard]] const KingdomsGame& game_of(const OrderQueueEnv& env) {
    if (env.game == nullptr) {
        not_implemented("game");
    }
    return *env.game;
}

/// Takes the next free slot of the order store, after the one handed out last.
/// The program allocates each order from the heap with no limit of its own;
/// the engine's bound is the store's slots, and a store with no free slot ends
/// the program naming "order". The slot is held until the order is destroyed:
/// the order queue's own routines give it back, and `build_order` does when the
/// script is missing.
[[nodiscard]] KingdomsOrder& take_order(OrderQueueEnv& env) {
    OrderStore* store = env.orders;
    if (store == nullptr || store->orders == nullptr || store->in_use == nullptr ||
        store->capacity < 2) {
        end_named("order");
    }
    const uint32_t slots = store->capacity - 1u;
    for (uint32_t step = 1; step <= slots; ++step) {
        const uint32_t slot = (store->cursor + step - 1u) % slots + 1u;
        if (store->in_use[slot] == 0) {
            store->in_use[slot] = 1;
            store->cursor = slot;
            KingdomsOrder& order = store->orders[slot];
            order = KingdomsOrder{};
            return order;
        }
    }
    end_named("order");
}

/// Gives an order's slot back to the store. The order queue's destroy leaves it
/// to the caller.
void release_order(OrderQueueEnv& env, const KingdomsOrder& order) noexcept {
    env.orders->in_use[&order - env.orders->orders] = 0;
}

/// One goal granted from the goal store: the token the order keeps, and the
/// bytes the movement calls fill.
struct GoalAllocation {
    uint32_t token{};
    uint8_t* bytes{};
};

/// Takes the next free slot of the goal store, after the one handed out last.
/// The program allocates each goal from the heap with no limit of its own and
/// does not survive a null result; the engine's bound is the store's slots, and
/// a store with no free slot ends the program naming "goal". The token is the
/// slot plus one, and the slot is given back when the goal is released.
[[nodiscard]] GoalAllocation take_goal(OrderQueueEnv& env, uint32_t bytes) {
    GoalStore* store = env.goals;
    if (bytes > goal_slot_bytes || store == nullptr || store->bytes == nullptr ||
        store->in_use == nullptr || store->slot_count == 0) {
        end_named("goal");
    }
    for (uint32_t step = 1; step <= store->slot_count; ++step) {
        const uint32_t slot = (store->cursor + step) % store->slot_count;
        if (store->in_use[slot] == 0) {
            store->in_use[slot] = 1;
            store->cursor = slot;
            GoalAllocation goal{};
            goal.token = slot + 1u;
            goal.bytes = store->bytes + static_cast<std::size_t>(slot) * goal_slot_bytes;
            std::memset(goal.bytes, 0, bytes);
            return goal;
        }
    }
    end_named("goal");
}

[[nodiscard]] KingdomsOrder* build_order(
    OrderQueueEnv& env,
    const char* name,
    KingdomsUnit* subject,
    const int32_t* position,
    int32_t count,
    int32_t extra,
    int32_t limit
) {
    KingdomsOrder& slot = take_order(env);
    const uint8_t kind = need(env.hooks.kind_for_name, "kind_for_name")(env.hooks.context, name);
    order_construct(slot, kind, subject, position, count, extra, limit, 0, 0, 0, 0, 0, 0, env);
    if (slot.kind == 0) {
        order_destroy(slot, env);
        release_order(env, slot);
        return nullptr;
    }
    return &slot;
}

/// Puts the order at the head of the unit's queue.
void queue_head(KingdomsUnit& unit, KingdomsOrder& order, OrderQueueEnv& env) {
    order_queue_at_head(unit, &order, env);
}

/// Puts the order at the end of the unit's queue.
void queue_tail(KingdomsUnit& unit, KingdomsOrder& order, OrderQueueEnv& env) {
    order_queue_front_or_drop(unit, &order, env);
}

void sleep_for(const AirHooks& hooks, KingdomsOrder& order, int32_t ticks) {
    need(hooks.sleep_order, "sleep_order")(hooks.context, order, ticks);
}

/// Sets the order's goal to the grant, or to none when the token is 0.
void bind_goal(const AirHooks& hooks, KingdomsOrder& order, uint32_t token) {
    need(hooks.replace_bound, "replace_bound")(hooks.context, order, token);
}

[[nodiscard]] int32_t clamp_edge(int32_t coord, int32_t screen) noexcept {
    if (coord < k_cruise_low) {
        return k_cruise_low;
    }
    const uint32_t sum = static_cast<uint32_t>(screen) + k_cruise_pad;
    const int32_t high = static_cast<int32_t>(sum << k_cruise_shift);
    if (coord > high) {
        return high;
    }
    return coord;
}

[[nodiscard]] int32_t
issue_cruise(KingdomsUnit& unit, KingdomsOrder& order, OrderQueueEnv& env, const AirHooks& hooks) {
    const KingdomsGame& game = game_of(env);
    const int32_t level = need(hooks.cruise_level, "cruise_level")(hooks.context, unit);
    if (level != game.altitude_limit) {
        return -1;
    }
    StrikePoint clamped{unit.pos_x, unit.pos_y, unit.pos_z};
    clamped.x = clamp_edge(unit.pos_x, game.screen_div_x);
    clamped.z = clamp_edge(unit.pos_z, game.screen_div_y);
    const uint16_t heading =
        oa::base::game_math::direction(sub32(unit.pos_x, clamped.x), sub32(unit.pos_z, clamped.z));
    const int32_t along_x = neg32(oa::base::game_math::sine_scaled(heading, k_cruise_magnitude));
    const int32_t along_z = neg32(oa::base::game_math::cosine_scaled(heading, k_cruise_magnitude));
    const StrikePoint point{add32(unit.pos_x, along_x), unit.pos_y, add32(unit.pos_z, along_z)};
    const GoalAllocation goal = take_goal(env, k_goal_bytes);
    need(hooks.make_move_at, "make_move_at")(hooks.context, goal.bytes, order, point);
    need(hooks.move_radius, "move_radius")(hooks.context, goal.bytes, k_cruise_radius);
    order.pieces |= k_pieces_cruise;
    bind_goal(hooks, order, goal.token);
    return 2;
}

[[nodiscard]] bool outside_limit(const KingdomsUnit& unit, const KingdomsOrder& order) noexcept {
    if (order.limit == 0) {
        return false;
    }
    const int32_t dx = sub32(high_half(unit.pos_x), static_cast<int32_t>(order.mark_x));
    const int32_t dz = sub32(high_half(unit.pos_z), static_cast<int32_t>(order.mark_z));
    return planar_length(dx, dz) >= order.limit;
}

[[nodiscard]] int32_t formation_extra(const KingdomsOrder& order) noexcept {
    if (order.extra < k_extra_threshold) {
        return 0;
    }
    return order.limit == 0 ? -1 : 1;
}

/// Returns a status when the span decides the step. Otherwise returns -1.
[[nodiscard]] int32_t formation_step(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirHooks& hooks
) {
    const int32_t beyond =
        need(hooks.beyond_span, "beyond_span")(hooks.context, unit, k_span_mode, k_span_limit);
    if (beyond != 0) {
        if ((order.marks & k_mark_formation) != 0 && draw(random_state, k_draw_coin) == 0) {
            KingdomsOrder* next = resolve_order(hooks, order.next);
            const bool rewrite = next == nullptr || (next->marks & k_mark_keep) == 0 ||
                                 (next->marks & k_mark_rewrite) != 0;
            if (rewrite) {
                need(hooks.rewrite_squad, "rewrite_squad")(hooks.context, unit);
            }
            return 8;
        }
        order.marks |= k_mark_formation;
        const int32_t extra = formation_extra(order);
        KingdomsOrder* built =
            build_order(env, k_script_formation, nullptr, nullptr, 0, extra, k_formation_limit);
        if (built == nullptr) {
            return 7;
        }
        queue_head(unit, *built, env);
        return 0;
    }
    if ((order.marks & k_mark_formation) != 0 && draw(random_state, k_draw_formation) == 0) {
        order.marks &= ~k_mark_formation;
    }
    return -1;
}

[[nodiscard]] bool dead_or_held(const KingdomsUnit* target) noexcept {
    if (target == nullptr) {
        return false;
    }
    const bool alive = (target->flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
    const bool held = (target->flags & k_unit_held) != 0;
    return !alive || held;
}

[[nodiscard]] int32_t queue_seek(KingdomsUnit& unit, KingdomsOrder* built, OrderQueueEnv& env) {
    if (built == nullptr) {
        return 5;
    }
    queue_tail(unit, *built, env);
    return 5;
}

[[nodiscard]] int32_t early_seek(KingdomsUnit& unit, KingdomsOrder& order, OrderQueueEnv& env) {
    if (order.next != 0) {
        return 5;
    }
    KingdomsOrder* built = build_order(env, k_script_seek, nullptr, &unit.pos_x, 0, 0, 0);
    return queue_seek(unit, built, env);
}

[[nodiscard]] int32_t
late_seek(KingdomsUnit& unit, KingdomsOrder& order, OrderQueueEnv& env, const AirHooks& hooks) {
    if (order.next != 0) {
        return 5;
    }
    if ((unit.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) == 0) {
        return 5;
    }
    KingdomsUnit* target = resolve_unit(hooks, order.target);
    KingdomsUnit* subject = dead_or_held(target) ? nullptr : target;
    KingdomsOrder* built = build_order(env, k_script_seek, subject, &order.pos_x, 0, 0, 0);
    return queue_seek(unit, built, env);
}

[[nodiscard]] bool target_rejected(const KingdomsUnit& target) noexcept {
    if ((target.flags & OA_KINGDOMS_UNIT_ALIVE) == 0) {
        return true;
    }
    if ((target.flags & k_unit_held) != 0) {
        return true;
    }
    if ((target.activity & k_activity_search) != 0) {
        return true;
    }
    return (target.flags & k_unit_class_mask) == 0;
}

/// The spell updates the point in the packed order. Pass an aligned copy to the callback.
void update_order_aim(
    const AirHooks& hooks, KingdomsUnit& unit, KingdomsOrder& order, uint32_t slot
) {
    StrikePoint point{order.pos_x, order.pos_y, order.pos_z};
    need(hooks.write_aim, "write_aim")(hooks.context, unit, point, slot);
    order.pos_x = point.x;
    order.pos_y = point.y;
    order.pos_z = point.z;
}

void copy_position(KingdomsOrder& order, const KingdomsUnit& from) noexcept {
    order.pos_x = from.pos_x;
    order.pos_y = from.pos_y;
    order.pos_z = from.pos_z;
}

/// Asks for a nearby unit to engage instead. Returns 5 when the order queue
/// took one and queued an order against it, otherwise -1.
[[nodiscard]] int32_t
chosen_or_continue(KingdomsUnit& unit, KingdomsOrder& order, const AirHooks& hooks) {
    KingdomsUnit* picked = need(hooks.pick_nearby, "pick_nearby")(hooks.context, unit);
    if (picked == nullptr) {
        return -1;
    }
    KingdomsUnit* target = resolve_unit(hooks, order.target);
    if (picked == target) {
        return -1;
    }
    const int32_t queued = need(hooks.queue_chosen, "queue_chosen")(
        hooks.context, unit, *picked, k_chosen_engage, nullptr, k_chosen_counted, k_chosen_force
    );
    return queued != 0 ? 5 : -1;
}

void apply_surge(
    StrikePoint& point,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    const AirMotion& motion
) {
    const int32_t scaled = scaled_product(motion.surge, k_surge_scale);
    int32_t cap = unit.speed_limit;
    if ((motion.surface & k_surface_road) != 0) {
        cap = scaled_product(def.road_multiplier, unit.speed_limit);
    } else if ((motion.surface & k_surface_water) != 0) {
        cap = scaled_product(def.water_multiplier, unit.speed_limit);
    }
    if (scaled > cap) {
        const int32_t along_x =
            neg32(oa::base::game_math::sine_scaled(unit.heading, k_surge_magnitude));
        const int32_t along_z =
            neg32(oa::base::game_math::cosine_scaled(unit.heading, k_surge_magnitude));
        point.x = add32(point.x, along_x);
        point.z = add32(point.z, along_z);
    }
}

void add_negated_trig(StrikePoint& point, uint16_t heading, int32_t magnitude) {
    const int32_t along_x = neg32(oa::base::game_math::sine_scaled(heading, magnitude));
    const int32_t along_z = neg32(oa::base::game_math::cosine_scaled(heading, magnitude));
    point.x = add32(point.x, along_x);
    point.z = add32(point.z, along_z);
}

void subtract_negated_trig(StrikePoint& point, uint16_t heading, int32_t magnitude) {
    const int32_t along_x = neg32(oa::base::game_math::sine_scaled(heading, magnitude));
    const int32_t along_z = neg32(oa::base::game_math::cosine_scaled(heading, magnitude));
    point.x = add32(point.x, neg32(along_x));
    point.z = add32(point.z, neg32(along_z));
}

int32_t issue_attack(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    StrikePoint point,
    int32_t saved,
    OrderQueueEnv& env,
    const AirHooks& hooks
) {
    KingdomsUnit* target = resolve_unit(hooks, order.target);
    if (target == nullptr) {
        not_implemented("unit");
    }
    const AirMotion pace = motion_of(hooks, *target);
    const GoalAllocation goal = take_goal(env, k_attack_goal_bytes);
    need(hooks.make_attack_move, "make_attack_move")(
        hooks.context, goal.bytes, order, point, pace.pace
    );
    const uint16_t facing = oa::base::game_math::direction(
        sub32(unit.pos_x, order.pos_x), sub32(unit.pos_z, order.pos_z)
    );
    need(hooks.move_face, "move_face")(hooks.context, goal.bytes, static_cast<int32_t>(facing));
    bind_goal(hooks, order, goal.token);
    sleep_for(hooks, order, saved);
    order.pieces |= k_pieces_attack;
    return 2;
}

StrikePoint approach_point(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    int32_t magnitude,
    uint32_t& random_state,
    bool jitter,
    const AirHooks& hooks
) {
    const KingdomsUnitDef* def = definition_of(hooks, unit);
    const AirMotion motion = motion_of(hooks, unit);
    StrikePoint point{order.pos_x, order.pos_y, order.pos_z};
    apply_surge(point, unit, *def, motion);
    uint16_t heading =
        oa::base::game_math::direction(sub32(point.x, unit.pos_x), sub32(point.z, unit.pos_z));
    if (jitter) {
        const int32_t turn = draw(random_state, k_draw_heading);
        heading = static_cast<uint16_t>(
            heading + static_cast<uint16_t>(turn) - static_cast<uint16_t>(k_heading_center)
        );
    }
    add_negated_trig(point, heading, magnitude);
    return point;
}

int32_t direct_approach(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    int32_t range,
    int32_t saved,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirHooks& hooks
) {
    const int32_t magnitude = static_cast<int32_t>(static_cast<uint32_t>(range) << 16);
    const StrikePoint point = approach_point(unit, order, magnitude, random_state, false, hooks);
    return issue_attack(unit, order, point, saved, env, hooks);
}

int32_t break_approach(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    int32_t range,
    int32_t half,
    int32_t saved,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirHooks& hooks
) {
    const int32_t first = draw(random_state, static_cast<uint32_t>(half));
    const int32_t spread =
        static_cast<int32_t>((static_cast<uint32_t>(first) << 16) - static_cast<uint32_t>(first));
    const int32_t second = draw(random_state, static_cast<uint32_t>(half));
    const int32_t units = add32(add32(range, spread), second);
    const int32_t magnitude = static_cast<int32_t>(static_cast<uint32_t>(units) << 16);
    const StrikePoint point = approach_point(unit, order, magnitude, random_state, true, hooks);
    return issue_attack(unit, order, point, saved, env, hooks);
}

int32_t evade_or_approach(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    int32_t range,
    int32_t saved,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirHooks& hooks
) {
    order.count = add32(order.count, saved);
    const int32_t sum = draw(random_state, k_draw_count) + draw(random_state, k_draw_count);
    if (order.count < sum) {
        return direct_approach(unit, order, range, saved, random_state, env, hooks);
    }
    bind_goal(hooks, order, 0);
    KingdomsUnit* target = resolve_unit(hooks, order.target);
    KingdomsOrder* built = build_order(env, k_script_evade, target, nullptr, 0, 0, 0);
    if (built == nullptr) {
        return 8;
    }
    queue_head(unit, *built, env);
    order.count = 0;
    order.pieces = 0;
    return 0;
}

struct Bearings {
    int32_t target_to_unit_0{};
    int32_t target_to_unit_2{};
    int32_t target_to_unit_6{};
    int32_t target_to_unit_all{};
    int32_t unit_to_target_0{};
    int32_t unit_to_target_2{};
    int32_t unit_to_target_6{};
    int32_t unit_to_target_all{};
    int32_t ahead{};
    int32_t second_group_ready{};
    int32_t both_bearings_off{};
};

[[nodiscard]] int32_t all_three_ahead(const KingdomsUnit& first, const KingdomsUnit& second) {
    if (sim_vtol_bearing_ahead(first, second, 0) == 0) {
        return 0;
    }
    if (sim_vtol_bearing_ahead(first, second, 7) == 0) {
        return 0;
    }
    return sim_vtol_bearing_ahead(first, second, 1) != 0 ? 1 : 0;
}

[[nodiscard]] Bearings read_bearings(const KingdomsUnit& unit, const KingdomsUnit& target) {
    Bearings out{};
    out.target_to_unit_0 = sim_vtol_bearing_ahead(target, unit, 0);
    out.target_to_unit_2 = sim_vtol_bearing_ahead(target, unit, 2);
    out.target_to_unit_6 = sim_vtol_bearing_ahead(target, unit, 6);
    out.target_to_unit_all = all_three_ahead(target, unit);
    out.unit_to_target_0 = sim_vtol_bearing_ahead(unit, target, 0);
    out.unit_to_target_2 = sim_vtol_bearing_ahead(unit, target, 2);
    out.unit_to_target_6 = sim_vtol_bearing_ahead(unit, target, 6);
    out.unit_to_target_all = all_three_ahead(unit, target);
    if (out.target_to_unit_0 == 0 && out.unit_to_target_0 != 0) {
        out.ahead = 1;
    }
    if (out.target_to_unit_0 == 0) {
        out.second_group_ready = out.unit_to_target_all != 0 ? 1 : 0;
        out.both_bearings_off = out.unit_to_target_0 == 0 ? 1 : 0;
    }
    return out;
}

int32_t strike_state_two(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    int32_t saved,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirHooks& hooks
) {
    const uint32_t aim_slot =
        need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit) & 0xffu;
    update_order_aim(hooks, unit, order, aim_slot);
    if (unit.stage >= k_stage_step) {
        if (order.extra != 0 && draw(random_state, k_draw_coin) == 0) {
            const int32_t replaced = chosen_or_continue(unit, order, hooks);
            if (replaced == 5) {
                return 5;
            }
        }
        const int32_t rolled = draw(random_state, k_draw_delay);
        KingdomsUnit* target = resolve_unit(hooks, order.target);
        if (target == nullptr) {
            not_implemented("unit");
        }
        const int32_t count = static_cast<int32_t>(
            static_cast<uint32_t>(
                rolled + static_cast<int32_t>(target->footprint_x) +
                static_cast<int32_t>(unit.footprint_x)
            )
            << k_count_shift
        );
        KingdomsOrder* built = build_order(env, k_script_step, nullptr, nullptr, count, 0, 0);
        if (built == nullptr) {
            return 8;
        }
        queue_head(unit, *built, env);
        sleep_for(hooks, order, k_sleep_one);
        return 0;
    }
    KingdomsUnit* target = resolve_unit(hooks, order.target);
    if (target == nullptr) {
        not_implemented("unit");
    }
    const Bearings bearings = read_bearings(unit, *target);
    const int32_t length =
        planar_length(sub32(unit.pos_x, order.pos_x), sub32(unit.pos_z, order.pos_z));
    const int32_t high = high_half(length);
    const uint32_t slot =
        need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit) & 0xffu;
    const KingdomsWeapon* weapon = slot_weapon(hooks, unit, slot);
    int32_t range = static_cast<int32_t>(weapon->air_to_air_distance);
    if (range == 0) {
        range = static_cast<int32_t>(definition_of(hooks, unit)->air_to_air_distance);
    }
    const int32_t half = range >> 1;
    const int32_t quarter = range >> 2;
    const int32_t three_halves = (range * 3) >> 1;
    const int32_t times_five = range * 5;
    const bool below_half = high < half;
    const bool below_quarter = high < quarter;
    const bool above_three = high > three_halves;
    if (high > times_five && order.extra != 0 && draw(random_state, k_draw_coin) == 0) {
        const int32_t replaced = chosen_or_continue(unit, order, hooks);
        if (replaced == 5) {
            return 5;
        }
    }
    const bool stay_clear = bearings.both_bearings_off == 0 && bearings.target_to_unit_0 == 0;
    auto stay = [&]() {
        if (!stay_clear) {
            order.count = 0;
        }
        return direct_approach(unit, order, range, saved, random_state, env, hooks);
    };
    if (bearings.ahead != 0) {
        // Break off.
    } else if (bearings.target_to_unit_all != 0) {
        if (bearings.unit_to_target_all == 0) {
            return stay();
        }
    } else if (below_quarter) {
        // Break off.
    } else if (bearings.unit_to_target_0 != 0 && below_half) {
        // Break off.
    } else if (above_three) {
        return stay();
    } else if (bearings.target_to_unit_6 != 0 && bearings.unit_to_target_6 != 0) {
        // Break off.
    } else if (bearings.target_to_unit_2 != 0 && bearings.unit_to_target_2 != 0) {
        // Break off.
    } else {
        return stay();
    }
    if (bearings.second_group_ready != 0 && draw(random_state, k_draw_coin) == 0) {
        return evade_or_approach(unit, order, range, saved, random_state, env, hooks);
    }
    if (bearings.ahead != 0 && draw(random_state, k_draw_ahead) == 0) {
        return evade_or_approach(unit, order, range, saved, random_state, env, hooks);
    }
    if (draw(random_state, k_draw_break) != 0) {
        if (bearings.target_to_unit_all != 0 && bearings.unit_to_target_all != 0) {
            if (draw(random_state, k_draw_five) == 0) {
                order.count = add32(order.count, saved);
            }
        } else {
            order.count = add32(order.count, saved);
        }
        const int32_t sum = draw(random_state, k_draw_count) + draw(random_state, k_draw_count);
        if (order.count < sum) {
            return direct_approach(unit, order, range, saved, random_state, env, hooks);
        }
        return break_approach(unit, order, range, half, saved, random_state, env, hooks);
    }
    return evade_or_approach(unit, order, range, saved, random_state, env, hooks);
}

int32_t strike_body(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t flags,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirHooks& hooks
) {
    const int32_t cruising = issue_cruise(unit, order, env, hooks);
    if (cruising >= 0) {
        return cruising;
    }
    if (outside_limit(unit, order)) {
        return 5;
    }
    if ((flags & k_flags_pause) != 0) {
        sleep_for(hooks, order, k_sleep_one);
        return 0;
    }
    const int32_t formed = formation_step(unit, order, random_state, env, hooks);
    if (formed >= 0) {
        return formed;
    }
    const int32_t saved = draw(random_state, k_draw_delay) + k_delay_add;
    if (order.state == 0) {
        if (unit.motion == 0) {
            return 7;
        }
        const KingdomsUnitDef* def = definition_of(hooks, unit);
        if ((def->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0) {
            return 7;
        }
        need(hooks.begin_flight, "begin_flight")(hooks.context, unit, order, 0, 0);
        sleep_for(hooks, order, k_sleep_one);
        order.count = 0;
        return 1;
    }
    if (order.state == 1) {
        need(hooks.set_busy, "set_busy")(hooks.context, unit, k_busy_aim);
        const uint32_t whole = need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit);
        need(hooks.clear_busy, "clear_busy")(hooks.context, unit, whole);
        const uint32_t stored =
            need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit) & 0xffu;
        KingdomsUnit* target = resolve_unit(hooks, order.target);
        need(hooks.store_aim, "store_aim")(hooks.context, unit, target, stored);
        const uint32_t aimed =
            need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit) & 0xffu;
        update_order_aim(hooks, unit, order, aimed);
        sleep_for(hooks, order, k_sleep_one);
        return 1;
    }
    if (order.state == 2) {
        return strike_state_two(unit, order, saved, random_state, env, hooks);
    }
    return 7;
}

[[nodiscard]] int32_t
hover_distance(const AirHooks& hooks, const KingdomsUnit& unit, uint32_t slot) {
    const KingdomsWeapon* weapon = slot_weapon(hooks, unit, slot);
    if (weapon->hover_attack_distance != 0) {
        return static_cast<int32_t>(weapon->hover_attack_distance);
    }
    return static_cast<int32_t>(definition_of(hooks, unit)->hover_attack_distance);
}

[[nodiscard]] int32_t
hover_altitude(const AirHooks& hooks, const KingdomsUnit& unit, uint32_t slot) {
    const KingdomsWeapon* weapon = slot_weapon(hooks, unit, slot);
    const int32_t word = static_cast<int32_t>(static_cast<int16_t>(weapon->hover_attack_altitude));
    if (word != 0) {
        return word;
    }
    return static_cast<int32_t>(definition_of(hooks, unit)->hover_attack_altitude);
}

[[nodiscard]] int32_t abs32(int32_t value) noexcept {
    return value < 0 ? neg32(value) : value;
}

[[nodiscard]] int32_t wander_magnitude(int32_t hover, uint32_t& random_state) {
    const int32_t mixed = add32(add32(draw(random_state, k_draw_eight), hover), -k_hover_bias);
    return static_cast<int32_t>(static_cast<uint32_t>(abs32(mixed)) << 16);
}

void finish_hover_move(
    KingdomsOrder& order,
    const GoalAllocation& goal,
    int32_t altitude,
    uint32_t pieces,
    const AirHooks& hooks
) {
    need(hooks.move_radius, "move_radius")(hooks.context, goal.bytes, k_wander_radius);
    need(hooks.move_height, "move_height")(hooks.context, goal.bytes, altitude);
    bind_goal(hooks, order, goal.token);
    order.pieces = pieces;
}

GoalAllocation hover_move(
    KingdomsOrder& order,
    const StrikePoint& point,
    KingdomsUnit* target,
    OrderQueueEnv& env,
    const AirHooks& hooks
) {
    const GoalAllocation move = take_goal(env, k_goal_bytes);
    if (target != nullptr) {
        need(hooks.make_move_bound, "make_move_bound")(
            hooks.context, move.bytes, order, target, point
        );
        return move;
    }
    need(hooks.make_move_at, "make_move_at")(hooks.context, move.bytes, order, point);
    const StrikePoint order_point{order.pos_x, order.pos_y, order.pos_z};
    const uint16_t heading = oa::base::game_math::direction(
        sub32(point.x, order_point.x), sub32(point.z, order_point.z)
    );
    need(hooks.move_heading, "move_heading")(
        hooks.context, move.bytes, static_cast<int32_t>(heading)
    );
    return move;
}

int32_t ground_case_three(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    int32_t hover,
    int32_t altitude,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirHooks& hooks
) {
    KingdomsUnit* target = resolve_unit(hooks, order.target);
    if (target != nullptr) {
        const uint32_t slot =
            need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit) & 0xffu;
        update_order_aim(hooks, unit, order, slot);
    }
    uint32_t heading_word = oa::base::game_math::direction(
        sub32(unit.pos_x, order.pos_x), sub32(unit.pos_z, order.pos_z)
    );
    if (draw(random_state, k_draw_percent) == 0) {
        if (draw(random_state, k_draw_coin) == 0) {
            const int32_t turn = draw(random_state, k_draw_turn);
            heading_word = static_cast<uint32_t>(add32(static_cast<int32_t>(heading_word), turn));
        } else {
            const int32_t turn = draw(random_state, k_draw_turn);
            heading_word = static_cast<uint32_t>(sub32(static_cast<int32_t>(heading_word), turn));
        }
    }
    const int32_t length =
        planar_length(sub32(unit.pos_x, order.pos_x), sub32(unit.pos_z, order.pos_z));
    const int32_t high = high_half(length);
    int32_t magnitude_units = high;
    if (abs32(sub32(high, hover)) > k_hover_close) {
        magnitude_units =
            abs32(add32(add32(draw(random_state, k_draw_eight), hover), -k_hover_bias));
    } else if (draw(random_state, k_draw_percent) == 0) {
        magnitude_units =
            abs32(add32(add32(draw(random_state, k_draw_eight), hover), -k_hover_bias));
    }
    const int32_t magnitude = static_cast<int32_t>(static_cast<uint32_t>(magnitude_units) << 16);
    StrikePoint point{order.pos_x, order.pos_y, order.pos_z};
    subtract_negated_trig(point, static_cast<uint16_t>(heading_word), magnitude);
    const GoalAllocation move = hover_move(order, point, target, env, hooks);
    finish_hover_move(order, move, altitude, k_pieces_wander, hooks);
    const int32_t ticks = draw(random_state, k_draw_delay) + k_sleep_approach;
    sleep_for(hooks, order, ticks);
    return 1;
}

int32_t ground_body(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t flags,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirHooks& hooks
) {
    const int32_t cruising = issue_cruise(unit, order, env, hooks);
    if (cruising >= 0) {
        return cruising;
    }
    if ((flags & k_flags_pause) != 0) {
        sleep_for(hooks, order, k_sleep_one);
        return 0;
    }
    if (outside_limit(unit, order)) {
        return 5;
    }
    const int32_t formed = formation_step(unit, order, random_state, env, hooks);
    if (formed >= 0) {
        return formed;
    }
    (void)need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit);
    const uint32_t distance_slot =
        need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit) & 0xffu;
    const int32_t hover = hover_distance(hooks, unit, distance_slot);
    const uint32_t altitude_slot =
        need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit) & 0xffu;
    const int32_t altitude = hover_altitude(hooks, unit, altitude_slot);
    if (order.state > 5) {
        return 7;
    }
    if (order.state == 0) {
        if (unit.motion == 0) {
            return 7;
        }
        const KingdomsUnitDef* def = definition_of(hooks, unit);
        if ((def->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0) {
            return 7;
        }
        need(hooks.begin_flight, "begin_flight")(hooks.context, unit, order, 0, 0);
        order.count = 0;
        KingdomsUnit* target = resolve_unit(hooks, order.target);
        if (target != nullptr) {
            copy_position(order, *target);
        }
        return 1;
    }
    if (order.state == 1) {
        KingdomsUnit* target = resolve_unit(hooks, order.target);
        if (target != nullptr) {
            copy_position(order, *target);
        }
        need(hooks.set_busy, "set_busy")(hooks.context, unit, k_busy_aim);
        const int32_t length =
            planar_length(sub32(order.pos_x, unit.pos_x), sub32(order.pos_z, unit.pos_z));
        if (high_half(length) > hover + k_hover_far) {
            const StrikePoint aim{order.pos_x, order.pos_y, order.pos_z};
            const GoalAllocation move = take_goal(env, k_goal_bytes);
            need(hooks.make_move_at, "make_move_at")(hooks.context, move.bytes, order, aim);
            need(hooks.move_radius, "move_radius")(
                hooks.context, move.bytes, hover + k_hover_radius
            );
            bind_goal(hooks, order, move.token);
            order.pieces = k_pieces_hover;
            sleep_for(hooks, order, k_sleep_approach);
            return 2;
        }
        return 1;
    }
    if (order.state == 2) {
        const uint32_t whole = need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit);
        need(hooks.clear_busy, "clear_busy")(hooks.context, unit, whole);
        KingdomsUnit* target = resolve_unit(hooks, order.target);
        if (target == nullptr) {
            const uint32_t slot =
                need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit) & 0xffu;
            const StrikePoint aim{order.pos_x, order.pos_y, order.pos_z};
            need(hooks.aim_ground, "aim_ground")(hooks.context, unit, aim, slot);
            return 1;
        }
        const uint32_t stored =
            need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit) & 0xffu;
        need(hooks.store_aim, "store_aim")(hooks.context, unit, target, stored);
        const uint32_t aimed =
            need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit) & 0xffu;
        update_order_aim(hooks, unit, order, aimed);
        return 1;
    }
    if (order.state == 3) {
        return ground_case_three(unit, order, hover, altitude, random_state, env, hooks);
    }
    if (order.state == 4) {
        if (unit.stage < k_stage_step) {
            if ((flags & k_flags_wait) != 0 && draw(random_state, k_draw_coin) == 0) {
                KingdomsUnit* target = resolve_unit(hooks, order.target);
                if (target != nullptr &&
                    (target->motion == 0 || (target->flags & k_unit_flags_move_gate) == 0)) {
                    sleep_for(hooks, order, k_sleep_one);
                    return 1;
                }
            }
            order.state = 3;
            sleep_for(hooks, order, k_sleep_one);
            return 4;
        }
        order.count = add32(order.count, 1);
        if (order.extra != 0 && draw(random_state, k_draw_coin) == 0) {
            const int32_t replaced = chosen_or_continue(unit, order, hooks);
            if (replaced == 5) {
                return 5;
            }
        }
        const int32_t rolled = draw(random_state, k_draw_ten) + draw(random_state, k_draw_ten) +
                               draw(random_state, k_draw_ten);
        const int32_t count = static_cast<int32_t>(
            static_cast<uint32_t>(rolled + static_cast<int32_t>(unit.footprint_x)) << k_count_shift
        );
        KingdomsOrder* built = build_order(env, k_script_step, nullptr, nullptr, count, 0, 0);
        if (built == nullptr) {
            return 8;
        }
        queue_head(unit, *built, env);
        order.pieces = 0;
        const int32_t threshold =
            draw(random_state, k_draw_five) + draw(random_state, k_draw_five) + 1;
        if (order.count > threshold) {
            return 8;
        }
        order.state = 1;
        sleep_for(hooks, order, k_sleep_one);
        return 4;
    }
    const int32_t magnitude = wander_magnitude(hover, random_state);
    const auto heading = static_cast<uint16_t>(draw(random_state, k_draw_circle));
    StrikePoint point{order.pos_x, order.pos_y, order.pos_z};
    subtract_negated_trig(point, heading, magnitude);
    KingdomsUnit* target = resolve_unit(hooks, order.target);
    const GoalAllocation move = hover_move(order, point, target, env, hooks);
    finish_hover_move(order, move, altitude, k_pieces_hover, hooks);
    order.state = 3;
    return 4;
}

} // namespace

int32_t
sim_vtol_bearing_ahead(const KingdomsUnit& first, const KingdomsUnit& second, int32_t offset) {
    const uint16_t bearing = oa::base::game_math::direction(
        sub32(second.pos_x, first.pos_x), sub32(second.pos_z, first.pos_z)
    );
    const int32_t bearing_sine =
        neg32(oa::base::game_math::sine_scaled(bearing, k_bearing_magnitude));
    const int32_t bearing_cosine =
        neg32(oa::base::game_math::cosine_scaled(bearing, k_bearing_magnitude));
    const uint16_t face = face_heading(offset, second.heading);
    const int32_t face_sine = neg32(oa::base::game_math::sine_scaled(face, k_bearing_magnitude));
    const int32_t face_cosine =
        neg32(oa::base::game_math::cosine_scaled(face, k_bearing_magnitude));
    const int16_t face_sine_hi = static_cast<int16_t>(static_cast<uint32_t>(face_sine) >> 16);
    const int16_t bearing_sine_hi = static_cast<int16_t>(static_cast<uint32_t>(bearing_sine) >> 16);
    const int16_t face_cosine_hi = static_cast<int16_t>(static_cast<uint32_t>(face_cosine) >> 16);
    const int16_t bearing_cosine_hi =
        static_cast<int16_t>(static_cast<uint32_t>(bearing_cosine) >> 16);
    const int16_t sum = static_cast<int16_t>(
        product16(face_sine_hi, bearing_sine_hi) + product16(face_cosine_hi, bearing_cosine_hi)
    );
    return sum >= 0 ? 1 : 0;
}

int32_t sim_order_air_strike(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t flags,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirHooks& hooks
) {
    if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) == 0) {
        return 7;
    }
    if ((flags & k_flags_seek) != 0) {
        return late_seek(unit, order, env, hooks);
    }
    KingdomsUnit* target = resolve_unit(hooks, order.target);
    if (target != nullptr && target_rejected(*target)) {
        return late_seek(unit, order, env, hooks);
    }
    if (target == nullptr && (order.marks & k_mark_seek) != 0) {
        return early_seek(unit, order, env);
    }
    return strike_body(unit, order, flags, random_state, env, hooks);
}

int32_t sim_order_air_to_ground(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t flags,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const AirHooks& hooks
) {
    if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) == 0) {
        return 7;
    }
    const KingdomsUnitDef* def = definition_of(hooks, unit);
    if ((def->trait_flags & OA_KINGDOMS_TRAIT_HOVER_ATTACK) == 0) {
        return 7;
    }
    const uint32_t gate_slot =
        need(hooks.selected_weapon, "selected_weapon")(hooks.context, unit) & 0xffu;
    const KingdomsWeapon* gate_weapon = weapon_of(hooks, def_weapon_ref(*def, gate_slot));
    const bool weapon_seeks = (gate_weapon->flags & k_weapon_seek) != 0;
    if ((flags & k_flags_seek) != 0) {
        return late_seek(unit, order, env, hooks);
    }
    KingdomsUnit* target = resolve_unit(hooks, order.target);
    if (target != nullptr && target_rejected(*target)) {
        return late_seek(unit, order, env, hooks);
    }
    if (weapon_seeks) {
        return late_seek(unit, order, env, hooks);
    }
    if (target == nullptr && (order.marks & k_mark_seek) != 0) {
        return early_seek(unit, order, env);
    }
    return ground_body(unit, order, flags, random_state, env, hooks);
}

} // namespace oa::kingdoms::sim::orders
