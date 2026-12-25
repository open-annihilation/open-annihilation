// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// air.off-map-targets: aircraft a little past the map's edge can be seen and
// hit. weapons.stacked-aircraft-damage: a blast reaches more than one aircraft
// over a cell.

#include "oa/core/weapon_def.h"
#include "blast_targets.hpp"
#include "tick_internal.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>

namespace oa::sim::match_runtime {
namespace {
constexpr int32_t fixed_to_cell_shift = 20;       // 16.16 to a 16-unit map cell
constexpr int32_t fixed_to_sight_cell_shift = 21; // 16.16 to a 32-unit sight cell
constexpr int32_t sight_cell_shift = 5;
// A shot flies on past the edge toward an aircraft for this long after it was
// fired, while fewer than this many shots are in flight.
constexpr uint32_t off_map_shot_ticks = 451;
constexpr int32_t off_map_shot_count = 270;

/// Returns how far a run of cells lies past one side of the map.
///
/// @param first the run's first cell
/// @param last the run's last cell
/// @param count cells on the map
/// @return cells between the run and the map's nearest edge cell; 0 for a run
///     that touches the map
int32_t cells_past(int32_t first, int32_t last, int32_t count) noexcept {
    if (last < 0)
        return -last;
    return std::max(first - (count - 1), 0);
}
} // namespace

bool Match::off_the_map(const oa::Unit& unit) const noexcept {
    const auto index = oa::world_unit_slot(&state(), &unit);
    if (index >= spatial_units_.size())
        return false;
    const auto& projected = spatial_units_[index];
    return projected.bucket_linked && !projected.bucket;
}

bool Match::within_off_map_margin(const oa::Unit& unit) const noexcept {
    const auto past_x = cells_past(
        unit.cell_x,
        unit.cell_x + unit.footprint_x - 1,
        static_cast<int32_t>(spatial_.terrain_width)
    );
    const auto past_z = cells_past(
        unit.cell_z,
        unit.cell_z + unit.footprint_z - 1,
        static_cast<int32_t>(spatial_.terrain_height)
    );
    return std::max(past_x, past_z) <= rules().air.off_map_targets.margin_cells;
}

std::optional<std::array<uint32_t, 3>>
Match::off_map_sight_point(const oa::Unit& unit) const noexcept {
    if (!airborne(unit) || sight_.width <= 0 || sight_.height <= 0)
        return std::nullopt;
    const auto whole_y = unit.position.y >> 16;
    const auto whole_z = unit.position.z >> 16;
    const auto x = unit.position.x >> fixed_to_sight_cell_shift;
    auto z = (whole_z - (whole_y >> 1)) >> sight_cell_shift;
    const auto on_grid = [](int32_t cell, int32_t count) { return cell >= 0 && cell < count; };
    if (!off_the_map(unit) && on_grid(x, sight_.width) && on_grid(z, sight_.height))
        return std::nullopt;
    // A height that lifts the aircraft's picture past the edge does not put
    // it there: its own ground row counts when that is on the map.
    if (!on_grid(z, sight_.height) && on_grid(whole_z >> sight_cell_shift, sight_.height))
        z = whole_z >> sight_cell_shift;
    const auto edge = [](int32_t cell, int32_t count) {
        return static_cast<uint32_t>(std::clamp(cell, 0, count - 1)) << fixed_to_sight_cell_shift;
    };
    return std::array<uint32_t, 3>{edge(x, sight_.width), 0U, edge(z, sight_.height)};
}

bool Match::strike_off_map_aircraft(oa::Projectile& shot, bool over_map) {
    if (rules().air.off_map_targets.margin_cells <= 0)
        return false;
    auto& world = state();
    const auto* weapon = oa::world_weapon_def(&world, shot.def);
    if (weapon == nullptr)
        return false;
    const auto cell_x = shot.position.x >> fixed_to_cell_shift;
    const auto cell_z = shot.position.z >> fixed_to_cell_shift;
    if (!over_map) {
        const auto past = std::max(
            cells_past(cell_x, cell_x, static_cast<int32_t>(spatial_.terrain_width)),
            cells_past(cell_z, cell_z, static_cast<int32_t>(spatial_.terrain_height))
        );
        if (past > rules().air.off_map_targets.margin_cells ||
            world.game.projectile_count >= off_map_shot_count ||
            world.game.tick - shot.burst_tick >= off_map_shot_ticks)
            return false;
    }
    bool in_reach = false;
    sim::unit_spawn::Slot* struck = nullptr;
    visit_off_map_aircraft([&](sim::unit_spawn::Slot& slot) {
        const auto& unit = slot.record;
        if (unit.owner_index == shot.owner_index)
            return true;
        in_reach = true;
        const auto* def = oa::world_unit_def_of(&world, &unit);
        if (def == nullptr || cell_x < unit.cell_x || cell_x >= unit.cell_x + unit.footprint_x ||
            cell_z < unit.cell_z || cell_z >= unit.cell_z + unit.footprint_z ||
            shot.position.y < unit.position.y + def->bounds_min_y ||
            shot.position.y > unit.position.y + def->model_height)
            return true;
        struck = &slot;
        return false;
    });
    if (struck != nullptr) {
        detonate(shot, struck);
        // A noexplode shot does not fly on past an aircraft off the map.
        if ((weapon->flags & OA_WEAPON_FLAG_NO_EXPLODE) != 0)
            sim::weapon_execution::retire_projectile(world, shot);
        return true;
    }
    return in_reach && !over_map;
}

void Match::keep_blast_visits() {
    if (rules().weapons.stacked_aircraft_damage.extra_per_cell <= 0)
        return;
    blast_marks_ = std::make_unique<uint32_t[]>(slots_.size());
    stacked_aircraft_ = std::make_unique<uint16_t[]>(slots_.size());
}

void Match::list_stacked_aircraft() {
    if (stacked_aircraft_tick_ == simulation_.tick && stacked_aircraft_listed_)
        return;
    stacked_aircraft_tick_ = simulation_.tick;
    stacked_aircraft_listed_ = true;
    stacked_aircraft_count_ = 0;
    for (std::size_t index = 1; index < slots_.size(); ++index) {
        const auto& slot = slots_[index];
        if (slot.unit != nullptr && airborne(slot.record) && link_parent(slot.record) == 0 &&
            !off_the_map(slot.record))
            stacked_aircraft_[stacked_aircraft_count_++] = static_cast<uint16_t>(index);
    }
}

bool Match::note_blast_visit(uint32_t blast, uint16_t unit) noexcept {
    if (blast_marks_[unit] >= blast)
        return false;
    blast_marks_[unit] = blast;
    return true;
}

uint32_t Match::begin_blast_visits() noexcept {
    if (++blast_count_ == 0) {
        std::fill_n(blast_marks_.get(), slots_.size(), 0U);
        blast_count_ = 1;
    }
    return blast_count_;
}

} // namespace oa::sim::match_runtime
