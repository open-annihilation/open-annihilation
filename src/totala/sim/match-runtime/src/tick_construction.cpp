// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "tick_internal.hpp"
#include "oa/sim/occupancy_shared/placement.hpp"

#include <cstdint>

namespace oa::sim::match_runtime {

namespace {
namespace placement = oa::sim::occupancy_shared;

/// Reads the claim marks and the features of a building site's plots, each
/// by its row-major index.
template <class MakesWay>
struct SiteFeatures {
    const sim::spatial_state::World& spatial;
    /// Whether the building on a plot is replaced by the new one.
    const MakesWay& makes_way;

    bool claimed(std::size_t index) const {
        return sim::spatial_state::plot_claimed_by_yard(spatial, index) && !makes_way(index);
    }

    bool blocking(std::size_t index) const {
        return sim::spatial_state::plot_feature_blocks(spatial, index);
    }

    bool indestructible(std::size_t index) const {
        return sim::spatial_state::plot_indestructible_feature(spatial, index);
    }

    /// One geothermal cell is enough for the whole yard.
    std::optional<int32_t> site_area(std::size_t index) const {
        if (sim::spatial_state::plot_geo_feature(spatial, index))
            return 1;
        return std::nullopt;
    }
};

// Stands in, as an 'o' cell, where a yard map is shorter than the footprint.
constexpr uint8_t yard_default_cell = 0x2f;
} // namespace

std::optional<uint8_t> Match::building_site(
    uint16_t type,
    int32_t cell_x,
    int32_t cell_z,
    uint16_t skip_unit,
    uint8_t placing_player,
    const BuildSiteOptions& options
) const {
    if (type == 0 || type >= world_.types.size())
        return std::nullopt;
    // Facing east or west swaps the footprint's width and depth.
    const auto facing = build_facing(type, options.facing);
    const bool turned = (facing & 1U) != 0;
    const auto fx = static_cast<int32_t>(
        turned ? world_.types[type].footprint_z : world_.types[type].footprint_x
    );
    const auto fz = static_cast<int32_t>(
        turned ? world_.types[type].footprint_x : world_.types[type].footprint_z
    );
    const placement::Footprint area{cell_x, cell_z, fx, fz};
    if (!area.fits(spatial_, 1))
        return std::nullopt;
    bool in_sight = true;
    // orders.build-site-kickout place-over-own-units: the placing player's
    // own units with a movement object leave the build cursor's site open.
    const bool own_units_pass = placing_player != no_placing_player &&
                                rules().orders.build_site_kickout.place_over_own_units;
    const auto placer_moves_off = [&](uint16_t slot) {
        const Unit* unit = world_unit_at(&state(), slot);
        return unit != nullptr && unit->owner_index == placing_player &&
               ground_runtime(slot) != nullptr;
    };
    if (placing_player != no_placing_player) {
        const auto corner = static_cast<std::size_t>(cell_z) * input_.map.attribute_width +
                            static_cast<std::size_t>(cell_x);
        const uint32_t corner_height =
            corner < input_.map.attributes.size() ? input_.map.attributes[corner].height : 0u;
        const std::array<uint32_t, 3> centre{
            static_cast<uint32_t>((cell_x * 2 + fx) * 0x80000),
            corner_height << 16,
            static_cast<uint32_t>((cell_z * 2 + fz) * 0x80000)
        };
        // The build cursor leaves mapped_player unset and reads the viewpoint.
        // A brain names its seat, and then the centre must lie on ground that
        // seat has explored.
        const uint8_t explored_by = options.mapped_player == no_site_units_player
                                        ? sight_.viewpoint_player
                                        : options.mapped_player;
        // A brain's check reads what its seat reads: for a replay seat, its
        // recorded player's own view rather than the whole map playback shows.
        if (options.seat_view) {
            if (!seat_explored(explored_by, centre))
                return std::nullopt;
            in_sight = seat_sees_point(placing_player, centre);
        } else {
            if (!player_mapped(explored_by, centre))
                return std::nullopt;
            in_sight = point_visible(placing_player, centre);
        }
    }
    // The building that makes way first (ui.extractor-upgrade) leaves its
    // cells open, those it claimed included.
    const Unit* replaced =
        options.replaced_unit != 0 ? world_unit_at(&state(), options.replaced_unit) : nullptr;
    const auto under_replaced = [this, replaced](std::size_t index) {
        if (replaced == nullptr)
            return false;
        const auto x = static_cast<int32_t>(index % spatial_.terrain_width);
        const auto z = static_cast<int32_t>(index / spatial_.terrain_width);
        return x >= replaced->cell_x && z >= replaced->cell_z &&
               x < replaced->cell_x + replaced->footprint_x &&
               z < replaced->cell_z + replaced->footprint_z;
    };
    std::span<const uint8_t> yard;
    uint8_t max_slope = 255;
    int16_t max_water_depth = 10000, min_water_depth = -10000;
    int8_t waterline = 0;
    if (type < input_.fields.size()) {
        yard = build_yard(type, facing);
        if (const auto* meta = input_.fields[type].runtime_metadata) {
            max_slope = meta->max_slope;
            max_water_depth = meta->max_water_depth;
            min_water_depth = meta->min_water_depth;
        }
        if (const auto* definition = input_.fields[type].definition)
            waterline = definition->waterline;
    }
    // A mobile unit of the placer can move off even when hidden or skipped.
    const auto blocked = [&](std::size_t index, bool visible) {
        const auto slot = spatial_.plots[index].ground;
        if (slot == sim::spatial_state::no_unit || own_mobile_unit(slot, options.own_units_player))
            return false;
        if (own_units_pass && placer_moves_off(slot)) {
            if (options.over_own_units != nullptr)
                *options.over_own_units = true;
            return false;
        }
        return slot != skip_unit && visible && !under_replaced(index);
    };
    return placement::building_site(
        spatial_,
        area,
        yard,
        {max_slope, max_water_depth, min_water_depth, waterline, yard_default_cell},
        in_sight,
        SiteFeatures{spatial_, under_replaced},
        blocked
    );
}

uint8_t
Match::footprint_height(uint16_t type, int32_t cell_x, int32_t cell_z, uint8_t facing) const {
    if (type == 0 || type >= world_.types.size())
        return 0;
    std::span<const uint8_t> yard;
    int8_t waterline = 0;
    const auto turn = build_facing(type, facing);
    if (type < input_.fields.size()) {
        yard = build_yard(type, turn);
        if (const auto* definition = input_.fields[type].definition)
            waterline = definition->waterline;
    }
    const bool turned = (turn & 1U) != 0;
    return sim::spatial_state::footprint_build_height(
        turned ? world_.types[type].footprint_z : world_.types[type].footprint_x,
        turned ? world_.types[type].footprint_x : world_.types[type].footprint_z,
        yard,
        waterline,
        cell_x,
        cell_z,
        spatial_
    );
}

void Match::snap_to_build_grid(uint16_t type, FixedVec3& position) const {
    const auto& world = state();
    if (type == 0 || type >= world.unit_def_count)
        return;
    const auto& def = world.unit_defs[type];
    auto x = position.x;
    auto y = position.y;
    auto z = position.z;
    build_site::snap_to_build_grid(
        def,
        def.bm_code,
        x,
        y,
        z,
        *this,
        [type](const Match& match, const UnitDef&, build_site::Origin origin) {
            return match.footprint_height(type, origin.x, origin.z);
        }
    );
    position = {x, y, z};
}

uint16_t Match::feature_word_under(
    const sim::ground_orders::Point& point, int16_t* origin_x, int16_t* origin_z
) const {
    const auto plot_index = [&](int32_t cell_x, int32_t cell_z) -> std::optional<std::size_t> {
        if (cell_x < 0 || cell_z < 0 || static_cast<uint32_t>(cell_x) >= spatial_.terrain_width ||
            static_cast<uint32_t>(cell_z) >= spatial_.terrain_height)
            return std::nullopt;
        const auto index = static_cast<std::size_t>(cell_z) * spatial_.terrain_width +
                           static_cast<std::size_t>(cell_x);
        if (index >= spatial_.map_plots.size())
            return std::nullopt;
        return index;
    };
    auto cell_x = static_cast<int16_t>(point[0] >> 20);
    auto cell_z = static_cast<int16_t>(point[2] >> 20);
    auto index = plot_index(cell_x, cell_z);
    if (!index)
        return sim::spatial_state::no_feature;
    if (sim::spatial_state::plot_feature_word(spatial_, *index) ==
        sim::spatial_state::feature_continuation) {
        cell_x = static_cast<int16_t>(
            cell_x - sim::spatial_state::plot_feature_back_x(spatial_, *index)
        );
        cell_z = static_cast<int16_t>(
            cell_z - sim::spatial_state::plot_feature_back_z(spatial_, *index)
        );
        index = plot_index(cell_x, cell_z);
        if (!index)
            return sim::spatial_state::no_feature;
    }
    const auto word = sim::spatial_state::plot_feature_word(spatial_, *index);
    if (word >= sim::spatial_state::first_reserved_feature)
        return sim::spatial_state::no_feature;
    if (origin_x != nullptr)
        *origin_x = cell_x;
    if (origin_z != nullptr)
        *origin_z = cell_z;
    return word;
}

bool Match::site_clear_for(
    uint16_t type,
    int32_t cell_x,
    int32_t cell_z,
    uint16_t skip_unit,
    uint8_t occupancy_kind,
    uint8_t facing
) const {
    const auto oob = occupancy_kind == 2;
    if (type == 0 || type >= world_.types.size())
        return oob;
    // A building facing east or west has its footprint's width and depth swapped.
    const bool turned = (build_facing(type, facing) & 1U) != 0;
    const auto fx = static_cast<int32_t>(
        turned ? world_.types[type].footprint_z : world_.types[type].footprint_x
    );
    const auto fz = static_cast<int32_t>(
        turned ? world_.types[type].footprint_x : world_.types[type].footprint_z
    );
    const auto width = static_cast<int32_t>(spatial_.terrain_width);
    const auto height = static_cast<int32_t>(spatial_.terrain_height);
    // Packed cell_x/cell_z >= 0 and footprint inside the far border.
    if (cell_x < 0 || cell_z < 0 || width <= cell_x + fx || height <= cell_z + fz)
        return oob;
    if (world_.types[type].bm_code == 0)
        return building_site_clear(type, cell_x, cell_z, 0, {facing});
    if (occupancy_kind != 1)
        return true;
    uint8_t max_slope = 255, max_water_slope = 255;
    int16_t max_water_depth = 10000, min_water_depth = -10000;
    if (type < input_.fields.size()) {
        if (const auto* meta = input_.fields[type].runtime_metadata) {
            max_slope = meta->max_slope;
            max_water_slope = meta->max_water_slope;
            max_water_depth = meta->max_water_depth;
            min_water_depth = meta->min_water_depth;
        }
    }
    const auto sea = static_cast<int32_t>(spatial_.sea_level);
    for (int32_t row = 0; row < fz; ++row) {
        for (int32_t column = 0; column < fx; ++column) {
            const auto index = static_cast<std::size_t>(cell_z + row) * spatial_.terrain_width +
                               static_cast<std::size_t>(cell_x + column);
            if (sim::spatial_state::plot_feature_blocks(spatial_, index))
                return false;
            const auto ground = spatial_.plots[index].ground;
            if (ground != sim::spatial_state::no_unit && ground != skip_unit)
                return false;
            const auto low =
                static_cast<int32_t>(sim::spatial_state::plot_low_height(spatial_, index));
            const auto high =
                static_cast<int32_t>(sim::spatial_state::plot_high_height(spatial_, index));
            if (low < sea - static_cast<int32_t>(max_water_depth))
                return false;
            if (sea - static_cast<int32_t>(min_water_depth) < high)
                return false;
            const auto slope = high - low;
            if (static_cast<int32_t>(max_slope) < slope) {
                if (sea <= low)
                    return false;
                if (static_cast<int32_t>(max_water_slope) < slope)
                    return false;
            }
        }
    }
    return true;
}

} // namespace oa::sim::match_runtime
