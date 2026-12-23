// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>
#include <span>

namespace oa::data::defs_shared {

/// Adds the category members that fit in a selection.
///
/// @param[in,out] target selection to extend
/// @param category words of the category mask
inline void
merge_category(std::span<uint32_t> target, std::span<const uint32_t> category) noexcept {
    for (std::size_t i = 0; i < target.size() && i < category.size(); ++i)
        target[i] |= category[i];
}

/// Adds a unit type or category to a selection. Only a miss can create a category.
///
/// @param[in,out] target selection to extend
/// @param name unit or category name
/// @param type_id looks up a unit name, returning zero on a miss
/// @param category_mask finds or creates the named mask, empty on allocation failure
/// @param set_bit sets a unit bit in the selection under the game's bounds rule
/// @return true for a unit type, false for a category
template <class TypeId, class CategoryMask, class SetBit>
[[nodiscard]] bool add_type_or_category(
    std::span<uint32_t> target,
    const char* name,
    TypeId type_id,
    CategoryMask category_mask,
    SetBit set_bit
) {
    if (const auto id = type_id(name)) {
        set_bit(id);
        return true;
    }
    merge_category(target, category_mask(name));
    return false;
}

} // namespace oa::data::defs_shared
