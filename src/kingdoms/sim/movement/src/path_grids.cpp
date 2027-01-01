// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shoreline samples from the ten start positions, and one path grid per live
// movement class.

#include "oa/kingdoms/sim/movement/path_grids.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::movement {

using MoveClass = data::defs_movement::MovementClass;

namespace {

using ClassSpan = std::span<MoveClass, data::defs_movement::move_class_count>;

/// Packs the tile column and row of a 16.16 start position.
[[nodiscard]] PathTile pack_tiles(const PathStartPosition& position) noexcept {
    PathTile tile;
    tile.column = static_cast<uint16_t>(position.horizontal >> path_position_tile_shift);
    tile.row = static_cast<uint16_t>(position.vertical >> path_position_tile_shift);
    return tile;
}

/// Stores the quotient of `numerator / divisor`.
void store_progress(KingdomsGame& game, int32_t numerator, int32_t divisor) noexcept {
    game.path_setup_percent = static_cast<uint8_t>(numerator / divisor);
}

/// Writes shoreline slots the walk accepts. A rejected slot is left as it is.
void fill_shore_slots(PathShoreSample& sample, const PathGridHooks& hooks) {
    for (int32_t slot = 0; slot < path_shore_slots; ++slot) {
        const PathTile tile = sample.tile;
        PathTile out{};
        if (hooks.shore_slot == nullptr) {
            not_implemented("shore_slot");
        }
        const int32_t accepted = hooks.shore_slot(hooks.context, &tile, slot, &out);
        if (static_cast<uint8_t>(accepted) != 0) {
            sample.shores[slot] = out;
        }
    }
}

/// How many classes have a name.
[[nodiscard]] int32_t count_live_classes(ClassSpan classes) noexcept {
    int32_t live = 0;
    for (const MoveClass& move_class : classes) {
        if (move_class.name != 0) {
            ++live;
        }
    }
    return live;
}

/// Names `name` and ends the program.
///
/// The sample is not stored, and nothing is written past the storage.
[[noreturn]] void end_list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// Refreshes live samples already in the list.
///
/// The count is read again for every sample. After every shore walk the sample
/// is read from storage again, so a walk that moves the storage is still
/// followed. The tile passed to the walk is the one read before that call.
void refresh_map_object_samples(PathShoreList& samples, const PathGridHooks& hooks) {
    for (int32_t index = 0; index < samples.count; ++index) {
        if (samples.storage[static_cast<std::size_t>(index)].live == 0) {
            continue;
        }
        for (int32_t slot = 0; slot < path_shore_slots; ++slot) {
            const PathTile tile = samples.storage[static_cast<std::size_t>(index)].tile;
            PathTile out{};
            if (hooks.shore_slot == nullptr) {
                not_implemented("shore_slot");
            }
            const int32_t accepted = hooks.shore_slot(hooks.context, &tile, slot, &out);
            if (static_cast<uint8_t>(accepted) != 0) {
                samples.storage[static_cast<std::size_t>(index)].shores[slot] = out;
            }
        }
    }
}

/// Allocates the grid of every live class in order, then fills and refreshes
/// them through the caller's parts, a class each.
void build_together(
    const KingdomsGame& game,
    std::span<MoveClass, data::defs_movement::move_class_count> classes,
    const PathGridHooks& hooks
) {
    const bool refresh = game.mission_script == 0;
    if (hooks.allocate_path_grid == nullptr)
        not_implemented("allocate_path_grid");
    if (hooks.fill_path_grid == nullptr)
        not_implemented("fill_path_grid");
    if (refresh && hooks.refresh_move_class == nullptr)
        not_implemented("refresh_move_class");
    std::array<MoveClass*, data::defs_movement::move_class_count> live{};
    uint32_t count = 0;
    for (MoveClass& move_class : classes) {
        if (move_class.name == 0)
            continue;
        hooks.allocate_path_grid(hooks.context, &move_class, game.map_tiles_x, game.map_tiles_y);
        live[count++] = &move_class;
    }
    base::threads::run_parts(hooks.parts, count, [&](uint32_t index) {
        hooks.fill_path_grid(hooks.context, live[index]);
        if (refresh)
            hooks.refresh_move_class(hooks.context, live[index]);
    });
}

} // namespace

void sim_latch_sample_heads(PathShoreList& starts, PathShoreList& sites) noexcept {
    starts.count = 0;
    sites.count = 0;
}

void sim_build_class_paths(
    KingdomsGame& game,
    std::span<MoveClass, data::defs_movement::move_class_count> classes,
    PathShoreList& start_samples,
    PathShoreList& map_object_samples,
    const PathGridHooks& hooks
) {
    const int32_t live = count_live_classes(classes);
    const int32_t divisor = live + 1;

    for (int32_t id = 0; id < path_start_count; ++id) {
        PathStartPosition position{};
        if (hooks.start_position == nullptr) {
            not_implemented("start_position");
        }
        const int32_t found = hooks.start_position(hooks.context, game.mission, &position, id);
        PathShoreSample sample{};
        if (hooks.clear_sample == nullptr) {
            not_implemented("clear_sample");
        }
        hooks.clear_sample(hooks.context, &sample);
        if (found != 0) {
            sample.live = 1;
            sample.tile = pack_tiles(position);
            fill_shore_slots(sample, hooks);
        }
        if (start_samples.count < 0 ||
            static_cast<std::size_t>(start_samples.count) >= start_samples.storage.size()) {
            end_list_full("start_samples");
        }
        start_samples.storage[static_cast<std::size_t>(start_samples.count)] = sample;
        ++start_samples.count;
    }

    refresh_map_object_samples(map_object_samples, hooks);

    store_progress(game, path_progress_start, divisor);
    if (hooks.parts.run != nullptr && live > 1) {
        build_together(game, classes, hooks);
        game.path_setup_percent = path_progress_done;
        return;
    }
    int32_t numerator = path_progress_start;
    for (MoveClass& move_class : classes) {
        if (move_class.name == 0) {
            continue;
        }
        if (hooks.allocate_path_grid == nullptr) {
            not_implemented("allocate_path_grid");
        }
        hooks.allocate_path_grid(hooks.context, &move_class, game.map_tiles_x, game.map_tiles_y);
        if (hooks.fill_path_grid == nullptr) {
            not_implemented("fill_path_grid");
        }
        hooks.fill_path_grid(hooks.context, &move_class);
        if (game.mission_script == 0) {
            if (hooks.refresh_move_class == nullptr) {
                not_implemented("refresh_move_class");
            }
            hooks.refresh_move_class(hooks.context, &move_class);
        }
        numerator += path_progress_step;
        store_progress(game, numerator, divisor);
    }
    game.path_setup_percent = path_progress_done;
}

void sim_refresh_movement_classes(
    std::span<MoveClass, data::defs_movement::move_class_count> classes, const PathGridHooks& hooks
) {
    for (MoveClass& move_class : classes) {
        if (move_class.name == 0) {
            continue;
        }
        if (hooks.refresh_move_class == nullptr) {
            not_implemented("refresh_move_class");
        }
        hooks.refresh_move_class(hooks.context, &move_class);
    }
}

} // namespace oa::kingdoms::sim::movement
