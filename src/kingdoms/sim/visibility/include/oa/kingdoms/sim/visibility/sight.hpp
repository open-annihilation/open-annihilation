// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sight cells, the per-seat sight bytes, and the queue of sight records.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/core/effect_slot.hpp"
#include "oa/kingdoms/sim/map/areas.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/sim/sight.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::sim::visibility {

/// World cell is this many units on a side. A coordinate shifts down by this.
inline constexpr int32_t sight_cell_shift = oa::sim::sight::cell_shift;

/// Pending sight records. A further one is stamped at once.
inline constexpr int32_t pending_sight_limit = oa::sim::sight::queue_capacity;

/// Both mark words stored on a filled sight record.
inline constexpr int16_t sight_mark = -1;

/// A world position in 16.16 units.
using MapPoint = map::CellPoint;

/// Pending sight records for one match. Not part of the match record.
struct SightQueue {
    int32_t count{};
    KingdomsSight entries[pending_sight_limit]{};
};

/// Resolved sight buffers. The match record names them with 32-bit slots.
struct SightBuffers {
    /// Word grid. The periodic seat's bit is tested when the per-seat map is off.
    uint16_t* grid{};
    /// Per-seat byte maps, one pointer per walked seat. A skipped seat is not read.
    uint8_t* los[OA_KINGDOMS_PLAYER_RECORD_COUNT]{};
    /// Low and high ground bytes for each sight cell.
    const uint8_t* heights{};
};

/// Radar state shared by the three lookups after a refill.
using SightRefreshObject = core::tick::EffectSlot;

/// Dirty byte set on the radar before refreshing the mapped picture.
inline constexpr std::size_t sight_refresh_mark_offset = 0x48;

/// Value stored in that byte.
inline constexpr uint8_t sight_refresh_mark = 1;

OA_ASSERT_OFFSET(SightRefreshObject, mark, sight_refresh_mark_offset);

struct SightHooks;

/// High half of a 16.16 coordinate, as a signed world short.
///
/// @param fixed 16.16 fixed-point coordinate
/// @return signed high 16 bits
[[nodiscard]] inline int16_t world_short(int32_t fixed) noexcept {
    return oa::sim::sight::high_word(static_cast<uint32_t>(fixed));
}

/// Whether the periodic seat's bit is set on the cell under a point.
///
/// The column is the point's x short shifted down by sight_cell_shift. The
/// row is the z short minus half the height, shifted the same way. A negative
/// column or row misses, because the bounds compare as unsigned. This path
/// always reads the word grid, including when the per-seat map is on.
///
/// @param seat periodic seat; its pitch and row count bound the cell
/// @param point world position
/// @param grid sight words, pitched by the seat
/// @param periodic_seat bit number in each word; only the low five bits select
/// @return 1 when the bit is set, 0 when the cell misses or the bit is clear
[[nodiscard]] int seat_sees_point(
    const KingdomsPlayer& seat, const MapPoint& point, const uint16_t* grid, uint8_t periodic_seat
) noexcept;

/// Whether the periodic seat can see a point.
///
/// The cell is chosen the same way as seat_sees_point. When the per-seat map
/// is off, the periodic seat's bit in the word grid is tested. When it is on,
/// the seat's byte for that cell is tested, and any byte other than 0 is seen.
///
/// @param seat periodic seat
/// @param point world position
/// @param settings match settings; los_on selects the byte map
/// @param grid sight words, used when the per-seat map is off
/// @param los seat bytes, used when the per-seat map is on
/// @param periodic_seat bit number; only the low five bits select
/// @return true when the cell is in range and visible
[[nodiscard]] bool local_seat_sees_point(
    const KingdomsPlayer& seat,
    const MapPoint& point,
    const KingdomsMatchSettings& settings,
    const uint16_t* grid,
    const uint8_t* los,
    uint8_t periodic_seat
) noexcept;

/// Tests opposite corners of a feature footprint against the viewer's sight.
///
/// @param seat viewing seat with its sight row pitch and count
/// @param x first plot column
/// @param z first plot row
/// @param width columns to the opposite corner
/// @param depth rows to the opposite corner
/// @param height ground height at the first plot
/// @param settings selects per-seat bytes or shared sight bits
/// @param grid live shared sight words
/// @param los viewing seat's coverage bytes
/// @param periodic_seat bit number within a sight word
/// @return true when the first or diagonally opposite corner can be seen
/// @quirk Both world coordinates wrap to a signed short before projection.
[[nodiscard]] bool feature_in_sight(
    const KingdomsPlayer& seat,
    int16_t x,
    int16_t z,
    int16_t width,
    int16_t depth,
    int16_t height,
    const KingdomsMatchSettings& settings,
    const uint16_t* grid,
    const uint8_t* los,
    uint8_t periodic_seat
) noexcept;

/// Tests a unit against the viewing seat's sight map.
///
/// @param game match selecting the bit in the shared sight grid
/// @param viewer seat whose ownership, dimensions and individual sight map apply
/// @param unit placed unit and its owning seat reference
/// @param def model bounds and extents of this unit
/// @param settings selects per-seat coverage or the shared word grid
/// @param buffers live sight maps
/// @return true for the viewer's own unit or a visible corner of an active unit
[[nodiscard]] bool ui_hud_format_unit_number(
    const KingdomsGame& game,
    uint8_t viewer,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    const KingdomsMatchSettings& settings,
    const SightBuffers& buffers
) noexcept;

/// Drops every pending sight record by setting the count to 0.
///
/// The records themselves are left as they were.
///
/// @param queue pending records
void clear_pending_sights(SightQueue& queue) noexcept;

/// Fills one unit's sight record from the unit and its definition.
///
/// Copies the position, stores a deadline of 0, both mark words, a zero tail,
/// the definition's sight distance, and the third byte of extent_or_model.
/// Live is cleared. The selected seat is the unit's seat when the local
/// player's team byte for the unit's seat is 0. Otherwise it is the local
/// player's reference, one plus the local seat index.
///
/// @param unit unit whose sight is written
/// @param def definition named by the unit
/// @param game match; local_seat selects the player whose team bytes are read
/// @param hooks team byte for a seat index past the named ten; unused otherwise
void fill_sight_record(
    KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    const KingdomsGame& game,
    const SightHooks& hooks
);

/// Refills the sight grid, each kept seat's bytes, and every alive unit past
/// the first.
///
/// The grid fill byte is 0xff when mapping is off and 0 otherwise. The byte
/// count is the product of the tile counts divided by two. Each of the ten
/// seats is kept when it is occupied, its
/// status is 1, 2 or 3, and its index is not 10. A kept seat's bytes are
/// filled to los_size, with 1 when the per-seat map is off and 0 when it is
/// on. Units are walked from the record after begin through end, inclusive.
/// An alive unit has its sight record filled. The pending count is then
/// cleared. The radar is looked up before each step: marking it dirty,
/// refreshing the mapped picture and plotting visible units.
///
/// @param game match; tile counts, the unit range and the seats are read
/// @param settings los_on and mapping_on select the fill bytes
/// @param units_begin first unit; the walk starts at the next record
/// @param units_end last unit, inclusive
/// @param buffers grid and per-seat byte maps
/// @param queue pending count cleared at the end
/// @param hooks definition, team byte and radar operations
void refill_sight(
    KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    KingdomsUnit* units_begin,
    KingdomsUnit* units_end,
    const SightBuffers& buffers,
    SightQueue& queue,
    const SightHooks& hooks
);

/// Queues a copy of a unit's sight record, or stamps it when the queue is full.
///
/// Does nothing when the per-seat map is off. Otherwise, when fewer than
/// pending_sight_limit records are waiting, the count is incremented first,
/// the record is copied, its deadline becomes the simulation tick plus delay,
/// and the unit's live byte is cleared. When the queue is full, the unit's
/// sight record is stamped with apply 0 and extra 0.
///
/// @param unit unit whose sight is copied or stamped
/// @param delay ticks added to the simulation tick
/// @param game match; sim_tick is the base of the deadline
/// @param settings los_on gates the whole call
/// @param queue pending records
/// @param hooks resolved grids and the periodic seat effect for a full queue
void queue_sight_stamp(
    KingdomsUnit& unit,
    int32_t delay,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    SightQueue& queue,
    const SightHooks& hooks
);

/// Points a sight record at another seat.
///
/// When the record is not live, the selected seat is replaced and nothing
/// else is written. When it is live, it is stamped with apply 0 and extra 0,
/// which clears live, and then the selected seat is replaced.
///
/// @param sight record to retarget
/// @param selected_seat seat reference stored into the record
/// @param game match containing the selected player and map dimensions
/// @param hooks resolved grids and the periodic seat effect for a live record
void retarget_sight(
    KingdomsSight& sight, oa_ref32 selected_seat, const KingdomsGame& game, const SightHooks& hooks
);

/// Stamps pending sight records whose deadline is before the simulation tick,
/// then closes the gaps.
///
/// The walk uses an unsigned compare of the deadline with the tick. Each
/// expired record is stamped with apply 0 and extra 0, and the count is read
/// again after the stamp so a stamp that changes the count changes the walk.
/// When nothing expired, the count is left as it was. Otherwise the records
/// still waiting are packed toward the front, keeping their order, and the
/// count becomes the number that were not stamped.
///
/// @param queue pending records
/// @param game match; sim_tick is the deadline
/// @param hooks resolved grids and the periodic seat effect
void expire_sight_queue(SightQueue& queue, const KingdomsGame& game, const SightHooks& hooks);

/// Calls the sight refill and the sight queue make into other modules.
///
/// An unset call ends the program and names the call. It does not skip.
struct SightHooks {
    void* context{};

    /// Definition named by a unit's def slot. Whole pointer, or null when the
    /// slot names nothing. Called only for a unit whose alive bit is set.
    const KingdomsUnitDef* (*definition)(void* context, oa_ref32 def){};

    /// Team byte for a seat index past the ten named team bytes.
    ///
    /// The refill reads team_seat for indexes 0 through 9. A larger seat byte
    /// continues into the bytes carried after that array. The low byte of the
    /// result is the team byte.
    uint8_t (*team_byte)(void* context, const KingdomsPlayer& local, uint8_t seat_byte){};

    /// Sight maps indexed by the selected player's one-based reference minus one.
    SightBuffers buffers{};

    /// The map marks this effect when the periodic seat loses coverage.
    map::SightHooks area_sight{};

    /// Returns the same radar on each of the three calls, creating it on first use.
    SightRefreshObject* (*make_object)(void* context){};

    /// Refreshes the mapped picture and consumes the dirty mark.
    void (*arm_object)(void* context, SightRefreshObject& object){};

    /// Plots the visible units on the refreshed picture.
    void (*finish_object)(void* context, SightRefreshObject& object){};

    /// Settings operation after a line-of-sight command. Both arguments are 0.
    void (*refresh_settings)(void* context, int32_t first, int32_t second){};

    /// Word of a command. Index is the word number. fallback is used when the
    /// word is absent. The returned text is the whole result.
    const char* (*command_word)(void* context, int32_t index, const char* fallback){};

    /// Shared sight operations. An unbound call ends the program by name.
    decltype(&refill_sight) refill{refill_sight};
    decltype(&expire_sight_queue) expire{expire_sight_queue};
};

/// Applies a line-of-sight command and refills sight.
///
/// A selector of 1 stores 1 when los_on is 0 and stores 0 otherwise. Any
/// other selector reads command word 1 twice at most. Comparisons ignore
/// ASCII letter case and use the whole word. The word "Off" stores
/// 0. Otherwise the word is read again, and "On" stores 1. Any other word
/// leaves los_on as it was. The sight grid is then refilled, and the settings
/// operation is called with 0, 0. Without a refill binding the program ends
/// naming refill_sight after updating the setting.
///
/// @param selector 1 toggles; any other value reads the command word
/// @param game match passed to the refill
/// @param settings los_on is updated
/// @param units_begin first unit of the refill
/// @param units_end last unit of the refill
/// @param buffers sight buffers
/// @param queue pending count cleared by the refill
/// @param hooks command word, refill and settings refresh
void apply_los_setting(
    int32_t selector,
    KingdomsGame& game,
    KingdomsMatchSettings& settings,
    KingdomsUnit* units_begin,
    KingdomsUnit* units_end,
    const SightBuffers& buffers,
    SightQueue& queue,
    const SightHooks& hooks
);

} // namespace oa::kingdoms::sim::visibility
