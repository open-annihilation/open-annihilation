// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shoreline samples and the path grid of each movement class.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/sim/movement/not_implemented.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::movement {

/// Start positions the pass turns into shoreline samples.
inline constexpr int32_t path_start_count = 10;

/// Shoreline directions stored on one sample.
inline constexpr int32_t path_shore_slots = 24;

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

#pragma pack(push, 1)

/// One map tile, a column and a row.
struct PathTile {
    uint16_t column{};
    uint16_t row{};
};

OA_ASSERT_SIZE(PathTile, 4);
OA_ASSERT_OFFSET(PathTile, column, 0);
OA_ASSERT_OFFSET(PathTile, row, 2);

/// One shoreline sample.
///
/// The live byte is first. The sample's own tile follows, then twenty-four
/// shore tiles. A walk writes one packed tile into a shore slot. A clear
/// writes zero in the live byte and all-ones in every sixteen-bit word after it.
struct PathShoreSample {
    uint8_t live{};
    PathTile tile{};
    PathTile shores[24]{};
};

OA_ASSERT_SIZE(PathShoreSample, 101);
OA_ASSERT_OFFSET(PathShoreSample, live, 0);
OA_ASSERT_OFFSET(PathShoreSample, tile, 1);
OA_ASSERT_OFFSET(PathShoreSample, shores, 5);

/// A start position: horizontal 16.16, height, then vertical 16.16.
///
/// The tile of a start position is the horizontal word and the vertical word
/// each shifted right by path_position_tile_shift as an unsigned value, and
/// each result kept as sixteen bits. The height word is not a tile.
struct PathStartPosition {
    uint32_t horizontal{};
    uint32_t height{};
    uint32_t vertical{};
};

OA_ASSERT_SIZE(PathStartPosition, 12);
OA_ASSERT_OFFSET(PathStartPosition, horizontal, 0);
OA_ASSERT_OFFSET(PathStartPosition, height, 4);
OA_ASSERT_OFFSET(PathStartPosition, vertical, 8);

#pragma pack(pop)

/// Calls this pass makes into the rest of the match.
///
/// Each function must be set. A call through an unset one ends the program
/// and names the hook. The program has no path that skips the call.
struct PathGridHooks {
    void* context{};

    /// Looks up start position `id` on the mission record. Must be set.
    ///
    /// Called on `mission`. Writes the twelve-byte position: horizontal 16.16,
    /// height, then vertical 16.16. Any nonzero return means that id is present.
    int32_t (*start_position)(
        void* context, uint32_t mission, PathStartPosition* position, int32_t id
    ){};

    /// Clears one shoreline sample. Must be set.
    ///
    /// Writes zero in the live byte and all-ones in every byte after it through
    /// the end of the sample.
    void (*clear_sample)(void* context, PathShoreSample* sample){};

    /// Walks one shoreline direction from `tile`. Must be set.
    ///
    /// `slot` runs from 0 through 23. Writes the packed tile at `out` when the
    /// walk stays on the map. Only the low eight bits of the return count: a
    /// nonzero low byte accepts the tile, and any other return leaves the slot
    /// as it was stored.
    int32_t (*shore_slot)(void* context, const PathTile* tile, int32_t slot, PathTile* out){};

    /// Allocates the class path grid for a map of `tiles_x` by `tiles_y`. Must be set.
    ///
    /// Called on the movement class.
    void (*allocate_path_grid)(
        void* context,
        data::defs_movement::MovementClass* move_class,
        int32_t tiles_x,
        int32_t tiles_y
    ){};

    /// Fills the class path grid from the map plots. Must be set.
    ///
    /// Called on the movement class.
    void (*fill_path_grid)(void* context, data::defs_movement::MovementClass* move_class){};

    /// Refreshes one live class from the shoreline samples. Must be set.
    ///
    /// Called on the movement class.
    void (*refresh_move_class)(void* context, data::defs_movement::MovementClass* move_class){};
};

/// Progress shown while path grids are built.
///
/// The pass writes each quotient here and finishes by storing 100.
///
/// @param[in,out] game match that shows the progress
/// @return the progress byte
[[nodiscard]] inline uint8_t& path_setup_progress(KingdomsGame& game) noexcept {
    return game.block_after_load_percent[path_setup_progress_index];
}

/// A shoreline-sample list. The owner provides the storage, and `count` is how
/// many samples are in use.
///
/// The start-position list holds one sample per start position, so its storage
/// is ten samples. This routine appends those ten. An append into a full list
/// names `start_samples` and ends the program.
///
/// ? The map-object list is the one map-object placement appends to and the
/// build-candidate search reads. Placement is `net_place_map_object`, which is
/// not declared; it belongs with the features module. It appends one sample
/// for a feature whose sacred-site value is nonzero, and it does not place a
/// second feature on a cell that already holds one, so that list is at most
/// the map's cell count. The features module should confirm the bound. This
/// routine does not append to that list.
struct PathShoreList {
    /// Storage the owner provides. An append writes at `count` and not past it.
    std::span<PathShoreSample> storage{};

    /// Samples in use. An append stores at this index, then adds one.
    int32_t count{};
};

/// Builds a shoreline sample for each start position, then a path grid for each
/// live movement class.
///
/// The ten start positions are looked up, cleared, packed when present, and
/// appended to `start_samples`. Samples already in `map_object_samples` then
/// refresh any shoreline slot whose walk stays on the map. Each class whose
/// name is nonzero is given a path grid of map_tiles_x by map_tiles_y. The
/// class is refreshed only when mission_script is zero. The progress byte
/// advances with the live classes and finishes at 100.
///
/// @param[in,out] game match whose progress, map size and mission script are used
/// @param classes the movement classes
/// @param[in,out] start_samples samples built from the start positions
/// @param[in,out] map_object_samples samples already placed for map objects
/// @param hooks lookup, clear, shore walk, grid allocate, grid fill and refresh
/// @quirk A position west or north of the origin is shifted as an unsigned
///        value, so its tile index wraps through the high bits.
/// @quirk A shoreline slot whose walk returns zero in the low eight bits keeps
///        the bytes already stored there.
/// @quirk A class whose match has a mission script still receives a path grid;
///        only the refresh is skipped.
/// @quirk The pass always finishes by storing 100.
void sim_build_class_paths(
    KingdomsGame& game,
    std::span<data::defs_movement::MovementClass, data::defs_movement::move_class_count> classes,
    PathShoreList& start_samples,
    PathShoreList& map_object_samples,
    const PathGridHooks& hooks
);

/// Refreshes every movement class whose name is nonzero.
///
/// An unset refresh ends the program and names the hook.
///
/// @param classes the movement classes
/// @param hooks class refresh, which must be set before a live class is reached
void sim_refresh_movement_classes(
    std::span<data::defs_movement::MovementClass, data::defs_movement::move_class_count> classes,
    const PathGridHooks& hooks
);

} // namespace oa::kingdoms::sim::movement
