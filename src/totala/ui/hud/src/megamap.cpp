// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/hud/megamap.hpp"

#include "oa/present/polygon.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <limits>

namespace oa::ui::hud {
namespace {

/// UI colours (Game.ui_colors) of the rings, as the minimap draws them.
constexpr std::size_t kSensorRingColor = 10;
constexpr std::size_t kJammerRingColor = 12;
constexpr std::size_t kInterceptorRingColor = 15;
/// UI colour of the first weapon's ring and palette index of the second's
/// and third's, while the order-queue modifier is held.
constexpr std::size_t kFirstWeaponRingColor = 6;
constexpr uint8_t kOtherWeaponRingColor = 1;
/// Chords of a dotted ring.
constexpr int32_t kDottedRingChords = 0x20;
/// Ticks a second, squared: a gravity a tick each tick times this is the
/// gravity a second each second.
constexpr int64_t kTicksSquared = 30 * 30;
/// One in 16.16 fixed point.
constexpr int64_t kFixedOne = 65536;

} // namespace

bool megamap_draws_feature(const FeatureDef& def) noexcept {
    return (def.flags & OA_FEATURE_FLAG_INDESTRUCTIBLE) != 0 &&
           (def.flags & OA_FEATURE_FLAG_RECLAIMABLE) == 0;
}

uint8_t feature_mark_color(const FeatureDef& def) noexcept {
    if (def.metal > 0.0F)
        return feature_mark_metal;
    constexpr std::string_view spire = "Spire";
    const std::string_view description(
        def.description, ::strnlen(def.description, sizeof def.description)
    );
    const bool is_spire =
        description.size() == spire.size() &&
        std::equal(description.begin(), description.end(), spire.begin(), [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) ==
                   std::tolower(static_cast<unsigned char>(b));
        });
    return is_spire ? feature_mark_spire : feature_mark_other;
}

const data::defs::CategoryMask*
icon_category_mask(const data::defs::CategoryRegistry& registry, const IconLine& line) noexcept {
    return data::defs::category_registry_find(&registry, line.category.c_str());
}

IconChoice choose_icon(
    bool visible,
    uint16_t type_id,
    std::span<const data::defs::CategoryMask* const> categories,
    std::size_t& line
) noexcept {
    if (!visible)
        return IconChoice::nothing;
    for (std::size_t index = 0; index < categories.size(); ++index)
        if (categories[index] != nullptr &&
            data::defs::category_mask_contains(categories[index], type_id)) {
            line = index;
            return IconChoice::category;
        }
    return IconChoice::unknown;
}

uint32_t megamap_rings(
    const World& world,
    const Unit& unit,
    const UnitDef& def,
    const std::array<int32_t, 5>& minimums,
    std::array<MegamapRing, kMegamapRingLimit>& out
) noexcept {
    const auto& colors = world.game.ui_colors;
    uint32_t count = 0;
    const auto add = [&](int32_t radius, int32_t minimum, std::size_t color) {
        if (radius > 0 && radius >= minimum)
            out[count++] = {radius, colors[color], false};
    };
    add(def.radar_distance, minimums[0], kSensorRingColor);
    add(def.sonar_distance, minimums[1], kSensorRingColor);
    add(def.radar_distance_jam, minimums[2], kJammerRingColor);
    add(def.sonar_distance_jam, minimums[3], kJammerRingColor);
    if ((def.flags & OA_UNIT_DEF_FLAG_ANTI_WEAPONS) == 0)
        return count;
    for (const UnitWeapon& slot : unit.weapons) {
        const WeaponDef* weapon = world_weapon_def(&world, slot.def);
        if (weapon == nullptr || (weapon->flags & OA_WEAPON_FLAG_INTERCEPTOR) == 0)
            continue;
        const int32_t radius =
            weapon->coverage -
            ((weapon->flags & OA_WEAPON_FLAG_STOCKPILE) != 0 ? kInterceptorRingInset : 0);
        if (radius > 0 && radius > minimums[4])
            out[count++] = {radius, colors[kInterceptorRingColor], slot.stockpile != 0};
    }
    return count;
}

int32_t megamap_weapon_reach(const WeaponDef& weapon, oa_fixed gravity) noexcept {
    int32_t reach = weapon.range;
    if ((weapon.flags & OA_WEAPON_FLAG_BALLISTIC) == 0 || weapon.weapon_velocity <= 0 ||
        gravity <= 0)
        return reach;
    // The map's gravity in map pixels a second each second, rounded, as the
    // map file gives it; the velocity is 16.16 map pixels a tick.
    const int64_t map_gravity =
        (static_cast<int64_t>(gravity) * kTicksSquared + kFixedOne / 2) / kFixedOne;
    if (map_gravity <= 0)
        return reach;
    const int64_t velocity = weapon.weapon_velocity;
    const int64_t flat =
        velocity * velocity * kTicksSquared / (kFixedOne * kFixedOne * map_gravity);
    if (flat < reach)
        reach = static_cast<int32_t>(flat);
    return reach;
}

uint32_t megamap_weapon_rings(
    const World& world, const Unit& unit, std::array<MegamapWeaponRing, 3>& out
) noexcept {
    uint32_t count = 0;
    for (std::size_t index = 3; index-- > 0;) {
        const UnitWeapon& slot = unit.weapons[index];
        const WeaponDef* weapon = world_weapon_def(&world, slot.def);
        if ((slot.flags & OA_UNIT_WEAPON_ENABLED) == 0 || weapon == nullptr || weapon->range == 0)
            continue;
        const uint8_t color =
            index == 0 ? world.game.ui_colors[kFirstWeaponRingColor] : kOtherWeaponRingColor;
        out[count++] = {megamap_weapon_reach(*weapon, world.game.gravity), color};
    }
    return count;
}

void draw_megamap_ring(
    oa::Surface& picture,
    int32_t x,
    int32_t y,
    int32_t radius,
    uint8_t color,
    bool dotted,
    int32_t phase
) noexcept {
    if (radius <= 0)
        return;
    if (dotted)
        oa::present::draw_dashed_range_ring(
            &picture, x, y, radius, color, kDottedRingChords, phase
        );
    else
        oa::present::draw_range_ring(&picture, x, y, radius, color);
}

bool megamap_icon_shown(const Unit& unit, bool under_attack_flash, int32_t phase) noexcept {
    return !under_attack_flash || unit.damage_countdown == 0 || (phase & 1) != 0;
}

ShotMark megamap_shot_mark(const WeaponDef& weapon, bool hidden) noexcept {
    if (hidden)
        return ShotMark::none;
    constexpr uint32_t missile = OA_WEAPON_FLAG_CRUISE | OA_WEAPON_FLAG_TARGETABLE;
    if ((weapon.flags & missile) == missile || (weapon.flags & OA_WEAPON_FLAG_INTERCEPTOR) != 0)
        return ShotMark::icon;
    return ShotMark::dot;
}

} // namespace oa::ui::hud
