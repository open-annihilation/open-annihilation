// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace oa::sim::occupancy_shared {
using Cell = std::array<int16_t, 2>;
using BucketIndex = std::optional<std::size_t>; ///< No index selects the off-map bucket.
inline constexpr int32_t cell_shift = 3;        ///< Eight cells per bucket.
inline constexpr int32_t position_shift = 23;   ///< 128 world units in 16.16.

/// Tests two half-open cell rectangles.
/// @param a first origin
/// @param size first extent
/// @param b second origin
/// @param other second extent
/// @return true when the rectangles overlap
inline bool rectangles_overlap(Cell a, Cell size, Cell b, Cell other) noexcept {
    return a[0] < b[0] + other[0] && b[0] < a[0] + size[0] && a[1] < b[1] + other[1] &&
           b[1] < a[1] + size[1];
}

/// Maintains intrusive bucket chains. A link and a plot slot may use different encodings.
/// Carried links use the bucket decoder unless a game supplies a separate one.
template <class Access, class Carried = Access>
struct Grid {
    using World = typename Access::World;
    using Unit = typename Access::Unit;
    using Bucket = typename Access::Bucket;
    using Error = typename Access::Error;

    /// Links a unit before the current head.
    /// @param[in,out] chain destination bucket
    /// @param[in,out] unit new head
    static void bucket_push_front(Bucket& chain, Unit& unit) noexcept {
        Access::set_next(unit, chain.head);
        chain.head = Access::link(unit);
    }

    /// Removes a unit without taking the address of a packed link.
    /// @param[in,out] chain source bucket
    /// @param[in,out] unit member to unlink
    /// @param[in,out] world unit table and its lazy reads
    /// @return a chain error if the walk cannot reach the unit
    static Error bucket_unlink(Bucket& chain, Unit& unit, World& world) {
        Unit* previous = nullptr;
        auto link = chain.head;
        std::size_t steps = 0;
        while (link != Access::link(unit)) {
            if (link == 0 || ++steps > world.units.size())
                return Error::broken_bucket_chain;
            previous = Access::linked_unit(world, link);
            if (!previous)
                return Error::broken_bucket_chain;
            link = Access::next(*previous);
        }
        if (previous)
            Access::set_next(*previous, Access::next(unit));
        else
            chain.head = Access::next(unit);
        Access::set_next(unit, 0);
        return Error::none;
    }

    /// Unlinks a unit unless it rides a carrier.
    /// @param[in,out] unit current member
    /// @param[in,out] world grid and unit table
    /// @return the first bucket or chain error
    static Error detach(Unit& unit, World& world) {
        if (Access::carried(unit) || !Access::filed(unit))
            return Error::none;
        const auto index = Access::bucket(unit, world);
        if (index && *index >= world.buckets.size())
            return Error::spatial_bucket_out_of_range;
        return bucket_unlink(index ? world.buckets[*index] : world.outside_bucket, unit, world);
    }

    /// Moves membership, keeping a carried unit on its parent's chain.
    /// @param[in,out] unit unit to move
    /// @param target new bucket index
    /// @param[in,out] world grid and unit table
    /// @return the first bucket or chain error
    static Error move_bucket(Unit& unit, BucketIndex target, World& world) {
        if (target && *target >= world.buckets.size())
            return Error::spatial_bucket_out_of_range;
        if (Access::filed(unit) && Access::bucket(unit, world) == target)
            return Error::none;
        if (const auto error = detach(unit, world); error != Error::none)
            return error;
        if (!Access::carried(unit))
            bucket_push_front(target ? world.buckets[*target] : world.outside_bucket, unit);
        Access::file(unit, target, world);
        return Error::none;
    }

    /// Visits each parent followed by its carried units, including children of a skipped parent.
    /// @param bucket head of the spatial list
    /// @param[in,out] world unit store used by both link decoders
    /// @param visit tests a member and can stop the walk with an error
    /// @return the first chain or visit error
    template <class Visit>
    static Error visit_bucket(const Bucket& bucket, World& world, Visit visit) {
        auto link = bucket.head;
        std::size_t steps = 0;
        while (link != 0) {
            auto* parent = Access::linked_unit(world, link);
            if (!parent || ++steps > world.units.size())
                return Error::broken_bucket_chain;
            if (const auto error = visit(*parent); error != Error::none)
                return error;
            auto child = Access::child(*parent);
            std::size_t child_steps = 0;
            while (child != 0) {
                auto* attached = Carried::linked_unit(world, child);
                if (!attached || ++child_steps > world.units.size())
                    return Error::broken_bucket_chain;
                if (const auto error = visit(*attached); error != Error::none)
                    return error;
                child = Access::next(*attached);
            }
            link = Access::next(*parent);
        }
        return Error::none;
    }

    /// Visits each overlapping parent and child in bucket order.
    /// @param origin first cell
    /// @param size rectangle extent in cells
    /// @param[in,out] world grid and unit table
    /// @param visit receives a unit and returns an error to stop
    /// @return the first chain or visit error
    /// @quirk Children of a parent outside the rectangle can still overlap it.
    template <class Visit>
    static Error visit_overlapping_units(Cell origin, Cell size, World& world, Visit visit) {
        const auto first_x = (origin[0] >> cell_shift) - 1;
        const auto last_x = ((origin[0] + size[0]) >> cell_shift) + 1;
        const auto first_z = (origin[1] >> cell_shift) - 1;
        const auto last_z = ((origin[1] + size[1]) >> cell_shift) + 1;
        const auto check = [&](Unit& member) {
            if (rectangles_overlap(origin, size, Access::cell(member), Access::size(member)))
                return visit(member);
            return Error::none;
        };
        for (auto bx = first_x; bx <= last_x; ++bx)
            for (auto bz = first_z; bz <= last_z; ++bz) {
                if (static_cast<uint32_t>(bx) >= world.bucket_width ||
                    static_cast<uint32_t>(bz) >= world.bucket_height)
                    continue;
                const auto& bucket = world.buckets
                                         [static_cast<std::size_t>(bz) * world.bucket_width +
                                          static_cast<std::size_t>(bx)];
                if (const auto error = visit_bucket(bucket, world, check); error != Error::none)
                    return error;
            }
        return Error::none;
    }
};
} // namespace oa::sim::occupancy_shared
