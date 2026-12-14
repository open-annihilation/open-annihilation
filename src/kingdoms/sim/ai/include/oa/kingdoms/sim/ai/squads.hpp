// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Squad records for every seat: construction, release, assignment, and the
// stored dwords. Human commands, unit state and orders use the same table.
#pragma once

#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/orders/build_sites.hpp"
#include "oa/kingdoms/sim/orders/squad_slots.hpp"

#include <array>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::ai::squads {

/// Every seat has 100 records, including the unused membership slot zero.
using SquadTable = std::array<orders::SquadState, orders::seat_squad_slots>;

/// Backs a squad's list with stable storage supplied by its seat. A squad
/// can contain at most the seat's unit limit. Round that up to a power of
/// two for the list's doubling capacity.
struct SquadMembers {
    oa_ref32 base{}; ///< first list position when the list is in use
    std::span<oa_ref32> units{};
};

/// Supplies one member store for each record in the table.
using SquadLists = std::array<SquadMembers, orders::seat_squad_slots>;

/// Connects squad changes to movement.
struct SquadHooks {
    void* context{};
    /// Tells the navigator object the unit's new squad is in place. Takes
    /// only the navigator reference, with no result. A waypoint path sets
    /// its changed mark. Other kinds do nothing. Null is fatal when called.
    void (*notify_navigator)(void* context, oa_ref32 navigator){};
};

/// Prepares an empty squad, clearing its values and movement tallies.
///
/// @param[in,out] squad record to initialise
/// @param seat owning player's reference
/// @param index record number, including zero
/// @return the initialised record
/// @quirk The list tag takes the high byte of the seat reference. The three
///        bytes following it keep their previous contents.
orders::SquadState&
sim_init_squad_record(orders::SquadState& squad, oa_ref32 seat, int32_t index) noexcept;

/// Releases every member list and detaches the table from its owner.
///
/// @param[in,out] seat player whose table is released if present
/// @param[in,out] table records named by the player's squads reference
void sim_free_squads(KingdomsPlayer& seat, SquadTable& table) noexcept;

/// Moves a unit between squads, filling its old place with the last member.
///
/// @param[in,out] unit unit whose squad number changes
/// @param unit_ref reference stored in member lists
/// @param index new squad number, zero for no list or -1 to force removal
/// @param game match whose send flag controls notifications
/// @param seat player named by the unit's seat reference
/// @param[in,out] table squad records of that seat
/// @param[in,out] lists member stores in table order
/// @param motion resolved unit motion, null when the unit has none
/// @param hooks movement notification for an occupied sending seat
/// @quirk A change to zero can notify the navigator even though the unit joins no list.
void sim_assign_unit_squad(
    KingdomsUnit& unit,
    oa_ref32 unit_ref,
    int32_t index,
    const KingdomsGame& game,
    const KingdomsPlayer& seat,
    SquadTable& table,
    const SquadLists& lists,
    const movement::Motion* motion,
    const SquadHooks& hooks
);

/// Writes one value when the seat, squad and slot are present.
///
/// @param seat owning player, or null
/// @param index squad number, 1 through 99
/// @param slot value index, 0 through 7
/// @param value new squad value
/// @param[in,out] table player's squad records
void sim_set_squad_dword(
    const KingdomsPlayer* seat, int32_t index, int32_t slot, int32_t value, SquadTable& table
) noexcept;

/// Reads one of the squad's eight values.
///
/// @param seat owning player, or null
/// @param index squad number, 1 through 99
/// @param slot value index, 0 through 7
/// @param table player's squad records
/// @return the stored value, or zero for a missing seat, table or slot
[[nodiscard]] int32_t sim_squad_dword(
    const KingdomsPlayer* seat, int32_t index, int32_t slot, const SquadTable& table
) noexcept;

/// Reads the squad's formation word.
///
/// @param seat owning player, or null
/// @param index squad number, 1 through 99
/// @param table player's squad records
/// @return the formation word, or zero for a missing seat, table or squad
[[nodiscard]] int32_t
sim_squad_field(const KingdomsPlayer* seat, int32_t index, const SquadTable& table) noexcept;

/// Marks the squad dirty before storing a different occupancy value.
///
/// @param seat owning player, or null
/// @param index squad number, 1 through 99
/// @param value new occupancy mark
/// @param[in,out] table player's squad records
void sim_set_squad_mark(
    const KingdomsPlayer* seat, int32_t index, int32_t value, SquadTable& table
) noexcept;

/// Lists the squad routines without a body.
///
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::ai::squads
