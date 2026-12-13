// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Coordinate steps, the seven-slot track list, a carry link and a drop, and
// the heading between two points.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::movement {

/// A point in the world: x, height, then z, each in 16.16.
///
/// Headings read x and z. The height is carried so the three words stay where
/// a point stores them.
using WorldPoint = oa::kingdoms::sim::map::CellPoint;

OA_ASSERT_SIZE(WorldPoint, 12);
OA_ASSERT_OFFSET(WorldPoint, x, 0);
OA_ASSERT_OFFSET(WorldPoint, y, 4);
OA_ASSERT_OFFSET(WorldPoint, z, 8);

/// Moves one coordinate toward another by `step` and stops on the target.
///
/// A coordinate already at the target stays there. A step of zero stays. A
/// step that would pass the target lands on the target. A negative step moves
/// away from the target and is not pulled back.
///
/// @param current coordinate to move
/// @param target coordinate to approach
/// @param step distance added or subtracted, in the same units
/// @return the coordinate after one step
/// @quirk The add and the subtract wrap at 32 bits. A wrapped result that has
///        not reached the target is kept.
[[nodiscard]] int32_t util_step_toward(int32_t current, int32_t target, int32_t step) noexcept;

/// Steps both halves of a packed pair toward another pair.
///
/// The low half is x and the high half is z, each a signed 16-bit word. Each
/// half moves by the low 16 bits of `step`: toward the target when the target
/// is greater, away when it is smaller, and not at all when the halves match.
/// The high half of `step` is ignored. Neither half is pulled back onto its
/// target.
///
/// @param from pair that moves
/// @param toward pair it moves toward
/// @param step distance; only the low 16 bits are used
/// @return the packed pair after one step
/// @quirk Each half wraps at 16 bits.
[[nodiscard]] uint32_t util_step_coord_pair(uint32_t from, uint32_t toward, uint32_t step) noexcept;

/// Larger absolute difference of two packed pairs.
///
/// Each pair is two signed 16-bit words. The result is the larger of the two
/// absolute differences.
///
/// @param left first pair
/// @param right second pair
/// @return the larger absolute half-difference
[[nodiscard]] int32_t util_max_axis_delta(uint32_t left, uint32_t right) noexcept;

/// Replaces a stored pair with a step between two other pairs.
///
/// The stored pair is compared with `first` and with `second`. The farther of
/// those two is stepped toward the nearer, by the smaller of that distance and
/// the distance between `first` and `second`. A tie steps `second` toward
/// `first`. The stored pair is only a distance; the value written is the
/// stepped pair.
///
/// @param[in,out] point stored pair
/// @param first one pair
/// @param second the other pair
/// @return the pair written into `point`
[[nodiscard]] uint32_t
util_step_pair_closer(uint32_t& point, uint32_t first, uint32_t second) noexcept;

/// Direction word from the signs of the short differences between two pairs.
///
/// x increasing with z increasing is 5, x increasing with z flat is 6, and x
/// increasing with z decreasing is 7. The other six sign pairs are 0 through
/// 4. The high bits of the vertical difference stay in the result, so a long
/// vertical step is not a single digit.
///
/// @param from pair the difference starts at
/// @param to pair the difference ends at
/// @return the direction word
/// @quirk A negative vertical difference leaves its high bits set, so the
///        result is wider than the low digit.
[[nodiscard]] int32_t util_octant_from_signs(uint32_t from, uint32_t to) noexcept;

/// Appends `slot` to a unit's track list.
///
/// The unit's own slot is ignored. A list of seven is closed. A count above
/// seven or below -1 is closed. A closed list stays closed and stores nothing.
/// Otherwise the slot is written at the count and the count grows by one. The
/// list holds seven slots.
///
/// @param unit unit whose track list changes
/// @param slot slot to append
/// @quirk A count of seven becomes -1 before the range check, so the seventh
///        stored slot is the last one the list will take.
void sim_push_track_slot(KingdomsUnit& unit, uint16_t slot) noexcept;

/// Removes `slot` from a unit's track list.
///
/// The unit's own slot is ignored. A count above seven or below -1 closes the
/// list, and a closed list is left closed. Otherwise every entry except the
/// last is compared. A match is overwritten with the last entry. The count
/// then falls by one, whether or not the slot was found. A count of zero
/// becomes -1.
///
/// @param unit unit whose track list changes
/// @param slot slot to remove
/// @quirk A missing slot still drops the count. The last entry is never the
///        one compared.
void sim_remove_track_slot(KingdomsUnit& unit, uint16_t slot) noexcept;

/// Calls a carry link and a drop make.
///
/// A hook a path calls must be set. A call through an unset one ends the
/// program and names the hook. The path that does not reach a hook does not
/// call it.
struct CarryHooks {
    void* context{};

    /// Sends one carry link. Must be set when a link or a cleared drop sends.
    ///
    /// `child` is the unit being carried, the unit the slot names. `parent` is the carrying unit, or
    /// null when the link clears the carrier. `piece` and `mode` are the words
    /// the send is given; the send keeps the low eight bits of each. `flag` is
    /// the whole word. A link passes the caller's piece and mode. A drop passes
    /// piece -1, mode 1 and a null parent. Both pass flag 1.
    /// Match::set_carry_link binds this once carry links are usable by both
    /// games. They are not, so this module does not call it.
    void (*send_carry_link)(
        void* context,
        KingdomsUnit& child,
        KingdomsUnit* parent,
        int32_t piece,
        int32_t mode,
        int32_t flag
    ){};

    /// Tests whether the child's footprint can sit on its cell. Must be set
    /// when a drop tests the cell.
    ///
    /// `definition` is the child's definition word. `slot_index` is the child's
    /// slot. The register that carries the slot also carries the high half of
    /// the piece-table pointer; the test compares a short, so only the slot is
    /// passed. `cell` is the child's cell, low half x and high half z. `select`
    /// is 1 and `occupied` is 0. Any nonzero return lets the drop send.
    /// The footprint test binds this. It is not declared yet.
    int32_t (*test_move_cells)(
        void* context,
        oa_ref32 definition,
        uint16_t slot_index,
        uint32_t cell,
        int32_t select,
        int32_t occupied
    ){};
};

/// Links a live unit onto the carrying unit when it is free to link.
///
/// A slot holds the unit's number in the pool; slot 0 means no unit and is
/// ignored. A slot whose address is outside the match's unit pool,
/// or whose unit is not alive, is ignored. The pool the caller gives must
/// hold every slot the match's bounds accept; a slot inside those bounds but
/// outside the pool ends the program and names the pool. When the child's
/// carrier is empty or already `owner_id`, the link is sent with `owner` as
/// the parent.
///
/// @param game match whose unit-pool bounds are read
/// @param units unit pool, indexed by slot
/// @param owner carrying unit, or null when the machine names none
/// @param owner_id identity the child's carrier word is compared with
/// @param slot child slot
/// @param piece piece the link names
/// @param mode mode the link names
/// @param hooks the carry send
/// @quirk `owner` and `owner_id` are one stored word: the unit the script
///        machine's piece table names. That piece table is not a named field
///        yet, so the caller passes the unit and the identity.
void sim_link_carried_unit(
    const KingdomsGame& game,
    std::span<KingdomsUnit> units,
    KingdomsUnit* owner,
    oa_ref32 owner_id,
    uint16_t slot,
    int32_t piece,
    int32_t mode,
    const CarryHooks& hooks
);

/// Drops a unit carried here when its footprint can sit on its cell.
///
/// The slot (0 means no unit), the pool bounds and the alive bit are the same
/// gate as the link.
/// The drop runs only when the child's carrier word equals `owner_id`, which
/// includes both being zero. The footprint test is then called. A zero return
/// leaves the link in place. Any other return sends a link with a null parent,
/// piece -1 and mode 1.
///
/// @param game match whose unit-pool bounds are read
/// @param units unit pool, indexed by slot
/// @param owner_id identity the child's carrier word is compared with. This is
///        the carrying unit's identity; the drop sends a null parent, so the
///        unit pointer is not passed.
/// @param slot child slot
/// @param hooks the footprint test and the carry send
/// @quirk A carrier of zero and an owner identity of zero still tests the
///        footprint and can send the drop.
void sim_drop_carried_if_clear(
    const KingdomsGame& game,
    std::span<KingdomsUnit> units,
    oa_ref32 owner_id,
    uint16_t slot,
    const CarryHooks& hooks
);

/// Heading from `from` to `to`, using x and z.
///
/// The height is not read. The angle is the shared heading of the difference
/// `from - to` on x and on z. A full turn is 65536. The result is a signed
/// 32-bit word from -32768 to 32768: a heading past the half turn is that
/// heading minus a full turn. A heading of exactly the half turn is -32768
/// when `from.x - to.x` is negative and 32768 when it is zero or positive.
///
/// @param from point the heading starts at
/// @param to point the heading looks toward
/// @return the heading, -32768 to 32768
[[nodiscard]] int32_t
sim_heading_between_points(const WorldPoint& from, const WorldPoint& to) noexcept;

/// Heading from `from` to `to`, or `heading` when the points share x and z.
///
/// The height is not read. When both differences are zero the low 16 bits of
/// `heading` are returned, zero-extended, and the high bits are discarded, so
/// a kept heading is 0 to 65535. Otherwise the result is the heading between
/// the points, with the range and the half turn of `sim_heading_between_points`.
///
/// @param from point the heading starts at
/// @param to point the heading looks toward
/// @param heading heading kept when the points share x and z
/// @return the heading
/// @quirk A kept heading whose low 16 bits are the half turn is the positive
///        value 32768, including when the supplied word had higher bits set.
[[nodiscard]] int32_t
sim_heading_or_keep(const WorldPoint& from, const WorldPoint& to, int32_t heading) noexcept;

} // namespace oa::kingdoms::sim::movement
