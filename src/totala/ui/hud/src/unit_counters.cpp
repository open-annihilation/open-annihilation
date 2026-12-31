// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/hud/unit_counters.hpp"

namespace oa::ui::hud {
namespace {

/// The most units followed along a transport's list, so that a damaged list ends.
constexpr uint32_t carried_limit = 4096;

uint32_t carried_units(const World& world, const Unit& unit) noexcept {
    uint32_t count = 0;
    auto ref = unit.attach_first_child;
    while (ref != 0 && count < carried_limit) {
        const Unit* carried = world_unit(&world, ref);
        if (carried == nullptr)
            break;
        ++count;
        ref = carried->attach_next;
        if (ref == unit.attach_first_child)
            break;
    }
    return count;
}

} // namespace

UnitCounterLines unit_counter_lines(
    const World& world, const Unit& unit, int32_t queued, const UnitCounterOptions& options
) {
    const UnitDef* def = world_unit_def_of(&world, &unit);
    if (def == nullptr || unit.health <= 0)
        return {};
    oa::ui::unit_counters::UnitFigures figures;
    for (const UnitWeapon& slot : unit.weapons) {
        const WeaponDef* weapon = world_weapon_def(&world, slot.def);
        if (weapon == nullptr || (weapon->flags & OA_WEAPON_FLAG_STOCKPILE) == 0)
            continue;
        figures.stockpiles = true;
        figures.ready += slot.stockpile;
    }
    figures.queued = queued;
    figures.capacity = static_cast<uint8_t>(def->transport_capacity);
    if (figures.capacity != 0)
        figures.carried = carried_units(world, unit);
    figures.flies = (def->flags & OA_UNIT_DEF_FLAG_CAN_FLY) != 0;
    return oa::ui::unit_counters::unit_counter_lines(figures, options);
}

} // namespace oa::ui::hud
