// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/combat.hpp"

#include "oa/base/game_math.hpp"
#include "oa/sim/unit_events.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace oa::kingdoms::sim::combat {
namespace {

constexpr uint32_t held_for_removal = 0x1000;
constexpr uint8_t local_player = 1;
constexpr uint8_t local_computer = 2;
constexpr uint8_t hit_mark = 0xf0;
constexpr uint8_t blood_hit = 1;
constexpr uint8_t last_script_hit = 3;
constexpr uint8_t paralyze_hit = 4;
constexpr uint8_t activate_hit = 5;
constexpr uint8_t stone_hit = 14;
constexpr uint8_t freeze_hit = 15;
constexpr int32_t response_scale = 400;
constexpr int direction_shift = 8;
constexpr int32_t hit_arguments = 4;
constexpr int32_t spray_capacity = 50;
constexpr int32_t wound_particles = 25;
constexpr uint32_t blood_colours = 3;

/// Requires a match call or the record it resolves when the path reaches it.
template <class T>
T* need(T* value, const char* name) {
    if (!value)
        not_implemented(name);
    return value;
}

/// Replaces both target words while keeping the last resolved world point.
void write_unit_target(KingdomsWeaponSlot& weapon, WeaponTarget target, uint16_t index) {
    target.unit_or_x = static_cast<int16_t>(index);
    target.marker_or_z = unit_target;
    std::memcpy(weapon.block_after_weapon, &target, sizeof target);
}

/// Visits the selected slots in order. Clearing a target can change later slots.
void change_busy(KingdomsUnit& unit, uint8_t slot, bool busy, const TargetHooks& hooks) {
    constexpr auto all = std::size(KingdomsUnit{}.weapons);
    if (slot > all)
        not_implemented("weapon slot");
    const auto change = [&](uint32_t index) {
        auto& weapon = unit.weapons[index];
        if (!weapon.weapon || ((weapon.flags & OA_KINGDOMS_SLOT_ATTACHED) != 0) == busy)
            return;
        if (busy)
            weapon.flags |= OA_KINGDOMS_SLOT_ATTACHED;
        else
            weapon.flags &= static_cast<uint16_t>(~OA_KINGDOMS_SLOT_ATTACHED);
        need(hooks.clear_weapon_target, "sim_clear_weapon_target")(hooks.context, unit, index);
    };
    if (slot == all) {
        for (uint32_t index = 0; index < all; ++index)
            change(index);
    } else {
        change(slot);
    }
}

/// Resolves the unit's current definition.
const KingdomsUnitDef& definition(const orders::OrderQueueEnv& queue, const KingdomsUnit& unit) {
    const auto& hooks = queue.hooks;
    return *need(
        need(hooks.unit_definition, "unit_definition")(hooks.context, unit.def), "definition"
    );
}

/// Tests whether this machine decides the unit's death and paralysis.
bool local(const orders::OrderQueueEnv& queue, const KingdomsUnit& unit) {
    const auto& hooks = queue.hooks;
    const auto& seat =
        *need(need(hooks.player_from_ref, "player_from_ref")(hooks.context, unit.seat), "seat");
    return seat.occupied && (seat.status == local_player || seat.status == local_computer);
}

/// Finds a live nonzero slot in the match, including the last unit.
KingdomsUnit* live(const UnitWindow& window, uint16_t index) {
    if (!index)
        return nullptr;
    auto* unit = unit_from(window, static_cast<oa_ref32>(index) + 1);
    return unit && (unit->flags & OA_KINGDOMS_UNIT_ALIVE) ? unit : nullptr;
}

/// Resolves the piece machine belonging to the unit at the time of the hit.
HitModel model(const HitEnv& env, const KingdomsUnit& unit) {
    return need(env.calls.model, "model")(env.calls.context, unit.script_machine);
}

/// Queries the piece before claiming the unit's spray. A second spray reuses the first emitter.
void spray(HitEnv& env, KingdomsUnit& unit, bool lethal) {
    const auto parts = model(env, unit);
    map::CellPoint point{}, direction{};
    if (!script::calls::query_blood_point(&unit, parts.pieces, point, direction, env.scripts))
        return;
    auto& machine = *need(parts.machine, "piece machine");
    if (!machine.spray_emitter)
        machine.spray_emitter = need(env.effects.make_emitter, "make_emitter")(
            env.effects.context, spray_capacity, definition(env.queue, unit), blood_colours
        );
    int32_t count = spray_capacity;
    if (!lethal) {
        constexpr int32_t whole = oa::sim::unit_events::whole_percent;
        const auto numerator = static_cast<uint32_t>(unit.health * whole);
        const auto maximum = definition(env.queue, unit).max_damage;
        if (!maximum)
            not_implemented("zero maximum health");
        const auto percent = std::clamp(static_cast<int32_t>(numerator / maximum), 0, whole);
        count = (whole - percent) * wound_particles / whole;
    }
    need(env.calls.emit, "emit")(env.calls.context, machine.spray_emitter, count, point, direction);
}

/// Runs the four-argument response with the heading's cosine first.
void hit_script(HitEnv& env, const KingdomsUnit& unit, const HitRecord& hit) {
    const auto heading = static_cast<uint16_t>(hit.direction << direction_shift);
    const auto along = oa::base::game_math::cosine_scaled(heading, response_scale);
    const auto across = oa::base::game_math::sine_scaled(heading, response_scale);
    need(env.scripts.start_named_script, "start_named_script")(
        env.scripts.context,
        unit.script,
        "HitByWeapon",
        0,
        0,
        hit_arguments,
        hit.kind,
        along,
        across,
        static_cast<uint16_t>(hit.amount)
    );
}

} // namespace

bool selected_slot(const ShotEnv& env, const KingdomsUnit& unit, uint32_t slot) {
    constexpr unsigned selection_shift = 30;
    if (!env.definitions.items || static_cast<int64_t>(unit.def) >= env.definitions.count)
        not_implemented("unit definition");
    const auto traits = env.definitions.items[unit.def].trait_flags;
    const auto selected = unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT;
    return !(traits & OA_KINGDOMS_TRAIT_HAS_WEAPONS) ||
           selected == OA_KINGDOMS_UNIT_WEAPON_SELECT || (selected >> selection_shift) == slot;
}

WeaponTarget read_target(const KingdomsWeaponSlot& slot) {
    WeaponTarget target{};
    static_assert(sizeof(target) == sizeof(slot.block_after_weapon));
    std::memcpy(&target, slot.block_after_weapon, sizeof(target));
    return target;
}

KingdomsUnit* sim_weapon_target(const ShotEnv& env, KingdomsUnit& unit, uint32_t slot) {
    if (slot >= std::size(unit.weapons))
        not_implemented("weapon slot");
    if (!selected_slot(env, unit, slot))
        return nullptr;
    const auto target = read_target(unit.weapons[slot]);
    if (target.marker_or_z != unit_target || !target.unit_or_x)
        return nullptr;
    const auto index = static_cast<uint16_t>(target.unit_or_x);
    auto* other = unit_from(env.units, static_cast<oa_ref32>(index) + 1);
    if (other && (other->flags & OA_KINGDOMS_UNIT_ALIVE) && !(other->flags & held_for_removal))
        return other;
    sim_clear_weapon_target(env, unit, slot);
    return nullptr;
}

void sim_set_weapon_target(
    const ShotEnv& env, KingdomsUnit& unit, const KingdomsUnit& target, uint32_t slot
) {
    constexpr uint32_t retained_dirty_bits = 0xfe08ffffu;
    if (slot >= std::size(unit.weapons))
        not_implemented("weapon slot");
    if (!selected_slot(env, unit, slot))
        return;
    auto& weapon = unit.weapons[slot];
    write_unit_target(weapon, read_target(weapon), target.slot_index);
    unit.dirty_bits &= retained_dirty_bits;
}

void sim_clear_weapon_target(const ShotEnv& env, KingdomsUnit& unit, uint32_t slot) {
    if (slot >= std::size(unit.weapons))
        not_implemented("weapon slot");
    auto& weapon = unit.weapons[slot];
    const auto target = read_target(weapon);
    if (target.unit_or_x == 0 && target.marker_or_z == unit_target)
        return;
    write_unit_target(weapon, target, 0);

    if (!selected_slot(env, unit, slot))
        return;
    need(env.calls.run_script, "run_script")(
        env.calls.context,
        unit.script,
        "TargetCleared",
        0,
        0,
        1,
        static_cast<int32_t>(slot),
        0,
        0,
        0
    );
}

void sim_set_weapon_busy(KingdomsUnit& unit, uint8_t slot, const TargetHooks& hooks) {
    change_busy(unit, slot, true, hooks);
}

void sim_clear_weapon_busy(KingdomsUnit& unit, uint8_t slot, const TargetHooks& hooks) {
    change_busy(unit, slot, false, hooks);
}

int32_t sim_weapon_slot_holds_id(const KingdomsUnit& unit, const KingdomsUnit& other) noexcept {
    for (const auto& slot : unit.weapons) {
        const auto target = read_target(slot);
        if (target.marker_or_z == unit_target && target.unit_or_x == other.slot_index)
            return 1;
    }
    return 0;
}

void sim_apply_paralyze(orders::OrderQueueEnv& queue, KingdomsUnit& unit, int32_t ticks) {
    if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE) || (unit.flags & held_for_removal) ||
        !local(queue, unit) ||
        (definition(queue, unit).trait_flags & OA_KINGDOMS_TRAIT_IMMUNE_PARALYZER))
        return;
    const auto kind =
        need(queue.hooks.kind_for_name, "kind_for_name")(queue.hooks.context, "paralyze");
    if (!kind)
        return;
    if (unit.node_list) {
        auto& store = *need(queue.orders, "order store");
        if (unit.node_list >= store.capacity)
            not_implemented("order head");
        auto& head = need(store.orders, "orders")[unit.node_list];
        if (head.kind == kind) {
            head.count = static_cast<int32_t>(
                static_cast<uint32_t>(head.count) + static_cast<uint32_t>(ticks)
            );
            return;
        }
    }
    constexpr int32_t keep_marked = 1;
    constexpr int32_t at_head = 1;
    orders::order_issue_built(
        kind, keep_marked, unit, nullptr, nullptr, ticks, 0, at_head, 0, nullptr, nullptr, queue
    );
}

void net_handle_weapon_hit(HitEnv& env, const HitRecord& hit) {
    auto& queue = env.queue;
    if (!queue.unit_count)
        return;
    const auto units = need(queue.units, "units");
    const UnitWindow window{units, units + (queue.unit_count - 1)};
    auto* target = live(window, hit.target);
    auto* source = live(window, hit.source);
    if (!target || (target->flags & held_for_removal))
        return;
    auto& unit = *target;
    if (hit.kind == hit_healing_kind) {
        unit.health = oa::sim::unit_events::healed_health(
            unit.health, hit.amount, definition(queue, unit).max_damage
        );
        return;
    }
    unit.attach_extra = hit_mark;
    const auto amount = static_cast<uint16_t>(hit.amount);
    if (hit.kind != hit_kept_kind)
        orders::sim_react_to_nearby_unit(
            *need(queue.game, "game"),
            source,
            unit,
            amount,
            *need(queue.random_state, "random state"),
            env.reactions
        );
    unit.credit_state = hit.kind;
    if (source) {
        unit.credit_unit = ref_of(window, source);
        unit.credit_seat = source->seat_byte;
    }
    if (hit.kind == paralyze_hit) {
        sim_apply_paralyze(queue, unit, amount);
        return;
    }
    if (hit.kind == stone_hit || hit.kind == freeze_hit) {
        unit.health = 0;
        if (local(queue, unit))
            unit.flags |= held_for_removal;
        return;
    }
    if (hit.kind == activate_hit) {
        auto& machine = *need(model(env, unit).machine, "piece machine");
        machine.silhouette = 1;
        machine.use_opacity = 1;
        machine.no_shadow = 1;
        machine.opacity = 1.0f;
    }

    const auto remaining = unit.build_remaining;
    unit.health = static_cast<int16_t>(static_cast<uint16_t>(unit.health) - amount);
    // Both signs of zero and unordered progress keep their original bits.
    // Divide and subtract in double precision, then round the fraction once to float.
    if (remaining < 0.0f || remaining > 0.0f) {
        const auto maximum = static_cast<int32_t>(definition(queue, unit).max_damage);
        unit.build_remaining = static_cast<float>(1.0 - static_cast<double>(unit.health) / maximum);
    }
    if (unit.health <= 0) {
        if (hit.kind == blood_hit && env.blood)
            spray(env, unit, true);
        if (local(queue, unit)) {
            unit.flags |= held_for_removal;
            return;
        }
        unit.health = 0;
    }
    if (hit.kind >= blood_hit && hit.kind <= last_script_hit) {
        hit_script(env, unit, hit);
        if (hit.kind == blood_hit && env.blood)
            spray(env, unit, false);
    }
}
} // namespace oa::kingdoms::sim::combat
