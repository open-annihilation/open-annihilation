// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What each builder can build, in menu order.
//
// One file grants one unit. The menu is the grants whose product is a loaded
// unit, ordered by the priority in the file. A smaller priority is earlier.
// Equal priorities keep the order the directory listed the files in.
#pragma once

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_units.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace oa::kingdoms::data::defs_canbuild {

/// Which build-menu directory a load reads.
enum class MenuSet : uint8_t {
    /// canbuild/<builder>/<unit>.tdf
    standard,
    /// The Crusades Balance directory, canbuildcb/<builder>/<unit>.tdf.
    crusades,
};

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

/// Replaces the table with one set of build menus.
///
/// A builder is a loaded unit with the builder trait. Its directory is named
/// by its unit name. A grant whose product is not a loaded unit is left out.
/// A file that does not parse fails the load.
///
/// @param store game files, after Kingdoms discovery
/// @param set which directory to read
/// @param units loaded definitions the grants name; null leaves the table clear
/// @param[out] table table to fill; cleared even when loading fails
/// @param[out] error parse failure of the first bad file; may be null
/// @return false when units is null or a file does not parse
[[nodiscard]] bool load_installed(
    const AssetStore& store,
    MenuSet set,
    const defs_units::UnitTable* units,
    MenuTable* table,
    formats::tdf::ParseError* error
);

/// Finds a builder's menu by unit name, ignoring ASCII case.
///
/// @param table loaded menus; null matches nothing
/// @param unitname builder unit name; null or empty matches nothing
/// @return the menu, or null
[[nodiscard]] const BuilderMenu* find_menu(const MenuTable* table, const char* unitname);

} // namespace oa::kingdoms::data::defs_canbuild
