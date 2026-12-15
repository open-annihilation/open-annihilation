// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/spatial_state/spatial.hpp"

#include "oa/sim/occupancy_shared.hpp"

#include <functional>
#include <algorithm>
#include <cstdint>
#include <limits>

namespace oa::sim::spatial_state {
namespace {
namespace shared = oa::sim::occupancy_shared;
using shared::BucketIndex;
using shared::Cell;
using shared::Change;
using shared::Layer;

/// Checks the sizes used in plot and bucket indexing.
bool valid(const World& w) {
    const auto plots = static_cast<uint64_t>(w.terrain_width) * w.terrain_height;
    const auto buckets = static_cast<uint64_t>(w.bucket_width) * w.bucket_height;
    return plots == w.plots.size() && buckets == w.buckets.size() && !w.units.empty();
}

int32_t signed_word(uint32_t bits) {
    return static_cast<int32_t>(bits);
}

/// Lists a plot of the world's plots in World::written_occupants, or marks
/// the list as lost when it is full; a plot outside them is not listed.
///
/// @param[in,out] world the world whose plots hold the plot
/// @param plot the plot whose ground or air word is written
void note_written_occupant(World& world, const Plot& plot) noexcept {
    const Plot* first = world.plots.data();
    const Plot* end = first + world.plots.size();
    if (std::less<const Plot*>{}(&plot, first) || !std::less<const Plot*>{}(&plot, end))
        return;
    if (world.written_occupant_count >= world.written_occupants.size()) {
        world.written_occupants_lost = true;
        return;
    }
    world.written_occupants[world.written_occupant_count++] = static_cast<uint32_t>(&plot - first);
}

/// Binds spatial records and lazy unit reads to the occupancy walks.
struct Access {
    using Unit = spatial_state::Unit;
    using Plot = spatial_state::Plot;
    using Bucket = spatial_state::Bucket;
    using World = spatial_state::World;
    using Error = spatial_state::Error;
    static constexpr auto structure = masked_footprint_flag;
    static constexpr auto pending = collision_self;
    static constexpr auto other = collision_other;
    static constexpr bool reject_invalid = true;
    static constexpr bool skip_empty_bounds = false;

    static bool valid(const World& world) { return spatial_state::valid(world); }

    static UnitId slot(const Unit& unit) { return unit.id; }

    static Cell cell(const Unit& unit) { return unit.cell; }

    static Cell size(const Unit& unit) { return unit.footprint; }

    static int32_t x(const Unit& unit) { return signed_word(unit.position[0]); }

    static int32_t z(const Unit& unit) { return signed_word(unit.position[2]); }

    static auto yard(const World&, const Unit& unit) { return unit.yard_mask; }

    static bool is_open(const Unit& unit) { return unit.yard_open; }

    static bool foreign(const World&, const Unit& unit, UnitId id) { return id != unit.id; }

    // The spatial grid keeps direct slots, even when a saved link uses a different encoding.
    static UnitId link(const Unit& unit) { return unit.id; }

    static UnitId next(const Unit& unit) { return unit.next_in_bucket; }

    static UnitId child(const Unit& unit) { return unit.first_attachment; }

    static void set_next(Unit& unit, UnitId id) { unit.next_in_bucket = id; }

    static bool carried(const Unit& unit) { return unit.spatial_link_locked; }

    static bool filed(const Unit& unit) { return unit.bucket_linked; }

    static BucketIndex bucket(const Unit& unit, const World&) { return unit.bucket; }

    static void file(Unit& unit, BucketIndex index, World&) {
        unit.bucket = index;
        unit.bucket_linked = true;
    }

    static void unfile(Unit& unit) { unit.bucket_linked = false; }

    static Unit* lookup(World& world, UnitId id) {
        return id < world.units.size() ? &unit_entry(world, id) : nullptr;
    }

    static Unit* linked_unit(World& world, UnitId id) { return lookup(world, id); }

    static bool alive(const Unit&) { return true; }

    static bool yields(const World&, const Unit& unit) {
        constexpr uint8_t yielding_status = 3;
        return unit.owner_object_present && unit.owner_status == yielding_status;
    }

    static Layer layer(const Unit& unit, Change change) {
        constexpr uint32_t ground_kind = 1, air_kind = 2;
        const auto kind = unit.flags & terrain_occupancy_mask;
        if (kind == ground_kind)
            return Layer::ground;
        // A pending non-ground footprint always refreshes the air word.
        return kind == air_kind || change == Change::update ? Layer::air : Layer::none;
    }

    static UnitId occupant(const Plot& plot, Layer layer) {
        return layer == Layer::air ? plot.air : plot.ground;
    }

    static void write(Plot& plot, Layer layer, UnitId slot) {
        if (layer == Layer::air)
            plot.air = slot;
        else
            plot.ground = slot;
    }

    static void note(World& world, const Plot& plot) { note_written_occupant(world, plot); }

    static void mark(World&, Plot& plot, const Unit&, uint8_t, Change change) {
        if (change == Change::insert)
            plot.flags |= plot_claimed;
        else if (change == Change::remove)
            plot.flags &= static_cast<uint8_t>(~plot_claimed);
    }

    static void stamp_tick(Unit& unit, const World& world) {
        if (unit.object_present)
            unit.object_tick = world.tick;
    }

    static void removed(Unit& unit, World& world, Host& host) {
        if (unit.object_present) {
            const auto old_tick = unit.object_tick;
            unit.object_tick = world.tick;
            host.notify_object_footprint_removed(unit, old_tick);
        } else
            host.notify_footprint_changed(unit.cell, unit.footprint);
    }

    static void before_unlink(Unit&, World&, Host&) {}
};

using Operations = shared::Occupancy<Access>;
using Grid = shared::Grid<Access>;
} // namespace

Error occupy(Plot& plot, bool air_layer, Unit& unit, World& world) {
    return Operations::occupy(plot, air_layer ? Layer::air : Layer::ground, unit, world);
}

void begin_fill_round(World& world, Unit& filled) noexcept {
    if (++world.fill_round == 0) {
        for (auto& unit : world.units)
            unit.filled_round = 0;
        world.fill_round = 1;
    }
    filled.filled_round = world.fill_round;
    filled.previous_filled = no_unit;
    world.last_filled = filled.id;
}

Error move_bucket(Unit& unit, std::optional<std::size_t> target, World& world) {
    return Grid::move_bucket(unit, target, world);
}

Error bucket_unlink(Bucket& chain, Unit& unit, World& world) {
    return Grid::bucket_unlink(chain, unit, world);
}

void bucket_push_front(Bucket& chain, Unit& unit) noexcept {
    Grid::bucket_push_front(chain, unit);
}

Error register_unit(Unit& unit, World& world, Host& host) {
    return Operations::register_unit(unit, world, host);
}

bool can_change_yard(const Unit& unit, int32_t value, const World& world) {
    return Operations::can_change_yard(unit, value, world);
}

Error update_occupancy(Unit& unit, World& world) {
    return Operations::update_occupancy(unit, world);
}

bool change_yard(Unit& unit, int32_t value, World& world, Host& host) {
    if (!can_change_yard(unit, value, world))
        return false;
    unit.flags |= collision_self;
    unit.yard_open = (value & 1) != 0;
    if (update_occupancy(unit, world) != Error::none)
        return false;
    host.notify_footprint_changed(unit.cell, unit.footprint);
    return true;
}

bool can_unload_at(
    const Unit& unit,
    int32_t world_x,
    int32_t world_z,
    bool player_sees_cell,
    bool flies_not_amphibious,
    const World& world
) {
    if (!valid(world))
        return false;
    const auto footprint_x = static_cast<int32_t>(unit.footprint[0]);
    const auto footprint_z = static_cast<int32_t>(unit.footprint[1]);
    const auto cell_x = static_cast<int32_t>(
        static_cast<uint32_t>(world_x + footprint_x * -0x80000 + 0x80000) >> 20
    );
    const auto cell_z = static_cast<int32_t>(
        static_cast<uint32_t>(world_z + footprint_z * -0x80000 + 0x80000) >> 20
    );
    if (cell_x < 0 || cell_z < 0)
        return false;
    const auto width = static_cast<int32_t>(world.terrain_width);
    const auto height = static_cast<int32_t>(world.terrain_height);
    if (cell_x + footprint_x >= width || cell_z + footprint_z >= height)
        return false;
    if (!player_sees_cell)
        return true;
    auto floor = static_cast<int32_t>(world.sea_level) - static_cast<int32_t>(unit.max_water_depth);
    if (flies_not_amphibious && floor < static_cast<int32_t>(world.sea_level))
        floor = static_cast<int32_t>(world.sea_level);
    const auto ceiling =
        static_cast<int32_t>(world.sea_level) - static_cast<int32_t>(unit.min_water_depth);
    for (int32_t row = 0; row < footprint_z; ++row)
        for (int32_t column = 0; column < footprint_x; ++column) {
            const auto& plot = world.plots
                                   [static_cast<std::size_t>(cell_z + row) * world.terrain_width +
                                    static_cast<std::size_t>(cell_x + column)];
            if (plot.blocking_feature || (plot.flags & plot_claimed) != 0)
                return false;
            if (plot.ground != no_unit && plot.ground != unit.id)
                return false;
            if (plot.air != no_unit && plot.air != unit.id)
                return false;
            if (static_cast<int32_t>(plot.low_height) < floor)
                return false;
            if (ceiling < static_cast<int32_t>(plot.high_height))
                return false;
            if (static_cast<int32_t>(unit.max_slope) <
                static_cast<int32_t>(plot.high_height) - static_cast<int32_t>(plot.low_height))
                return false;
        }
    return true;
}

std::optional<bool> can_occupy(
    const Unit& unit, UnitId ignored, std::array<int16_t, 2> cell, int32_t mode, const World& world
) {
    if (!valid(world))
        return false;
    return shared::can_occupy(
        world,
        {cell[0], cell[1], unit.footprint[0], unit.footprint[1]},
        unit,
        unit.bm_code != 0,
        mode,
        [ignored](const Plot& plot) {
            return plot.blocking_feature || (plot.ground != no_unit && plot.ground != ignored);
        },
        [](const Unit& type, bool underwater) {
            return underwater ? std::max(type.max_slope, type.max_water_slope) : type.max_slope;
        }
    );
}

bool rectangles_overlap(
    std::array<int16_t, 2> cell,
    std::array<int16_t, 2> size,
    std::array<int16_t, 2> other_cell,
    std::array<int16_t, 2> other_size
) noexcept {
    return shared::rectangles_overlap(cell, size, other_cell, other_size);
}

Error visit_overlapping_units(
    std::array<int16_t, 2> cell,
    std::array<int16_t, 2> footprint,
    World& world,
    Error (*visit)(Unit&, World&, void* context),
    void* context
) {
    return Grid::visit_overlapping_units(cell, footprint, world, [&](Unit& other) {
        return visit(other, world, context);
    });
}

Error refresh_footprint_occupancy(Unit& unit, World& world, Host& host) {
    return Operations::refresh_footprint_occupancy(unit, world, host);
}

Error remove_occupancy(Unit& unit, World& world, Host& host) {
    return Operations::remove_occupancy(unit, world, host);
}

Error remove_unit(Unit& unit, World& world, Host& host) {
    return Operations::remove_unit(unit, world, host);
}

uint8_t footprint_build_height(
    int16_t footprint_x,
    int16_t footprint_z,
    std::span<const uint8_t> yard_mask,
    int8_t waterline,
    int32_t cell_x,
    int32_t cell_z,
    const World& world
) {
    return shared::footprint_build_height(
        {cell_x, cell_z, footprint_x, footprint_z}, yard_mask, waterline, world
    );
}

namespace {
constexpr auto plots_per_bucket_shift = shared::cell_shift;
constexpr uint32_t world_units_per_plot = 16;
constexpr auto fixed_to_bucket_shift = shared::position_shift;

// Buckets along a map side of `plots` plots: its 16.16 extent rounded up.
uint32_t bucket_span(uint32_t plots) {
    const auto extent = (plots * world_units_per_plot) << 16;
    return static_cast<uint32_t>(static_cast<int32_t>(extent + 0x7fffffu) >> fixed_to_bucket_shift);
}

// Walks `count` buckets `stride` apart: each takes the highest value of itself
// and its two neighbours on the line, the last one that of the last pair. The
// values are high_height, or area_high_height when `from_area` is set.
void spread_highest(Bucket* first, uint32_t count, std::size_t stride, bool from_area) {
    const auto value = [from_area](const Bucket& b) {
        return from_area ? b.area_high_height : b.high_height;
    };
    uint8_t pair = 0;
    uint8_t previous = 0;
    Bucket* at = first;
    for (uint32_t i = 1; i < count; ++i) {
        Bucket* next = at + stride;
        pair = std::max(value(*at), value(*next));
        at->area_high_height = std::max(previous, pair);
        previous = pair;
        at = next;
    }
    at->area_high_height = pair;
}
} // namespace

const Bucket& unit_bucket(const World& world, const Unit& unit) noexcept {
    if (unit.bucket_linked)
        return unit.bucket && *unit.bucket < world.buckets.size() ? world.buckets[*unit.bucket]
                                                                  : world.outside_bucket;
    const auto bx = signed_word(unit.position[0]) >> fixed_to_bucket_shift;
    const auto bz = signed_word(unit.position[2]) >> fixed_to_bucket_shift;
    if (bx < 0 || bz < 0 || static_cast<uint32_t>(bx) >= world.bucket_width ||
        static_cast<uint32_t>(bz) >= world.bucket_height)
        return world.outside_bucket;
    return world
        .buckets[static_cast<std::size_t>(bz) * world.bucket_width + static_cast<std::size_t>(bx)];
}

void build_buckets(World& world) {
    world.outside_bucket = Bucket{};
    world.outside_bucket.edges = off_map_bucket_edges;
    const auto width = bucket_span(world.terrain_width);
    const auto height = bucket_span(world.terrain_height);
    world.bucket_width = width;
    world.bucket_height = height;
    world.buckets.assign(static_cast<std::size_t>(width) * height, Bucket{});
    if (width == 0 || height == 0)
        return;
    const auto at = [&](uint32_t x, uint32_t z) -> Bucket& {
        return world.buckets[static_cast<std::size_t>(z) * width + x];
    };
    for (uint32_t x = 0; x < width; ++x) {
        at(x, 0).edges |= bucket_edge_north;
        at(x, height - 1).edges |= bucket_edge_south;
    }
    for (uint32_t z = 0; z < height; ++z) {
        at(0, z).edges |= bucket_edge_west;
        at(width - 1, z).edges |= bucket_edge_east;
    }
    for (auto& b : world.buckets)
        b.high_height = world.sea_level;
    if (world.plots.size() == static_cast<std::size_t>(world.terrain_width) * world.terrain_height)
        for (uint32_t z = 0; z < world.terrain_height; ++z)
            for (uint32_t x = 0; x < world.terrain_width; ++x) {
                auto& b = at(x >> plots_per_bucket_shift, z >> plots_per_bucket_shift);
                b.high_height = std::max(
                    b.high_height,
                    world.plots[static_cast<std::size_t>(z) * world.terrain_width + x].high_height
                );
            }
    for (uint32_t z = 0; z < height; ++z)
        spread_highest(&at(0, z), width, 1, false);
    for (uint32_t x = 0; x < width; ++x)
        spread_highest(&at(x, 0), height, width, true);
}

} // namespace oa::sim::spatial_state
