// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Wide impacts on a map's units and features.
#include "oa/kingdoms/sim/features/scatter.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/features.hpp"
#include "oa/kingdoms/sim/features/events.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::features {
namespace {

/// Keep only the first targets. Once the list fills, later targets can be hit
/// again, but the first ones are still protected.
template <class T, std::size_t Capacity>
struct Visited {
    std::array<const T*, Capacity> entries{};
    std::size_t count{};

    /// Accept a target not already in the list.
    bool accept(const T* target) {
        const auto seen = std::span{entries}.first(count);
        if (std::find(seen.begin(), seen.end(), target) != seen.end())
            return false;
        if (count < Capacity)
            entries[count++] = target;
        return true;
    }
};

/// Coordinates and totals wrap at the word boundary.
int32_t add(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

/// Fixed-point displacement of one coordinate.
int32_t difference(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

/// Gap to a unit's bounding box along one axis.
int32_t gap(int32_t point, int32_t origin, int32_t low, int32_t high) {
    const int32_t first = add(origin, low);
    if (point < first)
        return difference(first, point);
    const int32_t last = add(origin, high);
    return point > last ? difference(point, last) : 0;
}

/// Damage falls quadratically from full strength to the edge factor.
float strength(int32_t distance, int32_t radius, float edge) {
    if (distance == 0)
        return 1.0f;
    const double offset = static_cast<double>(distance) / radius - 1.0;
    return static_cast<float>(offset * offset * (1.0 - edge) + edge);
}

/// Read the current shot definition, including changes made during scoring.
const KingdomsWeapon& weapon_for(const combat::ShotEnv& env, const KingdomsShot& shot) {
    if (!env.weapons.items || !shot.weapon || env.weapons.count <= 0 ||
        shot.weapon >= static_cast<oa_ref32>(env.weapons.count))
        not_implemented("area weapon");
    return env.weapons.items[shot.weapon];
}

/// Targets and accumulated scores for one impact.
struct Area {
    const map::ImpactHooks& hooks;
    KingdomsShot& shot;
    map::ImpactScore score;
    combat::ShotEnv& env;
    int32_t radius{};
    int32_t centre_x{};
    int32_t centre_z{};
    Visited<KingdomsUnit, 20> units{};
    Visited<map::MapPlot, 64> features{};
    int32_t same{};
    int32_t other{};

    /// Remember a live occupant before testing the distance to its box.
    void occupant(uint16_t slot) {
        if (!slot || !env.units.begin || !env.units.end || env.units.end < env.units.begin)
            return;
        auto* unit = combat::unit_from(env.units, static_cast<oa_ref32>(slot) + 1u);
        if (!unit || !(unit->flags & OA_KINGDOMS_UNIT_ALIVE) ||
            unit == combat::unit_from(env.units, shot.owner) || !units.accept(unit))
            return;
        if (!env.definitions.items || !unit->def || env.definitions.count <= 0 ||
            unit->def >= static_cast<oa_ref32>(env.definitions.count))
            not_implemented("area unit definition");
        const auto& def = env.definitions.items[unit->def];
        const int32_t distance =
            base::game_math::truncated_length(
                gap(shot.live_x, unit->pos_x, def.extent_min_x, def.extent_max_x),
                gap(shot.live_y, unit->pos_y, def.extent_min_y, def.extent_or_model),
                gap(shot.live_z, unit->pos_z, def.extent_min_z, def.extent_max_z)
            ) >>
            16;
        if (distance >= radius)
            return;
        const float scale = strength(distance, radius, weapon_for(env, shot).edge_effectiveness);
        const int32_t amount = score ? score(hooks.context, shot, *unit, scale)
                                     : combat::sim_scatter_weapon_damage(shot, *unit, scale, env);
        auto& total = shot.owner_byte == unit->seat_byte ? same : other;
        total = add(total, amount);
    }

    /// A continuation measures from the visited cell but damages its anchor.
    void feature(const map::MapPlot& plot, int32_t x, int32_t z) {
        if (weapon_for(env, shot).flags & OA_KINGDOMS_WEAPON_UNITS_ONLY)
            return;
        const auto* anchor = &plot;
        int32_t ax = x;
        int32_t az = z;
        if (plot.feature == map::feature_continuation) {
            ax -= plot.back_x;
            az -= plot.back_z;
            anchor = map::map_plot_cell(*env.game, env.plots, ax, az);
        }
        if (!anchor || anchor->feature >= map::feature_index_limit)
            return;
        if (!env.calls.context)
            not_implemented("area feature events");
        auto& events = *static_cast<FeatureEvents*>(env.calls.context);
        auto& objects = events.objects;
        if (objects.plots.data() != env.plots.data() || objects.plots.size() != env.plots.size())
            not_implemented("area feature map");
        const unsigned index = plot.back_z | (static_cast<unsigned>(plot.back_x) << 8);
        map::CellPoint pos{};
        if ((plot.marks & 0x800u) && (!objects.animations.empty() || index)) {
            if (index >= objects.animations.size())
                not_implemented("area feature animation");
            const auto& animation = objects.animations[index];
            pos = {animation.pos_x, animation.pos_y, animation.pos_z};
        } else {
            if (anchor->feature >= objects.definitions.size())
                not_implemented("area feature definition");
            const uint32_t cell = static_cast<uint16_t>(x) | (static_cast<uint32_t>(z) << 16);
            pos = sim_feature_centre(
                *env.game, env.plots, cell, objects.definitions[anchor->feature]
            );
        }
        const int32_t distance = base::game_math::truncated_length(
                                     difference(shot.live_x, pos.x),
                                     difference(shot.live_y, pos.y),
                                     difference(shot.live_z, pos.z)
                                 ) >>
                                 16;
        if ((distance >= radius && (x != centre_x || z != centre_z)) || !features.accept(anchor))
            return;
        const auto& weapon = weapon_for(env, shot);
        auto* target = &objects.plots[static_cast<std::size_t>(anchor - env.plots.data())];
        net_send_tile_damage(
            events,
            target,
            ax,
            az,
            weapon.damage_default,
            (weapon.flags & OA_KINGDOMS_WEAPON_FIRE_STARTER) != 0
        );
    }
};

} // namespace

void net_send_area_tile_damage(
    const map::ImpactHooks& hooks, KingdomsShot& shot, map::ImpactScore score
) {
    if (!hooks.context)
        not_implemented("area shot environment");
    auto& env = *static_cast<combat::ShotEnv*>(hooks.context);
    if (!env.game)
        not_implemented("area map");
    const int32_t radius = weapon_for(env, shot).area_of_effect / 2;
    const int32_t cx = (shot.live_x >> 16) / 16;
    const int32_t cz = (shot.live_z >> 16) / 16;
    const int32_t span = radius / 16 + 1;
    const int32_t left = std::max(0, cx - span);
    const int32_t width = env.game->map_tiles_x;
    const int32_t depth = env.game->map_tiles_y;
    const int32_t right = std::min(width, cx + span);
    const int32_t bottom = std::min(depth, cz + span);
    Area area{hooks, shot, score, env, radius, cx, cz};
    for (int32_t z = std::max(0, cz - span); z < bottom; ++z) {
        const auto* plot = map::map_plot_cell(*env.game, env.plots, left, z);
        if (!plot || left >= right)
            continue;
        if (static_cast<std::size_t>(right - left) >
            env.plots.size() - static_cast<std::size_t>(plot - env.plots.data()))
            not_implemented("area plot row");
        for (int32_t x = left; x < right; ++x, ++plot) {
            area.occupant(plot->ground_unit);
            if (plot->air_unit != 0xffffu)
                area.occupant(plot->air_unit);
            area.feature(*plot, x, z);
        }
    }
    if (shot.owner)
        (void)combat::sim_mark_weapon_bits(shot, area.other, area.same, env);
}
} // namespace oa::kingdoms::sim::features
