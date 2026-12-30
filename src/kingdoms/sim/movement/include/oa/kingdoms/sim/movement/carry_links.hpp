// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/net.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::movement {

struct Motion;

/// Match records and owner calls for carry links. A missing operation ends
/// the program when a link needs it.
struct CarryLinks {
    const KingdomsGame* game{};
    /// Pool indexed by slot. A carried chain uses unit references relative to
    /// unit_array_begin. The grid's own list uses slots.
    std::span<KingdomsUnit> units{};
    void* context{};

    /// Resolve the unit's motion, seat, definition and current grid cell.
    /// The owner keeps the grid link alongside the unit.
    Motion* (*motion)(void*, oa_ref32){};
    const KingdomsPlayer* (*seat)(void*, oa_ref32){};
    const KingdomsUnitDef* (*definition)(void*, oa_ref32){};
    map::GridCell* (*grid_cell)(void*, const KingdomsUnit&){};

    /// Network session. The whole local route, including a missing route,
    /// goes to the broadcast. Its result does not affect local handling.
    uint32_t (*local_route)(void*){};
    uint32_t (*broadcast_record)(void*, uint32_t, const KingdomsCarryRecord&){};

    /// Play the named sound at the child's position with the supplied priority.
    void (*play_sound)(void*, const char*, int32_t, const map::CellPoint&){};
    /// Add the named effect to the scene at this position.
    void (*spawn_effect)(void*, const map::CellPoint&, oa_ref32){};
    /// The order owner queues BECARRIED on the child with its new carrier.
    void (*queue_becarried)(void*, KingdomsUnit&){};
    /// Refresh the desktop for the changed child.
    void (*refresh)(void*, KingdomsUnit&){};
};

/// Broadcast a carry change accepted by the sending units, then apply it
/// against the current pool even when the broadcast failed.
///
/// @param links pool and owners
/// @param child unit being moved
/// @param parent carrying unit, null to put the child down
/// @param piece attachment piece, low byte only
/// @param mode motion mode, low byte sent
/// @param play whole sound request passed to the local handler
void net_send_carry_link(
    const CarryLinks& links,
    KingdomsUnit& child,
    KingdomsUnit* parent,
    int32_t piece,
    int32_t mode,
    int32_t play
);

/// Recheck a carry record and move the child between its cell and the
/// carriers' lists. A missing or dead parent puts the child down.
///
/// @param links pool and owners
/// @param record received slots, piece and mode
/// @param play the low byte requests sound and effects
void net_handle_carry_link(
    const CarryLinks& links, const KingdomsCarryRecord& record, uint32_t play
);

} // namespace oa::kingdoms::sim::movement
