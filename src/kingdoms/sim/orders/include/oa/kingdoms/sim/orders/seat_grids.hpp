// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat sight grids, the goal free list, footprint grades, chain marks, and
// order sounds.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> seat_grids_not_implemented = {};

/// Goals the free list can hold. A store outside this list ends the program
/// and names the list "goal pool".
inline constexpr int32_t order_goal_pool_limit = 1000;

/// Bytes of one goal record.
inline constexpr std::size_t order_goal_bytes = 0x4c;

/// Kind stored when a goal is freed or released.
inline constexpr uint32_t order_goal_base_kind = 1;

/// Flag bit that returns the goal to the pool.
inline constexpr uint8_t order_goal_return_to_pool = 1;

/// One goal. The buffer token and the two list words are cleared together
/// when the goal is freed. Releasing a goal leaves those three words.
struct OrderGoal {
    uint32_t kind{};
    /// Carried with the goal. Freeing and releasing do not read these bytes.
    uint8_t carried[0x0c]{};
    oa_ref32 buffer{};
    oa_ref32 list_begin{};
    oa_ref32 list_end{};
    /// Carried with the goal, after the list words.
    uint8_t tail[order_goal_bytes - 0x1c]{};
};

OA_ASSERT_SIZE(OrderGoal, order_goal_bytes);
OA_ASSERT_OFFSET(OrderGoal, kind, 0x0);
OA_ASSERT_OFFSET(OrderGoal, buffer, 0x10);
OA_ASSERT_OFFSET(OrderGoal, list_begin, 0x14);
OA_ASSERT_OFFSET(OrderGoal, list_end, 0x18);

/// The goal free list. `count` is the next slot a take would read. A store
/// writes the slot just below `count`.
struct OrderGoalPool {
    oa_ref32 slots[order_goal_pool_limit]{};
    int32_t count{};
};

/// High byte bit 5 of a plot's marks. A live gate on that cell is recorded in
/// the gate list. The low byte of the mark word is a different bit.
inline constexpr uint16_t plot_mark_gate_list = 0x2000;

/// Ground occupants of one footprint. At most one ground occupant stands on a
/// cell, so `capacity` must be at least the cell count. With duplicates
/// allowed, one slot can be recorded once per cell, which is still the cell
/// count. A further insert ends the program and names the list.
struct FootprintOccupants {
    uint16_t* slots{};
    int32_t count{};
    int32_t capacity{};
    /// Nonzero records a slot that is already present. Zero keeps one of each.
    uint8_t allow_duplicates{};
};

/// Grade of a footprint, then the ordinary occupants, then the gate occupants.
struct FootprintGrade {
    int32_t grade{};
    FootprintOccupants occupants{};
    FootprintOccupants gate_occupants{};
};

/// Calls the seat grid routines do not own. A null call ends the program and
/// names it. The squad calls belong to the squad table. The order-object calls
/// belong to the seat order record. The picture calls belong to the build picture.
struct SeatGridHooks {
    void* context{};

    /// Builds the seat's squad table. The seat is the whole record. The squad
    /// builder may write `squads`. Called before the order object is considered.
    void (*alloc_squads)(void* context, KingdomsPlayer& seat){};

    /// Releases the seat's squad table. The seat is the whole record. The
    /// squad release may clear `squads`.
    void (*free_squads)(void* context, KingdomsPlayer& seat){};

    /// Builds the seat order object and returns the token stored as
    /// `squad_group`. The seat is the whole record. Called only when the seat
    /// is empty or its status is not 3.
    oa_ref32 (*init_seat_orders)(void* context, KingdomsPlayer& seat){};

    /// Releases the order object. The token is `squad_group`. The caller then
    /// clears that field.
    void (*free_seat_orders)(void* context, oa_ref32 orders){};

    /// Fills the build picture. Only the seat's index byte is passed. Called
    /// after the order token is stored.
    void (*fill_build_picture)(void* context, uint8_t seat_index){};

    /// Releases the build picture. Only the seat's index byte is passed.
    /// Called while `squad_group` is still set, before the order object is
    /// released.
    void (*release_build_picture)(void* context, uint8_t seat_index){};
};

/// Plays one order cue. A null call ends the program when a cue would play.
struct OrderSoundHooks {
    void* context{};

    /// `sound_class` is the whole index. `name` is the cue. `mode` is 7 and
    /// `volume` is 127. The call writes no order state.
    void (*play_named_sound)(
        void* context, int32_t sound_class, const char* name, int32_t mode, int32_t volume
    ){};
};

/// Prepares one seat's sight grid, squad table, and order object.
///
/// Stores the match tick in `schedule_tick` and zeroes the three placement
/// words. The sight grid is half the map each way, rounded up to a multiple
/// of eight, and those bytes are cleared. The squad table is always built.
/// An empty seat, or a seat whose status is not 3, then receives an order
/// object and a build picture.
///
/// @param seat seat being prepared
/// @param game match whose tick and map size are read
/// @param los_grid sight bytes the caller owns, cleared when the size is not zero
/// @param los_capacity bytes available at `los_grid`
/// @param hooks squad table, order object, and build picture
/// @quirk The four bytes after `schedule_tick` are left as they were.
/// @quirk A grid whose size is zero stores no token and does not read `los_grid`.
/// @quirk A sight grid shorter than the size ends the program and names the
///        line of sight grid.
void sim_init_seat_grids(
    KingdomsPlayer& seat,
    const KingdomsGame& game,
    uint8_t* los_grid,
    uint32_t los_capacity,
    const SeatGridHooks& hooks
);

/// Releases the sight grid, squad table, and order object of every seat.
///
/// Eleven seats are walked, including the record a missing player resolves to.
/// The sight pitch, row count, size, and byte token are cleared. A seat with
/// an order object releases its build picture and that object. A float-pool
/// token is cleared. The caller owns the sight bytes.
///
/// @param game match whose seats are released
/// @param hooks squad table, order object, and build picture
/// @quirk The schedule tick and the three placement words stay as they were.
void sim_free_seat_grids(KingdomsGame& game, const SeatGridHooks& hooks);

/// Returns one goal to the free list.
///
/// The count drops by one and the token is stored at that index.
///
/// @param pool free list
/// @param goal token stored in the list
/// @quirk A count of zero, or a count above the 1000-slot limit, ends the
///        program and names the goal pool.
void sim_store_goal_down(OrderGoalPool& pool, oa_ref32 goal);

/// Returns one goal to the match goal pool.
///
/// @param pool the match goal pool
/// @param goal token stored in the pool
void sim_store_goal(OrderGoalPool& pool, oa_ref32 goal);

/// Clears a goal's buffer and returns it to the pool when asked.
///
/// The buffer token and both list words become zero, and the kind becomes the
/// base kind. Bit 0 of `flags` returns `token` to the pool. Other bits are
/// ignored. The caller owns the bytes the buffer token named.
///
/// @param goal goal being cleared
/// @param token index stored in the pool when bit 0 is set
/// @param flags return bit in the low bit
/// @param pool match goal pool
/// @return the same goal
OrderGoal* sim_free_goal(OrderGoal& goal, oa_ref32 token, uint8_t flags, OrderGoalPool& pool);

/// Marks a goal as the base kind and returns it to the pool when asked.
///
/// The buffer token and the list words are left as they were. Bit 0 of
/// `flags` returns `token` to the pool.
///
/// @param goal goal being marked
/// @param token index stored in the pool when bit 0 is set
/// @param flags return bit in the low bit
/// @param pool match goal pool
/// @return the same goal
OrderGoal* sim_release_goal(OrderGoal& goal, oa_ref32 token, uint8_t flags, OrderGoalPool& pool);

/// Grades a definition's footprint and records the other live ground occupants.
///
/// Both occupant lists are emptied first. Off the map, mode 2 stores 7 and
/// every other mode stores -1. On the map a definition with no motion stores
/// -1, and any mode other than 1 stores 7 without reading the cells. Mode 1
/// starts at 7. A blocking feature, a height outside the water window, or a
/// slope past the dry or underwater limit stores -1. A live occupant other
/// than `excluded_slot` is recorded, in the gate list only when the cell's
/// gate mark is set and the occupant's definition is a gate. A cell with no
/// road mark drops a grade above 6 to 6.
///
/// @param def definition whose footprint, motion, slopes, and water depths are read
/// @param excluded_slot slot that is not recorded
/// @param packed_cell low half is the x cell and high half is the z cell, both signed
/// @param mode 1 scans the cells, and 2 keeps grade 7 when the rectangle is off the map
/// @param result grade and the two occupant lists
/// @param game map size, sea level, and feature count
/// @param plots cells of the map, row by row
/// @param features feature definitions, indexed by a plot's feature word
/// @param units unit records, indexed by a plot's ground occupant
/// @param definitions definitions of those units
/// @param classes movement classes, indexed by the definition's class minus one
/// @return the grade stored in `result`
/// @quirk An occupant recorded on an earlier cell stays recorded when a later cell rejects.
/// @quirk A footprint side that is not positive is not walked. The grade stays 7 when that
///        rectangle still counts as on the map.
/// @quirk A continuation whose anchor word is at or above the feature index limit does not
///        reject the cell.
/// @quirk A high corner below the low corner makes the slope compare negative, so it does
///        not fail the slope limit.
int32_t map_grade_footprint_occupants(
    const KingdomsUnitDef& def,
    uint16_t excluded_slot,
    int32_t packed_cell,
    int32_t mode,
    FootprintGrade& result,
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    std::span<const KingdomsFeature> features,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsUnitDef> definitions,
    std::span<const data::defs_movement::MovementClass> classes
);

/// Reports whether a carried chain has no unit on `mark`.
///
/// A unit that is itself carried returns 0. Otherwise the chain is walked
/// from the first link, and a link whose attach piece equals `mark` returns 0.
/// The walk returns 1 when it ends.
///
/// @param unit unit whose carrier and chain are read
/// @param mark piece mark, compared with the signed attach piece
/// @param units unit records, indexed by the chain slots
/// @return 1 when no link carries `mark`, and 0 when one does or the unit is carried
/// @quirk The attach piece is a signed byte. A mark outside -128 to 127 does not match.
/// @quirk A chain slot of 0 ends the walk.
/// @quirk A chain slot past the unit list ends the program and names the carried units.
[[nodiscard]] int32_t
sim_chain_misses_mark(const KingdomsUnit& unit, int32_t mark, std::span<const KingdomsUnit> units);

/// Plays the cue for an order command.
///
/// A negative sound index plays nothing. `sound_override` is that index when
/// it is not negative; otherwise the definition's sound class is used, as a
/// signed word. A voice of zero plays "default". Otherwise commands 1 and 2
/// play "attack", 5 and 6 play "guard", 7 plays "patrol", 14 plays "move",
/// and 15 plays "select". Every other command plays "default". The cue is
/// played with mode 7 and volume 127.
///
/// @param unit unit whose definition supplies the sound class
/// @param command order command
/// @param sound_override sound class to force, or a negative value to use the definition
/// @param voice zero plays the default cue for every command
/// @param definitions definitions, indexed by the unit
/// @param hooks named-cue player
/// @quirk A negative sound index does not call the player.
void sim_play_order_sound(
    const KingdomsUnit& unit,
    int32_t command,
    int32_t sound_override,
    int32_t voice,
    std::span<const KingdomsUnitDef> definitions,
    const OrderSoundHooks& hooks
);

} // namespace oa::kingdoms::sim::orders
