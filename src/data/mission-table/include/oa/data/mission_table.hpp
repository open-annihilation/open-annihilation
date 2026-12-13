// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The leading MISSION blocks of a campaign document, for both games.
//
// The list is MISSION0, MISSION1, and so on, and it stops at the first
// missing number or at the caller's table size. A mission's shown name is
// the language word joined to missionname when that field is present,
// otherwise missionname, otherwise the unnamed-mission sentence.
#pragma once

#include "oa/formats/tdf.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>

namespace oa::data::mission_table {

/// The sentence stored for a mission block that names no mission.
inline constexpr char unnamed_mission[] = "Error -- Unnamed Mission";

/// The block MISSION0, MISSION1, and so on, or null when that number is absent.
///
/// @param root the campaign document's root, or null
/// @param index the mission number, from 0
/// @return the block, or null
[[nodiscard]] inline const oa::formats::tdf::Block*
mission_block(const oa::formats::tdf::Block* root, int32_t index) noexcept {
    if (root == nullptr || index < 0)
        return nullptr;
    char key[24];
    if (std::snprintf(key, sizeof key, "MISSION%d", index) >= static_cast<int>(sizeof key))
        return nullptr;
    return oa::formats::tdf::find_child(root, key);
}

/// How many leading mission blocks the document has.
///
/// Counting stops at `limit` and at the first missing number. `limit` is the
/// caller's table: one game holds 256 missions and the other holds 64.
///
/// @param root the campaign document's root, or null
/// @param limit the most missions to count; zero counts none
/// @return the count, never more than `limit`
[[nodiscard]] inline int32_t
count_missions(const oa::formats::tdf::Block* root, int32_t limit) noexcept {
    if (root == nullptr || limit <= 0)
        return 0;
    int32_t count = 0;
    while (count < limit && mission_block(root, count) != nullptr) {
        if (count == 2147483647)
            break;
        ++count;
    }
    return count;
}

/// Writes the name a mission shows in a language.
///
/// The language word joined to `missionname` wins when that field is
/// present, even when its text is empty. Otherwise `missionname` is used.
/// An empty language word reads `missionname`. A mission that names neither
/// is the unnamed-mission sentence.
///
/// @param mission the mission block, or null
/// @param language the language word, or empty for the mission's own name
/// @param[out] out the name, cut to `capacity - 1` characters
/// @param capacity size of `out` in bytes
inline void mission_title(
    const oa::formats::tdf::Block* mission,
    std::string_view language,
    char* out,
    std::size_t capacity
) noexcept {
    if (capacity == 0 || out == nullptr)
        return;
    out[0] = '\0';
    if (!language.empty() && language.size() + sizeof "missionname" <= 0x100) {
        char key[0x100];
        std::memcpy(key, language.data(), language.size());
        std::memcpy(key + language.size(), "missionname", sizeof "missionname");
        if (oa::formats::tdf::get_string(mission, key, out, capacity, nullptr))
            return;
    }
    (void)oa::formats::tdf::get_string(mission, "missionname", out, capacity, unnamed_mission);
}

/// Writes the mission file a block names, or an empty name when it names none.
///
/// @param mission the mission block, or null
/// @param[out] out the file name, cut to `capacity - 1` characters
/// @param capacity size of `out` in bytes
inline void
mission_file(const oa::formats::tdf::Block* mission, char* out, std::size_t capacity) noexcept {
    if (capacity == 0 || out == nullptr)
        return;
    (void)oa::formats::tdf::get_string(mission, "missionfile", out, capacity, "");
}

} // namespace oa::data::mission_table
