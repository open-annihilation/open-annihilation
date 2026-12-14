// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Releases the lookup tables a display owns when that display shuts down.
// The record, the flag word, the bits and whether a released slot is cleared
// are the caller's. Nothing here names one game's layout.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace oa::present::display_tables {

/// One lookup table a shutdown may release.
///
/// `slot` names the table pointer or store reference. `bit` is the flag
/// that owns it. The caller lists the tables in release order.
template <typename Record, typename Slot = uint8_t*>
struct OwnedTable {
    Slot Record::* slot{};
    uint32_t bit{};
};

/// Releases each listed table whose flag bit is set.
///
/// `flags` is the caller's flag word and is not modified. The tables are
/// visited in the order given, which need not be the order of the bits. A
/// set bit releases that table, and a null table is released too. `release`
/// frees the bytes; it is not asked to clear the slot. When `clear_released`
/// is set, the slot is set to null after the release. When it is clear, the
/// slot is left as it was.
///
/// @param[in,out] record the caller's record
/// @param flags the flag word
/// @param tables the tables, in release order
/// @param clear_released whether a released slot is set to null
/// @param release releases one table through its owner, even for a null slot
template <typename Record, typename Slot, std::size_t Count, typename Release>
void release_owned_tables(
    Record& record,
    uint32_t flags,
    const OwnedTable<Record, Slot> (&tables)[Count],
    bool clear_released,
    Release release
) noexcept {
    static_assert(std::is_trivially_copyable_v<Slot>);
    for (std::size_t index = 0; index < Count; ++index) {
        const auto& table = tables[index];
        if ((flags & table.bit) == 0u) {
            continue;
        }
        // A packed display can place a slot between word boundaries.
        auto* const bytes = reinterpret_cast<std::byte*>(&(record.*(table.slot)));
        Slot value;
        std::memcpy(&value, bytes, sizeof value);
        release(value);
        if (clear_released) {
            const Slot empty{};
            std::memcpy(bytes, &empty, sizeof empty);
        }
    }
}

} // namespace oa::present::display_tables
