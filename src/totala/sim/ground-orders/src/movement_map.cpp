// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/ground_orders/movement_map.hpp"
#include <algorithm>
#include "oa/sim/movement_grid.hpp"
#include <limits>
#include <memory>
#include <span>

namespace oa::sim::ground_orders {
namespace {
constexpr uint32_t cells_per_word = 16;

// Whether the grid's words fit in memory's address space.
bool addressable(uint32_t width, uint32_t height) noexcept {
    const auto rows = (uint64_t(height) + cells_per_word - 1) / cells_per_word;
    return uint64_t(width) * rows <= std::numeric_limits<std::size_t>::max();
}

std::size_t words_for(uint32_t width, uint32_t height) noexcept {
    const auto rows = (uint64_t(height) + cells_per_word - 1) / cells_per_word;
    return static_cast<std::size_t>(uint64_t(width) * rows);
}

} // namespace

uint32_t MovementMap::projection_at(uint32_t current_tick) const noexcept {
    return std::max(current_tick, history_ticks_) - history_ticks_;
}

MovementMap::MovementMap(
    uint32_t width,
    uint32_t height,
    int16_t footprint_x,
    int16_t footprint_z,
    MovementMapSampler& sampler
)
    : width_(addressable(width, height) ? width : 0),
      height_(addressable(width, height) ? height : 0), footprint_x_(footprint_x),
      footprint_z_(footprint_z), sampler_(&sampler), cells_(words_for(width_, height_)) {
}

uint8_t MovementMap::cell(uint32_t x, uint32_t z) const noexcept {
    if (x >= width_ || z >= height_)
        return 0;
    const auto word = (z / cells_per_word) * width_ + x;
    return static_cast<uint8_t>((cells_[word] >> ((z & (cells_per_word - 1)) * 2)) & 3u);
}

void MovementMap::store(uint32_t x, uint32_t z, uint8_t value) noexcept {
    const auto word = (z / cells_per_word) * width_ + x, shift = (z & (cells_per_word - 1)) * 2;
    const auto mask = uint32_t(3) << shift;
    cells_[word] = (cells_[word] & ~mask) | (uint32_t(value & 3u) << shift);
}

void MovementMap::refresh(OccupancyRectangle rectangle) {
    const auto bounds = movement_grid::changed_bounds(
        rectangle.origin, rectangle.extent, footprint_x_, footprint_z_, width_, height_
    );
    if (bounds.west >= bounds.east)
        return;
    for (int32_t z = bounds.north; z < bounds.south; ++z)
        for (int32_t x = bounds.west; x < bounds.east; ++x)
            store(
                static_cast<uint32_t>(x), static_cast<uint32_t>(z), sampler_->classify_cell(x, z)
            );
}

void MovementMap::prepare_search(
    OccupancyRectangle active,
    uint32_t& active_changed_tick,
    std::span<const OccupancyChange> units,
    uint32_t current_tick
) {
    const auto previous = projection_tick_;
    const auto next = projection_at(current_tick);
    projection_tick_ = next;
    const auto active_tick = active_changed_tick;
    active_changed_tick = current_tick;
    if (active_tick < previous)
        refresh(active);
    refresh_settled(units, previous, next);
    active_changed_tick = active_tick;
}

void MovementMap::refresh_settled(
    std::span<const OccupancyChange> units, uint32_t previous, uint32_t next
) {
    if (next == previous)
        return;
    for (const auto& unit : units)
        if (unit.live && unit.changed_tick >= previous && unit.changed_tick < next)
            refresh(unit.rectangle);
}

void MovementMap::place_own_ground(OccupancyRectangle rectangle, OwnGround& own) const noexcept {
    const auto bounds = movement_grid::changed_bounds(
        rectangle.origin, rectangle.extent, footprint_x_, footprint_z_, width_, height_
    );
    own.west = bounds.west;
    own.north = bounds.north;
    own.columns = std::max(bounds.east - bounds.west, 0);
    own.rows = std::max(bounds.south - bounds.north, 0);
    if (uint64_t(own.columns) * uint64_t(own.rows) > own.capacity)
        own.columns = own.rows = 0;
}

OwnGroundSource MovementMap::prepare_group_search(
    OccupancyRectangle active,
    uint32_t& active_changed_tick,
    std::span<const OccupancyChange> units,
    uint32_t current_tick,
    OwnGround& own
) {
    const auto previous = projection_tick_;
    const auto next = projection_at(current_tick);
    projection_tick_ = next;
    own.columns = own.rows = 0;
    const auto active_tick = active_changed_tick;
    active_changed_tick = current_tick;
    refresh_settled(units, previous, next);
    active_changed_tick = active_tick;
    if (active_tick >= next)
        return OwnGroundSource::map;
    const auto source = active_tick < previous ? OwnGroundSource::sampled : OwnGroundSource::kept;
    if (source == OwnGroundSource::kept) {
        place_own_ground(active, own);
        auto* out = own.classes;
        for (int32_t z = own.north; z < own.north + own.rows; ++z)
            for (int32_t x = own.west; x < own.west + own.columns; ++x)
                *out++ = cell(static_cast<uint32_t>(x), static_cast<uint32_t>(z));
    }
    refresh(active);
    return source;
}

void MovementMap::sample_own_ground(
    OccupancyRectangle active, uint32_t& active_changed_tick, uint32_t current_tick, OwnGround& own
) {
    const auto active_tick = active_changed_tick;
    active_changed_tick = current_tick;
    place_own_ground(active, own);
    auto* out = own.classes;
    for (int32_t z = own.north; z < own.north + own.rows; ++z)
        for (int32_t x = own.west; x < own.west + own.columns; ++x)
            *out++ = sampler_->classify_cell(x, z);
    active_changed_tick = active_tick;
}

bool MovementMap::projection_moves(uint32_t current_tick) const noexcept {
    return projection_at(current_tick) != projection_tick_;
}

void MovementMap::release_unit(OccupancyRectangle rectangle, uint32_t changed_tick) {
    if (changed_tick < projection_tick_)
        refresh(rectangle);
}

void MovementMap::rebuild() {
    const auto fx = static_cast<uint32_t>(std::max<int32_t>(footprint_x_, 0));
    const auto fz = static_cast<uint32_t>(std::max<int32_t>(footprint_z_, 0));
    const auto scratch_size = movement_grid::row_scratch_size(width_, fx, fz);
    const auto scratch = std::make_unique<uint8_t[]>(scratch_size);
    movement_grid::rebuild_rows(
        width_,
        height_,
        fx,
        fz,
        3,
        1,
        std::span(scratch.get(), scratch_size),
        [&](uint32_t z, std::span<uint8_t> row) {
            sampler_->classify_plot_row(static_cast<int32_t>(z), row);
        },
        [&](uint32_t z, std::span<const uint8_t> row) {
            constexpr uint32_t cell_mask = 3;
            auto* words = cells_.data() + std::size_t{z / cells_per_word} * width_;
            const auto shift = (z % cells_per_word) * 2;
            const auto others = ~(cell_mask << shift);
            for (std::size_t x = 0; x < row.size(); ++x)
                words[x] = (words[x] & others) | (uint32_t{row[x]} & cell_mask) << shift;
        }
    );
}

OccupancyRectangle occupancy_rectangle(const oa::Unit& unit) noexcept {
    const auto pack = [](int32_t x, int32_t z) {
        return uint32_t{static_cast<uint16_t>(x)} | uint32_t{static_cast<uint16_t>(z)} << 16;
    };
    return {pack(unit.cell_x, unit.cell_z), pack(unit.footprint_x, unit.footprint_z)};
}

} // namespace oa::sim::ground_orders
