// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Builder squads, the gate that starts them, and the reaction to a nearby unit.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::orders {
namespace {

/// Held unit. The unit record does not name this flag yet.
constexpr uint32_t k_unit_held = 0x1000u;

/// Low two flag bits. A value of 1 is a mobile unit the searches keep.
constexpr uint32_t k_unit_class_mask = 0x3u;

/// Flag bit the ready-builder count and the transport test require.
constexpr uint32_t k_unit_bit_0x20 = 0x20u;

/// Flag bits 2 and 3. A repair candidate must have both clear.
constexpr uint32_t k_unit_bits_0xc = 0xcu;

/// Flag bit the nearby search rejects.
constexpr uint32_t k_unit_bit_0x2000 = 0x2000u;

/// Middle value of the two-bit fire order. The mask is OA_KINGDOMS_UNIT_FIRE_ORDER.
constexpr uint32_t k_fire_order_middle = 0x00080000u;

/// Activity bit set while the unit is already active.
constexpr uint8_t k_activity_active = 0x1u;

/// Activity bit the nearby search rejects.
constexpr uint8_t k_activity_search = 0x4u;

/// Activity bit that blocks the engage path.
constexpr uint8_t k_activity_engaged = 0x8u;

/// Yard mark on a map cell.
constexpr uint8_t k_cell_yard = 0x20u;

/// Notify code sent before the rest of the reaction.
constexpr int32_t k_notify_nearby = 0x10;

/// Draws a commander takes when its seat status is 2.
constexpr uint32_t k_react_bound = 300u;

/// Added to those three draws and the simulation tick.
constexpr int32_t k_react_margin = 0x1e;

/// Order-node bit that clears a script.
constexpr uint32_t k_node_clear = 0x8u;

/// Order-node bit that lets the engage path run.
constexpr uint32_t k_node_engage = 0x10000u;

/// Activity byte that lets the engage path run.
constexpr uint8_t k_activity_ready = 7u;

/// Credit byte that skips a repair candidate and that allows local sound.
constexpr uint8_t k_credit_repair = 7u;
constexpr uint8_t k_credit_sound = 1u;

/// Local-flag bit that skips sound.
constexpr uint32_t k_local_quiet = 0x80u;

/// Weapon-behavior queries.
constexpr int32_t k_query_hold = 0x14;
constexpr int32_t k_query_stone = 0x1c;
constexpr int32_t k_query_freeze = 0x20;
constexpr int32_t k_query_capture = 0x24;

/// Phase marks around a placement.
constexpr int32_t k_mark_before = 0x21;
constexpr int32_t k_mark_after = 0x22;

/// Draws used while scoring a nearby unit.
constexpr uint32_t k_draw_interest = 10u;
constexpr uint32_t k_draw_yard = 5u;
constexpr uint32_t k_draw_build = 3u;
constexpr uint32_t k_draw_armed = 3u;

/// Seat unit-limit floor, and the cap on the scaled draw bound.
constexpr uint32_t k_limit_floor = 0x14u;
constexpr uint32_t k_limit_cap = 0x15u;

/// Script names issued around a unit.
constexpr const char* k_script_activate = "Activate";
constexpr const char* k_script_deactivate = "Deactivate";

/// Arguments of that issue, after the script id and the unit.
constexpr int32_t k_issue_one = 1;
constexpr int32_t k_issue_zero = 0;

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

[[nodiscard]] int32_t high_half(int32_t packed) noexcept {
    return static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(packed) >> 16));
}

[[nodiscard]] int32_t toward_zero(int32_t value, int32_t shift, int32_t mask) noexcept {
    const int32_t adjust = (value >> 31) & mask;
    return (value + adjust) >> shift;
}

[[nodiscard]] int32_t high_square(int32_t value) noexcept {
    const auto product = static_cast<int64_t>(value) * static_cast<int64_t>(value);
    return static_cast<int32_t>(static_cast<uint64_t>(product) >> 32);
}

[[nodiscard]] int32_t wrap_mul(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) * static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t squared_delta(int32_t dx, int32_t dz) noexcept {
    return static_cast<int32_t>(
        static_cast<uint32_t>(wrap_mul(dx, dx)) + static_cast<uint32_t>(wrap_mul(dz, dz))
    );
}

[[nodiscard]] int32_t roster_count(const SquadRoster& roster) noexcept {
    if (roster.units == nullptr || roster.count <= 0) {
        return 0;
    }
    return roster.count;
}

[[nodiscard]] bool category_rejected(uint32_t word, uint16_t category) noexcept {
    if ((category >> 5) != 0) {
        return false;
    }
    return (word & (1u << (category & 31u))) != 0;
}

[[nodiscard]] uint32_t bad_word(const KingdomsUnitDef& definition, uint32_t slot) noexcept {
    if (slot == 0) {
        return definition.bad_target_primary;
    }
    if (slot == 1) {
        return definition.bad_target_secondary;
    }
    if (slot == 2) {
        return definition.bad_target_special;
    }
    return 0;
}

[[nodiscard]] const KingdomsUnitDef&
definition_of(const KingdomsUnit& unit, const BuilderSquadHooks& hooks) {
    const KingdomsUnitDef* definition =
        need(hooks.unit_definition, "unit_definition")(hooks.context, unit);
    if (definition == nullptr) {
        not_implemented("unit_definition");
    }
    return *definition;
}

[[nodiscard]] KingdomsPlayer& owner_of(const KingdomsUnit& unit, const BuilderSquadHooks& hooks) {
    KingdomsPlayer* owner = need(hooks.unit_owner, "unit_owner")(hooks.context, unit);
    if (owner == nullptr) {
        not_implemented("unit_owner");
    }
    return *owner;
}

[[nodiscard]] int32_t draw(uint32_t& random_state, uint32_t bound) noexcept {
    return static_cast<int32_t>(oa::base::game_math::random_bounded(random_state, bound));
}

[[nodiscard]] bool
matches_class(const KingdomsUnit& unit, int32_t category, const BuilderSquadHooks& hooks) {
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (unit.flags & k_unit_held) != 0) {
        return false;
    }
    const bool structure = (unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0;
    const bool armed = (unit.flags & OA_KINGDOMS_UNIT_ARMED) != 0;
    if (category == 0) {
        return true;
    }
    if (category == 1) {
        return structure;
    }
    if (category < 2 || category > 7) {
        return false;
    }
    const KingdomsUnitDef& definition = definition_of(unit, hooks);
    const bool builds = definition.build_list_a != 0;
    const bool commander = (definition.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0;
    const bool flyer = (definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    if (category == 2) {
        return !structure && builds && !commander && unit.motion != 0;
    }
    if (category == 3) {
        if (structure || !builds || commander || unit.motion == 0) {
            return false;
        }
        if (unit.node_list == 0) {
            return true;
        }
        return (need(hooks.node_marks, "node_marks")(hooks.context, unit) & k_node_clear) == 0;
    }
    if (category == 4) {
        return !structure && !builds && !flyer && armed;
    }
    if (category == 5) {
        return !structure && !builds && armed && flyer;
    }
    if (category == 6) {
        return !structure && !builds && armed && unit.motion != 0 &&
               (definition.trait_flags & OA_KINGDOMS_TRAIT_FLOATER) != 0 &&
               definition.min_water_depth > 0;
    }
    return !builds;
}

void append_target(RepairTargetList& list, KingdomsUnit& unit) {
    if (list.units == nullptr || list.count < 0 || list.capacity < 0 ||
        list.count >= list.capacity || list.count >= k_repair_target_limit) {
        end_named("repair_targets");
    }
    list.units[list.count] = &unit;
    ++list.count;
}

[[nodiscard]] bool unit_in_array(const UnitRange& array, const KingdomsUnit* unit) noexcept {
    if (unit == nullptr || array.begin == nullptr || array.end == nullptr) {
        return false;
    }
    const auto address = reinterpret_cast<uintptr_t>(unit);
    const auto begin = reinterpret_cast<uintptr_t>(array.begin);
    const auto end = reinterpret_cast<uintptr_t>(array.end);
    return address >= begin && address <= end;
}

[[nodiscard]] KingdomsUnit* unit_by_index(const UnitRange& array, uint16_t index) noexcept {
    if (array.begin == nullptr || array.end == nullptr || index == 0) {
        return nullptr;
    }
    const auto begin = reinterpret_cast<uintptr_t>(array.begin);
    const auto end = reinterpret_cast<uintptr_t>(array.end);
    const auto address = begin + static_cast<uintptr_t>(index) * sizeof(KingdomsUnit);
    if (address < begin || address > end) {
        return nullptr;
    }
    return reinterpret_cast<KingdomsUnit*>(address);
}

[[nodiscard]] bool yard_on_footprint(const KingdomsUnit& unit, const BuilderSquadHooks& hooks) {
    const int32_t z0 = unit.cell[1];
    const int32_t z1 = z0 + unit.footprint_z - 1;
    const int32_t x0 = unit.cell[0];
    const int32_t x1 = x0 + unit.footprint_x - 1;
    for (int32_t z = z0; z <= z1; ++z) {
        for (int32_t x = x0; x <= x1; ++x) {
            const MapCell* cell = need(hooks.map_cell, "map_cell")(hooks.context, x, z);
            if (cell != nullptr && (cell->mark & k_cell_yard) != 0) {
                return true;
            }
        }
    }
    return false;
}

void issue_named(KingdomsUnit& unit, const char* name, const BuilderSquadHooks& hooks) {
    const uint8_t script = need(hooks.lookup_script, "lookup_script")(hooks.context, name);
    need(hooks.issue_order, "issue_order")(
        hooks.context,
        script,
        k_issue_one,
        k_issue_one,
        &unit,
        k_issue_zero,
        k_issue_zero,
        k_issue_zero,
        k_issue_zero,
        k_issue_one,
        k_issue_zero
    );
}

[[nodiscard]] bool queued_attack(
    KingdomsUnit& self,
    KingdomsUnit& other,
    const KingdomsUnitDef& definition,
    const BuilderSquadHooks& hooks
) {
    if (category_rejected(definition.no_target, other.type_index)) {
        return false;
    }
    const uint8_t selected = need(hooks.selected_weapon, "selected_weapon")(hooks.context, self);
    if (category_rejected(bad_word(definition, selected), other.type_index)) {
        return false;
    }
    const int32_t ranged = need(hooks.in_range, "in_range")(hooks.context, self, other, selected);
    if (ranged == 0) {
        if (self.motion == 0) {
            return false;
        }
        uint32_t leash = (static_cast<uint32_t>(definition.maneuver_leash) * 9u) / 10u;
        const uint8_t again = hooks.selected_weapon(hooks.context, self);
        const KingdomsWeapon* weapon =
            need(hooks.defined_weapon, "defined_weapon")(hooks.context, definition, again);
        if (weapon == nullptr) {
            not_implemented("defined_weapon");
        }
        if (need(hooks.weapon_query, "weapon_query")(hooks.context, *weapon, k_query_hold) == 0) {
            leash += static_cast<uint32_t>(weapon->range);
        }
        const int32_t reach = need(hooks.order_reach, "order_reach")(
            hooks.context,
            high_half(other.pos_x) - high_half(self.pos_x),
            high_half(other.pos_z) - high_half(self.pos_z)
        );
        if (reach >= static_cast<int32_t>(leash)) {
            return false;
        }
    }
    const uint8_t close = hooks.selected_weapon(hooks.context, self);
    const KingdomsWeapon* weapon =
        need(hooks.defined_weapon, "defined_weapon")(hooks.context, definition, close);
    if (weapon == nullptr) {
        return false;
    }
    const uint8_t stone =
        need(hooks.weapon_query, "weapon_query")(hooks.context, *weapon, k_query_stone);
    if (stone != 0 &&
        (definition_of(other, hooks).special_flags & OA_KINGDOMS_SPECIAL_CANT_STONE) != 0) {
        return false;
    }
    const uint8_t freeze = hooks.weapon_query(hooks.context, *weapon, k_query_freeze);
    if (freeze != 0 &&
        (definition_of(other, hooks).special_flags & OA_KINGDOMS_SPECIAL_CANT_FREEZE) != 0) {
        return false;
    }
    const uint8_t capture = hooks.weapon_query(hooks.context, *weapon, k_query_capture);
    const KingdomsUnitDef& other_def = definition_of(other, hooks);
    if (capture != 0 && (other_def.capability_flags & OA_KINGDOMS_CAP_CANT_CAPTURE) != 0) {
        return false;
    }
    if ((weapon->flags & OA_KINGDOMS_WEAPON_DAMAGE_MASK) == OA_KINGDOMS_WEAPON_DAMAGE_PARALYZER &&
        (other_def.trait_flags & OA_KINGDOMS_TRAIT_IMMUNE_PARALYZER) != 0) {
        return false;
    }
    const uint8_t hold = hooks.weapon_query(hooks.context, *weapon, k_query_hold);
    const uint32_t klass = other.flags & k_unit_class_mask;
    if (hold != 0 && klass != 1) {
        return false;
    }
    if ((weapon->flags & OA_KINGDOMS_WEAPON_TO_AIR) != 0 && klass != 2) {
        return false;
    }
    if ((weapon->flags & OA_KINGDOMS_WEAPON_NO_AIR) != 0 && klass == 2) {
        return false;
    }
    if (need(hooks.unit_worth, "unit_worth")(hooks.context, other) == 0) {
        return false;
    }
    int32_t flag = 0;
    if ((self.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) == k_fire_order_middle && self.node_list != 0 &&
        self.motion != 0) {
        if (need(hooks.activity_byte, "activity_byte")(hooks.context, self) == k_activity_ready) {
            flag = 1;
        }
    }
    return need(hooks.queue_order, "queue_order")(
               hooks.context, self, other, k_issue_zero, &self.pos_x, k_issue_one, flag
           ) != 0;
}

void retarget_slots(
    KingdomsUnit& self,
    KingdomsUnit& other,
    const KingdomsUnitDef& definition,
    const BuilderSquadHooks& hooks
) {
    if ((self.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) == 0) {
        return;
    }
    for (uint32_t slot = 0; slot < 3u; ++slot) {
        const KingdomsWeaponSlot& live = self.weapons[slot];
        if (live.weapon == 0 || (live.flags & OA_KINGDOMS_SLOT_ATTACHED) == 0) {
            continue;
        }
        if (need(hooks.bad_target, "bad_target")(hooks.context, self, other, slot) != 0) {
            continue;
        }
        const KingdomsWeapon* weapon =
            need(hooks.slot_weapon, "slot_weapon")(hooks.context, self, static_cast<int32_t>(slot));
        if (weapon == nullptr) {
            not_implemented("slot_weapon");
        }
        if (need(hooks.in_range, "in_range")(hooks.context, self, other, slot) == 0) {
            continue;
        }
        if ((weapon->flags & OA_KINGDOMS_WEAPON_COMMAND_FIRE) != 0) {
            continue;
        }
        const uint32_t selected = self.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT;
        const bool any_weapon = (definition.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) == 0 ||
                                0xbfffffffu < selected || (self.flags >> 30) == slot;
        if (!any_weapon) {
            continue;
        }
        KingdomsUnit* current =
            need(hooks.current_target, "current_target")(hooks.context, self, slot);
        if (current != nullptr && hooks.bad_target(hooks.context, self, *current, slot) == 0 &&
            hooks.in_range(hooks.context, self, *current, slot) != 0 &&
            !category_rejected(bad_word(definition, slot), current->type_index)) {
            continue;
        }
        need(hooks.set_target, "set_target")(hooks.context, self, other, slot);
    }
}

void play_reaction_sound(
    KingdomsGame& game,
    KingdomsUnit& self,
    const KingdomsUnitDef& definition,
    const BuilderSquadHooks& hooks
) {
    const uint32_t local = need(hooks.local_flags, "local_flags")(hooks.context, self);
    if ((local & k_local_quiet) != 0 || self.seat_byte != game.local_seat) {
        return;
    }
    if (self.credit_seat == self.seat_byte && unit_credit_state(self) != k_credit_sound) {
        return;
    }
    if ((definition.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0) {
        need(hooks.play_alarm, "play_alarm")(hooks.context, self);
        return;
    }
    if (need(hooks.sound_playing, "sound_playing")(hooks.context, self) == 0) {
        need(hooks.play_unit_sound, "play_unit_sound")(hooks.context, self);
    }
}

[[nodiscard]] int32_t score_unit(
    KingdomsGame& game,
    const KingdomsPlayer& seat,
    const KingdomsUnit& candidate,
    const KingdomsUnit& builder,
    int32_t origin_x,
    int32_t origin_z,
    uint32_t& random_state,
    const BuilderSquadHooks& hooks
) {
    const int32_t from_origin = need(hooks.order_reach, "order_reach")(
        hooks.context,
        high_half(origin_x) - high_half(candidate.pos_x),
        high_half(origin_z) - high_half(candidate.pos_z)
    );
    const int32_t from_builder = hooks.order_reach(
        hooks.context,
        high_half(builder.pos_x) - high_half(candidate.pos_x),
        high_half(builder.pos_z) - high_half(candidate.pos_z)
    );
    const int32_t origin_part = toward_zero(from_origin, 3, 7);
    const int32_t first = draw(random_state, static_cast<uint32_t>(origin_part));
    const int32_t second = draw(random_state, static_cast<uint32_t>(origin_part));
    const int32_t half = from_builder / 2;
    const int32_t third = draw(random_state, static_cast<uint32_t>(half));
    const int32_t fourth = draw(random_state, static_cast<uint32_t>(half));
    const int32_t near = toward_zero(first + second, 2, 3) + 1;
    const int32_t far = toward_zero(third + fourth, 2, 3) + 1;
    if (near == 0 || far == 0) {
        end_named("jitter_score");
    }
    int32_t score = static_cast<int32_t>(static_cast<int64_t>(0x7fffffff) / near) / far;
    const KingdomsPlayer* builder_seat =
        hooks.unit_owner == nullptr ? nullptr : hooks.unit_owner(hooks.context, builder);
    if (hooks.unit_owner == nullptr) {
        not_implemented("unit_owner");
    }
    if (need(hooks.hud_interest, "hud_interest")(hooks.context, builder_seat, candidate) == 0) {
        const int32_t left = draw(random_state, k_draw_interest);
        const int32_t right = draw(random_state, k_draw_interest);
        score /= left + 1 + right;
    }
    const KingdomsUnitDef& definition = definition_of(candidate, hooks);
    if ((definition.capability_flags & OA_KINGDOMS_CAP_YARD_SOLID) == 0) {
        const int32_t left = draw(random_state, k_draw_yard);
        const int32_t right = draw(random_state, k_draw_yard);
        score /= left + 1 + right;
    }
    const bool ready = (candidate.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
                       (candidate.flags & k_unit_held) == 0 && candidate.build_remaining == 0.0f;
    if (!ready) {
        score /= draw(random_state, k_draw_build) + 1;
    }
    if ((candidate.flags & OA_KINGDOMS_UNIT_ARMED) == 0) {
        score /= draw(random_state, k_draw_armed) + 1;
    }
    const uint32_t limit =
        seat.unit_limit < k_limit_floor ? k_limit_floor : static_cast<uint32_t>(seat.unit_limit);
    const uint32_t per = static_cast<uint32_t>(static_cast<uint16_t>(game.units_per_player));
    uint32_t bound = per / limit;
    if (bound >= k_limit_cap) {
        bound = k_limit_floor;
    }
    score /= draw(random_state, bound) + 1;
    return score;
}

void place_or_keep(
    KingdomsGame& game,
    KingdomsUnit*& best,
    int32_t& best_score,
    int32_t score,
    KingdomsUnit& candidate,
    KingdomsUnit& builder,
    const BuilderSquadHooks& hooks
) {
    if (best_score >= score) {
        return;
    }
    const KingdomsWeapon* weapon =
        need(hooks.slot_weapon, "slot_weapon")(hooks.context, builder, 0);
    if (weapon == nullptr) {
        not_implemented("slot_weapon");
    }
    int32_t range = toward_zero(weapon->range, 4, 15);
    if (range < 1) {
        range = 1;
    }
    if (game.phase_timer.phase_marks != 0) {
        need(hooks.phase_mark, "phase_mark")(hooks.context, game.phase_timer, k_mark_before);
    }
    const MotionView* motion = need(hooks.unit_motion, "unit_motion")(hooks.context, builder);
    if (motion == nullptr) {
        not_implemented("unit_motion");
    }
    int32_t water = 0;
    const KingdomsUnitDef& definition = definition_of(builder, hooks);
    if (builder.motion != 0 && (definition.trait_flags & OA_KINGDOMS_TRAIT_FLOATER) != 0 &&
        definition.min_water_depth > 0) {
        water = 1;
    }
    const int32_t packed_cell =
        static_cast<int32_t>(static_cast<uint16_t>(builder.cell[0])) |
        (static_cast<int32_t>(static_cast<uint16_t>(builder.cell[1])) << 16);
    const int32_t packed_foot =
        static_cast<int32_t>(static_cast<uint16_t>(builder.footprint_x)) |
        (static_cast<int32_t>(static_cast<uint16_t>(builder.footprint_z)) << 16);
    const int32_t target_cell =
        static_cast<int32_t>(static_cast<uint16_t>(candidate.cell[0])) |
        (static_cast<int32_t>(static_cast<uint16_t>(candidate.cell[1])) << 16);
    const int32_t range_pair = static_cast<int32_t>(static_cast<uint16_t>(range)) |
                               (static_cast<int32_t>(static_cast<uint16_t>(range)) << 16);
    const bool open =
        motion->gate == 0 ||
        need(hooks.probe_placement, "probe_placement")(
            hooks.context, packed_cell, packed_foot, target_cell, range_pair, k_issue_one, water
        ) != 0;
    if (open) {
        best = &candidate;
        best_score = score;
    }
    if (game.phase_timer.phase_marks != 0) {
        hooks.phase_mark(hooks.context, game.phase_timer, k_mark_after);
    }
}

void assign_unit(KingdomsUnit& unit, int32_t index, const BuilderSquadHooks& hooks) {
    need(hooks.assign_squad, "assign_squad")(hooks.context, unit, index);
}

} // namespace

void sim_collect_repair_target(
    RepairCollector& collector, KingdomsUnit& candidate, const BuilderSquadHooks& hooks
) {
    if (&candidate == collector.carrier) {
        return;
    }
    if ((candidate.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (candidate.flags & k_unit_held) != 0) {
        return;
    }
    const int32_t repair =
        need(hooks.accept_repair, "accept_repair")(hooks.context, collector.carrier, candidate);
    const int32_t accepted = repair != 0 ? repair
                                         : need(hooks.accept_reclaim, "accept_reclaim")(
                                               hooks.context, collector.carrier, candidate
                                           );
    if (accepted == 0 || (candidate.flags & k_unit_bits_0xc) != 0) {
        return;
    }
    if (collector.seat == nullptr) {
        not_implemented("repair_seat");
    }
    if (candidate.credit_seat == collector.seat->index &&
        unit_credit_state(candidate) == k_credit_repair) {
        return;
    }
    if (collector.targets == nullptr) {
        end_named("repair_targets");
    }
    append_target(*collector.targets, candidate);
}

void sim_react_to_nearby_unit(
    KingdomsGame& game,
    KingdomsUnit* other,
    KingdomsUnit& self,
    int32_t unused,
    uint32_t& random_state,
    const BuilderSquadHooks& hooks
) {
    (void)unused;
    need(hooks.notify_unit, "notify_unit")(hooks.context, self, k_notify_nearby);
    if (other == nullptr || other->type_index == 0 ||
        (other->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (other->flags & k_unit_held) != 0) {
        other = nullptr;
    }
    const KingdomsUnitDef& definition = definition_of(self, hooks);
    KingdomsPlayer& owner = owner_of(self, hooks);
    if ((definition.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0 && owner.occupied != 0 &&
        owner.status == 2) {
        const int32_t sum = draw(random_state, k_react_bound) + draw(random_state, k_react_bound) +
                            draw(random_state, k_react_bound) + k_react_margin +
                            static_cast<int32_t>(game.sim_tick);
        int32_t* clock = need(hooks.react_clock, "react_clock")(hooks.context, owner);
        if (clock == nullptr) {
            not_implemented("react_clock");
        }
        *clock = sum;
        if (self.node_list != 0 &&
            (need(hooks.node_marks, "node_marks")(hooks.context, self) & k_node_clear) != 0) {
            need(hooks.clear_script, "clear_script")(hooks.context, self, k_issue_zero);
        }
    }
    bool blocked =
        other == nullptr || owner.occupied == 0 || (owner.status != 1 && owner.status != 2);
    if (!blocked) {
        const bool armed = (self.flags & OA_KINGDOMS_UNIT_ARMED) != 0;
        const bool kamikaze = (definition.trait_flags & OA_KINGDOMS_TRAIT_KAMIKAZE) != 0;
        if ((!armed && !kamikaze) || self.build_remaining != 0.0f ||
            (self.activity & k_activity_engaged) != 0) {
            blocked = true;
        }
    }
    if (!blocked) {
        KingdomsPlayer& other_owner = owner_of(*other, hooks);
        const bool allied = other_owner.index < OA_KINGDOMS_PLAYER_RECORD_COUNT &&
                            owner.allied[other_owner.index] != 0;
        if (allied && (&owner == &other_owner || owner.units_live != 0)) {
            blocked = true;
        }
    }
    if (!blocked) {
        const bool weapon = (definition.capability_flags & OA_KINGDOMS_CAP_WEAPON1) != 0;
        const bool transport = (definition.capability_flags & OA_KINGDOMS_CAP_CAN_TRANSPORT) != 0;
        if (weapon && (!transport || (self.flags & k_unit_bit_0x20) != 0)) {
            bool enter = self.node_list == 0;
            if (!enter) {
                enter = (need(hooks.node_marks, "node_marks")(hooks.context, self) &
                         k_node_engage) != 0;
            }
            if (!enter && self.motion != 0) {
                enter = need(hooks.activity_byte, "activity_byte")(hooks.context, self) ==
                        k_activity_ready;
            }
            if (enter && queued_attack(self, *other, definition, hooks)) {
                blocked = true;
            }
        }
        if (!blocked) {
            retarget_slots(self, *other, definition, hooks);
        }
    }
    play_reaction_sound(game, self, definition, hooks);
}

uint8_t sim_activate_gate(const ActivateGate& gate, const ActivateReadiness& ready) noexcept {
    if (ready.secondary == 0 || ready.primary == 0 || gate.head == nullptr ||
        gate.head->occupied == 0 || gate.head->status != 1) {
        return gate.fallback;
    }
    return 1;
}

void sim_activate_around_unit(
    KingdomsGame& game, KingdomsUnit& unit, const BuilderSquadHooks& hooks
) {
    bool found = false;
    if (unit.footprint_x > -2) {
        for (int32_t dx = -1; dx <= unit.footprint_x && !found; ++dx) {
            if (unit.footprint_z <= -2) {
                continue;
            }
            for (int32_t dz = -1; dz <= unit.footprint_z; ++dz) {
                const MapCell* cell = need(hooks.map_cell, "map_cell")(
                    hooks.context, unit.cell[0] + dx, unit.cell[1] + dz
                );
                if (cell == nullptr || cell->unit_index == 0) {
                    continue;
                }
                const UnitRange array = need(hooks.unit_array, "unit_array")(hooks.context, game);
                KingdomsUnit* other = unit_by_index(array, cell->unit_index);
                if (!unit_in_array(array, other) || other == &unit) {
                    continue;
                }
                if ((other->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 ||
                    other->seat_byte != unit.seat_byte || other->motion == 0) {
                    continue;
                }
                const MotionView* motion =
                    need(hooks.unit_motion, "unit_motion")(hooks.context, *other);
                if (motion == nullptr) {
                    not_implemented("unit_motion");
                }
                if (motion->yard != 0 || yard_on_footprint(*other, hooks)) {
                    found = true;
                    break;
                }
            }
        }
    }
    if ((unit.activity & k_activity_active) == 0) {
        if (found) {
            issue_named(unit, k_script_activate, hooks);
        }
    } else if (!found) {
        issue_named(unit, k_script_deactivate, hooks);
    }
}

KingdomsUnit* sim_jitter_near_unit(
    KingdomsGame& game,
    const KingdomsPlayer& viewer,
    int32_t origin_x,
    int32_t origin_unused,
    int32_t origin_z,
    KingdomsUnit& builder,
    uint32_t& random_state,
    const BuilderSquadHooks& hooks
) {
    (void)origin_unused;
    if ((builder.flags & OA_KINGDOMS_UNIT_ARMED) == 0 || builder.motion == 0) {
        return nullptr;
    }
    KingdomsUnit* best = nullptr;
    int32_t best_score = 0;
    for (int32_t seat_index = 0; seat_index < OA_KINGDOMS_PLAYER_COUNT; ++seat_index) {
        const KingdomsPlayer& seat = game.players[seat_index];
        const bool status_ok = seat.status == 1 || seat.status == 2 || seat.status == 3;
        if (seat.occupied == 0 || !status_ok || seat.index == OA_KINGDOMS_PLAYER_COUNT) {
            continue;
        }
        if (seat.index >= OA_KINGDOMS_PLAYER_RECORD_COUNT || viewer.allied[seat.index] != 0) {
            continue;
        }
        const UnitRange range = need(hooks.seat_units, "seat_units")(hooks.context, seat);
        if (range.begin == nullptr || range.end == nullptr || range.end < range.begin) {
            continue;
        }
        for (KingdomsUnit* unit = range.begin; unit <= range.end; ++unit) {
            const bool mobile = (unit->flags & k_unit_class_mask) == 1;
            if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (unit->flags & k_unit_held) != 0 ||
                !mobile || (unit->flags & k_unit_bit_0x2000) != 0 ||
                (unit->activity & k_activity_search) != 0) {
                continue;
            }
            if (need(hooks.unit_worth, "unit_worth")(hooks.context, *unit) <= 0) {
                continue;
            }
            const int32_t score =
                score_unit(game, seat, *unit, builder, origin_x, origin_z, random_state, hooks);
            place_or_keep(game, best, best_score, score, *unit, builder, hooks);
        }
    }
    return best;
}

void sim_init_squad_helper(SquadHelper& helper, SquadGroup& group, Squad& squad) noexcept {
    helper.group = &group;
    helper.squad = &squad;
    helper.excluded = nullptr;
    helper.seat_mark = group.mark;
}

bool sim_unit_matches_build_class(
    const KingdomsUnit* unit, int32_t category, const BuilderSquadHooks& hooks
) {
    if (unit == nullptr) {
        return false;
    }
    return matches_class(*unit, category, hooks);
}

int32_t sim_count_ready_builders(
    const SquadHelper& helper, int32_t category, const BuilderSquadHooks& hooks
) {
    if (helper.squad == nullptr) {
        return 0;
    }
    const SquadRoster& roster = helper.squad->units;
    int32_t count = 0;
    for (int32_t index = 0; index < roster_count(roster); ++index) {
        KingdomsUnit* unit = roster.units[index];
        if (unit == nullptr || !matches_class(*unit, category, hooks)) {
            continue;
        }
        if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (unit->flags & k_unit_held) != 0 ||
            (unit->flags & k_unit_bit_0x20) == 0 || unit->build_remaining != 0.0f ||
            unit_occupy_follow(*unit) != 0) {
            continue;
        }
        if (unit->carrier != 0) {
            const KingdomsUnit* carrier =
                need(hooks.unit_carrier, "unit_carrier")(hooks.context, *unit);
            if (carrier == nullptr || (carrier->flags & OA_KINGDOMS_UNIT_AIRBASE) == 0) {
                continue;
            }
        }
        const KingdomsUnitDef& definition = definition_of(*unit, hooks);
        const uint32_t quarter =
            (static_cast<uint32_t>(static_cast<int32_t>(definition.max_damage)) * 3u) >> 2;
        const uint32_t health = static_cast<uint32_t>(static_cast<int32_t>(unit->health));
        if (quarter <= health) {
            ++count;
        }
    }
    return count;
}

int32_t
sim_count_squad_class(const SquadHelper& helper, int32_t category, const BuilderSquadHooks& hooks) {
    if (helper.squad == nullptr) {
        return 0;
    }
    int32_t count = 0;
    const SquadRoster& roster = helper.squad->units;
    for (int32_t index = 0; index < roster_count(roster); ++index) {
        KingdomsUnit* unit = roster.units[index];
        if (unit != nullptr && matches_class(*unit, category, hooks)) {
            ++count;
        }
    }
    return count;
}

int32_t sim_sum_squad_footprint_area(
    const SquadHelper& helper, int32_t category, const BuilderSquadHooks& hooks
) {
    if (helper.squad == nullptr) {
        return 0;
    }
    int32_t sum = 0;
    const SquadRoster& roster = helper.squad->units;
    for (int32_t index = 0; index < roster_count(roster); ++index) {
        KingdomsUnit* unit = roster.units[index];
        if (unit != nullptr && matches_class(*unit, category, hooks)) {
            sum +=
                static_cast<int32_t>(unit->footprint_z) * static_cast<int32_t>(unit->footprint_x);
        }
    }
    return sum;
}

int32_t sim_sum_squad_footprint_span(
    const SquadHelper& helper, int32_t category, const BuilderSquadHooks& hooks
) {
    if (helper.squad == nullptr) {
        return 0;
    }
    int32_t sum = 0;
    const SquadRoster& roster = helper.squad->units;
    for (int32_t index = 0; index < roster_count(roster); ++index) {
        KingdomsUnit* unit = roster.units[index];
        if (unit != nullptr && matches_class(*unit, category, hooks)) {
            sum +=
                static_cast<int32_t>(unit->footprint_x) + static_cast<int32_t>(unit->footprint_z);
        }
    }
    return sum;
}

int32_t sim_sum_squad_weapon_field(
    const SquadHelper& helper, int32_t category, const BuilderSquadHooks& hooks
) {
    if (helper.squad == nullptr) {
        return 0;
    }
    int32_t sum = 0;
    const SquadRoster& roster = helper.squad->units;
    for (int32_t index = 0; index < roster_count(roster); ++index) {
        KingdomsUnit* unit = roster.units[index];
        if (unit == nullptr || !matches_class(*unit, category, hooks) ||
            (unit->flags & OA_KINGDOMS_UNIT_ARMED) == 0) {
            continue;
        }
        const KingdomsWeapon* weapon =
            need(hooks.slot_weapon, "slot_weapon")(hooks.context, *unit, 0);
        if (weapon == nullptr) {
            not_implemented("slot_weapon");
        }
        if (weapon->reload_time == 0) {
            sum += weapon->damage_default;
        } else {
            sum += static_cast<int32_t>(weapon->damage_default / weapon->reload_time);
        }
    }
    return sum;
}

bool sim_average_squad_position(
    const SquadHelper& helper,
    int32_t out_position[3],
    int32_t category,
    const BuilderSquadHooks& hooks
) {
    if (helper.squad == nullptr) {
        return false;
    }
    int32_t sum_x = 0;
    int32_t sum_y = 0;
    int32_t sum_z = 0;
    int32_t count = 0;
    const SquadRoster& roster = helper.squad->units;
    for (int32_t index = 0; index < roster_count(roster); ++index) {
        KingdomsUnit* unit = roster.units[index];
        if (unit == nullptr || !matches_class(*unit, category, hooks)) {
            continue;
        }
        sum_x += high_half(unit->pos_x);
        sum_y += high_half(unit->pos_y);
        sum_z += high_half(unit->pos_z);
        ++count;
    }
    if (count == 0) {
        return false;
    }
    out_position[0] = (sum_x / count) << 16;
    out_position[1] = (sum_y / count) << 16;
    out_position[2] = (sum_z / count) << 16;
    return true;
}

int32_t sim_count_units_near_point(
    const SquadHelper& helper,
    const int32_t point[3],
    int32_t radius,
    const BuilderSquadHooks& hooks
) {
    if (helper.squad == nullptr || helper.squad->player == nullptr) {
        return 0;
    }
    const UnitRange range =
        need(hooks.seat_units, "seat_units")(hooks.context, *helper.squad->player);
    if (range.begin == nullptr || range.end == nullptr || range.end < range.begin) {
        return 0;
    }
    const int32_t limit = wrap_mul(radius, radius);
    int32_t count = 0;
    for (KingdomsUnit* unit = range.begin; unit <= range.end; ++unit) {
        if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (unit->flags & k_unit_held) != 0) {
            continue;
        }
        if (static_cast<int32_t>(unit_squad_index(*unit)) != helper.squad->index) {
            continue;
        }
        const int32_t dx = point[0] - unit->pos_x;
        const int32_t dz = point[2] - unit->pos_z;
        if (high_square(dx) + high_square(dz) <= limit) {
            ++count;
        }
    }
    return count;
}

void sim_walk_builder_orders(
    SquadHelper& helper, int32_t other_index, int32_t threshold, const BuilderSquadHooks& hooks
) {
    if (helper.group == nullptr || helper.squad == nullptr) {
        return;
    }
    if (other_index < 0 || other_index >= k_squad_slot_count) {
        end_named("squad_slot");
    }
    SquadHelper* other = helper.group->slots[other_index];
    if (other == &helper || other == nullptr || other->squad == nullptr) {
        return;
    }
    if (other->squad->index != other_index) {
        return;
    }
    if (roster_count(helper.squad->units) == 0) {
        if (roster_count(other->squad->units) == 0) {
            return;
        }
        assign_unit(*other->squad->units.units[0], helper.squad->index, hooks);
        if (roster_count(helper.squad->units) == 0) {
            return;
        }
    }
    int32_t sum_x = 0;
    int32_t sum_z = 0;
    for (int32_t index = 0; index < roster_count(helper.squad->units); ++index) {
        KingdomsUnit* unit = helper.squad->units.units[index];
        sum_x += high_half(unit->pos_x);
        sum_z += high_half(unit->pos_z);
    }
    while (roster_count(helper.squad->units) > 1) {
        const int32_t count = roster_count(helper.squad->units);
        const int32_t mean_x = sum_x / count;
        const int32_t mean_z = sum_z / count;
        int32_t best_distance = 0;
        int32_t best = count;
        for (int32_t index = 0; index < count; ++index) {
            KingdomsUnit* unit = helper.squad->units.units[index];
            const int32_t distance =
                squared_delta(high_half(unit->pos_x) - mean_x, high_half(unit->pos_z) - mean_z);
            if (best_distance < distance) {
                best_distance = distance;
                best = index;
            }
        }
        if (best_distance < wrap_mul(count, threshold)) {
            break;
        }
        if (best >= count) {
            end_named("squad_units");
        }
        KingdomsUnit* unit = helper.squad->units.units[best];
        const int32_t taken_x = high_half(unit->pos_x);
        const int32_t taken_z = high_half(unit->pos_z);
        const int32_t our_before = count;
        const int32_t other_before = roster_count(other->squad->units);
        assign_unit(*unit, other_index, hooks);
        sum_x -= taken_x;
        sum_z -= taken_z;
        if (roster_count(helper.squad->units) == our_before ||
            roster_count(other->squad->units) == other_before) {
            return;
        }
    }
    const int32_t mean_count = roster_count(helper.squad->units);
    if (mean_count < 1) {
        return;
    }
    const int32_t mean_x = sum_x / mean_count;
    const int32_t mean_z = sum_z / mean_count;
    KingdomsUnit* remembered[k_pull_back_limit];
    int32_t remembered_count = 0;
    const int32_t other_count = roster_count(other->squad->units);
    for (int32_t index = 0; index < other_count; ++index) {
        KingdomsUnit* unit = other->squad->units.units[index];
        const int32_t distance =
            squared_delta(high_half(unit->pos_x) - mean_x, high_half(unit->pos_z) - mean_z);
        if (distance < wrap_mul(roster_count(helper.squad->units), threshold)) {
            if (remembered_count >= k_pull_back_limit) {
                end_named("pull_back");
            }
            remembered[remembered_count] = unit;
            ++remembered_count;
        }
    }
    for (int32_t index = 0; index < remembered_count; ++index) {
        assign_unit(*remembered[index], helper.squad->index, hooks);
    }
}

int32_t sim_find_empty_squad_slot(const SquadGroup& group) {
    for (int32_t slot = k_squad_slot_first; slot <= k_squad_slot_last; ++slot) {
        const SquadHelper* helper = group.slots[slot];
        if (helper == nullptr || helper->squad == nullptr) {
            not_implemented("squad_slot");
        }
        if (roster_count(helper->squad->units) == 0) {
            return slot;
        }
    }
    return 0;
}

} // namespace oa::kingdoms::sim::orders

static_assert(oa::kingdoms::sim::orders::builder_squads_not_implemented.empty());
