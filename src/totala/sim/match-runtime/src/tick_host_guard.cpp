// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a guard does about the attacker of the unit it guards, on the ground and
// in the air.
#include "ground_missions.hpp"
#include "tick_internal.hpp"

#include <cstdint>

namespace oa::sim::match_runtime {

namespace {
/// The standing move order that chases within the manoeuvre leash.
constexpr uint32_t maneuver_order = 1u << OA_UNIT_FLAG_MOVE_ORDER_SHIFT;

/// Returns a unit's place in whole world units, as the leash measures it.
///
/// @param unit the unit
/// @return x and z
std::array<int16_t, 2> whole_place(const oa::Unit& unit) {
    return {
        static_cast<int16_t>(unit.position.x >> 16), static_cast<int16_t>(unit.position.z >> 16)
    };
}

/// Tells whether a guard on Maneuver is close enough to what it guards to chase.
///
/// @param guard whole world units
/// @param guarded whole world units
/// @param leash the guard type's manoeuvre leash; 0 has no end
/// @return true within the leash
bool within_leash(std::array<int16_t, 2> guard, std::array<int16_t, 2> guarded, uint16_t leash) {
    if (leash == 0)
        return true;
    const int64_t dx = int64_t{guard[0]} - guarded[0];
    const int64_t dz = int64_t{guard[1]} - guarded[1];
    return dx * dx + dz * dz < int64_t{leash} * leash;
}
} // namespace

bool TickHost::guard_attacker_counts(
    sim::simulation_state::Unit& guarded, sim::simulation_state::Order& order
) {
    if (!match.rules().orders.guard_stale_attacker.enabled)
        return true;
    auto& remembered = guarded.record.last_attacker_id;
    if (remembered == 0)
        return false;
    const auto* attacker = oa::world_unit_at(&match.state(), remembered);
    if (attacker != nullptr && (attacker->flags & OA_UNIT_FLAG_LIVE) != 0 &&
        attacker->type_index != 0)
        return true;
    remembered = 0;
    order.raised_events &= ~ground::target_attacked_event;
    return false;
}

TickHost::GuardAnswer TickHost::answer_guard_attacker(
    sim::unit_spawn::Slot& s,
    Match::RuntimeOrder& record,
    sim::simulation_state::Unit& guarded,
    sim::simulation_state::Unit& attacker
) {
    const auto attack = [&] {
        return match.issue_attack(s.unit_index, slot(attacker).unit_index, true)
                   ? GuardAnswer::attacks
                   : GuardAnswer::refused;
    };
    if (!match.rules().orders.guard_respects_stances.enabled)
        return attack();
    if ((s.record.flags & OA_UNIT_FLAG_FIRE_ORDER_MASK) == 0)
        return GuardAnswer::stays;
    const auto move_order = s.record.flags & OA_UNIT_FLAG_MOVE_ORDER_MASK;
    const auto leash = static_cast<uint16_t>(match.fields(s).definition->maneuver_leash_length);
    const auto anchor = whole_place(guarded.record);
    if (move_order == 0 ||
        (move_order == maneuver_order && !within_leash(whole_place(s.record), anchor, leash))) {
        aim_reaching_weapons(s, record, attacker);
        return GuardAnswer::stays;
    }
    const auto* const before = s.unit->primary;
    const auto answer = attack();
    if (answer != GuardAnswer::attacks || move_order != maneuver_order)
        return answer;
    if (s.unit->primary != nullptr && s.unit->primary != before) {
        // The leash and the anchor are one value each; every view of the order holds them.
        auto& chase = owned(*s.unit->primary);
        chase.attack.leash = leash;
        chase.construction.blocked_retries = leash;
        chase.attack.origin = {anchor[0], anchor[1]};
        chase.extra.anchor_x = anchor[0];
        chase.extra.anchor_z = anchor[1];
    }
    record.order.raised_events &= ~ground::target_attacked_event;
    return answer;
}

void TickHost::aim_reaching_weapons(
    sim::unit_spawn::Slot& s, Match::RuntimeOrder& record, sim::simulation_state::Unit& attacker
) {
    if ((attacker.record.flags & OA_UNIT_FLAG_LIVE) == 0 || attacker.record.type_index == 0)
        return;
    auto& world = match.state();
    const auto* masks = match.fields(s).target_masks;
    AttackAdapter weapons(*this, s, record);
    for (uint8_t index = 0; index < OA_UNIT_WEAPON_COUNT; ++index) {
        const auto flags = s.record.weapons[index].flags;
        const auto* weapon = oa::world_weapon_def(&world, s.record.weapons[index].def);
        if ((flags & OA_UNIT_WEAPON_ENABLED) == 0 || (flags & OA_UNIT_WEAPON_RETALIATE) == 0 ||
            weapon == nullptr || (weapon->flags & OA_WEAPON_FLAG_COMMAND_FIRE) != 0 ||
            !weapons.can_reach(attacker, index))
            continue;
        const auto* current = sim::weapon_execution::slot_target_unit(world, s.record, index);
        if (current != nullptr) {
            const auto type = static_cast<uint16_t>(current->type_index);
            const bool avoided = masks != nullptr && (index == 0   ? masks->primary_bad
                                                      : index == 1 ? masks->secondary_bad
                                                                   : masks->special_bad)
                                                         .contains(type);
            const auto held = static_cast<uint16_t>(oa::world_unit_slot(&world, current));
            if (!avoided && match.weapon_can_reach(s.unit_index, held, index))
                continue;
        }
        weapons.assign_target(attacker, index);
    }
}

} // namespace oa::sim::match_runtime
