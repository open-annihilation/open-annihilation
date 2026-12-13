// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sight cells, the per-seat sight bytes, and the queue of sight records.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::sim::visibility {

/// World cell is this many units on a side. A coordinate shifts down by this.
inline constexpr int32_t sight_cell_shift = 5;

/// Pending sight records. A further one is stamped at once.
inline constexpr int32_t pending_sight_limit = 20;

/// Bytes in one sight record.
inline constexpr std::size_t sight_record_bytes = 0x20;

/// Both mark words stored on a filled sight record.
inline constexpr uint16_t sight_mark = 0xffff;

/// High bit of the reference stored for the local player.
///
/// The low eight bits are the local seat. The bit keeps the value distinct
/// from a seat reference copied off a unit. A host pointer does not fit the
/// 32-bit slot.
inline constexpr uint32_t local_player_ref_bit = 0x80000000u;

/// A seat is kept when its status is one of these three.
inline constexpr uint8_t sight_seat_status_first = 1;
inline constexpr uint8_t sight_seat_status_second = 2;
inline constexpr uint8_t sight_seat_status_third = 3;

/// Mask applied while the sight-grid fill byte is built. Mapping off yields
/// a byte of 0xff; any other value yields 0.
inline constexpr uint32_t sight_grid_fill_mask = 0xffff0001u;

/// Added after sight_grid_fill_mask.
inline constexpr uint32_t sight_grid_fill_add = 0xffffu;

/// Sight byte stored for every kept seat when the per-seat map is off.
inline constexpr uint8_t sight_byte_open = 1;

/// Sight byte stored for every kept seat when the per-seat map is on.
inline constexpr uint8_t sight_byte_shut = 0;

/// One world position. Each coordinate is the high half of a 16.16 dword.
struct MapPoint {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// Sight record copied onto a unit and into the pending queue.
///
/// The same 32 bytes as KingdomsSight, with the carried bytes named.
struct SightStamp {
    uint32_t selected_seat{};
    uint32_t deadline{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    uint16_t mark_a{};
    uint16_t mark_b{};
    uint32_t mark_tail{};
    int16_t sight_distance{};
    uint8_t extent{};
    uint8_t live{};
};

OA_ASSERT_SIZE(SightStamp, sight_record_bytes);
OA_ASSERT_OFFSET(SightStamp, selected_seat, 0x0);
OA_ASSERT_OFFSET(SightStamp, deadline, 0x4);
OA_ASSERT_OFFSET(SightStamp, pos_x, 0x8);
OA_ASSERT_OFFSET(SightStamp, pos_y, 0xc);
OA_ASSERT_OFFSET(SightStamp, pos_z, 0x10);
OA_ASSERT_OFFSET(SightStamp, mark_a, 0x14);
OA_ASSERT_OFFSET(SightStamp, mark_b, 0x16);
OA_ASSERT_OFFSET(SightStamp, mark_tail, 0x18);
OA_ASSERT_OFFSET(SightStamp, sight_distance, 0x1c);
OA_ASSERT_OFFSET(SightStamp, extent, 0x1e);
OA_ASSERT_OFFSET(SightStamp, live, 0x1f);

/// Pending sight records for one match. Not part of the match record.
struct SightQueue {
    int32_t count{};
    SightStamp entries[pending_sight_limit]{};
};

/// Resolved sight buffers. The match record names them with 32-bit slots.
struct SightBuffers {
    /// Word grid. The periodic seat's bit is tested when the per-seat map is off.
    uint16_t* grid{};
    /// Per-seat byte maps, one pointer per walked seat. A skipped seat is not read.
    uint8_t* los[OA_KINGDOMS_PLAYER_COUNT]{};
};

/// Object created after the sight bytes are refilled. The first of the three
/// receives sight_refresh_mark.
struct SightRefreshObject {
    uint8_t carried[0x48]{};
    uint8_t mark{};
};

/// Byte set on the first object created after a refill.
inline constexpr std::size_t sight_refresh_mark_offset = 0x48;

/// Value stored in that byte.
inline constexpr uint8_t sight_refresh_mark = 1;

OA_ASSERT_OFFSET(SightRefreshObject, mark, sight_refresh_mark_offset);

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

    /// Stamps one sight record.
    ///
    /// `apply` and `extra` are the two bytes passed by the caller. When live
    /// is 0 and apply is 0, the stamp writes nothing. When live is not 0 and
    /// apply is not 0, it writes nothing. Otherwise it updates the sight disc
    /// and stores apply into live. Every caller in this module passes 0, 0,
    /// so a live record is stamped and cleared and a quiet one is left alone.
    /// The result register is ignored.
    void (*stamp)(void* context, SightStamp& sight, uint8_t apply, uint8_t extra){};

    /// A fresh object. Called three times, and each call returns a new one.
    SightRefreshObject* (*make_object)(void* context){};

    /// Called on the second object, with no further arguments.
    void (*arm_object)(void* context, SightRefreshObject& object){};

    /// Called on the third object, with no further arguments.
    void (*finish_object)(void* context, SightRefreshObject& object){};

    /// Settings operation after a line-of-sight command. Both arguments are 0.
    void (*refresh_settings)(void* context, int32_t first, int32_t second){};

    /// Word of a command. Index is the word number. fallback is used when the
    /// word is absent. The returned text is the whole result.
    const char* (*command_word)(void* context, int32_t index, const char* fallback){};

    /// Compares two texts. Returns 0 when they are equal. Any other whole
    /// result means they differ.
    int (*compare_text)(void* context, const char* text, const char* expected){};
};

/// High half of a 16.16 coordinate, as a signed world short.
[[nodiscard]] inline int16_t world_short(int32_t fixed) noexcept {
    return static_cast<int16_t>(static_cast<uint32_t>(fixed) >> 16);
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
/// player's reference (local_player_ref_bit with the local seat in the low
/// eight bits).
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
/// The grid fill byte is 0xff when mapping is off and 0 otherwise. The number
/// of bytes written is not the whole word grid: the tile product is doubled,
/// shifted down by two, and that count is stored as dwords with a tail of at
/// most three bytes. Each of the ten seats is kept when it is occupied, its
/// status is 1, 2 or 3, and its index is not 10. A kept seat's bytes are
/// filled to los_size, with 1 when the per-seat map is off and 0 when it is
/// on. Units are walked from the record after begin through end, inclusive.
/// An alive unit has its sight record filled. The pending count is then
/// cleared, and three fresh objects are made: the first is marked, the second
/// is armed, and the third is finished.
///
/// @param game match; tile counts, the unit range and the seats are read
/// @param settings los_on and mapping_on select the fill bytes
/// @param units_begin first unit; the walk starts at the next record
/// @param units_end last unit, inclusive
/// @param buffers grid and per-seat byte maps
/// @param queue pending count cleared at the end
/// @param hooks definition, team byte, stamp is not used here, and the three objects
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
/// @param hooks stamp, used only when the queue is full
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
/// @param hooks stamp, used only when the record is live
void retarget_sight(SightStamp& sight, uint32_t selected_seat, const SightHooks& hooks);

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
/// @param hooks stamp
void expire_sight_queue(SightQueue& queue, const KingdomsGame& game, const SightHooks& hooks);

/// Applies a line-of-sight command and refills sight.
///
/// A selector of 1 stores 1 when los_on is 0 and stores 0 otherwise. Any
/// other selector reads command word 1 twice at most. The word "Off" stores
/// 0. Otherwise the word is read again, and "On" stores 1. Any other word
/// leaves los_on as it was. The sight grid is then refilled, and the settings
/// operation is called with 0, 0.
///
/// @param selector 1 toggles; any other value reads the command word
/// @param game match passed to the refill
/// @param settings los_on is updated
/// @param units_begin first unit of the refill
/// @param units_end last unit of the refill
/// @param buffers sight buffers
/// @param queue pending count cleared by the refill
/// @param hooks command word, compare, and the refill's calls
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
