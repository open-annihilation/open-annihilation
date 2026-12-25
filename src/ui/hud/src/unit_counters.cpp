// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/hud/unit_counters.hpp"

#include <algorithm>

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
    UnitCounterLines lines;
    const UnitDef* def = world_unit_def_of(&world, &unit);
    if (def == nullptr || unit.health <= 0)
        return lines;
    if (options.stockpile) {
        uint32_t ready = 0;
        bool stockpiles = false;
        for (const UnitWeapon& slot : unit.weapons) {
            const WeaponDef* weapon = world_weapon_def(&world, slot.def);
            if (weapon == nullptr || (weapon->flags & OA_WEAPON_FLAG_STOCKPILE) == 0)
                continue;
            stockpiles = true;
            ready += slot.stockpile;
        }
        const int32_t waiting = std::max(queued, int32_t{0});
        if (stockpiles && (ready != 0 || waiting != 0))
            lines.stockpile = std::to_string(ready) + " +" + std::to_string(waiting);
    }
    const uint32_t capacity = static_cast<uint8_t>(def->transport_capacity);
    const bool single_airlift = (def->flags & OA_UNIT_DEF_FLAG_CAN_FLY) != 0 && capacity == 1;
    if (options.transport && capacity != 0 && !single_airlift) {
        if (const uint32_t carried = carried_units(world, unit); carried != 0)
            lines.transport = std::to_string(carried) + "/" + std::to_string(capacity);
    }
    return lines;
}

} // namespace oa::ui::hud
