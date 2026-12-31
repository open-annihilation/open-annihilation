// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit and movement tables used for the lifetime of a match.
#pragma once

#include "oa/kingdoms/data/defs_canbuild.hpp"
#include "oa/kingdoms/data/defs_units/snapshot.hpp"

#include <span>

namespace oa::kingdoms::data::defs_canbuild {

/// Match services above the definition layer. An absent required service stops loading.
struct DefinitionHooks {
    void* context{};
    /// Constructs the match's object cache. Zero means allocation failed.
    oa_ref32 (*create_cache)(void*){};
    /// Sizes the cache for the display, including after a failed allocation.
    void (*size_cache)(void*, oa_ref32){};
    /// Loads the unit's script into the indexed image store. Zero means no file.
    oa_ref32 (*load_script)(void*, uint16_t, const char*){};
    /// Resolves the pending category masks after all definitions have their new ids.
    void (*resolve_masks)(void*, defs_units::UnitTable&){};
};

/// The definitions span is the live packed table, including the empty first slot.
/// The match keeps both this table and the associated asset names in catalogue.
struct MatchDefinitions {
    const AssetStore& files;
    defs_movement::MovementTable& movement;
    defs_units::UnitTable& catalogue;
    std::span<KingdomsUnitDef> definitions;
    defs_units::UnitSnapshot& snapshot;
    MenuTable& menus;
    /// Product ids in menu order. A nonzero build list link is the first index plus one.
    std::vector<uint16_t>& products;
    defs_units::LoadContext context{};
    defs_units::UnitSet set{};
    bool delay_scripts{};
    const char* movement_path{"gamedata\\moveinfo.tdf"};
    /// Most entries each builder's menu keeps (limits.build-list-entries).
    uint32_t menu_entries{max_grants};
};

/// Loads movement classes, keeps the selected types, renumbers them by name,
/// reads their definitions and scripts, builds the menus and saves the table.
/// @param[in,out] game match with the active count and progress
/// @param[in,out] tables definitions, assets and their backing storage
/// @param hooks cache, script and category owners
/// @return false on a bad table, unreadable definition or invalid build menu
[[nodiscard]] bool tdf_load_moveinfo_and_canbuild(
    KingdomsGame& game, MatchDefinitions& tables, const DefinitionHooks& hooks
);

} // namespace oa::kingdoms::data::defs_canbuild
