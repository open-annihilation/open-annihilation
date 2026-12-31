// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Wide impacts on a map's units and features.
#include "oa/kingdoms/sim/features/scatter.hpp"

#include "oa/base/game_math/wrap.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/features.hpp"
#include "oa/kingdoms/sim/features/events.hpp"
#include "oa/sim/projectiles_shared/area_blast.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace oa::kingdoms::sim::features {
using oa::base::game_math::wrap_add;

namespace {
namespace blast = oa::sim::projectiles_shared;

/// Read the current shot definition, including changes made during scoring.
const KingdomsWeapon& weapon_for(const combat::ShotEnv& env, const KingdomsShot& shot) {
    if (!env.weapons.items || !shot.weapon || env.weapons.count <= 0 ||
        shot.weapon >= static_cast<oa_ref32>(env.weapons.count))
        not_implemented("area weapon");
    return env.weapons.items[shot.weapon];
}

/// The match's records, as the blast walk reads them.
struct Access {
    using Cell = const map::MapPlot*;
    using Victim = KingdomsUnit;

    const map::ImpactHooks& hooks;
    KingdomsShot& shot;
    map::ImpactScore score;
    combat::ShotEnv& env;
    /// How many units the blast has met, listed in the match's room for them while weapons.stacked-aircraft-damage is on.
    uint32_t met{};

    /// Aircraft a cell offers beyond the one it holds.
    int32_t stacked_most() const {
        return env.rules != nullptr ? env.rules->weapons.stacked_aircraft_damage.extra_per_cell : 0;
    }

    bool marks_units() const { return stacked_most() > 0; }

    bool mark(const KingdomsUnit& unit) {
        const auto room = env.aircraft->met;
        const auto seen = room.first(met);
        if (met == room.size() || std::ranges::find(seen, &unit) != seen.end())
            return false;
        room[met++] = &unit;
        return true;
    }

    /// Only a live unit other than the shooter can be hurt.
    bool hurtable(const KingdomsUnit* unit) const {
        return unit != nullptr && (unit->flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
               unit != combat::unit_from(env.units, shot.owner);
    }

    /// The further aircraft over a cell, which holds one at most.
    template <class Strike>
    void more_units(int32_t x, int32_t z, Strike&& strike) const {
        const int32_t most = stacked_most();
        if (most <= 0)
            return;
        const auto* plot = map::map_plot_cell(*env.game, env.plots, x, z);
        const KingdomsUnit* held = plot ? occupant(plot, blast::Layer::air) : nullptr;
        int32_t found = 0;
        for (KingdomsUnit* unit : combat::aircraft_in_flight(env)) {
            if (found == most)
                break;
            if (unit == held || !hurtable(unit) || x < unit->cell[0] || z < unit->cell[1] ||
                x >= unit->cell[0] + unit->footprint_x || z >= unit->cell[1] + unit->footprint_z)
                continue;
            ++found;
            strike(*unit);
        }
    }

    /// The aircraft past the map's edge that air.off-map-targets reaches.
    template <class Strike>
    void units_off_the_map(Strike&& strike) const {
        if (env.rules == nullptr || env.rules->air.off_map_targets.margin_cells <= 0)
            return;
        for (KingdomsUnit* unit : combat::aircraft_in_flight(env)) {
            if (hurtable(unit) && combat::within_off_map_margin(env, *unit))
                strike(*unit);
        }
    }

    int32_t width() const { return env.game->map_tiles_x; }

    int32_t depth() const { return env.game->map_tiles_y; }

    /// A row that begins on the map must be whole.
    std::optional<Cell> cells(int32_t x, int32_t z, int32_t count) const {
        const auto* plot = map::map_plot_cell(*env.game, env.plots, x, z);
        if (!plot)
            return std::nullopt;
        if (static_cast<std::size_t>(count) >
            env.plots.size() - static_cast<std::size_t>(plot - env.plots.data()))
            not_implemented("area plot row");
        return plot;
    }

    blast::Vector centre() const { return {shot.live_x, shot.live_y, shot.live_z}; }

    float edge() const { return weapon_for(env, shot).edge_effectiveness; }

    KingdomsUnit* occupant(Cell cell, blast::Layer layer) const {
        const uint16_t slot = layer == blast::Layer::ground ? cell->ground_unit : cell->air_unit;
        if (!slot || (layer == blast::Layer::air && slot == 0xffffu) || !env.units.begin ||
            !env.units.end || env.units.end < env.units.begin)
            return nullptr;
        auto* unit = combat::unit_from(env.units, static_cast<oa_ref32>(slot) + 1u);
        return hurtable(unit) ? unit : nullptr;
    }

    blast::Box box(const KingdomsUnit& unit) const {
        if (!env.definitions.items || !unit.def || env.definitions.count <= 0 ||
            unit.def >= static_cast<oa_ref32>(env.definitions.count))
            not_implemented("area unit definition");
        const auto& def = env.definitions.items[unit.def];
        return {
            {wrap_add(unit.pos_x, def.extent_min_x),
             wrap_add(unit.pos_y, def.extent_min_y),
             wrap_add(unit.pos_z, def.extent_min_z)},
            {wrap_add(unit.pos_x, def.extent_max_x),
             wrap_add(unit.pos_y, def.extent_or_model),
             wrap_add(unit.pos_z, def.extent_max_z)}
        };
    }

    bool own(const KingdomsUnit& unit) const { return shot.owner_byte == unit.seat_byte; }

    int32_t damage(KingdomsUnit& unit, float scale) const {
        return score ? score(hooks.context, shot, unit, scale)
                     : combat::sim_scatter_weapon_damage(shot, unit, scale, env);
    }

    bool skips_features() const {
        return (weapon_for(env, shot).flags & OA_KINGDOMS_WEAPON_UNITS_ONLY) != 0;
    }

    uint16_t feature(Cell cell) const { return cell->feature; }

    blast::BackStep back(Cell cell) const { return {cell->back_x, cell->back_z}; }

    /// A marked cell measures from its animation, any other from the footprint
    /// centre placement uses at that cell.
    std::optional<blast::Vector>
    feature_position(Cell cell, int32_t x, int32_t z, Cell anchor) const {
        if (anchor->feature >= map::feature_index_limit)
            return std::nullopt;
        if (!env.feature_events)
            not_implemented("area feature events");
        const auto& objects = env.feature_events->objects;
        if (objects.plots.data() != env.plots.data() || objects.plots.size() != env.plots.size())
            not_implemented("area feature map");
        const unsigned index = cell->back_z | (static_cast<unsigned>(cell->back_x) << 8);
        if ((cell->marks & 0x800u) && (!objects.animations.empty() || index)) {
            if (index >= objects.animations.size())
                not_implemented("area feature animation");
            const auto& animation = objects.animations[index];
            return blast::Vector{animation.pos_x, animation.pos_y, animation.pos_z};
        }
        if (anchor->feature >= objects.definitions.size())
            not_implemented("area feature definition");
        const uint32_t place = static_cast<uint16_t>(x) | (static_cast<uint32_t>(z) << 16);
        const map::CellPoint centre =
            sim_feature_centre(*env.game, env.plots, place, objects.definitions[anchor->feature]);
        return blast::Vector{centre.x, centre.y, centre.z};
    }

    void damage_feature(Cell anchor, int32_t x, int32_t z) const {
        auto& events = *env.feature_events;
        const auto& weapon = weapon_for(env, shot);
        net_send_tile_damage(
            events,
            &events.objects.plots[static_cast<std::size_t>(anchor - env.plots.data())],
            x,
            z,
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
    Access access{hooks, shot, score, env};
    const auto dealt =
        blast::walk_area(access, weapon_for(env, shot).area_of_effect / 2, {.centre_always = true});
    if (shot.owner)
        (void)combat::sim_mark_weapon_bits(shot, dealt.other, dealt.own, env);
}
} // namespace oa::kingdoms::sim::features
