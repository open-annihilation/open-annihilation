// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match's cells, definitions and animation pool, for the placement steps
// both games share. Indices are used as they are given.
#pragma once

#include "oa/kingdoms/sim/features/objects.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/sim/features_shared/placement.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::sim::features {

/// Reads and changes the match for the shared steps.
struct PlacementAccess {
    using CellIndex = oa::sim::features_shared::CellIndex;
    using Definition = KingdomsFeature;
    using Record = FeatureAnimation;
    using Point = map::CellPoint;
    using Angles = core::battle::AxisAngles;
    using Pose = oa::sim::features_shared::Pose<Point, Angles>;
    static constexpr uint16_t first_reserved = map::feature_index_limit;
    static constexpr uint8_t no_seat = 10;
    static constexpr bool reclaim_clears_indestructible = true;
    static constexpr uint16_t record_mark = 0x0800;
    static constexpr uint8_t reclaimed_bit = 2;

    FeatureObjects& objects;

    /// Returns the map's width in cells.
    int32_t columns() const noexcept { return objects.game.map_tiles_x; }

    /// Returns the map's depth in cells.
    int32_t rows() const noexcept { return objects.game.map_tiles_y; }

    /// Returns the plot at an index.
    map::MapPlot* cell(CellIndex index) const noexcept { return objects.plots.data() + index; }

    /// Returns the index of a plot of this match.
    CellIndex index_of(const map::MapPlot* plot) const noexcept {
        return plot - objects.plots.data();
    }

    /// Returns the index of the plot at a column and row, or off_map.
    CellIndex index_at(int32_t x, int32_t z) const {
        const auto* plot = map::map_plot_cell(objects.game, objects.plots, x, z);
        return plot ? index_of(plot) : oa::sim::features_shared::off_map;
    }

    /// Returns the definition a feature word names.
    const KingdomsFeature* definition(uint16_t word) const noexcept {
        return objects.definitions.data() + word;
    }

    /// Tests for a feature drawn as a picture, which has no model.
    static bool is_picture(const KingdomsFeature& definition) noexcept {
        return (definition.flags & OA_KINGDOMS_FEATURE_PICTURE) != 0;
    }

    /// Tests for a feature that only a forced removal clears.
    static bool is_indestructible(const KingdomsFeature& definition) noexcept {
        return (definition.flags & OA_KINGDOMS_FEATURE_INDESTRUCTIBLE) != 0;
    }

    /// A reclaimed feature leaves nothing behind.
    static uint16_t reclaimed_form(const KingdomsFeature&) noexcept { return map::feature_none; }

    /// Tests whether the plot's slot word names an animation.
    static bool has_record(const map::MapPlot& plot) noexcept {
        return (plot.marks & record_mark) != 0;
    }

    /// Sets or clears the mark has_record tests.
    static void set_has_record(map::MapPlot& plot, bool on) noexcept {
        plot.marks =
            static_cast<uint16_t>(on ? plot.marks | record_mark : plot.marks & ~record_mark);
    }

    /// Reads the animation slot, or the way back to the anchor.
    static uint16_t slot_word(const map::MapPlot& plot) noexcept {
        return static_cast<uint16_t>(plot.back_z | (plot.back_x << 8));
    }

    /// Writes the word slot_word reads, low byte first.
    static void set_slot_word(map::MapPlot& plot, uint16_t word) noexcept {
        plot.back_z = static_cast<uint8_t>(word);
        plot.back_x = static_cast<uint8_t>(word >> 8);
    }

    /// Keeps the placing seat in the plot's metal byte.
    static void set_seat(map::MapPlot& plot, uint8_t seat) noexcept { plot.metal = seat; }

    /// Returns the animation in a slot.
    FeatureAnimation* record(uint16_t slot) const noexcept {
        return objects.animations.data() + slot;
    }

    /// Tests whether the animation belongs to a feature being reclaimed.
    static bool was_reclaimed(const FeatureAnimation& animation) noexcept {
        return (animation.allow & reclaimed_bit) != 0;
    }

    /// Reads where the animation's model stands and how it is turned.
    static Pose pose(const FeatureAnimation& animation) noexcept {
        return {
            {animation.pos_x, animation.pos_y, animation.pos_z},
            {animation.angle_xy, animation.angle_xz, animation.angle_yz}
        };
    }

    /// Places and turns the animation's model.
    static void set_pose(FeatureAnimation& animation, const Pose& pose) noexcept {
        animation.pos_x = pose.position.x;
        animation.pos_y = pose.position.y;
        animation.pos_z = pose.position.z;
        animation.angle_xy = pose.angles.xy;
        animation.angle_xz = pose.angles.xz;
        animation.angle_yz = pose.angles.yz;
    }

    /// Names the feature and its anchor, and clears its damage.
    static void
    begin_record(FeatureAnimation& animation, uint16_t word, int16_t x, int16_t z) noexcept {
        animation.definition = word;
        animation.damage = 0;
        animation.cell_x = x;
        animation.cell_z = z;
    }

    /// Finds the footprint's centre on the ground.
    Point centre(int16_t x, int16_t z, const KingdomsFeature& definition) const;
    /// Takes a free animation slot.
    oa::sim::features_shared::Claim<FeatureAnimation> take_record() const;
    /// Creates the model, with a bounding radius equal to half the footprint
    /// diagonal, and lets the animation accept the definition's orders.
    void create_model(FeatureAnimation& animation, const KingdomsFeature& definition) const;
    /// Releases the model and effect and moves the animation onto the free list.
    void release(uint16_t slot, const KingdomsFeature& definition) const;
    /// Retires every sacred site at the feature's anchor.
    void before_removal(CellIndex index, const KingdomsFeature& definition) const;
    /// Adds the sacred site of a feature that is one.
    void after_placement(CellIndex index, const KingdomsFeature& definition, const Point*) const;
    /// Updates movement costs after the entire footprint has changed.
    void footprint_changed(CellIndex index, const KingdomsFeature& definition) const;
};

} // namespace oa::kingdoms::sim::features
