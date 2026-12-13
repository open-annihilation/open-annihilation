// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shoreline samples from the ten start positions, and one path grid per live
// movement class.

#include "oa/kingdoms/sim/movement/path_grids.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::kingdoms::sim::movement {

namespace {

using MoveClass = data::defs_movement::MovementClass;

static_assert(
    offsetof(KingdomsGame, block_after_load_percent) + path_setup_progress_index ==
    offsetof(KingdomsGame, load_percent) + path_setup_progress_after_load_percent
);
static_assert(
    path_sample_header_bytes + static_cast<std::size_t>(path_shore_slots) * 4 == path_sample_bytes
);
static_assert(path_setup_progress_index < sizeof(KingdomsGame::block_after_load_percent));

/// Reads four bytes at `bytes` as an unsigned value.
[[nodiscard]] uint32_t load_u32(const uint8_t* bytes) noexcept {
    uint32_t value = 0;
    std::memcpy(&value, bytes, sizeof value);
    return value;
}

/// Writes four bytes at `bytes`.
void store_u32(uint8_t* bytes, uint32_t value) noexcept {
    std::memcpy(bytes, &value, sizeof value);
}

/// Packs the tile column and row of a 16.16 start position.
[[nodiscard]] uint32_t pack_tiles(const uint8_t* position) noexcept {
    const auto tile_x = static_cast<uint16_t>(load_u32(position) >> path_position_tile_shift);
    const auto tile_z =
        static_cast<uint16_t>(load_u32(position + path_position_z) >> path_position_tile_shift);
    return static_cast<uint32_t>(tile_x) | (static_cast<uint32_t>(tile_z) << 16);
}

/// Signed count of samples in `[base, end)`.
[[nodiscard]] int32_t kept_sample_count(const uint8_t* base, const uint8_t* end) noexcept {
    const auto bytes = static_cast<ptrdiff_t>(
        reinterpret_cast<uintptr_t>(end) - reinterpret_cast<uintptr_t>(base)
    );
    return static_cast<int32_t>(bytes / static_cast<ptrdiff_t>(path_sample_bytes));
}

/// Stores the low eight bits of `numerator / divisor`.
void store_progress(KingdomsGame& game, int32_t numerator, int32_t divisor) noexcept {
    path_setup_progress(game) = static_cast<uint8_t>(numerator / divisor);
}

/// Writes shoreline slots the walk accepts. A rejected slot is left as it is.
void fill_shore_slots(uint8_t* sample, const PathGridHooks& hooks) noexcept {
    for (int32_t slot = 0; slot < path_shore_slots; ++slot) {
        uint8_t out[4] = {};
        int32_t accepted = 0;
        if (hooks.shore_slot != nullptr) {
            accepted = hooks.shore_slot(hooks.context, sample + 1, slot, out);
        }
        if (static_cast<uint8_t>(accepted) != 0) {
            store_u32(
                sample + path_sample_header_bytes + static_cast<std::size_t>(slot) * 4,
                load_u32(out)
            );
        }
    }
}

/// How many classes have a name.
[[nodiscard]] int32_t
count_live_classes(std::span<MoveClass, path_move_class_count> classes) noexcept {
    int32_t live = 0;
    for (const MoveClass& move_class : classes) {
        if (move_class.name != 0) {
            ++live;
        }
    }
    return live;
}

/// Refreshes live samples already in the list.
void refresh_kept_samples(PathSampleList& kept, const PathGridHooks& hooks) noexcept {
    uint8_t* base = kept.begin;
    uint32_t index = 0;
    uint32_t record_at = 0;
    while (base != nullptr) {
        const int32_t count = kept_sample_count(base, kept.end);
        if (index >= static_cast<uint32_t>(count)) {
            break;
        }
        if (base[record_at] != 0) {
            uint32_t slot_at = record_at;
            for (int32_t slot = 0; slot < path_shore_slots; ++slot) {
                const uint8_t* tile = base + record_at + 1;
                uint8_t out[4] = {};
                int32_t accepted = 0;
                if (hooks.shore_slot != nullptr) {
                    accepted = hooks.shore_slot(hooks.context, tile, slot, out);
                }
                if (static_cast<uint8_t>(accepted) != 0) {
                    store_u32(kept.begin + slot_at + path_sample_header_bytes, load_u32(out));
                }
                base = kept.begin;
                slot_at += 4;
            }
        }
        ++index;
        record_at += static_cast<uint32_t>(path_sample_bytes);
    }
}

} // namespace

std::span<const std::string_view> path_grids_not_implemented() noexcept {
    return {};
}

void prepare_path_grids(
    KingdomsGame& game,
    std::span<MoveClass, path_move_class_count> classes,
    PathSampleList& start_samples,
    PathSampleList& kept_samples,
    const PathGridHooks& hooks
) {
    const int32_t live = count_live_classes(classes);
    const int32_t divisor = live + 1;

    for (int32_t id = 0; id < path_start_count; ++id) {
        uint8_t position[path_position_bytes] = {};
        int32_t found = 0;
        if (hooks.start_position != nullptr) {
            found = hooks.start_position(hooks.context, game.mission, position, id);
        }
        uint8_t sample[path_sample_bytes] = {};
        if (hooks.clear_sample != nullptr) {
            hooks.clear_sample(hooks.context, sample);
        }
        if (found != 0) {
            sample[0] = 1;
            store_u32(sample + 1, pack_tiles(position));
            fill_shore_slots(sample, hooks);
        }
        if (hooks.insert_samples != nullptr) {
            hooks.insert_samples(hooks.context, &start_samples, start_samples.end, 1, sample);
        }
    }

    refresh_kept_samples(kept_samples, hooks);

    store_progress(game, path_progress_start, divisor);
    int32_t numerator = path_progress_start;
    for (MoveClass& move_class : classes) {
        if (move_class.name == 0) {
            continue;
        }
        if (hooks.allocate_path_grid != nullptr) {
            hooks.allocate_path_grid(
                hooks.context, &move_class, game.map_tiles_x, game.map_tiles_y
            );
        }
        if (hooks.fill_path_grid != nullptr) {
            hooks.fill_path_grid(hooks.context, &move_class);
        }
        if (game.mission_script == 0 && hooks.refresh_move_class != nullptr) {
            hooks.refresh_move_class(hooks.context, &move_class);
        }
        numerator += path_progress_step;
        store_progress(game, numerator, divisor);
    }
    path_setup_progress(game) = path_progress_done;
}

void refresh_live_move_classes(
    std::span<MoveClass, path_move_class_count> classes, const PathGridHooks& hooks
) {
    if (hooks.refresh_move_class == nullptr) {
        return;
    }
    for (MoveClass& move_class : classes) {
        if (move_class.name != 0) {
            hooks.refresh_move_class(hooks.context, &move_class);
        }
    }
}

} // namespace oa::kingdoms::sim::movement
