// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match unit sets and mission restrictions.
#pragma once

#include "oa/kingdoms/data/defs_units/unit_filter.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::data::defs_units {

/// Storage operations on the live unit table. Both calls are required
/// when the mission's unit list opens.
struct UnitSnapshotHooks {
    void* context{};
    /// Releases the previous image, clears its state and enables writes
    /// to the live table. A missing call stops the load.
    void (*discard)(void*, std::span<KingdomsUnitDef>){};
    /// Protects the live table and saves a new image of the active slots.
    /// A missing call stops the load.
    void (*store)(void*, std::span<const KingdomsUnitDef>){};
};

/// Match owner's file and definition storage. The definitions span backs
/// game.unit_defs and includes slot zero. The file loader retains weapon
/// and asset data in loaded. Only the packed definitions drive the match.
struct MissionUnits {
    uint8_t initial_load{1};
    uint8_t previous_balance{};
    UnitNameFilter filter{};
    const AssetStore* files{};
    LoadContext context{};
    UnitTable* loaded{};
    std::span<KingdomsUnitDef> definitions{};
    UnitSnapshotHooks snapshots{};
};

/// Refreshes the match definitions when missing, marked for reload or
/// switching between standard and Crusades Balance.
///
/// @param[in,out] game match with the table's active count and reload flag
/// @param[in,out] units catalogue state and storage for every selected file plus slot zero
/// @quirk The first check remembers the balance without comparing it to a previous set.
void defs_reload_unit_fbi(KingdomsGame& game, MissionUnits& units);

/// Marks the first definition matching each listed name and each side's
/// commander. A missing file leaves all flags alone.
///
/// @param game match with the live definition count and side records
/// @param[in,out] units match catalogue and snapshot operations
/// @param path mission string in slot five, or null when absent
/// @quirk Slot zero keeps its acceptance bit even when unlisted.
void defs_select_mission_units(const KingdomsGame& game, MissionUnits& units, const char* path);

/// Lists the unit table operations still needed by match loading.
///
/// @return required snapshot and seat operations
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::data::defs_units
