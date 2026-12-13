// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Releases the lookup tables a display owns when that display shuts down.
// The record, the flag word, the bits and whether a released slot is cleared
// are the caller's. Nothing here names one game's layout.
#pragma once

#include <cstddef>
#include <cstdint>

namespace oa::present::display_tables {

/// One lookup table a shutdown may release.
///
/// `slot` is the record's pointer to the table. `bit` is the flag that owns
/// it. The caller lists the tables in the order they are released.
template <typename Record>
struct OwnedTable {
    uint8_t* Record::* slot{};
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
/// @param release frees one table's bytes; a null pointer is passed through
template <typename Record, std::size_t Count, typename Release>
void release_owned_tables(
    Record& record,
    uint32_t flags,
    const OwnedTable<Record> (&tables)[Count],
    bool clear_released,
    Release release
) noexcept {
    for (std::size_t index = 0; index < Count; ++index) {
        const OwnedTable<Record>& table = tables[index];
        if ((flags & table.bit) == 0u) {
            continue;
        }
        release(record.*(table.slot));
        if (clear_released) {
            record.*(table.slot) = nullptr;
        }
    }
}

} // namespace oa::present::display_tables
