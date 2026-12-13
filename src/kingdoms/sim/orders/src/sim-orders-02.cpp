// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Suppress, chase, and follow orders.

#include "oa/kingdoms/sim/orders/chase_orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace oa::kingdoms::sim::orders {
namespace {

using map::feature_continuation;
using map::feature_index;
using map::feature_index_limit;
using map::occupy_mask;

constexpr uint32_t k_formation_mark = 0x08000000u;
constexpr uint32_t k_aim_dirty = 0x10000000u;
constexpr uint32_t k_parent_keep = 0x01000000u;
constexpr uint32_t k_parent_drop = 0x04000000u;
constexpr uint32_t k_not_attack_target = 0x1000u;
constexpr uint32_t k_occupy_air = 2u;
constexpr uint32_t k_behavior_kind = 0x14u;
constexpr uint32_t k_behavior_special_a = 0x1cu;
constexpr uint32_t k_behavior_special_b = 0x20u;
constexpr int32_t k_cell_half = 0x80000;
constexpr int32_t k_cell_shift = 20;
constexpr int32_t k_foot_shift = 19;

/// Prints `not implemented:` and the routine name, then ends the program.
[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

template <typename Fn>
Fn need(Fn fn, const char* name) {
    if (fn == nullptr)
        not_implemented(name);
    return fn;
}

[[noreturn]] void missing(const char* name) {
    not_implemented(name);
}

uint32_t draw(ChaseEnv& env, int32_t bound) {
    if (env.random_state == nullptr)
        missing("random state");
    return oa::base::game_math::random_bounded(*env.random_state, static_cast<uint32_t>(bound));
}

int32_t whole(int32_t fixed) noexcept {
    return static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(fixed) >> 16));
}

int32_t trunc_distance(int32_t dz, int32_t dx) noexcept {
    const double z = static_cast<double>(dz);
    const double x = static_cast<double>(dx);
    return static_cast<int32_t>(std::sqrt(z * z + x * x));
}

int32_t origin_distance(const KingdomsUnit& unit, const ChaseOrder& order) noexcept {
    const int32_t dz = whole(unit.pos_z) - static_cast<int32_t>(order.origin_z);
    const int32_t dx = whole(unit.pos_x) - static_cast<int32_t>(order.origin_x);
    return trunc_distance(dz, dx);
}

int32_t aim_distance(const KingdomsUnit& unit, const ChaseOrder& order) noexcept {
    const int32_t dz = whole(unit.pos_z) - whole(order.aim_z);
    const int32_t dx = whole(unit.pos_x) - whole(order.aim_x);
    return trunc_distance(dz, dx);
}

const KingdomsUnitDef* def_of(const ChaseEnv& env, const KingdomsUnit& unit) {
    if (unit.def == 0 || env.definitions == nullptr ||
        unit.def >= static_cast<oa_ref32>(env.definition_count))
        missing("unit definition");
    return &env.definitions[unit.def];
}

KingdomsUnit* unit_at(const ChaseEnv& env, uint32_t ref) noexcept {
    if (ref == 0 || env.units == nullptr || ref > env.unit_count)
        return nullptr;
    return &env.units[ref - 1];
}

ChaseOrder* order_at(const ChaseEnv& env, uint32_t ref) {
    if (ref == 0)
        return nullptr;
    if (env.orders == nullptr || ref > env.order_count)
        missing("parent order");
    return &env.orders[ref - 1];
}

const KingdomsWeapon* weapon_at(const ChaseEnv& env, oa_ref32 ref) {
    if (ref == 0)
        return nullptr;
    if (env.weapons == nullptr || ref >= static_cast<oa_ref32>(env.weapon_count))
        missing("weapon");
    return &env.weapons[ref];
}

const KingdomsWeapon* def_weapon(const ChaseEnv& env, const KingdomsUnitDef& def, int32_t slot) {
    if (slot < 0 || slot > 2)
        missing("weapon slot");
    const oa_ref32 ref = (&def.weapon_1)[slot];
    return weapon_at(env, ref);
}

int32_t chosen_slot(ChaseEnv& env, KingdomsUnit& unit, int32_t stored) {
    const KingdomsUnitDef& def = *def_of(env, unit);
    if ((def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) == 0)
        return stored;
    if ((unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT) >= OA_KINGDOMS_UNIT_WEAPON_SELECT)
        return stored;
    return need(env.hooks.selected_weapon, "selected_weapon")(unit);
}

uint8_t behavior(ChaseEnv& env, const KingdomsWeapon& weapon, uint32_t method) {
    return need(env.hooks.behavior_query, "behavior_query")(weapon, method);
}

WorldPoint point_of(const KingdomsUnit& unit) noexcept {
    return WorldPoint{unit.pos_x, unit.pos_y, unit.pos_z};
}

WorldPoint aim_of(const ChaseOrder& order) noexcept {
    return WorldPoint{order.aim_x, order.aim_y, order.aim_z};
}

void copy_aim(ChaseOrder& order, const KingdomsUnit& unit) noexcept {
    order.aim_x = unit.pos_x;
    order.aim_y = unit.pos_y;
    order.aim_z = unit.pos_z;
}

uint16_t heading_toward(const WorldPoint& from, const WorldPoint& to) noexcept {
    return oa::base::game_math::direction(to.x - from.x, to.z - from.z);
}

uint32_t pack_words(int16_t low, int16_t high) noexcept {
    return static_cast<uint32_t>(static_cast<uint16_t>(low)) |
           (static_cast<uint32_t>(static_cast<uint16_t>(high)) << 16);
}

int16_t snapped(int32_t coord, int16_t footprint) noexcept {
    const int32_t shifted = coord - (static_cast<int32_t>(footprint) << k_foot_shift);
    return static_cast<int16_t>((shifted + k_cell_half) >> k_cell_shift);
}

bool aim_covers_cell(const ChaseOrder& order, const KingdomsUnit& target) noexcept {
    const int16_t cell_x = snapped(order.aim_x, target.footprint_x);
    const int16_t cell_z = snapped(order.aim_z, target.footprint_z);
    return cell_x == target.cell[0] && cell_z == target.cell[1];
}

int approach_map(int32_t approach) noexcept {
    const uint32_t index = static_cast<uint32_t>(approach);
    if (index > 105)
        return 5;
    const uint32_t folded = index >= 100 ? index - 100 : index;
    if (folded >= 6)
        return 5;
    if (folded <= 1)
        return 0;
    return static_cast<int>(folded) - 1;
}

int32_t give_up_formation(ChaseEnv& env, KingdomsUnit& unit, const ChaseOrder& order) {
    bool drop = true;
    if (order.parent != 0) {
        const ChaseOrder& parent = *order_at(env, order.parent);
        if ((parent.marks & k_parent_keep) != 0 && (parent.marks & k_parent_drop) == 0)
            drop = false;
    }
    if (drop)
        need(env.hooks.leave_squad, "leave_squad")(unit);
    return 8;
}

int32_t queue_formation(ChaseEnv& env, KingdomsUnit& unit, ChaseOrder& order, int32_t leash) {
    order.marks |= k_formation_mark;
    if (env.formation == nullptr)
        missing("formation order");
    FormationDraft draft{};
    uint8_t script = 0;
    need(env.hooks.script_id_of, "script_id_of")(&script, "Move_Ground_Formation");
    draft.script = script;
    draft.leash = leash;
    if (order.approach >= 100)
        draft.counter = order.leash != 0 ? 1 : -1;
    ChaseOrder& made = *need(env.hooks.make_order, "make_order")(*env.formation, draft);
    if (made.script != 0) {
        need(env.hooks.queue_order, "queue_order")(unit, made);
        return 0;
    }
    need(env.hooks.destroy_order, "destroy_order")(made);
    return 7;
}

int32_t off_span(
    ChaseEnv& env, KingdomsUnit& unit, ChaseOrder& order, int32_t roll, int32_t leash
) {
    if ((order.marks & k_formation_mark) != 0 && draw(env, roll) == 0)
        return give_up_formation(env, unit, order);
    return queue_formation(env, unit, order, leash);
}

void clear_formation_mark(ChaseEnv& env, ChaseOrder& order, int32_t roll) {
    if ((order.marks & k_formation_mark) != 0 && draw(env, roll) == 0)
        order.marks &= ~k_formation_mark;
}

int32_t short_wait(ChaseEnv& env, ChaseOrder& order) {
    const int32_t ticks = static_cast<int32_t>(draw(env, 6)) + 3;
    need(env.hooks.sleep_order, "sleep_order")(order, ticks);
    return 2;
}

bool target_rejected(const KingdomsUnit* target, uint32_t events) noexcept {
    if (target == nullptr)
        return true;
    if ((target->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return true;
    if ((target->flags & k_not_attack_target) != 0)
        return true;
    if ((target->activity & 4u) != 0)
        return true;
    if ((target->flags & occupy_mask) == 0)
        return true;
    return (events & 0x28u) != 0;
}

bool can_fly(const KingdomsUnitDef& def) noexcept {
    return (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
}

bool armed(const KingdomsUnit& unit) noexcept {
    return (unit.flags & OA_KINGDOMS_UNIT_ARMED) != 0;
}

void flank(
    ChaseEnv& env, KingdomsUnit& unit, ChaseOrder& order, KingdomsUnit& target, int32_t minimum,
    int32_t span
) {
    order.marks |= k_aim_dirty;
    order.approach += 1;
    const uint16_t heading = heading_toward(point_of(unit), point_of(target));
    const int32_t turned =
        static_cast<int32_t>(heading) + static_cast<int32_t>(draw(env, 0x5555)) - 0x2aaa;
    const uint16_t angle = static_cast<uint16_t>(turned);
    int32_t magnitude = 0;
    if (draw(env, 2) == 0) {
        magnitude = minimum + static_cast<int32_t>(draw(env, span / 2));
    } else if (draw(env, 2) == 0) {
        magnitude = minimum + static_cast<int32_t>(draw(env, span));
    } else {
        const int32_t half = span / 2;
        magnitude = minimum + half + static_cast<int32_t>(draw(env, half));
    }
    magnitude <<= 16;
    const int32_t sx = -oa::base::game_math::sine_scaled(angle, magnitude);
    const int32_t cx = -oa::base::game_math::cosine_scaled(angle, magnitude);
    WorldPoint point = point_of(target);
    point.x += sx;
    point.z += cx;
    need(env.hooks.circle_goal, "circle_goal")(order, point, 0x10);
    order.wait_mask = 0x700;
}

int32_t close_range(
    ChaseEnv& env, KingdomsUnit& unit, ChaseOrder& order, int32_t range, int32_t minimum
) {
    const int32_t span = range - minimum;
    const int which = approach_map(order.approach);
    if (which == 5)
        return 7;
    const WorldPoint aim = aim_of(order);
    if (which == 0) {
        if (minimum == 0)
            need(env.hooks.circle_goal, "circle_goal")(order, aim, range);
        else
            need(env.hooks.ring_goal, "ring_goal")(order, aim, range, minimum);
        order.wait_mask = 0x700;
        return short_wait(env, order);
    }
    if (which == 4) {
        order.wait_mask = 0x700;
        return short_wait(env, order);
    }
    if (which == 3) {
        KingdomsUnit* target = unit_at(env, order.target);
        if (target == nullptr)
            missing("target");
        flank(env, unit, order, *target, minimum, span);
        return short_wait(env, order);
    }
    order.marks |= k_aim_dirty;
    int32_t outer = 0;
    int32_t inner = minimum;
    int32_t third = 0;
    if (which == 1) {
        third = span / 3;
        outer = range - static_cast<int32_t>(draw(env, third)) -
                static_cast<int32_t>(draw(env, third));
        const int32_t eighth = (span + ((span >> 31) & 7)) >> 3;
        inner = minimum + static_cast<int32_t>(draw(env, eighth));
        const int32_t distance = aim_distance(unit, order);
        if (distance <= outer && distance >= inner && draw(env, 3) != 0)
            order.approach += 1;
        if (minimum == 0) {
            need(env.hooks.circle_goal, "circle_goal")(order, aim, outer);
            order.wait_mask = 0x700;
            return short_wait(env, order);
        }
        if (outer - inner >= 0x32) {
            need(env.hooks.ring_goal, "ring_goal")(order, aim, outer, inner);
        } else if (span < 0x4b) {
            need(env.hooks.ring_goal, "ring_goal")(order, aim, range, minimum);
        } else {
            need(env.hooks.ring_goal, "ring_goal")(order, aim, range - third, minimum);
        }
        order.wait_mask = 0x700;
        return short_wait(env, order);
    }
    const int32_t quarter = (span + ((span >> 31) & 3)) >> 2;
    const int32_t three_quarters = ((span * 3) + (((span * 3) >> 31) & 3)) >> 2;
    outer = range - three_quarters - static_cast<int32_t>(draw(env, quarter));
    const int32_t distance = aim_distance(unit, order);
    if (distance <= outer && distance >= minimum && draw(env, 3) != 0)
        order.approach += 1;
    if (minimum == 0) {
        need(env.hooks.circle_goal, "circle_goal")(order, aim, outer);
        order.wait_mask = 0x700;
        return short_wait(env, order);
    }
    if (outer - minimum >= 0x32) {
        need(env.hooks.ring_goal, "ring_goal")(order, aim, outer, minimum);
    } else if (span < 100) {
        need(env.hooks.ring_goal, "ring_goal")(order, aim, range, minimum);
    } else {
        need(env.hooks.ring_goal, "ring_goal")(order, aim, range - span / 2, minimum);
    }
    order.wait_mask = 0x700;
    return short_wait(env, order);
}

bool feature_ready(const ChaseEnv& env, const map::MapPlot& plot) {
    const uint16_t word = plot.feature;
    uint16_t index = word;
    bool check_count = true;
    if (word >= feature_index_limit) {
        if (word != feature_continuation)
            return false;
        if (env.game == nullptr)
            missing("map");
        index = feature_index(*env.game, plot);
        if (index >= feature_index_limit)
            return false;
        check_count = false;
    }
    if (check_count) {
        if (env.game == nullptr)
            missing("map");
        if (static_cast<int32_t>(index) >= env.game->feature_def_count)
            return false;
    }
    if (env.features == nullptr || index >= env.feature_count)
        missing("feature");
    const uint32_t flags = env.features[index].flags;
    if ((flags & OA_KINGDOMS_FEATURE_BLOCKING) == 0)
        return false;
    return (flags & OA_KINGDOMS_FEATURE_DECAYS) != 0;
}

const map::MapPlot* plot_world(ChaseEnv& env, const WorldPoint& point) {
    return need(env.hooks.plot_at_world, "plot_at_world")(point);
}

int32_t follow_held(ChaseEnv& env, ChaseOrder& order, const WorldPoint& aim) {
    const map::MapPlot* plot = plot_world(env, aim);
    if (plot == nullptr || !feature_ready(env, *plot))
        return 5;
    uint32_t cell = 0;
    uint32_t footprint = 0;
    need(env.hooks.feature_cell, "feature_cell")(aim, cell, footprint);
    order.leash = 1;
    need(env.hooks.rect_goal, "rect_goal")(order, cell, footprint);
    order.wait_mask = 0x740;
    return 1;
}

KingdomsUnit* unit_from_plot(const ChaseEnv& env, uint16_t index) noexcept {
    if (index == 0 || env.units_begin == nullptr)
        return nullptr;
    KingdomsUnit* const unit = env.units_begin + index;
    const auto address = reinterpret_cast<uintptr_t>(unit);
    if (address < reinterpret_cast<uintptr_t>(env.units_begin))
        return nullptr;
    if (address > reinterpret_cast<uintptr_t>(env.units_end))
        return nullptr;
    if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return nullptr;
    return unit;
}

void bump_below_four(ChaseEnv& env, ChaseOrder& order, int32_t roll) {
    if (draw(env, roll) == 0)
        return;
    const int32_t approach = order.approach;
    const int32_t remainder = approach % 100;
    if (remainder < 4)
        order.approach = approach + 1;
}

int32_t chase_far_wait(ChaseEnv& env, KingdomsUnit& unit, ChaseOrder& order) {
    const KingdomsUnitDef& def = *def_of(env, unit);
    const int32_t speed = def.speed_byte;
    const int32_t sum = static_cast<int32_t>(draw(env, speed)) + speed;
    const int32_t quarter = ((sum + ((sum >> 31) & 3)) >> 2) + 1;
    const int32_t alt = static_cast<int32_t>(draw(env, 6)) + 3;
    if (alt < quarter) {
        const int32_t ticks = static_cast<int32_t>(draw(env, 6)) + 3;
        need(env.hooks.sleep_order, "sleep_order")(order, ticks);
        return 1;
    }
    const int32_t again = static_cast<int32_t>(draw(env, speed)) + speed;
    const int32_t ticks = ((again + ((again >> 31) & 3)) >> 2) + 1;
    need(env.hooks.sleep_order, "sleep_order")(order, ticks);
    return 1;
}

} // namespace

int32_t sim_order_suppress(
    ChaseEnv& env, KingdomsUnit& unit, ChaseOrder& order, uint32_t events
) noexcept {
    const KingdomsUnitDef& def = *def_of(env, unit);
    int32_t slot = chosen_slot(env, unit, order.weapon_slot);
    if ((def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0 &&
        (unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT) < OA_KINGDOMS_UNIT_WEAPON_SELECT) {
        const KingdomsWeapon* selected = def_weapon(env, def, slot);
        if (selected == nullptr)
            missing("weapon");
        if (behavior(env, *selected, k_behavior_kind) != 0) {
            uint8_t script = 0;
            need(env.hooks.script_id_of, "script_id_of")(&script, "Attack_Melee");
            need(env.hooks.apply_script, "apply_script")(order, script);
            return 0;
        }
    }
    const KingdomsWeapon* weapon = def_weapon(env, def, slot);
    if (weapon == nullptr)
        return 7;
    if (behavior(env, *weapon, k_behavior_kind) != 0)
        return 5;
    if ((events & 0x40000u) != 0)
        return 5;
    KingdomsUnit* target = unit_at(env, order.target);
    if (target_rejected(target, events))
        return 5;
    if (behavior(env, *weapon, k_behavior_special_a) != 0) {
        const KingdomsUnitDef& target_def = *def_of(env, *target);
        if ((target_def.special_flags & 2u) != 0)
            return 5;
    }
    if (behavior(env, *weapon, k_behavior_special_b) != 0) {
        const KingdomsUnitDef& target_def = *def_of(env, *target);
        if ((target_def.special_flags & 4u) != 0)
            return 5;
    }
    if (order.leash != 0 && origin_distance(unit, order) >= order.leash)
        return 5;
    if (need(env.hooks.damage_accepts, "damage_accepts")(*weapon, *target) == 0)
        return 5;
    if ((weapon->flags & OA_KINGDOMS_WEAPON_TO_AIR) != 0 &&
        (target->flags & occupy_mask) != k_occupy_air)
        return 5;
    if ((weapon->flags & OA_KINGDOMS_WEAPON_NO_AIR) != 0 &&
        (target->flags & occupy_mask) == k_occupy_air)
        return 5;
    if (need(env.hooks.within_span, "within_span")(unit, 1, 5) != 0)
        return off_span(env, unit, order, 3, -4);
    clear_formation_mark(env, order, 0xf);
    if (order.phase == 0) {
        if (unit.motion == 0 || can_fly(def) || !armed(unit))
            return 7;
        if (order.approach != 0)
            order.approach = 100;
        copy_aim(order, unit);
        if (slot == 0)
            order.weapon_slot = need(env.hooks.selected_weapon, "selected_weapon")(unit);
        return 1;
    }
    if (order.phase == 1) {
        if ((events & 0x1000000u) != 0) {
            const int32_t remainder = order.approach % 100;
            if (remainder > 0 && draw(env, 2) == 0) {
                const int32_t taken = static_cast<int32_t>(draw(env, remainder + 1));
                order.approach -= taken;
            }
        }
        if ((events & 0xf00000u) == 0) {
            const int32_t blocked =
                need(env.hooks.inside_min_range, "inside_min_range")(unit, *target, slot);
            const int32_t hit = blocked == 0
                                    ? need(env.hooks.can_hit, "can_hit")(unit, *target, slot)
                                    : 0;
            if (blocked == 0 && hit != 0) {
                need(env.hooks.replace_bound, "replace_bound")(order, 0);
                KingdomsUnit* aimed = need(env.hooks.weapon_target, "weapon_target")(unit, slot);
                if (aimed != target)
                    need(env.hooks.clear_busy, "clear_busy")(unit, slot);
                need(env.hooks.assign_target, "assign_target")(unit, *target, slot);
                order.wait_mask = 0x1f40068;
                return short_wait(env, order);
            }
        }
        bump_below_four(env, order, 2);
        if ((events & 0xe00000u) != 0) {
            const int32_t blocked =
                need(env.hooks.inside_min_range, "inside_min_range")(unit, *target, slot);
            const int32_t hit = blocked == 0
                                    ? need(env.hooks.can_hit, "can_hit")(unit, *target, slot)
                                    : 0;
            if (blocked == 0 && hit != 0) {
                bump_below_four(env, order, 3);
                bump_below_four(env, order, 3);
                bump_below_four(env, order, 2);
            }
        }
        order.approach += 1000;
        return 1;
    }
    if (order.phase != 2)
        return 7;
    bool crossed = false;
    if (order.approach >= 1000) {
        order.approach += static_cast<int32_t>(0xfffffc18u);
        crossed = true;
    }
    if ((events & 0x700u) != 0) {
        if (order.approach % 100 == 5)
            order.approach -= 1;
        order.phase = 1;
        need(env.hooks.sleep_order, "sleep_order")(order, 1);
        return 4;
    }
    if (!aim_covers_cell(order, *target)) {
        crossed = true;
        if (order.aim_x != unit.pos_x || order.aim_z != unit.pos_z || order.aim_y != unit.pos_y)
            order.marks |= k_aim_dirty;
        copy_aim(order, *target);
        const int32_t blocked =
            need(env.hooks.inside_min_range, "inside_min_range")(unit, *target, slot);
        const int32_t hit =
            blocked == 0 ? need(env.hooks.can_hit, "can_hit")(unit, *target, slot) : 0;
        if (blocked == 0 && hit != 0) {
            const int32_t remainder = order.approach % 100;
            if (draw(env, remainder + 1) == 0 && draw(env, 6) == 0) {
                order.approach -= order.approach % 100;
                order.phase = 1;
                need(env.hooks.sleep_order, "sleep_order")(order, 1);
                return 4;
            }
        }
    }
    if (order.approach >= 100 && (unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) != 0) {
        const int32_t remainder = order.approach % 100;
        if (draw(env, remainder + 1) != 0) {
            KingdomsUnit* nearby = need(env.hooks.nearby_builder, "nearby_builder")(unit);
            if (nearby != nullptr && nearby != target) {
                need(env.hooks.rebind, "rebind")(order, nearby);
                order.phase = 0;
                return 4;
            }
        }
    }
    if (!crossed) {
        order.wait_mask = 0x700;
        return short_wait(env, order);
    }
    const int32_t range = need(env.hooks.weapon_range, "weapon_range")(unit, slot);
    const int32_t minimum = need(env.hooks.weapon_min_range, "weapon_min_range")(unit, slot);
    return close_range(env, unit, order, range, minimum);
}

int32_t sim_order_attack_chase(
    ChaseEnv& env, KingdomsUnit& unit, ChaseOrder& order, uint32_t events
) noexcept {
    const KingdomsUnitDef& def = *def_of(env, unit);
    if (unit.motion == 0 || can_fly(def) || !armed(unit))
        return 7;
    int32_t slot = order.weapon_slot;
    if ((def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0 &&
        (unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT) < OA_KINGDOMS_UNIT_WEAPON_SELECT) {
        slot = need(env.hooks.selected_weapon, "selected_weapon")(unit);
        const KingdomsWeapon* selected = def_weapon(env, def, slot);
        if (selected == nullptr)
            missing("weapon");
        if (behavior(env, *selected, k_behavior_kind) == 0) {
            uint8_t script = 0;
            need(env.hooks.script_id_of, "script_id_of")(&script, "Attack_Chase");
            need(env.hooks.apply_script, "apply_script")(order, script);
            return 0;
        }
    }
    const KingdomsWeapon* weapon = def_weapon(env, def, slot);
    if (weapon == nullptr)
        return 7;
    if (behavior(env, *weapon, k_behavior_kind) == 0)
        return 5;
    KingdomsUnit* target = unit_at(env, order.target);
    if (target_rejected(target, events))
        return 5;
    const uint32_t occupy = target->flags & occupy_mask;
    if (order.leash != 0 && origin_distance(unit, order) >= order.leash)
        return 5;
    if (occupy == k_occupy_air)
        return 5;
    if (need(env.hooks.damage_accepts, "damage_accepts")(*weapon, *target) == 0)
        return 5;
    const int32_t can_reach = need(env.hooks.can_hit, "can_hit")(unit, *target, slot);
    if (need(env.hooks.within_span, "within_span")(unit, 1, 5) != 0)
        return off_span(env, unit, order, 2, -4);
    clear_formation_mark(env, order, 0x19);
    if (order.phase == 0) {
        need(env.hooks.clear_busy, "clear_busy")(unit, slot);
        need(env.hooks.assign_target, "assign_target")(unit, *target, slot);
        if (can_reach != 0) {
            need(env.hooks.replace_bound, "replace_bound")(order, 0);
        } else if (target->motion != 0) {
            need(env.hooks.circle_goal, "circle_goal")(order, point_of(*target), 0);
        } else {
            need(env.hooks.rect_goal, "rect_goal")(
                order, pack_words(target->cell[0], target->cell[1]),
                pack_words(target->footprint_x, target->footprint_z)
            );
        }
        copy_aim(order, *target);
        return 1;
    }
    if (order.phase == 1) {
        if (!aim_covers_cell(order, *target)) {
            need(env.hooks.circle_goal, "circle_goal")(order, point_of(*target), 0);
            copy_aim(order, *target);
            order.marks |= k_aim_dirty;
        }
        order.wait_mask = can_reach != 0 ? 0x140068u : 0x40068u;
        int16_t wide = unit.footprint_x;
        if (wide <= target->footprint_x)
            wide = target->footprint_x;
        const int32_t limit = (static_cast<int32_t>(wide) * 3) / 2 + 1;
        const int32_t dz =
            static_cast<int32_t>(unit.cell[1]) - static_cast<int32_t>(target->cell[1]);
        const int32_t dx =
            static_cast<int32_t>(unit.cell[0]) - static_cast<int32_t>(target->cell[0]);
        const int32_t reached = need(env.hooks.reach, "reach")(dx, dz);
        if (reached > limit) {
            const int32_t ticks =
                static_cast<int32_t>(draw(env, 5)) + static_cast<int32_t>(draw(env, 5)) + 4;
            need(env.hooks.sleep_order, "sleep_order")(order, ticks);
            return 1;
        }
        return chase_far_wait(env, unit, order);
    }
    if (order.phase != 2)
        return 7;
    if (order.approach == 0) {
        if (can_reach == 0) {
            order.phase = 1;
            return 4;
        }
    } else if (can_reach == 0) {
        bool retarget = (unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) != 0 && draw(env, 2) == 0;
        KingdomsUnit* nearby = nullptr;
        if (retarget) {
            nearby = need(env.hooks.nearby_builder, "nearby_builder")(unit);
            if (nearby == nullptr || nearby == target)
                retarget = false;
        }
        if (retarget && order.leash != 0 && origin_distance(*nearby, order) >= order.leash)
            retarget = false;
        if (retarget && draw(env, 0xa) != 0)
            retarget = false;
        if (retarget) {
            order.marks |= k_aim_dirty;
            need(env.hooks.rebind, "rebind")(order, nearby);
            order.phase = 0;
            return 4;
        }
        order.phase = 1;
        return 4;
    }
    const bool open = target->motion != 0 && unit.motion != 0 &&
                      need(env.hooks.movement_open, "movement_open")(unit);
    if (open) {
        const uint16_t heading = heading_toward(point_of(unit), point_of(*target));
        int32_t diff = static_cast<int32_t>(heading) - static_cast<int32_t>(target->heading);
        if (diff < 0)
            diff = -diff;
        if (static_cast<uint16_t>(diff) < 0x4000) {
            need(env.hooks.replace_bound, "replace_bound")(order, 0);
        } else {
            const uint16_t away = static_cast<uint16_t>(static_cast<int32_t>(heading) + 0x8000);
            const int32_t sx = -oa::base::game_math::sine_scaled(away, 0x40000);
            const int32_t cx = -oa::base::game_math::cosine_scaled(away, 0x40000);
            int32_t x = unit.pos_x + sx;
            int32_t z = unit.pos_z + cx;
            x -= static_cast<int32_t>(unit.footprint_x) << k_foot_shift;
            z -= static_cast<int32_t>(unit.footprint_z) << k_foot_shift;
            const int32_t cell_x = static_cast<int16_t>((x + k_cell_half) >> k_cell_shift);
            const int32_t cell_z = static_cast<int16_t>((z + k_cell_half) >> k_cell_shift);
            const map::MapPlot* plot =
                need(env.hooks.plot_at_cell, "plot_at_cell")(cell_x, cell_z);
            KingdomsUnit* stood = nullptr;
            if (plot != nullptr && plot->ground_unit != 0)
                stood = unit_from_plot(env, plot->ground_unit);
            if (stood == target)
                need(env.hooks.replace_bound, "replace_bound")(order, 0);
        }
    }
    order.phase = 1;
    return 4;
}

int32_t sim_order_follow_ground(
    ChaseEnv& env, KingdomsUnit& unit, ChaseOrder& order, uint32_t events
) noexcept {
    const KingdomsUnitDef& def = *def_of(env, unit);
    const int32_t slot = chosen_slot(env, unit, order.weapon_slot);
    bool chase_weapon = false;
    if (slot < 0 || slot > 2)
        missing("weapon slot");
    if (unit.weapons[slot].weapon != 0) {
        const KingdomsWeapon* weapon = def_weapon(env, def, slot);
        if (weapon == nullptr)
            missing("weapon");
        chase_weapon = behavior(env, *weapon, k_behavior_kind) != 0;
    }
    if ((events & 0x40000u) != 0)
        return 5;
    if (need(env.hooks.within_span, "within_span")(unit, 1, 4) != 0)
        return off_span(env, unit, order, 3, -3);
    clear_formation_mark(env, order, 0xf);
    if (order.phase == 0) {
        if (can_fly(def))
            return 8;
        const int32_t minimum = need(env.hooks.weapon_min_range, "weapon_min_range")(unit, slot);
        const int32_t range = need(env.hooks.weapon_range, "weapon_range")(unit, slot);
        order.approach = range - minimum;
        return 1;
    }
    if (order.phase == 1) {
        const WorldPoint aim = aim_of(order);
        if (chase_weapon)
            return follow_held(env, order, aim);
        const map::MapPlot* plot = plot_world(env, aim);
        if (plot != nullptr && feature_ready(env, *plot)) {
            order.leash = 1;
            return 1;
        }
        if (order.leash == 0)
            return 1;
        return 5;
    }
    if (order.phase == 2) {
        if (!chase_weapon)
            return 1;
        if ((events & 0x40u) != 0) {
            need(env.hooks.sleep_order, "sleep_order")(order, 1);
            return 0;
        }
        if ((events & 0x100u) == 0)
            return 9;
        WorldPoint here = aim_of(order);
        if (need(env.hooks.accepts_point, "accepts_point")(unit, here, slot) != 0)
            return 1;
        int32_t steps = 0;
        while (steps < 100) {
            const uint16_t heading = heading_toward(point_of(unit), here);
            here.x += -oa::base::game_math::sine_scaled(heading, 0x80000);
            here.z += -oa::base::game_math::cosine_scaled(heading, 0x80000);
            steps += 1;
            order.aim_x = here.x;
            order.aim_z = here.z;
            if (need(env.hooks.accepts_point, "accepts_point")(unit, here, slot) != 0)
                return steps < 100 ? 1 : 8;
        }
        return 8;
    }
    if (order.phase == 3) {
        need(env.hooks.clear_busy, "clear_busy")(unit, 3);
        const WorldPoint aim = aim_of(order);
        need(env.hooks.aim_ground, "aim_ground")(unit, aim, slot);
        const bool full_select =
            (unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT) == OA_KINGDOMS_UNIT_WEAPON_SELECT;
        if ((def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) == 0 || full_select) {
            for (int32_t other = 0; other < 3; ++other) {
                if (other == slot || unit.weapons[other].weapon == 0)
                    continue;
                if (!chase_weapon) {
                    const KingdomsWeapon* other_weapon = def_weapon(env, def, other);
                    if (other_weapon == nullptr)
                        missing("weapon");
                    if (behavior(env, *other_weapon, k_behavior_kind) != 0)
                        continue;
                }
                need(env.hooks.aim_ground, "aim_ground")(unit, aim, other);
            }
        }
        order.wait_mask = 0x150040;
        return 1;
    }
    if (order.phase != 4)
        return 7;
    if ((events & 0x10000u) != 0) {
        if (order.leash == 0) {
            order.phase = 3;
            return 6;
        }
        const WorldPoint aim = aim_of(order);
        const map::MapPlot* plot = plot_world(env, aim);
        if (plot == nullptr || !feature_ready(env, *plot))
            return 5;
        order.phase = 3;
        need(env.hooks.sleep_order, "sleep_order")(order, 1);
        return 4;
    }
    if ((events & 0x40u) != 0) {
        need(env.hooks.sleep_order, "sleep_order")(order, 1);
        return 0;
    }
    need(env.hooks.set_busy, "set_busy")(unit, 3);
    if (unit.motion == 0)
        return 9;
    const int32_t range = need(env.hooks.weapon_range, "weapon_range")(unit, slot);
    const int32_t minimum = need(env.hooks.weapon_min_range, "weapon_min_range")(unit, slot);
    const int32_t span = range - minimum;
    const int32_t remainder = span % 3;
    if (order.approach <= remainder)
        return 9;
    const WorldPoint aim = aim_of(order);
    if (minimum <= 0) {
        need(env.hooks.circle_goal, "circle_goal")(order, aim, order.approach);
        order.approach -= static_cast<int32_t>(draw(env, range / 3));
    } else {
        const int32_t sixth = span / 6;
        const int32_t spread = static_cast<int32_t>(draw(env, sixth));
        need(env.hooks.ring_goal, "ring_goal")(
            order, aim, order.approach + minimum, spread + minimum
        );
        order.approach -= span / 3;
    }
    order.wait_mask = 0x700;
    order.phase = 3;
    return 4;
}

} // namespace oa::kingdoms::sim::orders
