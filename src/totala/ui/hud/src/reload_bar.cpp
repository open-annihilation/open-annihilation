// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/hud/reload_bar.hpp"

#include <algorithm>

namespace oa::ui::hud {
namespace {

constexpr uint32_t percent_per_colour = 15;

/// The marked weapon slot a unit's bar follows, and its reload time.
struct FollowedWeapon {
    const UnitWeapon* slot{};
    uint32_t reload_time{}; ///< ticks
};

FollowedWeapon followed_weapon(
    const World& world, const Unit& unit, const data::match_rules::MatchRulesView& rules
) noexcept {
    FollowedWeapon followed;
    for (const UnitWeapon& slot : unit.weapons) {
        const WeaponDef* weapon = world_weapon_def(&world, slot.def);
        if (weapon == nullptr || !rules.weapon(oa_weapon_def_id(weapon)).reload_bar ||
            (weapon->flags & OA_WEAPON_FLAG_STOCKPILE) != 0)
            continue;
        const auto reload_time = uint32_t{static_cast<uint16_t>(weapon->reload_time)};
        if (reload_time > followed.reload_time)
            followed = {&slot, reload_time};
    }
    return followed;
}

} // namespace

bool unit_reload_bar(
    const World& world,
    const Unit& unit,
    const data::match_rules::MatchRulesView& rules,
    int32_t x,
    int32_t y,
    HealthBar& bar,
    const HealthBarSize& size
) noexcept {
    if (unit.health <= 0 || unit.build_remaining != 0.0F)
        return false;
    const auto [slot, reload_time] = followed_weapon(world, unit, rules);
    if (slot == nullptr)
        return false;
    // A wait longer than the reload time shows an empty bar.
    const uint32_t reloaded = reload_time - std::min(uint32_t{slot->reload}, reload_time);
    const int32_t centre = y + 2 * size.half_height + 1;
    bar.trough = {
        x - size.half_width,
        centre - size.half_height,
        x + size.half_width,
        centre + size.half_height,
    };
    bar.trough_color = world.game.ui_colors[kHealthTroughColor];
    const auto full_fill = static_cast<uint32_t>(2 * size.half_width - 2);
    const auto filled = static_cast<int32_t>(full_fill * reloaded / reload_time);
    const int32_t fill_left = bar.trough.x1 + 1;
    bar.fill = {
        fill_left,
        bar.trough.y1 + 1,
        filled > 0 ? fill_left + filled : fill_left - 1,
        bar.trough.y2 - 1,
    };
    const auto brighter = static_cast<int32_t>(reloaded * 100 / reload_time / percent_per_colour);
    bar.fill_color =
        world.game.ui_colors[std::max(kReloadBarDarkest - brighter, kReloadBarBrightest)];
    return true;
}

} // namespace oa::ui::hud
