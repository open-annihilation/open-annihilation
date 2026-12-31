// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What each builder can build, in menu order.
//
// One file grants one unit. The menu is the grants whose product is a loaded
// unit, ordered by the priority in the file. A smaller priority is earlier.
// From the last entry down, compare each with every earlier entry in reverse
// order and swap if strictly smaller. Equal priorities can change places.
#pragma once

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_units.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace oa::kingdoms::data::defs_canbuild {

/// Most loaded units one builder can be granted. A 33rd fails the load.
inline constexpr uint32_t max_grants = 32;

/// Priority left when the file has no menu section, or cannot be read.
inline constexpr double priority_when_menu_missing = 9999999999.0;

/// Priority left when the menu section is present and the priority key is not.
inline constexpr double priority_when_key_missing = 1410065407.0;

/// One unit a builder can build, after units that are not loaded are left out.
struct MenuEntry {
    /// Unit name of the product, as the unit definition stores it.
    std::string unitname;
    /// Definition index of the product.
    uint16_t id{};
    /// Priority the file stored. Smaller is earlier in the menu.
    double priority{};
};

/// One builder's menu. begin is the first entry in MenuTable::entries.
struct BuilderMenu {
    /// Unit name of the builder, as the unit definition stores it.
    std::string unitname;
    /// Definition index of the builder.
    uint16_t id{};
    /// Index of the first entry.
    uint32_t begin{};
    /// How many entries this menu holds. Zero when the builder builds nothing.
    uint32_t count{};
};

/// Every builder's menu from one load.
///
/// Builders follow the unit table. A unit that is not a builder is absent,
/// including a unit that has a directory of grants. A builder with no grants
/// is present with a count of zero.
struct MenuTable {
    std::vector<BuilderMenu> builders;
    std::vector<MenuEntry> entries;
};

/// Clears every menu.
///
/// @param[out] table table to clear; null is ignored
void reset(MenuTable* table) noexcept;

/// Reads canbuild/<builder>/*.tdf for either unit table. Crusades Balance changes
/// the definitions only. The game never opens a separate balance menu folder.
/// Index zero is neither builder nor product. Unknown products are skipped unopened.
/// Unreadable or malformed files grant their product at priority_when_menu_missing.
/// Starting at the last entry, compare against all earlier entries backwards,
/// swapping only when strictly smaller. Equal priorities can change places.
///
/// @param store game files after discovery. Listing exceptions propagate.
/// @param units loaded definitions
/// @param[out] table menus, cleared on failure
/// @param[out] overflow_builder name of the builder exceeding 32 loaded grants, otherwise empty
/// @param kept most entries each menu keeps, the first ones in its order
/// @return false for a null table, null units, duplicate product names or an oversized menu
[[nodiscard]] bool load_installed(
    const AssetStore& store,
    const defs_units::UnitTable* units,
    MenuTable* table,
    std::string* overflow_builder = nullptr,
    uint32_t kept = max_grants
);

/// Sets build counts and adjusts guard and weapon capabilities for immobile builders.
/// The 32-bit build_list_b slot stays zero. MenuTable owns the lists.
///
/// @param[in,out] units definitions used to load the menus
/// @param table menus for these definitions
void apply_menus(defs_units::UnitTable& units, const MenuTable& table);

/// Finds a builder's menu by unit name, ignoring ASCII case.
///
/// @param table loaded menus; null matches nothing
/// @param unitname builder unit name; null or empty matches nothing
/// @return the menu, or null
[[nodiscard]] const BuilderMenu* find_menu(const MenuTable* table, const char* unitname);

} // namespace oa::kingdoms::data::defs_canbuild
