// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/data/persist.hpp"
#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/script/binding.hpp"

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::app {

struct UnitSession;

/// Reads the script machine for a placed unit from its open script blob.
void read_unit_script(UnitSession& match, KingdomsUnit& unit, oa::data::save_bank::Bank& bank);

/// Live owners of the units in a saved match.
struct UnitSession {
    sim::core::units::UnitEnv& pool;
    sim::orders::OrderQueueEnv& queue;
    std::span<sim::ai::squads::SquadTable> squads;
    sim::script::UnitScripts& scripts;
    /// Maps a terminated unit name to a definition number, zero for no match.
    uint16_t (*type)(void*, const char*){};
    /// Reads the open script blob into the machine created for this unit.
    decltype(&read_unit_script) script{read_unit_script};
    /// Placement selects the saved slot and marks it live before resolving links.
    decltype(&sim::core::units::sim_place_unit) place{sim::core::units::sim_place_unit};
    /// Updates the occupied cells after all unit fields and its orders are restored.
    decltype(&sim::map::map_refresh_footprint) refresh{sim::map::map_refresh_footprint};
};

/// Binds both directions of the Units account to the match's live stores.
/// @param[in,out] match owners that remain valid while the bank is in use
/// @return calls for the session reader and writer
[[nodiscard]] data::persist::UnitSaveHooks unit_save_hooks(UnitSession& match);

/// Resolves an existing unit or restores it from the open Units account.
/// @param[in,out] match prepared match and its order, motion and squad stores
/// @param slot unit slot, zero for no unit
/// @param[in,out] bank saved game with the Units account open
/// @return the live unit, or null if the record or placement is unavailable
KingdomsUnit*
sim_eval_unit_expr(UnitSession& match, uint16_t slot, oa::data::save_bank::Bank& bank);

/// Tells whether each saved unit's script record fits the installed script of its unit.
///
/// A unit with no installed script is passed over. So is every unit when a
/// mutator is mounted or saved with the battle: it may bring its own scripts.
///
/// @param[in,out] bank saved battle, whose blob positions are moved
/// @param store mounted game files
/// @return false when a record is not a whole state of that script
[[nodiscard]] bool saved_scripts_fit(oa::data::save_bank::Bank& bank, const AssetStore& store);

} // namespace oa::kingdoms::app
