// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A remote path read from a bit cursor, and the allied-seat marks.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/net.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::core::remote {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> remote_not_implemented = {};

/// Names the routines of this unit that have no body yet.
///
/// @return an empty list
[[nodiscard]] inline std::span<const std::string_view> not_implemented_routines() noexcept {
    return remote_not_implemented;
}

/// Most points kept on one remote path. The point count is two bits wide,
/// so it never passes this.
inline constexpr int32_t remote_point_limit = 3;

/// Seats the alliance walk visits.
inline constexpr int32_t allied_seat_count = 10;

/// Seat index stored for the absent seat. A visited seat with this index is skipped.
inline constexpr uint8_t allied_absent_index = 10;

/// Accepted status bytes, each compared on its own. No names for these three
/// values are established. Any other status skips the seat.
inline constexpr uint8_t allied_status_one = 1;
inline constexpr uint8_t allied_status_two = 2;
inline constexpr uint8_t allied_status_three = 3;

/// Compared again after the three accepted statuses. Those three already
/// excluded every other value, so this compare changes nothing.
inline constexpr uint8_t allied_status_after = 4;

/// Occupied word of an empty seat.
inline constexpr uint32_t seat_vacant = 0;

/// Value stored in both mark bytes for an allied seat.
inline constexpr uint8_t team_mark_set = 1;

/// Argument of the alliance reset. Only its low byte is tested, and zero
/// does not clear seats.
inline constexpr uint8_t alliance_reset_argument = 0;

/// Result that ends the alliance walk.
inline constexpr int32_t allied_scan_end = -1;

/// Added to a returned index to form the next start index.
inline constexpr int32_t allied_scan_step = 1;

/// A count at or below this stores no points.
inline constexpr int32_t empty_point_count = 0;

/// Bits of one cursor word. Reaching this bit index moves to the next word.
inline constexpr int32_t cursor_word_bits = 32;

/// A shift count keeps this mask: the low five bits.
inline constexpr uint32_t bit_index_mask = 31;

/// Bit of the mode word filled from the first stream bit.
inline constexpr uint16_t motion_mode_lead = 1u << 2;

/// Bit of the mode word filled from the stream bit that follows the points.
///
/// When it is set, the next eight stream bits replace the mark word.
inline constexpr uint16_t motion_mode_marked = 1u << 4;

/// Width of the optional extra value, in bits. The result is the whole register.
inline constexpr int32_t extra_value_bits = 32;

/// Width of one absolute coordinate, in bits. The stored word keeps the low half.
inline constexpr int32_t absolute_coordinate_bits = 16;

/// Width of the mark sample, in bits.
inline constexpr int32_t mark_value_bits = 8;

/// Width of the point count, in bits.
inline constexpr int32_t point_count_bits = 2;

/// Left shift of a delta sample before the footprint is added.
inline constexpr int delta_sample_shift = 1;

/// Left shift of the 16-bit footprint sum. The stored word is the low half.
inline constexpr int delta_place_shift = 3;

/// Left shift that places the mark sample in the high byte. The low byte is 0.
inline constexpr int mark_byte_shift = 8;

/// One remote point: horizontal word, then vertical word.
struct RemotePoint {
    int16_t x{};
    int16_t z{};
};

OA_ASSERT_SIZE(RemotePoint, 4);
OA_ASSERT_OFFSET(RemotePoint, x, 0);
OA_ASSERT_OFFSET(RemotePoint, z, 2);

/// Points, how many were kept, and the optional extra value.
///
/// At most remote_point_limit points are stored. A point equal to the
/// previous slot is written and not counted, and the next point overwrites
/// it. A duplicate that is last stays in the slot after the kept points.
struct RemotePath {
    RemotePoint points[remote_point_limit]{};
    int32_t count{};
    int32_t extra_present{};
    int32_t extra_value{};
};

OA_ASSERT_SIZE(RemotePath, 24);
OA_ASSERT_OFFSET(RemotePath, points, 0);
OA_ASSERT_OFFSET(RemotePath, count, 12);
OA_ASSERT_OFFSET(RemotePath, extra_present, 16);
OA_ASSERT_OFFSET(RemotePath, extra_value, 20);

/// Bytes carried ahead of the three words this unpack writes.
inline constexpr std::size_t motion_carried_before_hold = 0x30;

/// The three motion words the unpack writes.
///
/// step_hold is stored as 0. mark is replaced only when the marked mode bit
/// is set. mode keeps every bit except the lead bit and the marked bit,
/// which come from the stream. The motion record's owner should adopt these
/// fields.
struct MotionMarks {
    uint8_t carried[motion_carried_before_hold]{};
    uint32_t step_hold{};
    uint16_t mark{};
    uint16_t mode{};
};

OA_ASSERT_SIZE(MotionMarks, 0x38);
OA_ASSERT_OFFSET(MotionMarks, step_hold, 0x30);
OA_ASSERT_OFFSET(MotionMarks, mark, 0x34);
OA_ASSERT_OFFSET(MotionMarks, mode, 0x36);

/// Bit counts for a delta coordinate.
///
/// The match record carries these as the first two words after the map's
/// vertical tile count. That record's owner should split them out. The
/// horizontal count is read again before each delta x, and the vertical
/// count before each delta z.
struct MapCoordBits {
    int32_t horizontal{};
    int32_t vertical{};
};

OA_ASSERT_SIZE(MapCoordBits, 8);
OA_ASSERT_OFFSET(MapCoordBits, horizontal, 0);
OA_ASSERT_OFFSET(MapCoordBits, vertical, 4);

/// Cursor over a stream of 32-bit words, least significant bit first.
///
/// word_index selects the word. bit_index is the next bit in that word.
/// A bit index of cursor_word_bits becomes 0 and the word index advances.
struct BitCursor {
    const uint32_t* words{};
    int32_t word_index{};
    int32_t bit_index{};
    /// A bounded byte stream can own the position instead of the word array.
    void* stream{};
    /// Reads a single bit from that stream, sharing its position with wider reads.
    uint32_t (*single_bit)(void*){};

    /// @return the next bit, advancing the active source
    [[nodiscard]] uint32_t take_bit() noexcept;
};

/// Reads wider fields from the cursor. An unset call ends the program and
/// names the call. It does not skip.
struct MotionBitHooks {
    void* context{};

    /// Reads `bit_count` bits and returns the whole register.
    ///
    /// The cursor is the object. `bit_count` is the one stack argument.
    ///
    /// A count that stays inside the current word (the bit index plus the
    /// count is below 32) returns those bits and advances the bit index by
    /// the count. A count of 32 or more with the bit index at 0 returns the
    /// current word unmasked and advances the word index; the bit index
    /// stays 0. Otherwise the low bits come from the current word and the
    /// high bits from the next word, the word index advances by one, and
    /// the bit index becomes the number of bits taken from the next word.
    /// A shift count keeps its low five bits.
    ///
    /// Null ends the program.
    uint32_t (*read_bits)(void* context, BitCursor& cursor, int32_t bit_count){};
};

/// The setup lookup, the walk, and the calls of the
/// alliance reset. An unset call ends the program and names the call. It
/// does not skip.
struct AlliedHooks {
    void* context{};

    /// Network setup the seat's setup reference names.
    ///
    /// Asked for a qualifying seat, and for an occupied other seat the walk
    /// returns. An empty other seat is marked without asking. A null return
    /// ends the program and names `player_setup`. Null ends the program.
    KingdomsNetPlayerSetup* (*setup_for)(void* context, KingdomsGame& game, int32_t seat){};

    /// Next allied index at or after `start` for `seat`, or allied_scan_end.
    ///
    /// The object register is ignored. Both arguments and the result are the
    /// whole register. A start at or above allied_seat_count returns
    /// allied_scan_end. Otherwise the result is the first index from `start`
    /// through the last visited seat whose alliance mark matches the seat's,
    /// whose status byte is nonzero, and whose alliance mark is not 4, or the
    /// index that is the seat itself. Null ends the program.
    int32_t (*next_allied_seat)(void* context, int32_t seat, int32_t start){};

    /// Calls of the alliance reset, with their own context.
    ///
    /// The reset is asked with alliance_reset_argument, so `info_for` is not
    /// called.
    phases::SeatHooks seats{};
};

/// Reads one remote path from the cursor into `path` and `motion`.
///
/// The first stream bit replaces the lead bit of the mode word. The next
/// bit selects the extra value: clear stores zero in both extra fields, and
/// set stores one and the extra sample. The point count is
/// point_count_bits wide, 0 through 3. It is compared with
/// remote_point_limit, and no count that wide is greater, so the compare
/// changes nothing. A count at or below empty_point_count stores a kept
/// count of zero.
///
/// Each point reads one bit for x and one bit for z. A set bit stores the
/// low half of an absolute_coordinate_bits-wide sample. A clear bit stores
/// a delta from the unit footprint: the sample shifts left by
/// delta_sample_shift, the footprint short is added in 16 bits, the sum
/// shifts left by delta_place_shift, and the low half is stored. The
/// horizontal bit count is read from `widths` before each delta x, and the
/// vertical count before each delta z. The x word is stored before the z
/// bit is read.
///
/// The first point is kept. A later point is kept when either stored word
/// differs from the previous slot. A duplicate is written on the current
/// slot and that slot is used again, so the kept count does not include it.
///
/// The following stream bit replaces the marked bit of the mode word. When
/// that bit is set, a mark_value_bits-wide sample replaces the mark word,
/// shifted left by mark_byte_shift so the low byte is zero. step_hold is
/// then stored as zero.
///
/// Single bits are read here. Wider fields go through the hook.
///
/// @param[out] path points, kept count, and the extra value
/// @param unit footprint added into each delta
/// @param[in,out] motion mode, mark, and the cleared hold
/// @param[in,out] cursor stream position; single-bit reads advance it here,
///        and the hook advances it for wider fields
/// @param widths bit counts for delta coordinates, re-read per axis
/// @param hooks wider reads; an unset call ends the program
void sim_unpack_motion_bits(
    RemotePath& path,
    const KingdomsUnit& unit,
    MotionMarks& motion,
    BitCursor& cursor,
    const MapCoordBits& widths,
    const MotionBitHooks& hooks
) noexcept;

/// Searches from start for the seat itself or an active seat with the same
/// alliance mark. Mark four denotes an unassigned team. Returns allied_scan_end
/// if there are no further matches among the ten playing seats.
[[nodiscard]] int32_t sim_next_allied_seat(
    const KingdomsGame& game, int32_t seat, int32_t start, const phases::SeatHooks& hooks
) noexcept;

/// Marks allied seats across the ten visited seats.
///
/// Calls phases::sim_reset_seat_alliances with alliance_reset_argument and
/// a local object, then walks allied_seat_count seats of the match from the
/// first. An empty seat is skipped. The status must equal
/// allied_status_one, allied_status_two, or allied_status_three.
/// allied_absent_index skips the seat. The status is then compared with
/// allied_status_after. A setup whose role is OA_KINGDOMS_NET_ROLE_NO_LOBBY
/// skips the seat. A qualifying seat with a null setup ends the program.
///
/// The walk starts at zero. Each returned index other than the seat itself
/// is marked when the other seat is empty or its role is not
/// OA_KINGDOMS_NET_ROLE_NO_LOBBY: team_seat and the parallel mark at that
/// index become team_mark_set. An empty other seat does not read its setup.
/// An occupied other seat with a null setup ends the program. The next start
/// is the returned index plus allied_scan_step. allied_scan_end ends that
/// seat's walk.
///
/// @param[in,out] game match whose first ten seats are visited
/// @param hooks setup lookup, walk, and the reset's calls;
///        an unset call ends the program
void sim_mark_allied_team_bytes(KingdomsGame& game, const AlliedHooks& hooks) noexcept;

/// Rebuilds both alliance rows from the setup marks when play starts.
/// @param[in,out] game all seat records including the spare
/// @param hooks allied seat scan for the current match
void sim_rebuild_alliance_rows(KingdomsGame& game, const AlliedHooks& hooks) noexcept;

} // namespace oa::kingdoms::sim::core::remote
