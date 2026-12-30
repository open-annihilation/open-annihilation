// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The seven-slot track list, a carry link and a drop, and the heading between two points.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/movement/carry_links.hpp"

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
    /// The link names the carried unit, the carrying unit or null to clear the carrier, the piece
    /// and the mode. Only the low eight bits of the piece and of the mode count. A link passes the
    /// caller's piece and mode. A drop passes piece -1, mode 1 and a null parent. Both pass flag 1.
    CarryLinks carry{};
    decltype(&net_send_carry_link) send_carry_link{net_send_carry_link};

    /// Tests whether the child's footprint can sit on its cell. Must be set
    /// when a drop tests the cell.
    ///
    /// `definition` is the child's definition word and `slot_index` its slot.
    /// `cell` is the child's cell, low half x and high half z. `select` is 1
    /// and `occupied` is 0. Any nonzero return lets the drop send.
    /// `map::map_test_move_cells` is that test.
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
/// @quirk `owner` and `owner_id` name the same unit: the one the script
///        machine's piece table belongs to.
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

} // namespace oa::kingdoms::sim::movement
