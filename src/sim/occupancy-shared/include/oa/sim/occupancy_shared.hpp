// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/sim/occupancy_shared/grading.hpp"
#include "oa/sim/occupancy_shared/grid.hpp"
#include "oa/sim/occupancy_shared/placement.hpp"

namespace oa::sim::occupancy_shared {

enum class Layer { none, ground, air };
enum class Change { insert, update, remove };

/// Maintains the occupancy words, yard marks and collision flags of a unit table.
template <class Access>
struct Occupancy {
    using World = typename Access::World;
    using Unit = typename Access::Unit;
    using Plot = typename Access::Plot;
    using Error = typename Access::Error;
    using Buckets = Grid<Access>;

    /// Checks that a unit belongs to the supplied map.
    /// @param unit unit about to change
    /// @param world map and unit table
    /// @return the first table or identity error
    static Error validate(const Unit& unit, const World& world) {
        if (!Access::valid(world))
            return Error::malformed_world;
        const auto id = Access::slot(unit);
        if (id == 0 || id >= world.units.size() || &world.units[id] != &unit)
            return Error::invalid_unit_id;
        return Error::none;
    }

    /// Arbitrates one plot claim and marks both sides of a collision.
    /// @param[in,out] plot target plot
    /// @param layer ground or air
    /// @param[in,out] unit unit taking the plot
    /// @param[in,out] world map and unit table
    /// @return a slot error if an invalid occupant cannot be replaced
    static Error occupy(Plot& plot, Layer layer, Unit& unit, World& world) {
        const auto slot = Access::occupant(plot, layer);
        Access::note(world, plot);
        if (slot != 0) {
            auto* previous = Access::lookup(world, slot);
            if (!previous && Access::reject_invalid)
                return Error::invalid_unit_id;
            if (previous && Access::alive(*previous)) {
                if (!Access::yields(world, *previous, unit)) {
                    previous->flags |= Access::other;
                    unit.flags |= Access::pending;
                    return Error::none;
                }
                previous->flags |= Access::pending;
                unit.flags |= Access::other;
            }
        }
        Access::write(plot, layer, Access::slot(unit));
        return Error::none;
    }

    /// Applies a claim, refresh or removal to every cell in row order.
    /// @param[in,out] unit unit standing on the footprint
    /// @param[in,out] world terrain and unit table
    /// @param change how to handle inactive cells and marks
    /// @return the first footprint or claim error
    static Error stamp(Unit& unit, World& world, Change change) {
        const auto origin = Access::cell(unit), size = Access::size(unit);
        const Footprint area{origin[0], origin[1], size[0], size[1]};
        const bool masked = (unit.flags & Access::structure) != 0;
        const Layer layer = masked ? Layer::ground : Access::layer(unit, change);
        if (layer == Layer::none && Access::skip_empty_bounds)
            return Error::none;
        if (area.x < 0 || area.z < 0 ||
            area.x + area.width > static_cast<int32_t>(world.terrain_width) ||
            area.z + area.depth > static_cast<int32_t>(world.terrain_height))
            return Error::malformed_world;
        if (layer == Layer::none)
            return Error::none;
        std::span<const uint8_t> yard;
        if (masked) {
            yard = Access::yard(world, unit);
            if (area.width < 0 || area.depth < 0 ||
                yard.size() !=
                    static_cast<std::size_t>(area.width) * static_cast<std::size_t>(area.depth))
                return Error::invalid_yard_mask;
        }
        std::size_t index = 0;
        for (int32_t row = 0; row < area.depth; ++row)
            for (int32_t column = 0; column < area.width; ++column, ++index) {
                const auto plot_index = area.index(world.terrain_width, column, row);
                auto& plot = world.plots[plot_index];
                const uint8_t mask = masked ? yard[index] : 0;
                if (change != Change::remove &&
                    (!masked || (mask & (Access::is_open(unit) ? open : closed)) != 0)) {
                    if (const auto error = occupy(plot, layer, unit, world); error != Error::none)
                        return error;
                } else if (
                    change != Change::insert && Access::occupant(plot, layer) == Access::slot(unit)
                ) {
                    Access::write(plot, layer, 0);
                    Access::note(world, plot);
                }
                if (masked && (change == Change::update || (mask & claim) != 0))
                    Access::mark(world, plot_index, unit, mask, change);
            }
        return Error::none;
    }

    /// Refreshes the one-cell rim around a structure.
    /// @param unit structure whose yard changed
    /// @param[in,out] host receives the enlarged rectangle
    template <class Host>
    static void refresh_heights(const Unit& unit, Host& host) {
        const auto cell = Access::cell(unit), size = Access::size(unit);
        host.refresh_plot_height_range(
            {static_cast<int16_t>(cell[0] - 1), static_cast<int16_t>(cell[1] - 1)},
            {static_cast<int16_t>(size[0] + 2), static_cast<int16_t>(size[1] + 2)}
        );
    }

    /// Files a unit and lays down its footprint unless it lies off the map.
    /// @param[in,out] unit arriving unit
    /// @param[in,out] world map and unit table
    /// @param[in,out] host receives height and movement updates
    /// @return the first world, grid or occupancy error
    template <class Host>
    static Error register_unit(Unit& unit, World& world, Host& host) {
        if (const auto error = validate(unit, world); error != Error::none)
            return error;
        Access::stamp_tick(unit, world);
        const auto cell = Access::cell(unit), size = Access::size(unit);
        const Footprint area{cell[0], cell[1], size[0], size[1]};
        BucketIndex target;
        if (area.fits(world, 0)) {
            const auto bx = Access::x(unit) >> position_shift,
                       bz = Access::z(unit) >> position_shift;
            if (static_cast<uint32_t>(bx) >= world.bucket_width ||
                static_cast<uint32_t>(bz) >= world.bucket_height)
                return Error::spatial_bucket_out_of_range;
            target =
                static_cast<std::size_t>(bz) * world.bucket_width + static_cast<std::size_t>(bx);
        }
        if (const auto error = Buckets::move_bucket(unit, target, world); error != Error::none)
            return error;
        if (!target)
            return Error::none;
        if (const auto error = stamp(unit, world, Change::insert); error != Error::none)
            return error;
        if ((unit.flags & Access::structure) != 0) {
            refresh_heights(unit, host);
            host.notify_footprint_changed(Access::cell(unit), Access::size(unit));
        }
        return Error::none;
    }

    /// Checks the cells active in the requested yard state.
    /// @param unit unit owning the yard
    /// @param value any nonzero value tests the open state
    /// @param world map and unit table
    /// @return true if no other blocking unit occupies an active cell
    /// @quirk The far coordinates are signed 16-bit sums.
    static bool can_change_yard(const Unit& unit, int32_t value, const World& world) {
        if (!Access::valid(world))
            return false;
        const auto cell = Access::cell(unit), size = Access::size(unit);
        if (cell[0] <= 0 || cell[1] <= 0 || size[0] < 0 || size[1] < 0)
            return false;
        const int32_t end_x = static_cast<int16_t>(cell[0] + size[0]);
        const int32_t end_z = static_cast<int16_t>(cell[1] + size[1]);
        if (end_x >= static_cast<int32_t>(world.terrain_width) ||
            end_z >= static_cast<int32_t>(world.terrain_height))
            return false;
        const auto yard = Access::yard(world, unit);
        if (yard.size() != static_cast<std::size_t>(size[0]) * static_cast<std::size_t>(size[1]))
            return false;
        std::size_t index = 0;
        for (int32_t z = cell[1]; z < end_z; ++z)
            for (int32_t x = cell[0]; x < end_x; ++x) {
                if ((yard[index++] & (value != 0 ? open : closed)) == 0)
                    continue;
                const auto& plot = world.plots
                                       [static_cast<std::size_t>(z) * world.terrain_width +
                                        static_cast<std::size_t>(x)];
                const auto slot = Access::occupant(plot, Layer::ground);
                if (slot != 0 && Access::foreign(world, unit, slot))
                    return false;
            }
        return true;
    }

    /// Rewrites a pending footprint, clearing inactive cells it owns.
    /// @param[in,out] unit unit to check
    /// @param[in,out] world map and unit table
    /// @return the first validation or claim error
    static Error update_occupancy(Unit& unit, World& world) {
        if (const auto error = validate(unit, world); error != Error::none)
            return error;
        if ((unit.flags & Access::pending) == 0)
            return Error::none;
        unit.flags &= ~Access::pending;
        return stamp(unit, world, Change::update);
    }

    /// Lets overlapping units reclaim plots after a change.
    /// @param unit unit defining the rectangle
    /// @param[in,out] world grid and unit table
    /// @return the first walk or occupancy error
    static Error wake(const Unit& unit, World& world) {
        return Buckets::visit_overlapping_units(
            Access::cell(unit), Access::size(unit), world, [&](Unit& member) {
                return update_occupancy(member, world);
            }
        );
    }

    /// Restores a yard and its neighbours before refreshing movement.
    /// @param[in,out] unit restored unit
    /// @param[in,out] world map and unit table
    /// @param[in,out] host receives the movement update
    /// @return the first validation or walk error
    template <class Host>
    static Error refresh_footprint_occupancy(Unit& unit, World& world, Host& host) {
        if (const auto error = validate(unit, world); error != Error::none)
            return error;
        unit.flags |= Access::pending;
        if (const auto error = wake(unit, world); error != Error::none)
            return error;
        host.notify_footprint_changed(Access::cell(unit), Access::size(unit));
        return Error::none;
    }

    /// Clears the footprint and wakes any displaced units.
    /// @param[in,out] unit departing unit
    /// @param[in,out] world map and unit table
    /// @param[in,out] host receives height and movement updates
    /// @return the first validation, footprint or walk error
    template <class Host>
    static Error remove_occupancy(Unit& unit, World& world, Host& host) {
        if (const auto error = validate(unit, world); error != Error::none)
            return error;
        if (!Access::filed(unit) || Access::bucket(unit, world)) {
            if (const auto error = stamp(unit, world, Change::remove); error != Error::none)
                return error;
            if ((unit.flags & Access::structure) != 0)
                refresh_heights(unit, host);
        }
        unit.flags &= ~Access::pending;
        if ((unit.flags & Access::other) != 0) {
            unit.flags &= ~Access::other;
            if (const auto error = wake(unit, world); error != Error::none)
                return error;
        }
        Access::removed(unit, world, host);
        return Error::none;
    }

    /// Clears a departing unit and drops its grid membership.
    /// @param[in,out] unit departing unit
    /// @param[in,out] world map and unit table
    /// @param[in,out] host receives map and flight updates
    /// @return the first occupancy or grid error
    template <class Host>
    static Error remove_unit(Unit& unit, World& world, Host& host) {
        if (const auto error = remove_occupancy(unit, world, host); error != Error::none)
            return error;
        Access::before_unlink(unit, world, host);
        if (const auto error = Buckets::detach(unit, world); error != Error::none)
            return error;
        Access::unfile(unit);
        return Error::none;
    }
};
} // namespace oa::sim::occupancy_shared
