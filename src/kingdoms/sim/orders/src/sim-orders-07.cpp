// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Factory build queue: strike, backup and VTOL squads, the opening assignment,
// and the walk that retargets finished units.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>

namespace oa::kingdoms::sim::orders {
namespace {

/// Held unit. The unit record does not name this flag yet.
constexpr uint32_t k_unit_held = 0x1000u;

/// Pad flag on a finished unit that still has no squad.
constexpr uint32_t k_unit_pad = 0x20u;

/// Low two flag bits. Zero is not a mobile unit.
constexpr uint32_t k_class_mask = 0x3u;

/// Middle value of the standing fire order.
constexpr uint32_t k_fire_order_middle = 0x00080000u;

/// Order-node bit set while the unit is still being built.
constexpr uint32_t k_node_building = 0x2000u;

/// Order-node bit set when the unit is holding its plan point.
constexpr uint32_t k_node_holding = 0x400u;

/// Order-node bit that lets a holding unit roll to leave the plan.
constexpr uint32_t k_node_loose = 0x10000u;

/// Activity bits the retarget walk reads.
constexpr uint8_t k_activity_busy = 0x8u;
constexpr uint8_t k_activity_reject = 0x4u;
constexpr uint8_t k_activity_paralyzed = 0x10u;

/// Weapon-behavior queries.
constexpr int32_t k_query_hold = 0x14;
constexpr int32_t k_query_stone = 0x1c;
constexpr int32_t k_query_freeze = 0x20;
constexpr int32_t k_query_capture = 0x24;

/// A category sum below this is raised to it, and the sum is not taken again.
constexpr int32_t k_workforce_floor = 100;

/// Slot used when no builder slot is near the point.
constexpr int32_t k_fallback_slot = 2;

/// Strike tick: a draw of this many ticks, plus the margin below.
constexpr uint32_t k_strike_span = 0x3cu;

/// Added to a squad tick's draw.
constexpr uint32_t k_tick_margin = 0xfu;

/// Backup tick, and the extra delay when a strike has no build unit.
constexpr uint32_t k_backup_margin = 0x96u;

/// Draw that replaces the strike tick when the build unit is missing.
constexpr uint32_t k_idle_span = 0x384u;

/// Draw that keeps the remembered build unit.
constexpr uint32_t k_retarget_bound = 0xfau;

/// Draw added to 3 before it divides max damage.
constexpr uint32_t k_health_draw = 3u;

/// Added to the health draw. The divisor is at least 3.
constexpr int32_t k_health_add = 3;

/// Draw that lets an armed unit try the placement probe.
constexpr uint32_t k_probe_bound = 0x14u;

/// Draw that lets a loose holding order be issued at once.
constexpr uint32_t k_loose_bound = 0x32u;

/// Draw that lets a unit standing on the plan be issued again.
constexpr uint32_t k_near_bound = 0xau;

/// VTOL tick, and the draw a busy VTOL squad must win before it moves.
constexpr uint32_t k_vtol_span = 0x1eu;

/// Draw that picks which map edge a VTOL squad flies to.
constexpr uint32_t k_edge_coin = 2u;

/// Added to a map extent before the edge is shifted up 16.
constexpr uint32_t k_map_edge = 0xffffu;

/// How far a shift moves a map draw into a world point.
constexpr int32_t k_world_shift = 16;

/// High halves of the squared plan deltas must add to less than this.
constexpr int32_t k_close_limit = 2500;

/// Radius the spread starts from, before sight and weapon range raise it.
constexpr int32_t k_spread_start = 10;

/// The spread is this many times the radius, divided by the divisor below.
constexpr int32_t k_spread_num = 3;
constexpr int32_t k_spread_den = 2;

/// Finished-unit visits stop after one more than the count divided by this.
constexpr int32_t k_quota_divisor = 30;

/// Low half left by the visit limit. Returned when the walk stops on the count.
constexpr uint32_t k_quota_magic = 0x88888889u;

/// Opening assignment runs while the simulation tick is at most this.
constexpr uint32_t k_opening_tick = 0x1eu;

/// Low squad slots scanned before every live unit is dumped onto 0x60.
constexpr int32_t k_opening_slot_first = 1;
constexpr int32_t k_opening_slot_last = 0x14;

/// Squad given to a live unit when no builder slot is free.
constexpr int32_t k_dump_slot = 0x60;

/// Squad a ready formation unit is moved onto.
constexpr int32_t k_formation_slot = 0x62;

/// Squad left alone by that formation walk.
constexpr int32_t k_formation_skip = 0x61;

/// Commander squad, and the slot whose build site is claimed.
constexpr int32_t k_commander_slot = 1;

/// Spacing passed when an opening unit searches for a build radius.
constexpr int32_t k_opening_spacing = 1;

/// Weapon slots a finished builder may aim.
constexpr int32_t k_weapon_slots = 3;

/// An area this small forces that weapon without counting nearby units.
constexpr uint16_t k_area_small = 0x32u;

/// An area this large counts the third list with a factor of three.
constexpr uint16_t k_area_large = 0xc8u;

/// Nearby count must beat the third list times this factor.
constexpr int32_t k_third_wide = 3;
constexpr int32_t k_third_narrow = 5;

/// Strike order command.
constexpr int32_t k_strike_command = 6;

/// Command issued for a built unit, a backup squad, and a script choice.
constexpr int32_t k_build_command = 2;

/// Command issued when a VTOL squad picks a map edge.
constexpr int32_t k_vtol_command = 9;

/// Standing fire mode written by the opening walks.
constexpr int32_t k_standing_mode = 2;

/// Phase marks around a placement.
constexpr int32_t k_mark_before = 0x21;
constexpr int32_t k_mark_after = 0x22;

/// A mana cost below this skips the second cost read.
constexpr double k_mana_tiny = 0.01;

/// A factor above a tenth of maximum mana can clear the weapon.
constexpr double k_mana_tenth = 0.1;

/// Draw that clears a weapon with no live target.
constexpr uint32_t k_clear_bound = 0xau;

/// Smallest footprint cell stored for a placement.
constexpr int32_t k_min_cells = 1;

/// Divisor that turns a weapon range into footprint cells.
constexpr int32_t k_cell_span = 16;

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

[[nodiscard]] int32_t draw(uint32_t& random_state, uint32_t bound) noexcept {
    return static_cast<int32_t>(oa::base::game_math::random_bounded(random_state, bound));
}

[[nodiscard]] int32_t squad_count(const Squad* squad) noexcept {
    if (squad == nullptr || squad->units.units == nullptr || squad->units.count <= 0) {
        return 0;
    }
    return squad->units.count;
}

[[nodiscard]] bool squad_empty(const Squad* squad) noexcept {
    return squad_count(squad) == 0;
}

[[nodiscard]] bool live_unit(const KingdomsUnit& unit) noexcept {
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (unit.flags & k_unit_held) == 0;
}

[[nodiscard]] uint32_t widened_health(int16_t health) noexcept {
    return static_cast<uint32_t>(static_cast<int32_t>(health));
}

[[nodiscard]] int32_t pack_words(int16_t low, int16_t high) noexcept {
    return static_cast<int32_t>(
        static_cast<uint16_t>(low) | (static_cast<uint32_t>(static_cast<uint16_t>(high)) << 16)
    );
}

[[nodiscard]] int32_t shift_world(int32_t value) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(value) << k_world_shift);
}

[[nodiscard]] int32_t edge_coord(int32_t pixels) noexcept {
    return static_cast<int32_t>((static_cast<uint32_t>(pixels) + k_map_edge) << k_world_shift);
}

[[nodiscard]] int32_t high_square(int32_t value) noexcept {
    const auto product = static_cast<int64_t>(value) * static_cast<int64_t>(value);
    return static_cast<int32_t>(static_cast<uint64_t>(product) >> 32);
}

/// True when the plan point is strictly inside 2500 on the added high halves.
[[nodiscard]] bool plan_is_close(int32_t dx, int32_t dz) noexcept {
    const uint32_t sum =
        static_cast<uint32_t>(high_square(dx)) + static_cast<uint32_t>(high_square(dz));
    return static_cast<int32_t>(sum) < k_close_limit;
}

[[nodiscard]] bool opening_too_far(int32_t dx, int32_t dz, int32_t radius) noexcept {
    const double squared = static_cast<double>(dx) * static_cast<double>(dx) +
                           static_cast<double>(dz) * static_cast<double>(dz);
    const auto trunc = static_cast<int32_t>(std::sqrt(squared));
    const int32_t high =
        static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(trunc) >> 16));
    return high > radius;
}

[[nodiscard]] const KingdomsUnitDef&
definition_of(const KingdomsUnit& unit, const BuildQueueHooks& hooks) {
    const KingdomsUnitDef* definition =
        need(hooks.unit_definition, "unit_definition")(hooks.context, unit);
    if (definition == nullptr) {
        not_implemented("unit_definition");
    }
    return *definition;
}

void set_changed(
    const BuildQueueHooks& hooks,
    const OrderRoster& roster,
    const SquadBuildOrder& order,
    int32_t changed
) {
    need(hooks.set_slot_changed, "set_slot_changed")(
        hooks.context, roster.player, order.issuer_word, changed
    );
}

void bind_helper(
    BuildQueueHelper& helper,
    SquadGroup& group,
    Squad& squad,
    OrderRoster& roster,
    SquadBuildOrder& order,
    SquadKind kind
) {
    sim_init_squad_helper(helper.base, group, squad);
    helper.roster = &roster;
    helper.order = &order;
    helper.next_tick = 0;
    helper.kind = kind;
    order.squad = &squad;
}

[[nodiscard]] int32_t
builder_slot(BuildQueueHelper& helper, const int32_t point[3], const BuildQueueHooks& hooks) {
    if (hooks.squads == nullptr) {
        not_implemented("builder_squads");
    }
    if (helper.roster == nullptr) {
        not_implemented("squad_slot");
    }
    const int32_t first = sim_sum_squad_weapon_field(helper.base, 0, *hooks.squads);
    int32_t minimum = k_workforce_floor;
    if (first >= k_workforce_floor) {
        minimum = sim_sum_squad_weapon_field(helper.base, 0, *hooks.squads);
    }
    int32_t slot =
        need(hooks.nearest_slot, "nearest_slot")(hooks.context, *helper.roster, point, minimum);
    if (slot == 0) {
        slot = need(hooks.nearest_slot, "nearest_slot")(hooks.context, *helper.roster, point, 0);
    }
    if (slot == 0) {
        return k_fallback_slot;
    }
    return slot;
}

void drain_onto(Squad& squad, int32_t slot, const BuildQueueHooks& hooks) {
    while (!squad_empty(&squad)) {
        KingdomsUnit* unit = squad.units.units[0];
        if (unit == nullptr) {
            not_implemented("order_units");
        }
        need(hooks.clear_order, "clear_order")(hooks.context, *unit, 0);
        if (squad_empty(&squad) || squad.units.units[0] == nullptr) {
            not_implemented("order_units");
        }
        KingdomsUnit* again = squad.units.units[0];
        need(hooks.assign_squad, "assign_squad")(hooks.context, *again, slot);
        if (!squad_empty(&squad) && squad.units.units[0] == again) {
            not_implemented("order_units");
        }
    }
}

void append_dropped(KingdomsUnit** list, int32_t& count, KingdomsUnit* unit) {
    if (count >= k_dropped_unit_limit) {
        end_named("dropped_units");
    }
    list[count] = unit;
    ++count;
}

[[nodiscard]] uint8_t choose_script_byte(
    const BuildQueueHooks& hooks, int32_t command, KingdomsUnit& unit, const int32_t* point
) {
    uint8_t buffer = 0;
    return need(hooks.choose_script, "choose_script")(
        hooks.context, &buffer, command, unit, 0, point, 0
    );
}

void issue_at(
    const BuildQueueHooks& hooks,
    uint8_t script,
    KingdomsUnit& unit,
    const int32_t* point,
    int32_t radius,
    int32_t seventh
) {
    need(hooks.issue_built, "issue_built")(
        hooks.context, script, 0, unit, 0, point, radius, seventh, 0, 0, 0, 0
    );
}

[[nodiscard]] bool
too_hurt(const KingdomsUnit& unit, int32_t divisor, const BuildQueueHooks& hooks) {
    const KingdomsUnitDef& definition = definition_of(unit, hooks);
    const uint32_t quotient = definition.max_damage / static_cast<uint32_t>(divisor);
    return widened_health(unit.health) < quotient;
}

void issue_dropped(
    BuildQueueHelper& helper,
    int32_t slot_index,
    KingdomsUnit** dropped,
    int32_t dropped_count,
    const BuildQueueHooks& hooks
) {
    if (helper.roster == nullptr) {
        not_implemented("squad_slot");
    }
    if (slot_index < 0 || slot_index >= k_order_slot_count) {
        not_implemented("squad_slot");
    }
    Squad* slot = helper.roster->slots[slot_index];
    if (slot == nullptr) {
        not_implemented("squad_slot");
    }
    for (int32_t index = 0; index < dropped_count; ++index) {
        KingdomsUnit* unit = dropped[index];
        if (unit == nullptr) {
            not_implemented("order_units");
        }
        need(hooks.assign_squad, "assign_squad")(hooks.context, *unit, slot_index);
        need(hooks.clear_order, "clear_order")(hooks.context, *unit, 0);
        int32_t anchor[3]{};
        if (need(hooks.slot_anchor, "slot_anchor")(hooks.context, *slot, anchor) == 0) {
            continue;
        }
        int32_t radius = 0;
        if (need(hooks.search_radius, "search_radius")(hooks.context, *slot, 0, &radius) == 0) {
            continue;
        }
        const uint8_t script = choose_script_byte(hooks, k_build_command, *unit, anchor);
        if (script == 0) {
            continue;
        }
        issue_at(hooks, script, *unit, anchor, radius, 0);
    }
}

[[nodiscard]] int32_t
opening_slot(OrderRoster& roster, KingdomsUnit& unit, const BuildQueueHooks& hooks) {
    const int32_t* point = &unit.pos_x;
    const int32_t nearest =
        need(hooks.nearest_slot, "nearest_slot")(hooks.context, roster, point, 0);
    if (nearest > 0) {
        if (nearest >= k_order_slot_count) {
            not_implemented("squad_slot");
        }
        Squad* slot = roster.slots[nearest];
        if (slot == nullptr) {
            not_implemented("squad_slot");
        }
        int32_t radius = 0;
        const uint8_t searched = need(hooks.search_radius, "search_radius")(
            hooks.context, *slot, k_opening_spacing, &radius
        );
        if (searched != 0) {
            int32_t anchor[3]{};
            const uint8_t anchored =
                need(hooks.slot_anchor, "slot_anchor")(hooks.context, *slot, anchor);
            if (anchored != 0) {
                const int32_t dx = anchor[0] - unit.pos_x;
                const int32_t dz = anchor[2] - unit.pos_z;
                if (!opening_too_far(dx, dz, radius)) {
                    return nearest;
                }
            }
        }
    }
    if (roster.group == nullptr) {
        not_implemented("squad_slot");
    }
    const int32_t empty = sim_find_empty_squad_slot(*roster.group);
    if (empty <= 0) {
        return k_dump_slot;
    }
    return empty;
}

void each_unit(UnitRange window, void (*visit)(KingdomsUnit&, void*), void* context) {
    if (window.begin == nullptr || window.end == nullptr) {
        not_implemented("order_units");
    }
    if (window.begin > window.end) {
        return;
    }
    for (KingdomsUnit* unit = window.begin; unit <= window.end; ++unit) {
        visit(*unit, context);
    }
}

struct OpeningWalk {
    OrderRoster* roster{};
    const BuildQueueHooks* hooks{};
    int32_t mission_kind{};
};

void claim_commander(KingdomsUnit& unit, void* context) {
    auto* walk = static_cast<OpeningWalk*>(context);
    if (!live_unit(unit)) {
        return;
    }
    const KingdomsUnitDef& definition = definition_of(unit, *walk->hooks);
    if ((definition.capability_flags & OA_KINGDOMS_CAP_COMMANDER) == 0) {
        return;
    }
    need(walk->hooks->assign_squad, "assign_squad")(walk->hooks->context, unit, k_commander_slot);
    if (walk->mission_kind == 1) {
        return;
    }
    KingdomsPlayer* owner = need(walk->hooks->unit_owner, "unit_owner")(walk->hooks->context, unit);
    if (owner == nullptr) {
        not_implemented("unit_owner");
    }
    if (walk->roster->slots[k_commander_slot] == nullptr) {
        not_implemented("squad_slot");
    }
    need(walk->hooks->claim_build_site, "claim_build_site")(
        walk->hooks->context, *walk->roster->slots[k_commander_slot], owner->roster_flag
    );
}

void assign_yard(KingdomsUnit& unit, void* context) {
    auto* walk = static_cast<OpeningWalk*>(context);
    if (!live_unit(unit)) {
        return;
    }
    const KingdomsUnitDef& definition = definition_of(unit, *walk->hooks);
    if ((definition.capability_flags & OA_KINGDOMS_CAP_YARD_SOLID) == 0) {
        return;
    }
    const int32_t slot = opening_slot(*walk->roster, unit, *walk->hooks);
    need(walk->hooks->assign_squad, "assign_squad")(walk->hooks->context, unit, slot);
}

void assign_builder(KingdomsUnit& unit, void* context) {
    auto* walk = static_cast<OpeningWalk*>(context);
    if (!live_unit(unit)) {
        return;
    }
    if (static_cast<int32_t>(unit_squad_index(unit)) > 0) {
        return;
    }
    const KingdomsUnitDef& definition = definition_of(unit, *walk->hooks);
    if ((definition.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) == 0) {
        return;
    }
    const int32_t slot = opening_slot(*walk->roster, unit, *walk->hooks);
    need(walk->hooks->assign_squad, "assign_squad")(walk->hooks->context, unit, slot);
}

void dump_live(KingdomsUnit& unit, void* context) {
    auto* walk = static_cast<OpeningWalk*>(context);
    if (!live_unit(unit)) {
        return;
    }
    need(walk->hooks->assign_squad, "assign_squad")(walk->hooks->context, unit, k_dump_slot);
}

void form_ready(KingdomsUnit& unit, void* context) {
    auto* walk = static_cast<OpeningWalk*>(context);
    if (!live_unit(unit)) {
        return;
    }
    const int32_t squad = static_cast<int32_t>(unit_squad_index(unit));
    if (squad == k_formation_slot || squad == k_formation_skip) {
        return;
    }
    if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) == 0 || unit.motion == 0) {
        return;
    }
    const KingdomsUnitDef& definition = definition_of(unit, *walk->hooks);
    if (static_cast<int32_t>(definition.build_list_a) > 0) {
        return;
    }
    need(walk->hooks->standing_fire, "standing_fire")(walk->hooks->context, unit, k_standing_mode);
    need(walk->hooks->clear_order, "clear_order")(walk->hooks->context, unit, 0);
    need(walk->hooks->assign_squad, "assign_squad")(walk->hooks->context, unit, k_formation_slot);
}

void assign_pad(KingdomsUnit& unit, void* context) {
    auto* walk = static_cast<OpeningWalk*>(context);
    if (!live_unit(unit) || (unit.flags & k_unit_pad) == 0 || unit.build_remaining != 0.0f) {
        return;
    }
    if (unit_occupy_follow(unit) != 0) {
        return;
    }
    if (unit.carrier != 0) {
        KingdomsUnit* carrier =
            need(walk->hooks->unit_carrier, "unit_carrier")(walk->hooks->context, unit);
        if (carrier == nullptr) {
            not_implemented("unit_carrier");
        }
        if ((carrier->flags & OA_KINGDOMS_UNIT_AIRBASE) == 0) {
            return;
        }
    }
    if (unit_squad_index(unit) != 0) {
        return;
    }
    need(walk->hooks->standing_fire, "standing_fire")(walk->hooks->context, unit, k_standing_mode);
    int32_t slot = need(walk->hooks->nearest_slot, "nearest_slot")(
        walk->hooks->context, *walk->roster, &unit.pos_x, 0
    );
    if (slot <= 0) {
        slot = k_fallback_slot;
    }
    need(walk->hooks->assign_squad, "assign_squad")(walk->hooks->context, unit, slot);
}

[[nodiscard]] bool
mana_rejects(const KingdomsWeapon& weapon, const KingdomsUnit& unit, const BuildQueueHooks& hooks) {
    const float cost = need(hooks.mana_cost, "mana_cost")(hooks.context, weapon, unit);
    if (static_cast<double>(cost) < k_mana_tiny) {
        return false;
    }
    const float again = need(hooks.mana_cost, "mana_cost")(hooks.context, weapon, unit);
    return !(again <= unit.mana_current);
}

[[nodiscard]] bool behavior_rejects(
    const KingdomsWeapon& weapon, const KingdomsUnit& target, const BuildQueueHooks& hooks
) {
    const KingdomsUnitDef& definition = definition_of(target, hooks);
    const auto flagged = [&](int32_t query) {
        return need(hooks.behavior_byte, "behavior_byte")(hooks.context, weapon, query) != 0;
    };
    const bool building = target.build_remaining > 0.0f;
    if (flagged(k_query_stone) &&
        ((definition.special_flags & OA_KINGDOMS_SPECIAL_CANT_STONE) != 0 || building)) {
        return true;
    }
    if (flagged(k_query_freeze) &&
        ((definition.special_flags & OA_KINGDOMS_SPECIAL_CANT_FREEZE) != 0 || building)) {
        return true;
    }
    if (flagged(k_query_capture) &&
        ((definition.capability_flags & OA_KINGDOMS_CAP_CANT_CAPTURE) != 0 || building)) {
        return true;
    }
    const bool paralyzer =
        (weapon.flags & OA_KINGDOMS_WEAPON_DAMAGE_MASK) == OA_KINGDOMS_WEAPON_DAMAGE_PARALYZER;
    return paralyzer && ((definition.trait_flags & OA_KINGDOMS_TRAIT_IMMUNE_PARALYZER) != 0 ||
                         (target.activity & k_activity_paralyzed) != 0);
}

enum class WeaponAttempt { next, done };

WeaponAttempt consider_weapon(
    KingdomsUnit& unit,
    KingdomsUnit& target,
    int32_t slot_index,
    bool hurt,
    uint8_t seat,
    uint8_t mark,
    int32_t& chosen,
    const BuildQueueHooks& hooks
) {
    const KingdomsWeapon* weapon =
        need(hooks.slot_weapon, "slot_weapon")(hooks.context, unit, slot_index);
    if (weapon == nullptr || mana_rejects(*weapon, unit, hooks) ||
        behavior_rejects(*weapon, target, hooks)) {
        return WeaponAttempt::next;
    }
    if (weapon->area_of_effect <= k_area_small) {
        chosen = slot_index;
        return WeaponAttempt::done;
    }
    KingdomsUnit* sorted[k_dropped_unit_limit];
    KingdomsUnit* third[k_dropped_unit_limit];
    const int32_t sorted_count = need(hooks.gather_sorted, "gather_sorted")(
        hooks.context,
        seat,
        &target.pos_x,
        weapon->area_of_effect,
        0,
        mark,
        sorted,
        k_dropped_unit_limit
    );
    if (sorted_count > k_dropped_unit_limit) {
        end_named("nearby_units");
    }
    const bool wide = weapon->area_of_effect >= k_area_large;
    if (wide && sorted_count <= 2) {
        return slot_index == 2 && chosen == 2 ? WeaponAttempt::done : WeaponAttempt::next;
    }
    const int32_t third_count = need(hooks.gather_third, "gather_third")(
        hooks.context,
        seat,
        &target.pos_x,
        weapon->area_of_effect,
        0,
        mark,
        third,
        k_dropped_unit_limit
    );
    if (third_count > k_dropped_unit_limit) {
        end_named("nearby_units");
    }
    const int32_t factor = wide ? k_third_wide : k_third_narrow;
    if (third_count * factor < sorted_count || hurt) {
        chosen = slot_index;
    }
    if (slot_index == 2 && chosen != 2) {
        return WeaponAttempt::next;
    }
    return WeaponAttempt::done;
}

void switch_chosen(
    KingdomsUnit& unit,
    const KingdomsUnit& target,
    int32_t chosen,
    int32_t selected,
    const BuildQueueHooks& hooks
) {
    if (chosen == selected) {
        return;
    }
    if ((unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT) != 0) {
        need(hooks.switch_weapon, "switch_weapon")(hooks.context, unit, chosen);
        return;
    }
    const KingdomsWeapon* chosen_weapon =
        need(hooks.slot_weapon, "slot_weapon")(hooks.context, unit, chosen);
    if (chosen_weapon == nullptr) {
        not_implemented("slot_weapon");
    }
    const bool wide = need(hooks.behavior_byte, "behavior_byte")(
                          hooks.context, *chosen_weapon, k_query_capture
                      ) != 0 ||
                      chosen_weapon->area_of_effect >= k_area_large;
    if (wide) {
        need(hooks.switch_weapon, "switch_weapon")(hooks.context, unit, chosen);
        return;
    }
    const KingdomsWeapon* current = need(hooks.slot_weapon, "slot_weapon")(hooks.context, unit, 0);
    if (current == nullptr) {
        not_implemented("slot_weapon");
    }
    if (static_cast<int32_t>(current->damage_default) < target.health / 2) {
        need(hooks.switch_weapon, "switch_weapon")(hooks.context, unit, chosen);
    }
}

void clear_lost_target(
    KingdomsUnit& unit, int32_t selected, uint32_t& random_state, const BuildQueueHooks& hooks
) {
    if ((unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT) == 0) {
        return;
    }
    const KingdomsWeapon* weapon =
        need(hooks.slot_weapon, "slot_weapon")(hooks.context, unit, selected);
    if (weapon == nullptr) {
        not_implemented("slot_weapon");
    }
    const auto flagged = [&](int32_t query) {
        return need(hooks.behavior_byte, "behavior_byte")(hooks.context, *weapon, query) != 0;
    };
    bool special =
        flagged(k_query_stone) || flagged(k_query_freeze) || flagged(k_query_capture) ||
        (weapon->flags & OA_KINGDOMS_WEAPON_DAMAGE_MASK) == OA_KINGDOMS_WEAPON_DAMAGE_PARALYZER ||
        weapon->area_of_effect >= k_area_large;
    if (!special) {
        const float factor = need(hooks.mana_cost, "mana_cost")(hooks.context, *weapon, unit);
        const double limit = static_cast<double>(unit.mana_max) * k_mana_tenth;
        special = static_cast<double>(factor) > limit;
    }
    if (special && draw(random_state, k_clear_bound) == 0) {
        need(hooks.switch_weapon, "switch_weapon")(hooks.context, unit, 0);
    }
}

void aim_finished_weapons(
    OrderRoster& roster, KingdomsUnit& unit, uint8_t allow_command, const BuildQueueHooks& hooks
) {
    if ((unit.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) != k_fire_order_middle ||
        (unit.activity & k_activity_busy) != 0) {
        return;
    }
    const KingdomsUnitDef& definition = definition_of(unit, hooks);
    const bool filter_slots =
        (definition.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0 &&
        (unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT) < OA_KINGDOMS_UNIT_WEAPON_SELECT;
    const int32_t selected = static_cast<int32_t>(unit.flags >> 30);
    for (int32_t index = 0; index < k_weapon_slots; ++index) {
        if (static_cast<std::size_t>(index) >= std::size(unit.weapons)) {
            not_implemented("slot_weapon");
        }
        const KingdomsWeapon* weapon =
            need(hooks.slot_weapon, "slot_weapon")(hooks.context, unit, index);
        if (weapon == nullptr || (unit.weapons[index].flags & OA_KINGDOMS_SLOT_ATTACHED) == 0 ||
            (weapon->flags & OA_KINGDOMS_WEAPON_DROPPED) != 0) {
            continue;
        }
        if (allow_command == 0 && (weapon->flags & OA_KINGDOMS_WEAPON_COMMAND_FIRE) != 0) {
            continue;
        }
        if (filter_slots && index != selected) {
            continue;
        }
        KingdomsUnit* target =
            need(hooks.current_target, "current_target")(hooks.context, unit, index);
        bool aim = target == nullptr || !live_unit(*target);
        if (!aim) {
            KingdomsPlayer* owner = need(hooks.unit_owner, "unit_owner")(hooks.context, *target);
            if (owner == nullptr) {
                not_implemented("unit_owner");
            }
            if (roster.player == nullptr || owner->index >= OA_KINGDOMS_PLAYER_RECORD_COUNT) {
                not_implemented("unit_owner");
            }
            const bool allied = roster.player->allied[owner->index] != 0;
            const bool hold =
                need(hooks.behavior_byte, "behavior_byte")(hooks.context, *weapon, k_query_hold) !=
                0;
            const uint32_t klass = target->flags & k_class_mask;
            const bool bad = need(hooks.bad_target, "bad_target")(
                hooks.context, definition_of(*target, hooks), index, target->type_index
            );
            const bool paralyzer = (weapon->flags & OA_KINGDOMS_WEAPON_DAMAGE_MASK) ==
                                       OA_KINGDOMS_WEAPON_DAMAGE_PARALYZER &&
                                   (target->activity & k_activity_paralyzed) != 0;
            aim = allied || (target->activity & k_activity_reject) != 0 || klass == 0 ||
                  (hold && klass != 1) || bad || paralyzer;
        }
        if (aim) {
            sim_aim_builder_weapon(unit, index, hooks);
        }
    }
}

void retarget_one(
    OrderRoster& roster,
    KingdomsGame& game,
    KingdomsUnit& unit,
    uint32_t argument,
    const ActivateReadiness& readiness,
    uint32_t& random_state,
    const BuildQueueHooks& hooks
) {
    const KingdomsUnitDef& definition = definition_of(unit, hooks);
    if ((definition.capability_flags & OA_KINGDOMS_CAP_GATE) != 0) {
        const ActivateGate gate{roster.player, roster.gate_fallback};
        if (sim_activate_gate(gate, readiness) != 0) {
            if (hooks.squads == nullptr) {
                not_implemented("builder_squads");
            }
            sim_activate_around_unit(game, unit, *hooks.squads);
        }
    }
    if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) == 0) {
        return;
    }
    const bool skip_score =
        (definition.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) == 0 ||
        (unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT) >= OA_KINGDOMS_UNIT_WEAPON_SELECT;
    bool score = !skip_score;
    if (score) {
        KingdomsPlayer* owner = need(hooks.unit_owner, "unit_owner")(hooks.context, unit);
        if (owner == nullptr) {
            not_implemented("unit_owner");
        }
        score = owner->occupied != 0 && owner->status == 2;
    }
    if (score) {
        const int32_t selected = static_cast<int32_t>(unit.flags >> 30);
        KingdomsUnit* target =
            need(hooks.current_target, "current_target")(hooks.context, unit, selected);
        if (target == nullptr || !live_unit(*target)) {
            clear_lost_target(unit, selected, random_state, hooks);
        } else {
            bool hurt = false;
            if ((definition.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0) {
                hurt = widened_health(unit.health) < definition.max_damage / 3u;
            }
            int32_t chosen = 0;
            const uint8_t mark = static_cast<uint8_t>(argument >> 24);
            if (consider_weapon(unit, *target, 2, hurt, unit.seat_byte, mark, chosen, hooks) ==
                WeaponAttempt::next) {
                consider_weapon(unit, *target, 1, hurt, unit.seat_byte, mark, chosen, hooks);
            }
            switch_chosen(unit, *target, chosen, selected, hooks);
        }
    }
    aim_finished_weapons(roster, unit, static_cast<uint8_t>(argument), hooks);
}

void issue_holding(
    SquadBuildOrder& order,
    KingdomsUnit& remembered,
    bool changed,
    bool state_two,
    uint32_t& random_state,
    const BuildQueueHooks& hooks
) {
    bool holding = false;
    bool near = false;
    const int32_t count = squad_count(order.squad);
    if (state_two && !changed) {
        for (int32_t index = 0; index < count; ++index) {
            KingdomsUnit* unit = order.squad->units.units[index];
            if (unit == nullptr) {
                not_implemented("order_units");
            }
            const uint8_t script =
                choose_script_byte(hooks, k_build_command, *unit, &remembered.pos_x);
            if (script == 0 || unit->node_list == 0) {
                continue;
            }
            const OrderNode* node = need(hooks.order_node, "order_node")(hooks.context, *unit);
            if (node == nullptr || node->script != script) {
                continue;
            }
            holding = true;
            if ((node->flags & k_node_holding) == 0) {
                continue;
            }
            const int32_t dx = node->plan_x - remembered.pos_x;
            const int32_t dz = node->plan_z - remembered.pos_z;
            if (plan_is_close(dx, dz)) {
                near = true;
                break;
            }
        }
    }
    for (int32_t index = 0; index < count; ++index) {
        KingdomsUnit* unit = order.squad->units.units[index];
        if (unit == nullptr) {
            not_implemented("order_units");
        }
        const uint8_t script = choose_script_byte(hooks, k_build_command, *unit, &remembered.pos_x);
        if (script == 0) {
            continue;
        }
        bool issue = false;
        if (!state_two) {
            const OrderNode* node = nullptr;
            if (unit->node_list != 0) {
                node = need(hooks.order_node, "order_node")(hooks.context, *unit);
            }
            if (changed || node == nullptr || (node->flags & k_node_loose) != 0) {
                issue = true;
            } else if (node->script == script && draw(random_state, k_near_bound) == 0) {
                issue = true;
            }
        } else if (changed || !holding) {
            issue = true;
        } else if (unit->node_list == 0) {
            issue = true;
        } else {
            const OrderNode* node = need(hooks.order_node, "order_node")(hooks.context, *unit);
            if (node == nullptr) {
                issue = true;
            } else {
                if ((node->flags & k_node_loose) != 0 && draw(random_state, k_loose_bound) == 0) {
                    issue = true;
                }
                if (!issue && node->script == script &&
                    (!near || draw(random_state, k_near_bound) == 0)) {
                    issue = true;
                }
            }
        }
        if (issue) {
            issue_at(hooks, script, *unit, &remembered.pos_x, 0, -1);
        }
    }
}

} // namespace

int32_t sim_first_empty_high_slot(const OrderRoster& roster) noexcept {
    for (int32_t slot = k_high_slot_first; slot <= k_high_slot_last; ++slot) {
        if (slot < 0 || slot >= k_order_slot_count) {
            not_implemented("squad_slot");
        }
        if (squad_empty(roster.slots[slot])) {
            return slot;
        }
    }
    return 0;
}

int32_t sim_strike_builder_slot(
    BuildQueueHelper& helper, const int32_t point[3], const BuildQueueHooks& hooks
) {
    return builder_slot(helper, point, hooks);
}

int32_t sim_vtol_builder_slot(
    BuildQueueHelper& helper, const int32_t point[3], const BuildQueueHooks& hooks
) {
    return builder_slot(helper, point, hooks);
}

BuildQueueHelper& sim_make_strike_squad(
    BuildQueueHelper& helper,
    SquadGroup& group,
    Squad& squad,
    OrderRoster& roster,
    SquadBuildOrder& order,
    int32_t slot,
    int32_t stored,
    const BuildQueueHooks& hooks
) {
    bind_helper(helper, group, squad, roster, order, SquadKind::strike);
    order.state = 0;
    order.command = k_strike_command;
    order.progress = 0;
    order.stored = stored;
    order.slot = slot;
    need(hooks.remember_build_unit, "remember_build_unit")(hooks.context, helper, nullptr);
    return helper;
}

BuildQueueHelper& sim_make_backup_squad(
    BuildQueueHelper& helper,
    SquadGroup& group,
    Squad& squad,
    OrderRoster& roster,
    SquadBuildOrder& order,
    int32_t slot
) {
    bind_helper(helper, group, squad, roster, order, SquadKind::backup);
    order.slot = slot;
    return helper;
}

BuildQueueHelper& sim_make_vtol_squad(
    BuildQueueHelper& helper,
    SquadGroup& group,
    Squad& squad,
    OrderRoster& roster,
    SquadBuildOrder& order
) {
    bind_helper(helper, group, squad, roster, order, SquadKind::vtol);
    return helper;
}

void sim_tick_backup_squad(
    BuildQueueHelper& helper, const KingdomsGame& game, const BuildQueueHooks& hooks
) {
    helper.next_tick = static_cast<int32_t>(game.sim_tick + k_backup_margin);
    if (helper.order == nullptr || helper.roster == nullptr) {
        not_implemented("order_units");
    }
    SquadBuildOrder& order = *helper.order;
    if (squad_empty(order.squad)) {
        return;
    }
    if (order.slot < 0 || order.slot >= k_order_slot_count) {
        not_implemented("order_slot");
    }
    Squad* slot = helper.roster->slots[order.slot];
    if (slot == nullptr) {
        not_implemented("squad_slot");
    }
    if (squad_empty(slot)) {
        return;
    }
    int32_t point[3]{};
    if (need(hooks.slot_anchor, "slot_anchor")(hooks.context, *slot, point) == 0) {
        return;
    }
    if (order.issuer == nullptr) {
        not_implemented("issue_matching");
    }
    need(hooks.issue_matching, "issue_matching")(
        hooks.context, *order.issuer, order.issuer_word, k_build_command, 0, 0, point, 0, -1
    );
}

void sim_tick_vtol_squad(
    BuildQueueHelper& helper,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuildQueueHooks& hooks
) {
    const int32_t span = draw(random_state, k_vtol_span);
    helper.next_tick =
        static_cast<int32_t>(game.sim_tick + static_cast<uint32_t>(span) + k_tick_margin);
    if (helper.order == nullptr || helper.roster == nullptr) {
        not_implemented("order_units");
    }
    SquadBuildOrder& order = *helper.order;
    OrderRoster& roster = *helper.roster;
    if (squad_empty(order.squad)) {
        set_changed(hooks, roster, order, 0);
        return;
    }
    int32_t point[3]{};
    if (need(hooks.helper_anchor, "helper_anchor")(hooks.context, helper, point) == 0) {
        return;
    }
    const int32_t slot_index = sim_vtol_builder_slot(helper, point, hooks);
    bool busy = false;
    KingdomsUnit* hurt[k_dropped_unit_limit];
    int32_t hurt_count = 0;
    const int32_t count = squad_count(order.squad);
    for (int32_t index = 0; index < count; ++index) {
        KingdomsUnit* unit = order.squad->units.units[index];
        if (unit == nullptr) {
            not_implemented("order_units");
        }
        const int32_t divisor = draw(random_state, k_health_draw) + k_health_add;
        if (too_hurt(*unit, divisor, hooks)) {
            append_dropped(hurt, hurt_count, unit);
            continue;
        }
        if (unit->node_list == 0) {
            continue;
        }
        const OrderNode* node = need(hooks.order_node, "order_node")(hooks.context, *unit);
        if (node != nullptr && (node->flags & k_node_building) == 0) {
            busy = true;
        }
    }
    if (hurt_count != 0) {
        issue_dropped(helper, slot_index, hurt, hurt_count, hooks);
    }
    if (squad_empty(order.squad)) {
        set_changed(hooks, roster, order, 0);
        return;
    }
    set_changed(hooks, roster, order, 1);
    if (busy && draw(random_state, k_vtol_span) != 0) {
        return;
    }
    int32_t map_point[3]{};
    if (draw(random_state, k_edge_coin) == 0) {
        map_point[0] = shift_world(draw(random_state, static_cast<uint32_t>(game.map_pixels_x)));
        map_point[2] = shift_world(draw(random_state, static_cast<uint32_t>(game.map_pixels_y)));
    } else if (draw(random_state, k_edge_coin) == 0) {
        map_point[0] = shift_world(draw(random_state, static_cast<uint32_t>(game.map_pixels_x)));
        if (draw(random_state, k_edge_coin) == 0) {
            map_point[2] = edge_coord(game.map_pixels_y);
        }
    } else {
        if (draw(random_state, k_edge_coin) == 0) {
            map_point[0] = edge_coord(game.map_pixels_x);
        }
        map_point[2] = shift_world(draw(random_state, static_cast<uint32_t>(game.map_pixels_y)));
    }
    if (order.issuer == nullptr) {
        not_implemented("issue_matching");
    }
    need(hooks.issue_matching, "issue_matching")(
        hooks.context, *order.issuer, order.issuer_word, k_vtol_command, 0, 0, map_point, 0, 0
    );
}

void sim_aim_builder_weapon(
    KingdomsUnit& unit, int32_t weapon_index, const BuildQueueHooks& hooks
) {
    if ((unit.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) != k_fire_order_middle) {
        return;
    }
    KingdomsUnit* target =
        need(hooks.pick_nearby, "pick_nearby")(hooks.context, unit, weapon_index);
    if (target != nullptr) {
        need(hooks.store_target, "store_target")(hooks.context, unit, *target, weapon_index);
    } else {
        need(hooks.clear_target, "clear_target")(hooks.context, unit, weapon_index);
    }
}

void sim_assign_opening_squads(
    OrderRoster& roster,
    KingdomsGame& game,
    UnitRange window,
    int32_t mission_kind,
    uint32_t formation_ready_tick,
    const BuildQueueHooks& hooks
) {
    OpeningWalk walk{&roster, &hooks, mission_kind};
    if (roster.opening_done == 0) {
        roster.opening_done = 1;
        if (game.sim_tick <= k_opening_tick) {
            each_unit(window, claim_commander, &walk);
            if (mission_kind == 1) {
                each_unit(window, assign_yard, &walk);
                each_unit(window, assign_builder, &walk);
                bool occupied = false;
                for (int32_t slot = k_opening_slot_first; slot <= k_opening_slot_last; ++slot) {
                    if (slot < 0 || slot >= k_order_slot_count) {
                        not_implemented("squad_slot");
                    }
                    if (roster.slots[slot] == nullptr) {
                        not_implemented("squad_slot");
                    }
                    if (!squad_empty(roster.slots[slot])) {
                        occupied = true;
                        break;
                    }
                }
                if (!occupied) {
                    each_unit(window, dump_live, &walk);
                }
            }
        }
    }
    if (formation_ready_tick != 0 && game.sim_tick >= formation_ready_tick) {
        each_unit(window, form_ready, &walk);
    }
    each_unit(window, assign_pad, &walk);
}

uintptr_t sim_retarget_finished_units(
    OrderRoster& roster,
    KingdomsGame& game,
    UnitRange window,
    int32_t units_per_player,
    uint32_t argument,
    const ActivateReadiness& readiness,
    uint32_t& random_state,
    const BuildQueueHooks& hooks
) {
    if (units_per_player / k_quota_divisor < 0) {
        return 1;
    }
    const int32_t quota = units_per_player / k_quota_divisor;
    if (window.begin == nullptr || window.end == nullptr) {
        not_implemented("order_units");
    }
    KingdomsUnit* const saved = roster.cursor;
    int32_t counter = 0;
    for (;;) {
        if (roster.cursor == nullptr) {
            not_implemented("order_units");
        }
        KingdomsUnit* next = roster.cursor == window.end ? window.begin : roster.cursor + 1;
        roster.cursor = next;
        if (next == saved) {
            return reinterpret_cast<uintptr_t>(saved);
        }
        const bool finished = live_unit(*next) && next->build_remaining == 0.0;
        if (!finished) {
            --counter;
        } else {
            retarget_one(roster, game, *next, argument, readiness, random_state, hooks);
        }
        ++counter;
        if (counter > quota) {
            return static_cast<uintptr_t>(static_cast<uint32_t>(units_per_player) * k_quota_magic);
        }
    }
}

void sim_tick_build_queue(
    BuildQueueHelper& helper,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuildQueueHooks& hooks
) {
    if (hooks.squads == nullptr) {
        not_implemented("builder_squads");
    }
    if (helper.order == nullptr || helper.roster == nullptr) {
        not_implemented("order_units");
    }
    SquadBuildOrder& order = *helper.order;
    OrderRoster& roster = *helper.roster;
    const int32_t span = draw(random_state, k_strike_span);
    helper.next_tick =
        static_cast<int32_t>(game.sim_tick + static_cast<uint32_t>(span) + k_tick_margin);
    sim_walk_builder_orders(helper.base, order.slot, order.stored, *hooks.squads);
    if (squad_empty(order.squad)) {
        order.state = 0;
        set_changed(hooks, roster, order, 0);
        return;
    }
    int32_t point[3]{};
    if (need(hooks.helper_anchor, "helper_anchor")(hooks.context, helper, point) == 0) {
        return;
    }
    const int32_t builder = sim_strike_builder_slot(helper, point, hooks);
    const int32_t paired =
        need(hooks.paired_squad_count, "paired_squad_count")(hooks.context, helper);
    if (paired <= order.progress) {
        if (order.squad != nullptr) {
            drain_onto(*order.squad, builder, hooks);
        }
        if (order.slot < 0 || order.slot >= k_order_slot_count) {
            not_implemented("order_slot");
        }
        Squad* tied = roster.slots[order.slot];
        if (tied == nullptr) {
            not_implemented("squad_slot");
        }
        drain_onto(*tied, builder, hooks);
        order.state = 0;
        set_changed(hooks, roster, order, 0);
        return;
    }

    bool retarget = order.state == 0;
    if (!retarget) {
        KingdomsUnit* remembered =
            need(hooks.remembered_build_unit, "remembered_build_unit")(hooks.context, helper);
        if (remembered == nullptr) {
            retarget = true;
        } else {
            remembered =
                need(hooks.remembered_build_unit, "remembered_build_unit")(hooks.context, helper);
            if (remembered == nullptr) {
                not_implemented("order_units");
            }
            if (!live_unit(*remembered) || draw(random_state, k_retarget_bound) == 0) {
                retarget = true;
            }
        }
    }
    bool changed = false;
    if (retarget) {
        KingdomsUnit* const old =
            need(hooks.remembered_build_unit, "remembered_build_unit")(hooks.context, helper);
        const int32_t count = squad_count(order.squad);
        if (count <= 0 || order.squad->units.units == nullptr) {
            not_implemented("order_units");
        }
        const int32_t index = draw(random_state, static_cast<uint32_t>(count));
        KingdomsUnit* picked = order.squad->units.units[index];
        if (picked == nullptr) {
            not_implemented("order_units");
        }
        if (roster.player == nullptr) {
            not_implemented("unit_owner");
        }
        KingdomsUnit* placed = sim_jitter_near_unit(
            game, *roster.player, point[0], point[1], point[2], *picked, random_state, *hooks.squads
        );
        need(hooks.remember_build_unit, "remember_build_unit")(hooks.context, helper, placed);
        KingdomsUnit* now =
            need(hooks.remembered_build_unit, "remembered_build_unit")(hooks.context, helper);
        if (now != nullptr && now != old) {
            changed = true;
        } else if (now == nullptr) {
            const int32_t idle = draw(random_state, k_idle_span);
            helper.next_tick =
                static_cast<int32_t>(game.sim_tick + static_cast<uint32_t>(idle) + k_backup_margin);
        }
    }

    KingdomsUnit* remembered =
        need(hooks.remembered_build_unit, "remembered_build_unit")(hooks.context, helper);
    if (remembered != nullptr) {
        KingdomsUnit* dropped[k_dropped_unit_limit];
        int32_t dropped_count = 0;
        const int32_t count = squad_count(order.squad);
        for (int32_t index = 0; index < count; ++index) {
            KingdomsUnit* unit = order.squad->units.units[index];
            if (unit == nullptr) {
                not_implemented("order_units");
            }
            if ((unit->flags & OA_KINGDOMS_UNIT_ARMED) == 0 || unit->motion == 0) {
                append_dropped(dropped, dropped_count, unit);
                continue;
            }
            const int32_t divisor = draw(random_state, k_health_draw) + k_health_add;
            if (too_hurt(*unit, divisor, hooks)) {
                append_dropped(dropped, dropped_count, unit);
                continue;
            }
            if (need(hooks.motion_gate, "motion_gate")(hooks.context, *unit) == 0) {
                continue;
            }
            if (!changed && draw(random_state, k_probe_bound) != 0) {
                continue;
            }
            const KingdomsWeapon* weapon =
                need(hooks.slot_weapon, "slot_weapon")(hooks.context, *unit, 0);
            if (weapon == nullptr) {
                not_implemented("slot_weapon");
            }
            int32_t cells = weapon->range / k_cell_span;
            if (cells < k_min_cells) {
                cells = k_min_cells;
            }
            const auto side = static_cast<int16_t>(cells);
            const int32_t pair = pack_words(side, side);
            if (game.phase_timer.phase_marks != 0) {
                need(hooks.phase_sample, "phase_sample")(hooks.context, game, k_mark_before);
            }
            const uint8_t placed = need(hooks.probe_placement, "probe_placement")(
                hooks.context,
                *unit,
                pack_words(unit->cell[0], unit->cell[1]),
                pack_words(unit->footprint_x, unit->footprint_z),
                pack_words(remembered->cell[0], remembered->cell[1]),
                pair,
                1,
                0
            );
            if (placed == 0) {
                append_dropped(dropped, dropped_count, unit);
                continue;
            }
            if (game.phase_timer.phase_marks != 0) {
                need(hooks.phase_sample, "phase_sample")(hooks.context, game, k_mark_after);
            }
        }
        if (dropped_count != 0) {
            issue_dropped(helper, builder, dropped, dropped_count, hooks);
        }
        if (squad_empty(order.squad)) {
            order.state = 0;
            set_changed(hooks, roster, order, 0);
            return;
        }
        remembered =
            need(hooks.remembered_build_unit, "remembered_build_unit")(hooks.context, helper);
    }
    if (remembered == nullptr) {
        order.state = 0;
        set_changed(hooks, roster, order, 0);
        return;
    }

    int32_t radius = k_spread_start;
    bool hold = false;
    const int32_t count = squad_count(order.squad);
    for (int32_t index = 0; index < count; ++index) {
        KingdomsUnit* unit = order.squad->units.units[index];
        if (unit == nullptr) {
            not_implemented("order_units");
        }
        if ((unit->flags & OA_KINGDOMS_UNIT_ARMED) != 0) {
            const KingdomsUnitDef& definition = definition_of(*unit, hooks);
            const KingdomsWeapon* weapon =
                need(hooks.slot_weapon, "slot_weapon")(hooks.context, *unit, 0);
            if (weapon == nullptr) {
                not_implemented("slot_weapon");
            }
            const int32_t sight = definition.sight_distance;
            const int32_t reach = weapon->range;
            const int32_t best = sight > reach ? sight : reach;
            if (best > radius) {
                radius = best;
            }
        }
        if (unit->node_list == 0) {
            continue;
        }
        const uint8_t first = need(hooks.order_stage, "order_stage")(hooks.context, *unit);
        if (first == 1) {
            hold = true;
            break;
        }
        const uint8_t second = need(hooks.order_stage, "order_stage")(hooks.context, *unit);
        if (second == 2) {
            hold = true;
            break;
        }
    }
    if (!hold) {
        const int32_t spread =
            static_cast<int32_t>(
                static_cast<uint32_t>(radius) * static_cast<uint32_t>(k_spread_num)
            ) /
            k_spread_den;
        const uint8_t occupied =
            need(hooks.point_occupied, "point_occupied")(hooks.context, roster.seat, point, spread);
        hold = occupied != 0;
    }
    order.state = hold ? 1 : 2;
    issue_holding(order, *remembered, changed, !hold, random_state, hooks);
    set_changed(hooks, roster, order, order.state == 2 ? 1 : 0);
}

} // namespace oa::kingdoms::sim::orders

static_assert(oa::kingdoms::sim::orders::build_queue_not_implemented.empty());
static_assert(
    offsetof(oa::kingdoms::KingdomsUnit, pos_z) == offsetof(oa::kingdoms::KingdomsUnit, pos_x) + 8
);
