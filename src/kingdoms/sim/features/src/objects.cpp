// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature placement, map lookup and removal.
#include "oa/kingdoms/sim/features/objects.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/features.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"

namespace oa::kingdoms::sim::features {
namespace {

constexpr uint16_t animation_mark = 0x0800;
constexpr uint16_t special_cell = 0xfffc;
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

/// Returns a plot's column and row in the match terrain.
movement::PathTile tile_of(const FeatureObjects& objects, const map::MapPlot* plot) {
    const auto index = plot - objects.plots.data();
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

/// Updates movement costs after the entire footprint has changed.
void stamp(
    const FeatureObjects& objects, movement::PathTile tile, const KingdomsFeature& definition
) {
    if (!objects.hooks.stamp)
        not_implemented("feature movement costs");
    objects.hooks.stamp(
        objects.hooks.context,
        pack(tile.column, tile.row),
        pack(definition.footprint_x, definition.footprint_z)
    );
}

/// Clears the feature and slot mark only. The slot or continuation bytes remain.
void erase(map::MapPlot& plot) noexcept {
    plot.feature = map::feature_none;
    plot.marks &= static_cast<uint16_t>(~animation_mark);
}

/// Releases resources and moves the animation back onto the free list.
void release_slot(
    FeatureObjects& objects, const map::MapPlot& plot, const KingdomsFeature& definition
) {
    const int32_t slot = plot.back_z | (plot.back_x << 8);
    auto& animation = objects.animations[static_cast<std::size_t>(slot)];
    const auto& hooks = objects.hooks;
    if ((definition.flags & OA_KINGDOMS_FEATURE_PICTURE) == 0) {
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

/// Creates the model with a bounding radius equal to half the footprint diagonal.
void create_model(
    const FeatureObjects& objects, FeatureAnimation& animation, const KingdomsFeature& definition
) {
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

} // namespace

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
    const int32_t stride = objects.game.map_tiles_x;
    if (plot->feature == map::feature_continuation)
        plot -= plot->back_z * stride + plot->back_x;
    if (plot->feature >= map::feature_index_limit)
        return 0;
    const auto& definition = objects.definitions[plot->feature];
    if (!force && (definition.flags & OA_KINGDOMS_FEATURE_INDESTRUCTIBLE))
        return 0;

    const auto tile = tile_of(objects, plot);
    if (is_site(definition.sacred_site)) {
        for (auto& site : objects.sites.first(objects.site_count)) {
            if (site.tile.column == tile.column && site.tile.row == tile.row)
                site.live = 0;
        }
    }
    if (plot->marks & animation_mark)
        release_slot(objects, *plot, definition);
    erase(*plot);
    for (int32_t z = 0; z < static_cast<int16_t>(definition.footprint_z); ++z) {
        for (int32_t x = 0; x < static_cast<int16_t>(definition.footprint_x); ++x) {
            auto& part = plot[z * stride + x];
            if (part.feature == map::feature_continuation)
                erase(part);
        }
    }
    stamp(objects, tile, definition);
    return 1;
}

FeatureAnimation* net_place_map_object(
    FeatureObjects& objects,
    map::MapPlot* plot,
    uint16_t index,
    const map::CellPoint* point,
    const core::battle::AxisAngles* angles,
    uint8_t metal
) {
    if (!plot || index == map::feature_none)
        return nullptr;
    if (index == special_cell) {
        plot->feature = index;
        return nullptr;
    }
    const auto& definition = objects.definitions[index];
    const auto tile = tile_of(objects, plot);
    const auto width = static_cast<int16_t>(definition.footprint_x);
    const auto depth = static_cast<int16_t>(definition.footprint_z);
    const auto stride = objects.game.map_tiles_x;
    const auto x = static_cast<int16_t>(tile.column);
    const auto z = static_cast<int16_t>(tile.row);
    if (x + width > stride || z + depth > objects.game.map_tiles_y)
        return nullptr;
    for (int32_t row = 0; row < depth; ++row) {
        for (int32_t col = 0; col < width; ++col) {
            auto* part = plot + row * stride + col;
            if (part->feature != map::feature_none && !net_test_feature_cell(objects, part, 0))
                return nullptr;
        }
    }

    FeatureAnimation* placed = nullptr;
    if (definition.flags & OA_KINGDOMS_FEATURE_PICTURE) {
        plot->marks &= static_cast<uint16_t>(~animation_mark);
        plot->back_z = 0;
        plot->back_x = 0;
    } else {
        const int32_t slot = sim_take_feature_slot(objects);
        if (slot >= OA_KINGDOMS_FEATURE_ANIM_COUNT)
            return nullptr;
        placed = &objects.animations[static_cast<std::size_t>(slot)];
        placed->definition = index;
        placed->damage = 0;
        placed->cell_x = x;
        placed->cell_z = z;
        const auto position =
            point ? *point
                  : sim_feature_centre(
                        objects.game, objects.plots, pack(tile.column, tile.row), definition
                    );
        placed->pos_x = position.x;
        placed->pos_y = position.y;
        placed->pos_z = position.z;
        placed->angle_xy = angles ? angles->xy : 0;
        placed->angle_xz = angles ? angles->xz : 0;
        placed->angle_yz = angles ? angles->yz : 0;
        create_model(objects, *placed, definition);
        plot->marks |= animation_mark;
        plot->back_z = static_cast<uint8_t>(slot);
        plot->back_x = static_cast<uint8_t>(slot >> 8);
    }
    plot->feature = index;
    if (is_site(definition.sacred_site)) {
        if (objects.site_count >= objects.sites.size())
            not_implemented("shore site list full");
        auto& site = objects.sites[objects.site_count++];
        movement::sim_clear_sample_24(site);
        site.live = 1;
        site.tile = tile;
    }

    plot->metal = metal;
    for (int32_t row = 0; row < depth; ++row) {
        for (int32_t col = 0; col < width; ++col) {
            if (!row && !col)
                continue;
            auto& part = plot[row * stride + col];
            part.marks &= static_cast<uint16_t>(~animation_mark);
            part.feature = map::feature_continuation;
            part.back_z = static_cast<uint8_t>(row);
            part.back_x = static_cast<uint8_t>(col);
        }
    }
    stamp(objects, tile, definition);
    return placed;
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
    uint16_t index = stone ? definition.stone : frozen ? definition.frozen : definition.corpse;
    while (index < map::feature_index_limit && level > 1) {
        if (index >= objects.definitions.size())
            not_implemented("wreck chain definition");
        index = objects.definitions[index].dead_feature;
        --level;
    }
    if (index >= map::feature_index_limit)
        return;
    const int32_t x = unit.cell[0] + definition.corpse_adjust_x;
    const int32_t z = unit.cell[1] + definition.corpse_adjust_z;
    const auto* anchor = map::map_plot_cell(objects.game, objects.plots, x, z);
    if (!anchor)
        return;
    if (index >= objects.definitions.size())
        not_implemented("wreck definition");
    auto* plot = objects.plots.data() + (anchor - objects.plots.data());
    const map::CellPoint point{unit.pos_x, unit.pos_y, unit.pos_z};
    const core::battle::AxisAngles angles{
        static_cast<int16_t>(unit.bank),
        static_cast<int16_t>(unit.heading),
        static_cast<int16_t>(unit.pitch)
    };
    const auto height = map::map_ground_height(objects.game, objects.plots, point);
    auto* placed = net_place_map_object(objects, plot, index, &point, &angles, unit.seat_byte);
    if (placed) {
        if (height <= objects.game.sea_level) {
            if (!(definition.trait_flags & OA_KINGDOMS_TRAIT_FEATURE)) {
                constexpr int32_t sinking_speed = -11468;
                placed->velocity_y = sinking_speed;
                placed->velocity_z = 0;
            }
            return;
        }
        placed->sink_ticks = 0;
        placed->decompose_time = objects.definitions[placed->definition].decompose_time;
    }
    if (effect)
        core::units::sim_effect_column(point, 15, 900, 9);
}

} // namespace oa::kingdoms::sim::features
