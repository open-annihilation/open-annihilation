// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Flying footprints. Empty plots take the flyer's slot. A cell several flyers
// share keeps one of them, drawn from the shared generator.

#include "oa/kingdoms/sim/movement.hpp"

#include "oa/base/game_math.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace oa::kingdoms::sim::movement {

namespace {

constexpr uint32_t k_unit_alive = 0x01000000u;
constexpr uint32_t k_occupy_mask = 3u;
constexpr uint32_t k_occupy_air = 2u;
constexpr uint16_t k_cell_unset = 0xd8f1u;
constexpr uint16_t k_cell_overflow = 0xffffu;
constexpr int8_t k_track_overflow = -1;
constexpr int32_t k_member = 7;
constexpr int32_t k_cover = 7;
constexpr uint32_t k_can_fly = 0x800u;
constexpr int32_t k_forced = 1;
constexpr std::string_view k_stamp = "sim_step_flyers_second";
constexpr std::string_view k_restore = "sim_step_flyers_first";

/// Prints the routine, `: missing ` and the part, then ends the program.
[[noreturn]] void missing(std::string_view routine, std::string_view what) noexcept {
    std::fprintf(
        stderr,
        "%.*s: missing %.*s\n",
        static_cast<int>(routine.size()),
        routine.data(),
        static_cast<int>(what.size()),
        what.data()
    );
    std::fflush(stderr);
    std::abort();
}

[[nodiscard]] int32_t wrapping_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t wrapping_sub(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t wrapping_mul(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) * static_cast<uint32_t>(right));
}

[[nodiscard]] bool alive(const KingdomsUnit& unit) noexcept {
    return (unit.flags & k_unit_alive) != 0;
}

[[nodiscard]] bool on_map(
    int16_t cell_x,
    int16_t cell_z,
    int16_t footprint_x,
    int16_t footprint_z,
    const KingdomsGame& game
) noexcept {
    if (cell_x < 0 || cell_z < 0)
        return false;
    const int32_t reach_x = static_cast<int32_t>(footprint_x) + static_cast<int32_t>(cell_x);
    const int32_t reach_z = static_cast<int32_t>(footprint_z) + static_cast<int32_t>(cell_z);
    return reach_x < game.map_tiles_x && reach_z < game.map_tiles_y;
}

[[nodiscard]] int32_t plot_index(int32_t cell_z, int32_t cell_x, int32_t width) noexcept {
    return wrapping_add(wrapping_mul(cell_z, width), cell_x);
}

[[nodiscard]] int16_t here_coord(int16_t origin, int32_t offset) noexcept {
    const auto sum =
        static_cast<uint16_t>(static_cast<uint16_t>(origin) + static_cast<uint16_t>(offset));
    return static_cast<int16_t>(sum);
}

[[nodiscard]] bool rect_covers(
    int16_t origin_x,
    int16_t origin_z,
    int16_t footprint_x,
    int16_t footprint_z,
    int16_t here_x,
    int16_t here_z
) noexcept {
    if (origin_x > here_x)
        return false;
    const int32_t end_x = static_cast<int32_t>(footprint_x) + static_cast<int32_t>(origin_x) - 1;
    if (end_x < static_cast<int32_t>(here_x))
        return false;
    if (origin_z > here_z)
        return false;
    const int32_t end_z = static_cast<int32_t>(footprint_z) + static_cast<int32_t>(origin_z) - 1;
    return end_z >= static_cast<int32_t>(here_z);
}

[[nodiscard]] KingdomsUnit*
unit_at(const sim::map::UnitWindow& units, uint16_t slot, std::string_view routine) noexcept {
    if (units.begin == nullptr)
        missing(routine, "unit window");
    if (units.end < units.begin)
        return nullptr;
    const auto last = static_cast<uint32_t>(units.end - units.begin);
    if (static_cast<uint32_t>(slot) > last)
        return nullptr;
    return units.begin + slot;
}

[[nodiscard]] const KingdomsUnitDef*
definition_at(const FlyerDefinitions& definitions, const KingdomsUnit& unit) noexcept {
    if (definitions.items == nullptr || definitions.count <= 0 || unit.def == 0)
        return nullptr;
    if (unit.def >= static_cast<uint32_t>(definitions.count))
        return nullptr;
    return &definitions.items[unit.def];
}

[[nodiscard]] sim::map::MapPlot&
plot_at(std::span<sim::map::MapPlot> plots, int32_t index, std::string_view routine) {
    if (index < 0 || static_cast<uint32_t>(index) >= plots.size())
        missing(routine, "plots");
    return plots[static_cast<std::size_t>(index)];
}

[[nodiscard]] uint32_t draw_index(FlyerWorld& world, int32_t bound, std::string_view routine) {
    if (world.random_state == nullptr)
        missing(routine, "generator state");
    return oa::base::game_math::random_bounded(*world.random_state, static_cast<uint32_t>(bound));
}

[[nodiscard]] uint16_t
listed_slot(const KingdomsUnit& unit, int32_t index, std::string_view routine) {
    if (index < 0 || index >= k_member)
        missing(routine, "track entry");
    return unit.track_unit[index];
}

template <typename Visit>
void walk_rectangle(
    int32_t index, int16_t footprint_x, int16_t footprint_z, KingdomsGame& game, Visit visit
) {
    if (footprint_z <= 0)
        return;
    for (int32_t row = 0; row < static_cast<int32_t>(footprint_z); ++row) {
        if (footprint_x > 0) {
            for (int32_t column = 0; column < static_cast<int32_t>(footprint_x); ++column) {
                visit(index, column, row);
                index = wrapping_add(index, 1);
            }
        }
        const int32_t span = wrapping_sub(game.map_tiles_x, static_cast<int32_t>(footprint_x));
        index = wrapping_add(index, span);
    }
}

void stamp_plot(KingdomsUnit& unit, FlyerWorld& world, int32_t index, int32_t column, int32_t row) {
    sim::map::MapPlot& plot = plot_at(world.plots, index, k_stamp);
    const uint16_t occupant = plot.air_unit;
    if (occupant == 0) {
        plot.air_unit = unit.slot_index;
        return;
    }
    if (occupant == k_cell_overflow) {
        unit.track_count = k_track_overflow;
        return;
    }
    KingdomsUnit* other = unit_at(world.units, occupant, k_stamp);
    if (other == nullptr || !alive(*other) || other->track_count <= k_track_overflow) {
        plot.air_unit = k_cell_overflow;
        unit.track_count = k_track_overflow;
        return;
    }
    if (flyer_track_holds(*other, unit.slot_index) == 0)
        sim_push_track_slot(*other, unit.slot_index);
    if (flyer_track_holds(unit, other->slot_index) == 0)
        sim_push_track_slot(unit, other->slot_index);

    const int16_t here_x = here_coord(unit.cell[0], column);
    const int16_t here_z = here_coord(unit.cell[1], row);
    uint16_t candidates[8]{};
    candidates[0] = plot.air_unit;
    candidates[1] = unit.slot_index;
    int32_t chosen = 2;

    if (other->track_count > 0) {
        int32_t cursor = 0;
        while (cursor < static_cast<int32_t>(other->track_count)) {
            const uint16_t tracked_slot = listed_slot(*other, cursor, k_stamp);
            if (tracked_slot != unit.slot_index && tracked_slot != 0) {
                KingdomsUnit* tracked = unit_at(world.units, tracked_slot, k_stamp);
                const bool covers = tracked != nullptr && alive(*tracked) &&
                                    rect_covers(
                                        tracked->cell[0],
                                        tracked->cell[1],
                                        tracked->footprint_x,
                                        tracked->footprint_z,
                                        here_x,
                                        here_z
                                    );
                if (covers) {
                    if (chosen >= k_cover) {
                        plot.air_unit = k_cell_overflow;
                        tracked->track_count = k_track_overflow;
                        for (int32_t mark = 0; mark < k_cover; ++mark) {
                            const uint16_t id = candidates[mark];
                            if (id == 0)
                                continue;
                            KingdomsUnit* marked = unit_at(world.units, id, k_stamp);
                            if (marked != nullptr && alive(*marked))
                                marked->track_count = k_track_overflow;
                        }
                        return;
                    }
                    if (flyer_track_holds(*tracked, unit.slot_index) == 0)
                        sim_push_track_slot(*tracked, unit.slot_index);
                    if (flyer_track_holds(unit, tracked->slot_index) == 0)
                        sim_push_track_slot(unit, tracked->slot_index);
                    candidates[chosen] = tracked->slot_index;
                    ++chosen;
                }
            }
            ++cursor;
        }
    }

    if (plot.air_unit == k_cell_overflow)
        return;
    if (chosen > k_cover) {
        plot.air_unit = k_cell_overflow;
        return;
    }
    const uint32_t pick = draw_index(world, chosen, k_stamp);
    plot.air_unit = candidates[pick];
}

void restore_plot(
    KingdomsUnit& unit,
    FlyerWorld& world,
    bool clear,
    int32_t& force,
    int32_t index,
    int32_t column,
    int32_t row
) {
    sim::map::MapPlot& plot = plot_at(world.plots, index, k_restore);
    if (clear) {
        plot.air_unit = 0;
        return;
    }
    const uint16_t occupant = plot.air_unit;
    if (occupant == 0)
        return;
    if (occupant == k_cell_overflow) {
        plot.air_unit = 0;
        force = k_forced;
        return;
    }
    if (occupant != unit.slot_index)
        return;
    if (unit.track_count <= 0) {
        plot.air_unit = 0;
        return;
    }

    const int16_t here_x = here_coord(static_cast<int16_t>(unit.saved_cell_x), column);
    const int16_t here_z = here_coord(static_cast<int16_t>(unit.saved_cell_z), row);
    const int32_t count = unit.track_count;
    uint16_t candidates[8]{};
    int32_t found = 0;
    for (int32_t cursor = 0; cursor < count; ++cursor) {
        const uint16_t id = listed_slot(unit, cursor, k_restore);
        if (id == 0)
            continue;
        KingdomsUnit* tracked = unit_at(world.units, id, k_restore);
        if (tracked == nullptr || !alive(*tracked))
            continue;
        if (!rect_covers(
                static_cast<int16_t>(tracked->saved_cell_x),
                static_cast<int16_t>(tracked->saved_cell_z),
                tracked->footprint_x,
                tracked->footprint_z,
                here_x,
                here_z
            ))
            continue;
        if (found >= k_cover)
            continue;
        candidates[found] = tracked->slot_index;
        ++found;
    }
    if (found > 0) {
        const uint32_t pick = draw_index(world, found, k_restore);
        plot.air_unit = candidates[pick];
    } else {
        plot.air_unit = 0;
    }
}

void release_pool(KingdomsUnit& unit, FlyerWorld& world) {
    const sim::map::UnitWindow& units = world.units;
    if (units.begin == nullptr)
        missing(k_restore, "unit window");
    if (units.end < units.begin)
        return;
    for (KingdomsUnit* cursor = units.begin; cursor <= units.end; ++cursor) {
        if (!alive(*cursor))
            continue;
        const KingdomsUnitDef* definition = definition_at(world.definitions, *cursor);
        if (definition == nullptr)
            missing(k_restore, "unit definition");
        if ((definition->trait_flags & k_can_fly) == 0)
            continue;
        if (flyer_track_holds(*cursor, unit.slot_index) == 0)
            continue;
        sim_remove_track_slot(*cursor, unit.slot_index);
    }
}

void release_tracked(KingdomsUnit& unit, FlyerWorld& world) {
    int32_t cursor = 0;
    while (cursor < static_cast<int32_t>(unit.track_count)) {
        const uint16_t id = listed_slot(unit, cursor, k_restore);
        if (id != 0) {
            KingdomsUnit* other = unit_at(world.units, id, k_restore);
            if (other != nullptr && alive(*other) &&
                flyer_track_holds(*other, unit.slot_index) != 0)
                sim_remove_track_slot(*other, unit.slot_index);
        }
        ++cursor;
    }
}

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    static constexpr std::string_view names[] = {
        "path_sift_heap_down",
        "path_grow_node_heap",
        "sim_damp_and_bank",
        "sim_step_flyer_velocity",
    };
    return names;
}

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

int32_t flyer_track_holds(const KingdomsUnit& unit, uint16_t slot) noexcept {
    if (unit.track_count > k_member)
        return 0;
    const int32_t count = unit.track_count;
    if (count <= 0)
        return 0;
    for (int32_t index = 0; index < count; ++index) {
        if (unit.track_unit[index] == slot)
            return 1;
    }
    return 0;
}

void sim_step_flyers_second(KingdomsUnit& unit, KingdomsGame& game, FlyerWorld& world) {
    const uint32_t flags = unit.flags;
    if ((flags & k_unit_alive) == 0)
        return;
    const int16_t footprint_x = unit.footprint_x;
    const int16_t footprint_z = unit.footprint_z;
    const int16_t cell_x = unit.cell[0];
    const int16_t cell_z = unit.cell[1];
    if ((flags & k_occupy_mask) != k_occupy_air ||
        !on_map(cell_x, cell_z, footprint_x, footprint_z, game)) {
        unit.saved_cell_x = k_cell_unset;
        unit.saved_cell_z = k_cell_unset;
        return;
    }
    const int32_t index = plot_index(cell_z, cell_x, game.map_tiles_x);
    walk_rectangle(
        index, footprint_x, footprint_z, game, [&](int32_t at, int32_t column, int32_t row) {
            stamp_plot(unit, world, at, column, row);
        }
    );
    unit.saved_cell_x = static_cast<uint16_t>(unit.cell[0]);
    unit.saved_cell_z = static_cast<uint16_t>(unit.cell[1]);
}

void sim_step_flyers_first(KingdomsUnit& unit, KingdomsGame& game, bool clear, FlyerWorld& world) {
    if (!alive(unit))
        return;
    const int16_t saved_x = static_cast<int16_t>(unit.saved_cell_x);
    const int16_t saved_z = static_cast<int16_t>(unit.saved_cell_z);
    const int16_t footprint_x = unit.footprint_x;
    const int16_t footprint_z = unit.footprint_z;
    if (!on_map(saved_x, saved_z, footprint_x, footprint_z, game)) {
        unit.track_count = 0;
        return;
    }
    int32_t force = 0;
    if (!clear && unit.track_count == k_track_overflow)
        force = k_forced;
    const int32_t index = plot_index(saved_z, saved_x, game.map_tiles_x);
    walk_rectangle(
        index, footprint_x, footprint_z, game, [&](int32_t at, int32_t column, int32_t row) {
            restore_plot(unit, world, clear, force, at, column, row);
        }
    );
    if (clear) {
        unit.track_count = 0;
        return;
    }
    if (force != 0) {
        release_pool(unit, world);
        unit.track_count = 0;
        return;
    }
    release_tracked(unit, world);
    unit.track_count = 0;
}

} // namespace oa::kingdoms::sim::movement
