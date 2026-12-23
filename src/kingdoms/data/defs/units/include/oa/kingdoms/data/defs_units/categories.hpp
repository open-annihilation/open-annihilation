// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/data/defs_units/expression.hpp"

#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::data::defs_units {

/// Category links in the packed definitions are one-based indices into masks.
/// Expressions keep their original link after the pending table is cleared.
struct UnitCategories {
    std::vector<CategoryMask> masks;
    std::map<std::string, oa_ref32> names;
    std::map<std::string, oa_ref32> expressions;
    std::vector<std::pair<std::string, std::string>> pending;
};

/// Active definitions and category names for a match or a deferred expression.
struct CategoryLookup {
    const UnitTable& units;
    const UnitCategories& table;

    /// @return lookups borrowing this object for the duration of a mask evaluation
    [[nodiscard]] CategoryNames names() &;
};

/// @param text category name or filter
/// @return whether the text contains a category expression operator or a space
[[nodiscard]] bool category_expression(std::string_view text);

/// Finds or allocates a category, deferring expressions until all units are known.
/// @param[in,out] table storage for the current match
/// @param text category name or expression
/// @return the link to the existing or new mask
[[nodiscard]] oa_ref32 defs_get_category_mask(UnitCategories& table, std::string_view text);

/// Adds a named type or all members of a category to a selection.
/// A type numbered past the selection's 512 bits is found but adds nothing.
/// @param[in,out] bits selection to extend, low bit first
/// @param text type or category name
/// @param units sorted match definitions
/// @param[in,out] table categories for those definitions
/// @return true for an individual type, false for a category
[[nodiscard]] bool defs_or_name_into_bitset(
    std::span<uint32_t, 16> bits, const char* text, const UnitTable& units, UnitCategories& table
);

/// Records the unit bit in each category, including the ALL entry supplied by the reader.
/// @param[in,out] table match categories
/// @param unit loaded unit with its final id and token list
void defs_load_category(UnitCategories& table, const LoadedUnit& unit);

/// Compiles pending names first, then fills all masks referenced by expressions.
/// @param[in,out] table the match's categories and pending names
/// @param units sorted definitions with their new ids
void defs_resolve_category_masks(UnitCategories& table, const UnitTable& units);

/// Binds the four target category links, installs membership and resolves expressions.
/// @param[in,out] table fresh category state for this definition pass
/// @param[in,out] units the selected unit types, including the empty first slot
void bind_unit_categories(UnitCategories& table, UnitTable& units);

} // namespace oa::kingdoms::data::defs_units
