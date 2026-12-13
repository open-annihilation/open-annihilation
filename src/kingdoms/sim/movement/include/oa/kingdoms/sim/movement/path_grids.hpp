// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shoreline samples and the path grid of each movement class.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::movement {

/// Movement classes the path-grid pass walks, CLASS0 through CLASS31.
inline constexpr std::size_t path_move_class_count = 32;

/// Start positions the pass turns into shoreline samples.
inline constexpr int32_t path_start_count = 10;

/// Shoreline directions stored on one sample.
inline constexpr int32_t path_shore_slots = 24;

/// Bytes of one shoreline sample: a live byte, a packed tile and twenty-four slots.
inline constexpr std::size_t path_sample_bytes = 101;

/// Bytes before the first shoreline slot.
inline constexpr std::size_t path_sample_header_bytes = 5;

/// Bytes of a start position: horizontal, height, vertical.
inline constexpr std::size_t path_position_bytes = 12;

/// Byte offset of the vertical word inside a start position.
inline constexpr std::size_t path_position_z = 8;

/// Logical shift from a 16.16 start position to a tile index.
///
/// Sixteen fraction bits, and a tile is sixteen world units.
inline constexpr uint32_t path_position_tile_shift = 20;

/// Numerator stored before any live class is given a grid.
inline constexpr int32_t path_progress_start = 200;

/// Added to the numerator after each live class.
inline constexpr int32_t path_progress_step = 100;

/// Progress stored when the pass finishes.
inline constexpr uint8_t path_progress_done = 100;

/// Index of the path-setup progress byte in KingdomsGame::block_after_load_percent.
inline constexpr std::size_t path_setup_progress_index = 5;

/// Bytes from load_percent to that progress byte.
inline constexpr std::size_t path_setup_progress_after_load_percent = 6;

/// One list of 101-byte shoreline samples.
///
/// `begin` is the first byte, `end` is one past the last sample, and `limit`
/// is one past the bytes reserved for the list. The insert hook may move all
/// three when it grows the list.
struct PathSampleList {
    uint8_t* begin{};
    uint8_t* end{};
    uint8_t* limit{};
};

/// Calls the path-grid pass makes into the rest of the match.
///
/// A null function pointer skips that call. The sample pointer passed to
/// `insert_samples` is valid only until the call returns; the hook copies it.
struct PathGridHooks {
    void* context{};

    /// Looks up start position `id` on mission record `mission`.
    ///
    /// Writes path_position_bytes at `position`: horizontal 16.16, height, then
    /// vertical 16.16. Returns nonzero when that id is present. Null returns
    /// zero and writes nothing.
    int32_t (*start_position)(void* context, uint32_t mission, uint8_t* position, int32_t id){};

    /// Clears one shoreline sample. Null leaves the zeroes the caller prepared.
    void (*clear_sample)(void* context, uint8_t* sample){};

    /// Walks one shoreline direction from the packed tile at `tile`.
    ///
    /// `slot` runs from 0 to path_shore_slots - 1. Writes four bytes at `out`.
    /// The low eight bits of the return are nonzero when the walk stays on the
    /// map. Null returns zero.
    int32_t (*shore_slot)(void* context, const uint8_t* tile, int32_t slot, uint8_t* out){};

    /// Inserts `count` copies of a shoreline sample at `at` in `list`.
    ///
    /// The pass calls this with `at` equal to the list's end and `count` 1.
    /// Null leaves the list unchanged.
    void (*insert_samples)(
        void* context, PathSampleList* list, uint8_t* at, uint32_t count, const uint8_t* sample
    ){};

    /// Allocates the class path grid for a map of `tiles_x` by `tiles_y`.
    ///
    /// Null skips the allocation.
    void (*allocate_path_grid)(
        void* context,
        data::defs_movement::MovementClass* move_class,
        int32_t tiles_x,
        int32_t tiles_y
    ){};

    /// Fills the class path grid from the map plots. Null skips the fill.
    void (*fill_path_grid)(void* context, data::defs_movement::MovementClass* move_class){};

    /// Refreshes one live class from the shoreline samples. Null skips the refresh.
    void (*refresh_move_class)(void* context, data::defs_movement::MovementClass* move_class){};
};

/// Progress shown while path grids are built.
///
/// The pass writes the low eight bits of each quotient here and finishes at
/// path_progress_done.
///
/// @param[in,out] game match that shows the progress
/// @return the progress byte
[[nodiscard]] inline uint8_t& path_setup_progress(KingdomsGame& game) noexcept {
    return game.block_after_load_percent[path_setup_progress_index];
}

/// Builds a shoreline sample for each start position, then a path grid for each
/// live movement class.
///
/// The ten start positions are looked up, cleared, packed when present, and
/// appended to `start_samples`. Samples already in `kept_samples` then refresh
/// any shoreline slot whose walk stays on the map. Each class whose name is
/// nonzero is given a path grid of map_tiles_x by map_tiles_y. The class is
/// refreshed only when mission_script is zero. The progress byte advances with
/// the live classes and finishes at 100.
///
/// @param[in,out] game match whose progress, map size and mission script are used
/// @param classes the path_move_class_count movement classes
/// @param[in,out] start_samples samples built from the start positions
/// @param[in,out] kept_samples samples already held
/// @param hooks lookup, clear, shore walk, insert, grid allocate, grid fill and refresh
/// @quirk A position west or north of the origin is shifted as an unsigned
///        value, so its tile index wraps through the high bits.
/// @quirk The progress byte keeps the low eight bits of each quotient, and the
///        pass always finishes by storing 100.
/// @quirk A shoreline slot whose walk returns zero in the low eight bits keeps
///        the bytes already stored there.
/// @quirk A class whose match has a mission script still receives a path grid;
///        only the refresh is skipped.
/// @quirk The kept-sample walk keeps the list base it already holds and reads
///        the list end again for every sample. The index is compared as an
///        unsigned count, so a list whose end sits below its base does not stop.
void prepare_path_grids(
    KingdomsGame& game,
    std::span<data::defs_movement::MovementClass, path_move_class_count> classes,
    PathSampleList& start_samples,
    PathSampleList& kept_samples,
    const PathGridHooks& hooks
);

/// Refreshes every movement class whose name is nonzero.
///
/// @param classes the path_move_class_count movement classes
/// @param hooks class refresh; a null refresh skips every class
void refresh_live_move_classes(
    std::span<data::defs_movement::MovementClass, path_move_class_count> classes,
    const PathGridHooks& hooks
);

/// Names of the path-grid routines declared here that have no body yet.
///
/// @return those names; both routines have a body, so the list is empty
[[nodiscard]] std::span<const std::string_view> path_grids_not_implemented() noexcept;

} // namespace oa::kingdoms::sim::movement
