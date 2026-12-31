// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature placement, map lookup and removal.
#include "oa/kingdoms/sim/features/objects.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/features.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "placement_access.hpp"

namespace oa::kingdoms::sim::features {
namespace {

constexpr int cell_shift = 20;
constexpr int fixed_shift = 16;
constexpr uint8_t retained_flags = 0x8c;
constexpr uint8_t reclaim = 0x10;
constexpr uint8_t resurrect = 0x20;
constexpr uint8_t animate = 0x40;

/// Packs a column and row, or a width and depth, into one word.
uint32_t pack(uint16_t x, uint16_t z) noexcept {
    return x | (static_cast<uint32_t>(z) << 16);
}

/// Returns a cell's column and row in the match terrain.
movement::PathTile tile_of(const FeatureObjects& objects, PlacementAccess::CellIndex index) {
    const auto width = objects.game.map_tiles_x;
    return {static_cast<uint16_t>(index % width), static_cast<uint16_t>(index / width)};
}

/// Returns the fixed-point position at a number of half cells from the origin.
int32_t half_cells(int32_t count) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(count) << (cell_shift - 1));
}

/// Tests for a nonzero sacred site value, excluding unordered values.
bool is_site(float value) noexcept {
    return value > 0 || value < 0;
}

/// The match's definitions, ground and placement, for the wreck step both
/// games share. A word past the definitions ends the program.
struct WreckAccess {
    using CellIndex = PlacementAccess::CellIndex;
    using Record = FeatureAnimation;
    using Point = map::CellPoint;
    using Angles = core::battle::AxisAngles;
    static constexpr uint16_t first_reserved = map::feature_index_limit;

    FeatureObjects& objects;

    const KingdomsFeature* wreck_form(uint16_t word) const {
        if (word >= objects.definitions.size())
            not_implemented("wreck chain definition");
        return &objects.definitions[word];
    }

    CellIndex index_at(int32_t x, int32_t z) const {
        return PlacementAccess{objects}.index_at(x, z);
    }

    int32_t ground_height(const Point& at) const {
        return map::map_ground_height(objects.game, objects.plots, at);
    }

    int32_t sea_level() const noexcept { return objects.game.sea_level; }

    FeatureAnimation*
    place(CellIndex anchor, uint16_t word, const PlacementAccess::Pose& pose, uint8_t seat) const {
        if (word >= objects.definitions.size())
            not_implemented("wreck definition");
        return net_place_map_object(
            objects, objects.plots.data() + anchor, word, &pose.position, &pose.angles, seat
        );
    }

    static void sink(FeatureAnimation& animation, int32_t speed) noexcept {
        animation.velocity_y = speed;
        animation.velocity_z = 0;
    }

    /// Starts the decay of a wreck on land, and the fall of one above it when the rule is on.
    void rest(FeatureAnimation& animation) const {
        const Point at{animation.pos_x, animation.pos_y, animation.pos_z};
        if (objects.airborne_wrecks_fall &&
            !(objects.definitions[animation.definition].flags & OA_KINGDOMS_FEATURE_PICTURE) &&
            animation.velocity_x == 0 && animation.velocity_y == 0 && animation.velocity_z == 0)
            animation.velocity_y =
                oa::sim::features_shared::first_fall_speed(at.y, ground_height(at));
        animation.sink_ticks = 0;
        animation.decompose_time = objects.definitions[animation.definition].decompose_time;
    }
};

} // namespace

map::CellPoint
PlacementAccess::centre(int16_t x, int16_t z, const KingdomsFeature& definition) const {
    return sim_feature_centre(
        objects.game,
        objects.plots,
        pack(static_cast<uint16_t>(x), static_cast<uint16_t>(z)),
        definition
    );
}

oa::sim::features_shared::Claim<FeatureAnimation> PlacementAccess::take_record() const {
    const int32_t slot = sim_take_feature_slot(objects);
    if (slot >= OA_KINGDOMS_FEATURE_ANIM_COUNT)
        return {};
    return {&objects.animations[static_cast<std::size_t>(slot)], static_cast<uint16_t>(slot)};
}

void PlacementAccess::create_model(
    FeatureAnimation& animation, const KingdomsFeature& definition
) const {
    const auto& hooks = objects.hooks;
    if (!hooks.create_model)
        not_implemented("create feature model");
    animation.model = hooks.create_model(hooks.context, definition.model, definition.palette);
    const auto radius = static_cast<int32_t>(oa::base::game_math::distance(
        half_cells(definition.footprint_x),
        half_cells(definition.footprint_z),
        oa::base::game_math::SumOfSquares{}
    ));
    const FeatureBounds bounds{
        objects.game.feature_unit,
        radius,
        definition.height << fixed_shift,
        (radius >> fixed_shift) / 4
    };
    if (!hooks.bind_bounds)
        not_implemented("bind feature bounds");
    hooks.bind_bounds(hooks.context, animation.model, bounds);
    if (definition.flags & OA_KINGDOMS_FEATURE_RECLAIMABLE)
        animation.allow |= reclaim;
    if (definition.flags & OA_KINGDOMS_FEATURE_RESURRECTABLE)
        animation.allow |= resurrect;
    if (definition.flags & OA_KINGDOMS_FEATURE_ANIMATABLE)
        animation.allow |= animate;
}

void PlacementAccess::release(uint16_t slot, const KingdomsFeature& definition) const {
    auto& animation = objects.animations[slot];
    const auto& hooks = objects.hooks;
    if (!is_picture(definition)) {
        if (!hooks.release_model)
            not_implemented("release feature model");
        hooks.release_model(hooks.context, animation.model);
        animation.model = 0;
    }
    if (animation.effect) {
        if (!hooks.release_effect)
            not_implemented("release feature effect");
        hooks.release_effect(hooks.context, animation.effect, 1);
    }
    int32_t free_head = static_cast<int32_t>(objects.game.feature_extra);
    sim_unlink_feature_slot(objects.animations.data(), slot, &free_head, objects.game);
    objects.game.feature_extra = static_cast<uint32_t>(free_head);
}

void PlacementAccess::before_removal(CellIndex index, const KingdomsFeature& definition) const {
    if (!is_site(definition.sacred_site))
        return;
    const auto tile = tile_of(objects, index);
    for (auto& site : objects.sites.first(objects.site_count)) {
        if (site.tile.column == tile.column && site.tile.row == tile.row)
            site.live = 0;
    }
}

void PlacementAccess::after_placement(
    CellIndex index, const KingdomsFeature& definition, const Point*
) const {
    if (!is_site(definition.sacred_site))
        return;
    if (objects.site_count >= objects.sites.size())
        not_implemented("shore site list full");
    auto& site = objects.sites[objects.site_count++];
    movement::sim_clear_sample_24(site);
    site.live = 1;
    site.tile = tile_of(objects, index);
}

void PlacementAccess::footprint_changed(CellIndex index, const KingdomsFeature& definition) const {
    if (!objects.hooks.stamp)
        not_implemented("feature movement costs");
    const auto tile = tile_of(objects, index);
    objects.hooks.stamp(
        objects.hooks.context,
        pack(tile.column, tile.row),
        pack(definition.footprint_x, definition.footprint_z)
    );
}

uint16_t sim_feature_at_point(
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    std::span<const KingdomsFeature> definitions,
    const map::CellPoint& point,
    uint32_t* cell,
    uint32_t* footprint
) {
    int32_t x = point.x >> cell_shift;
    int32_t z = point.z >> cell_shift;
    const auto* plot = map::map_plot_cell(game, plots, x, z);
    if (plot && plot->feature == map::feature_continuation) {
        x -= plot->back_x;
        z -= plot->back_z;
        plot = map::map_plot_cell(game, plots, x, z);
    }
    if (!plot || plot->feature >= map::feature_index_limit)
        return map::feature_none;
    if (cell)
        *cell = pack(static_cast<uint16_t>(x), static_cast<uint16_t>(z));
    if (footprint) {
        if (plot->feature >= definitions.size())
            not_implemented("feature definition");
        const auto& definition = definitions[plot->feature];
        *footprint = pack(definition.footprint_x, definition.footprint_z);
    }
    return plot->feature;
}

map::CellPoint sim_feature_centre(
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    uint32_t cell,
    const KingdomsFeature& definition
) {
    map::CellPoint centre{
        half_cells(2 * static_cast<int16_t>(cell) + static_cast<int16_t>(definition.footprint_x)),
        0,
        half_cells(
            2 * static_cast<int16_t>(cell >> 16) + static_cast<int16_t>(definition.footprint_z)
        )
    };
    const auto height = map::map_ground_height(game, plots, centre);
    centre.y = static_cast<int32_t>(static_cast<uint32_t>(height) << fixed_shift);
    return centre;
}

int32_t sim_take_feature_slot(FeatureObjects& objects) {
    const int32_t slot = static_cast<int32_t>(objects.game.feature_extra);
    if (slot == feature_link_none)
        return OA_KINGDOMS_FEATURE_ANIM_COUNT;
    int32_t active_head = objects.game.feature_index;
    sim_unlink_feature_slot(objects.animations.data(), slot, &active_head, objects.game);
    objects.game.feature_index = active_head;
    auto& animation = objects.animations[static_cast<std::size_t>(slot)];
    animation.allow &= retained_flags;
    animation.phase = 0;
    animation.state = 0;
    animation.sink_ticks = 0;
    animation.decompose_time = 0;
    animation.model = 0;
    animation.effect = 0;
    animation.back_flame.sequence = 0;
    animation.front_flame.sequence = 0;
    return slot;
}

int32_t net_test_feature_cell(FeatureObjects& objects, map::MapPlot* plot, uint32_t force) {
    if (!plot)
        return 0;
    PlacementAccess access{objects};
    return oa::sim::features_shared::clear(access, access.index_of(plot), force != 0) ? 1 : 0;
}

FeatureAnimation* net_place_map_object(
    FeatureObjects& objects,
    map::MapPlot* plot,
    uint16_t index,
    const map::CellPoint* point,
    const core::battle::AxisAngles* angles,
    uint8_t metal
) {
    if (!plot)
        return nullptr;
    PlacementAccess access{objects};
    return oa::sim::features_shared::place(
        access, access.index_of(plot), index, point, angles, metal
    );
}

void sim_place_unit_remains(
    FeatureObjects& objects,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    int32_t level,
    int32_t effect,
    uint8_t stone,
    uint8_t frozen
) {
    const uint16_t first = stone    ? definition.stone
                           : frozen ? definition.frozen
                                    : definition.corpse;
    const map::CellPoint point{unit.pos_x, unit.pos_y, unit.pos_z};
    WreckAccess access{objects};
    const auto wreck = oa::sim::features_shared::place_wreck(
        access,
        first,
        level,
        unit.cell[0] + definition.corpse_adjust_x,
        unit.cell[1] + definition.corpse_adjust_z,
        {point,
         {static_cast<int16_t>(unit.bank),
          static_cast<int16_t>(unit.heading),
          static_cast<int16_t>(unit.pitch)}},
        unit.seat_byte,
        !(definition.trait_flags & OA_KINGDOMS_TRAIT_FEATURE)
    );
    if (effect && wreck.smokes)
        core::units::sim_effect_column(point, 15, 900, 9);
}

} // namespace oa::kingdoms::sim::features
