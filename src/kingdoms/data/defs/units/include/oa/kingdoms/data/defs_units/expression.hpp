// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::data::defs_units {

/// One bit per type, in ascending order from the low bit of the first word.
using CategoryMask = std::array<uint32_t, 16>;
static_assert(sizeof(CategoryMask) == 64);

/// The active unit and category tables. Lookups never create a category.
struct CategoryNames {
    void* context{};
    /// Returns the type id in the active table, or zero for a miss.
    uint16_t (*unit)(void*, std::string_view){};
    /// Borrows the named mask or returns null if absent.
    const CategoryMask* (*category)(void*, std::string_view){};
};

/// Evaluates one category expression using the match's definition tables.
/// Parentheses group expressions. Adjacent operands form a union after the
/// explicit operations. Complements are relative to the registered ALL mask.
/// @param text expression with space-separated words or symbolic operators
/// @param names unit and category lookups
/// @return the resulting type mask, empty for an invalid expression
/// @quirk Each operand's text is cleared before the unit and category lookups.
///        The complement operation looks up ALL separately by name.
[[nodiscard]] CategoryMask
defs_compile_category_mask(std::string_view text, const CategoryNames& names);

} // namespace oa::kingdoms::data::defs_units
