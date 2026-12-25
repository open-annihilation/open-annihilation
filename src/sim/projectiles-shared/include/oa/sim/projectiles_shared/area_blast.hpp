// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The damage one wide impact spreads over the units and features around it.
#pragma once

#include "oa/base/game_math.hpp"
#include "oa/base/game_math/wrap.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::sim::projectiles_shared {

using Vector = std::array<int32_t, 3>; ///< x, y and z, signed 16.16 world units.

inline constexpr int32_t cell_units = 16;           ///< World units along one map cell.
inline constexpr int32_t whole_shift = 16;          ///< Fraction bits of a position.
inline constexpr uint16_t continuation = 0xfffe;    ///< Feature word of a footprint's other cells.
inline constexpr std::size_t unit_capacity = 20;    ///< Units one blast remembers.
inline constexpr std::size_t feature_capacity = 64; ///< Feature anchors one blast remembers.

enum class Layer { ground, air };

/// A unit's bounding box in the world.
struct Box {
    Vector low{};
    Vector high{};
};

/// Cells from a footprint's cell back to its anchor.
struct BackStep {
    int32_t x{};
    int32_t z{};
};

/// What differs between the games' walks.
struct Rule {
    /// A feature in the blast's own cell is hit however far its centre is.
    bool centre_always{};
};

/// Damage dealt to units, by the seat they belong to.
struct Totals {
    int32_t own{};
    int32_t other{};
};

using oa::base::game_math::wrap_add;
using oa::base::game_math::wrap_sub;

/// The targets a blast has already met, so that each is damaged once.
/// @quirk Once the list is full, later targets are damaged at every cell they
///        cover. The ones already listed stay protected.
template <class Key, std::size_t Capacity>
struct Visited {
    std::array<Key, Capacity> entries{};
    std::size_t count{};

    /// Meets a target and remembers it while there is room.
    /// @param target unit or feature anchor
    /// @return false when the target is already in the list
    [[nodiscard]] bool accept(const Key& target) {
        const auto seen = std::span{entries}.first(count);
        if (std::find(seen.begin(), seen.end(), target) != seen.end())
            return false;
        if (count < Capacity)
            entries[count++] = target;
        return true;
    }
};

/// Measures from a blast to a point.
/// @param blast blast centre
/// @param point the other end
/// @return whole world units
/// @quirk The length wraps at 32 bits, so a far point can be at a negative
///        distance, which is inside every blast.
[[nodiscard]] inline int32_t point_reach(const Vector& blast, const Vector& point) noexcept {
    return base::game_math::truncated_length(
               wrap_sub(blast[0], point[0]),
               wrap_sub(blast[1], point[1]),
               wrap_sub(blast[2], point[2])
           ) >>
           whole_shift;
}

/// Measures from a blast to the nearest point of a box.
/// @param blast blast centre
/// @param box the box
/// @return whole world units, zero inside the box; far boxes wrap as in point_reach
[[nodiscard]] inline int32_t box_reach(const Vector& blast, const Box& box) noexcept {
    Vector nearest = blast;
    for (std::size_t axis = 0; axis < nearest.size(); ++axis) {
        if (blast[axis] < box.low[axis])
            nearest[axis] = box.low[axis];
        else if (blast[axis] > box.high[axis])
            nearest[axis] = box.high[axis];
    }
    return point_reach(blast, nearest);
}

/// Returns the share of a weapon's damage that lands at a distance.
/// @param reach distance from the blast, world units
/// @param radius radius of the blast, world units
/// @param edge share of the damage left at the radius
/// @return edge + (1 - edge) * (reach / radius - 1)^2; exactly 1 at reach 0
[[nodiscard]] inline float damage_scale(int32_t reach, int32_t radius, float edge) noexcept {
    if (reach == 0)
        return 1.0F;
    const double offset = static_cast<double>(reach) / static_cast<double>(radius) - 1.0;
    return static_cast<float>(offset * offset * (1.0 - edge) + edge);
}

/// Damages every unit and feature a blast reaches, cell by cell in row order.
///
/// Each cell offers its ground unit, its air unit and its feature, in that
/// order. A unit is remembered before its distance is measured, a feature
/// after. A continuation cell is measured from that cell, and the damage goes
/// to the footprint's anchor.
///
/// `Access` reads and damages the game's own records. The walk keeps none of
/// its answers from one target to the next, because a hit can change the map
/// and the weapon:
/// - `Victim` and `Cell`: a unit record, and a map cell that `++` moves along
///   its row and `==` compares.
/// - `width()`, `depth()`: map size in cells.
/// - `cells(x, z, count)`: the first of `count` cells of a row, or no value off
///   the map.
/// - `centre()`: the blast centre. `edge()`: the share of the damage left at the
///   radius.
/// - `occupant(cell, layer)`: the unit there that the blast may hurt, or null.
///   The shooter is not one.
/// - `box(unit)`, `own(unit)`: its bounding box, and whether it shares the
///   shooter's seat.
/// - `damage(unit, scale)`: damages it and returns the amount.
/// - `skips_features()`: whether the weapon leaves features alone.
/// - `feature(cell)`, `back(cell)`: its feature word, and the way to its anchor.
/// - `feature_position(cell, x, z, anchor)`: the point to measure from, or no
///   value when the anchor holds no feature.
/// - `damage_feature(anchor, x, z)`: damages the feature. The coordinates are
///   the anchor's.
///
/// A game whose map cells do not hold every unit may add:
/// - `marks_units()`, `mark(unit)`: whether it remembers the units met by
///   itself, without the list's limit, and meeting one; false when met before.
/// - `more_units(x, z, strike)`: calls `strike(unit)` for further units over a
///   cell, after its ground and air units and before its feature.
/// - `units_off_the_map(strike)`: the same after the last cell, for units past
///   the map's edge.
///
/// @param access the game's records
/// @param radius radius of the blast, world units
/// @param rule what differs between the games
/// @return the damage dealt to units, wrapped at 32 bits
template <class Access>
Totals walk_area(Access& access, int32_t radius, Rule rule) {
    using Cell = typename Access::Cell;
    using Victim = typename Access::Victim;
    const Vector centre = access.centre();
    const int32_t centre_x = (centre[0] >> whole_shift) / cell_units;
    const int32_t centre_z = (centre[2] >> whole_shift) / cell_units;
    const int32_t padding = radius / cell_units + 1;
    const int32_t left = std::max(0, centre_x - padding);
    const int32_t right = std::min(access.width(), centre_x + padding);
    const int32_t bottom = std::min(access.depth(), centre_z + padding);
    Visited<const Victim*, unit_capacity> units;
    Visited<Cell, feature_capacity> features;
    Totals totals;

    const auto first_meeting = [&](Victim& unit) {
        if constexpr (requires { access.mark(unit); }) {
            if (access.marks_units())
                return access.mark(unit);
        }
        return units.accept(&unit);
    };
    const auto strike = [&](Victim& unit) {
        if (!first_meeting(unit))
            return;
        const int32_t reach = box_reach(access.centre(), access.box(unit));
        if (reach >= radius)
            return;
        const int32_t amount = access.damage(unit, damage_scale(reach, radius, access.edge()));
        int32_t& total = access.own(unit) ? totals.own : totals.other;
        total = wrap_add(total, amount);
    };
    const auto hit_unit = [&](const Cell& cell, Layer layer) {
        if (Victim* unit = access.occupant(cell, layer); unit != nullptr)
            strike(*unit);
    };
    const auto hit_feature = [&](const Cell& cell, int32_t x, int32_t z) {
        if (access.skips_features())
            return;
        Cell anchor = cell;
        int32_t anchor_x = x;
        int32_t anchor_z = z;
        if (access.feature(cell) == continuation) {
            const BackStep back = access.back(cell);
            anchor_x -= back.x;
            anchor_z -= back.z;
            const auto found = access.cells(anchor_x, anchor_z, 1);
            if (!found)
                return;
            anchor = *found;
        }
        const auto position = access.feature_position(cell, x, z, anchor);
        if (!position)
            return;
        const bool in_centre = rule.centre_always && x == centre_x && z == centre_z;
        if (point_reach(access.centre(), *position) >= radius && !in_centre)
            return;
        if (features.accept(anchor))
            access.damage_feature(anchor, anchor_x, anchor_z);
    };

    for (int32_t z = std::max(0, centre_z - padding); left < right && z < bottom; ++z) {
        const auto row = access.cells(left, z, right - left);
        if (!row)
            continue;
        Cell cell = *row;
        for (int32_t x = left; x < right; ++x, ++cell) {
            hit_unit(cell, Layer::ground);
            hit_unit(cell, Layer::air);
            if constexpr (requires { access.more_units(x, z, strike); })
                access.more_units(x, z, strike);
            hit_feature(cell, x, z);
        }
    }
    if constexpr (requires { access.units_off_the_map(strike); })
        access.units_off_the_map(strike);
    return totals;
}

} // namespace oa::sim::projectiles_shared
