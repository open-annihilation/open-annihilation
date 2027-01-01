// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/weapon_execution/projectile_contact.hpp"
#include "oa/base/game_math/wrap.hpp"

#include "oa/core/unit_def.h"
#include "oa/core/weapon_def.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace oa::sim::weapon_execution {

namespace {

constexpr uint16_t feature_continuation_word = 0xfffe;
constexpr int32_t feature_cell_units = 16;

using oa::base::game_math::high_word;
using oa::base::game_math::wrap_add;

// Cell of a 16.16 coordinate for feature re-entry: the high word over 16, truncating.
int16_t feature_cell(int32_t fixed) noexcept {
    return static_cast<int16_t>(high_word(fixed) / feature_cell_units);
}

namespace shots = oa::sim::projectiles_shared;

struct ContactAccess {
    World& world;
    Projectile& shot;
    const WeaponDef& weapon;
    ProjectileContact& contact;
    bool ignore_surface{};
    bool through_allies{};

    /// Clears the unit from the result.
    void clear_hit() { contact.unit = 0; }

    /// Stores the hit slot as a unit reference.
    void hit(uint16_t slot) { contact.unit = oa_unit_ref_from_slot(slot); }

    /// Reads the moved shot's position.
    shots::Vector position() const { return {shot.position.x, shot.position.y, shot.position.z}; }

    /// Looks up the interceptor's target.
    std::optional<shots::Vector> linked_position() const {
        if (shot.intercept_target != 0) {
            if (const auto* target = world_projectile(&world, shot.intercept_target))
                return shots::Vector{target->position.x, target->position.y, target->position.z};
        }
        return std::nullopt;
    }

    /// Reads the interceptor's reach.
    uint32_t radius() const { return static_cast<uint16_t>(weapon.area_of_effect); }

    /// Stores the mean plot height.
    void sample(int16_t average) { shot.plot_height = average; }

    /// Finds an occupant the shot does not fly through.
    const Unit* enemy(uint16_t slot) const {
        if (slot >= world.unit_slot_count || world.units == nullptr)
            return nullptr;
        const Unit& unit = world.units[slot];
        return passes_through(world, shot, unit.owner_index, through_allies) ? nullptr : &unit;
    }

    /// Tests the model top without a lower bound.
    bool hits_ground_unit(uint16_t slot) const {
        const Unit* unit = enemy(slot);
        const auto* def = unit ? world_unit_def_of(&world, unit) : nullptr;
        return def && shot.position.y < wrap_add(def->model_height, unit->position.y);
    }

    /// Finds the air occupant's vertical extent.
    std::optional<shots::AirBand> air_band(uint16_t slot) const {
        const Unit* unit = enemy(slot);
        const auto* def = unit ? world_unit_def_of(&world, unit) : nullptr;
        if (!def)
            return std::nullopt;
        return shots::AirBand{
            wrap_add(def->bounds_min_y, unit->position.y),
            wrap_add(def->model_height, unit->position.y)
        };
    }

    /// Reads the resolved feature height.
    std::optional<int32_t> feature_height(const ContactPlot& plot) const {
        if (!plot.has_feature)
            return std::nullopt;
        return plot.feature_height;
    }

    /// Remembers a feature cell only on first entry.
    bool enter_feature() {
        const int16_t x = feature_cell(shot.position.x);
        const int16_t z = feature_cell(shot.position.z);
        if (shot.feature_cell_x == x && shot.feature_cell_z == z)
            return false;
        shot.feature_cell_x = x;
        shot.feature_cell_z = z;
        return true;
    }

    /// Tests whether terrain is ignored.
    bool units_only() const { return (weapon.flags & OA_WEAPON_FLAG_UNITS_ONLY) != 0; }

    /// Tests whether ground contact reflects the shot.
    bool bounces() const { return (weapon.flags & OA_WEAPON_FLAG_GROUND_BOUNCE) != 0; }

    /// Reads the vertical velocity.
    int32_t vertical_speed() const { return shot.velocity.y; }

    /// Stores the reflected velocity.
    void reflect(int32_t speed) { shot.velocity.y = speed; }

    /// Tests whether the weapon travels underwater.
    bool water_weapon() const { return (weapon.flags & OA_WEAPON_FLAG_WATER_WEAPON) != 0; }

    /// Reads the water surface.
    int32_t sea_level() const { return static_cast<int16_t>(world.game.sea_level); }

    /// Tests the match's water override.
    bool ignore_water() const { return ignore_surface; }
};

constexpr int32_t cell_shift = 20; // 16 whole units of 16.16
constexpr int64_t cell_size = int64_t{1} << cell_shift;
constexpr int32_t whole_shift = 16;

/// Returns the point a share of the way along a step, kept inside a cell.
///
/// @param from start of the step
/// @param step the step, by axis
/// @param part numerator of the share
/// @param whole its denominator, above 0
/// @param cell_x cell column
/// @param cell_z cell row
/// @return the point, each axis rounded toward the start
FixedVec3 along(
    const FixedVec3& from,
    const int64_t (&step)[3],
    int64_t part,
    int64_t whole,
    int64_t cell_x,
    int64_t cell_z
) noexcept {
    const auto inside = [](int64_t value, int64_t cell) {
        return static_cast<int32_t>(
            std::clamp(value, cell * cell_size, cell * cell_size + cell_size - 1)
        );
    };
    return {
        inside(from.x + step[0] * part / whole, cell_x),
        static_cast<int32_t>(from.y + step[1] * part / whole),
        inside(from.z + step[2] * part / whole, cell_z)
    };
}

} // namespace

std::optional<StepContact> feature_in_step(
    const Projectile& shot,
    const FixedVec3& from,
    void* context,
    int32_t (*top)(void* context, int32_t cell_x, int32_t cell_z)
) noexcept {
    const auto& to = shot.position;
    int64_t cell_x = from.x >> cell_shift;
    int64_t cell_z = from.z >> cell_shift;
    const int64_t last_x = to.x >> cell_shift;
    const int64_t last_z = to.z >> cell_shift;
    if (cell_x == last_x && cell_z == last_z)
        return std::nullopt;
    const int64_t step[3] = {
        int64_t{to.x} - from.x, int64_t{to.y} - from.y, int64_t{to.z} - from.z
    };
    const int64_t size_x = step[0] < 0 ? -step[0] : step[0];
    const int64_t size_z = step[2] < 0 ? -step[2] : step[2];
    // The way from the start to where the next column or row begins.
    const auto way = [](int64_t start, int64_t cell, int64_t direction) {
        return direction < 0 ? start - cell * cell_size + 1 : (cell + 1) * cell_size - start;
    };
    FixedVec3 enter = from;
    for (bool first = true;; first = false) {
        const bool last = cell_x == last_x && cell_z == last_z;
        FixedVec3 leave = to;
        int64_t next_x = cell_x;
        int64_t next_z = cell_z;
        if (!last) {
            const int64_t way_x = way(from.x, cell_x, step[0]);
            const int64_t way_z = way(from.z, cell_z, step[2]);
            const bool more_x = cell_x != last_x;
            const bool more_z = cell_z != last_z;
            // Through a corner both change at once.
            const bool cross_x = more_x && (!more_z || way_x * size_z <= way_z * size_x);
            const bool cross_z = more_z && (!more_x || way_z * size_x <= way_x * size_z);
            if (cross_x)
                next_x += step[0] < 0 ? -1 : 1;
            if (cross_z)
                next_z += step[2] < 0 ? -1 : 1;
            leave = cross_x ? along(from, step, way_x, size_x, next_x, next_z)
                            : along(from, step, way_z, size_z, next_x, next_z);
        }
        const auto x = static_cast<int16_t>(cell_x);
        const auto z = static_cast<int16_t>(cell_z);
        if (shot.feature_cell_x != x || shot.feature_cell_z != z) {
            const int32_t height =
                top(context, static_cast<int32_t>(cell_x), static_cast<int32_t>(cell_z));
            const bool below = (enter.y >> whole_shift) < height;
            const bool ends_below = last && (to.y >> whole_shift) < height;
            if (below && !first && !ends_below)
                return StepContact{enter, x, z};
            if (!below && !last && (leave.y >> whole_shift) < height) {
                // The highest point whose whole height is below the top.
                const int64_t under = (int64_t{height} << whole_shift) - 1;
                return StepContact{
                    along(from, step, from.y - under, -step[1], cell_x, cell_z), x, z
                };
            }
        }
        if (last)
            return std::nullopt;
        cell_x = next_x;
        cell_z = next_z;
        enter = leave;
    }
}

const FeatureDef* plot_feature_def(const World& world, const MapPlot& plot) noexcept {
    if (world.feature_defs == nullptr)
        return nullptr;
    const uint16_t word = plot.feature;
    if (word < OA_PLOT_FEATURE_RESERVED) {
        if (static_cast<int32_t>(word) < world.game.feature_def_count &&
            word < world.feature_def_count)
            return &world.feature_defs[word];
        return nullptr;
    }
    if (word != feature_continuation_word || world.plots == nullptr)
        return nullptr;
    const size_t rows_back = plot.feature_record & 0xffu;
    const size_t columns_back = plot.feature_record >> 8;
    const size_t back = rows_back * static_cast<size_t>(world.game.map_width) + columns_back;
    const size_t index = static_cast<size_t>(&plot - world.plots);
    if (back > index)
        return nullptr;
    const uint16_t origin_word = world.plots[index - back].feature;
    if (origin_word >= OA_PLOT_FEATURE_RESERVED || origin_word >= world.feature_def_count)
        return nullptr;
    return &world.feature_defs[origin_word];
}

ContactPlot contact_plot(const World& world, const MapPlot& plot) noexcept {
    ContactPlot cell;
    cell.ground_unit = plot.ground_unit;
    cell.air_unit = plot.air_unit;
    cell.high_height = plot.high_height;
    cell.low_height = plot.low_height;
    if (const FeatureDef* feature = plot_feature_def(world, plot); feature != nullptr) {
        cell.has_feature = true;
        cell.feature_height = static_cast<uint8_t>(feature->height);
    }
    return cell;
}

bool passes_through(
    const World& world, const Projectile& shot, uint8_t owner, bool through_allies
) noexcept {
    if (owner == shot.owner_index)
        return true;
    // A map's own shots have an owner past the last player.
    if (!through_allies || shot.owner_index >= OA_PLAYER_COUNT || owner >= OA_PLAYER_COUNT)
        return false;
    return world_players_allied(&world, shot.owner_index, owner);
}

ProjectileContact projectile_plot_contact(
    World& world,
    Projectile& shot,
    const ContactPlot* plot,
    bool water_surface_ignored,
    bool through_allies
) noexcept {
    ProjectileContact contact;
    const WeaponDef* weapon = world_weapon_def(&world, shot.def);
    if (weapon == nullptr) {
        contact.kind = ContactKind::off_map;
        return contact;
    }
    ContactAccess access{world, shot, *weapon, contact, water_surface_ignored, through_allies};
    constexpr shots::CellRules rules{
        .include_surface = false, .stop_at_intercept = false, .truncate_bounce = false
    };
    contact.kind = shots::probe_cell(access, plot, rules, contact.intercepted);
    return contact;
}

ProjectileContact projectile_map_contact(
    World& world, Projectile& shot, bool water_surface_ignored, bool through_allies
) noexcept {
    const MapPlot* plot = world_plot(&world, shot.position.x >> 20, shot.position.z >> 20);
    if (plot == nullptr)
        return projectile_plot_contact(world, shot, nullptr, water_surface_ignored, through_allies);
    const ContactPlot cell = contact_plot(world, *plot);
    return projectile_plot_contact(world, shot, &cell, water_surface_ignored, through_allies);
}

} // namespace oa::sim::weapon_execution
