// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reading a typed gift under sharing.give-commands: the player it names and the
// amount. Both games' consoles call these with their own players.
#pragma once

#include "oa/ui/services/commands.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace oa::ui::services {

/// The most characters of a player's name a give command compares and shows.
inline constexpr std::size_t gift_name_bytes = 64;

/// Reads a whole amount made of digits only.
///
/// @param text the token, or null
/// @param[out] amount the amount, at most 999,999,999
/// @return false for anything else, or an amount of 0
[[nodiscard]] inline bool read_gift_amount(const char* text, uint32_t& amount) noexcept {
    constexpr uint32_t most = 999'999'999;
    constexpr uint32_t base = 10;
    if (text == nullptr || *text == '\0')
        return false;
    uint32_t total = 0;
    for (; *text != '\0'; ++text) {
        if (*text < '0' || *text > '9')
            return false;
        total = total * base + static_cast<uint32_t>(*text - '0');
        if (total > most)
            total = most;
    }
    amount = total;
    return total != 0;
}

/// Tells whether a name begins with a text, ignoring ASCII case.
///
/// @param name the name
/// @param text the text
/// @return true when it does
[[nodiscard]] inline bool begins_nocase(const char* name, const char* text) noexcept {
    for (; *text != '\0'; ++name, ++text)
        if (lower_ascii(*name) != lower_ascii(*text))
            return false;
    return true;
}

/// Joins the tokens that make a player's name, which may hold spaces.
///
/// @param token gives a token's text for its index
/// @param first the first token of the name
/// @param last the token after the name
/// @param[out] wanted the name, cut at its size
template <class Token>
void join_gift_name(
    const Token& token, int32_t first, int32_t last, char (&wanted)[gift_name_bytes]
) noexcept {
    std::size_t length = 0;
    wanted[0] = '\0';
    for (int32_t at = first; at < last; ++at) {
        const int written = std::snprintf(
            wanted + length, sizeof wanted - length, at == first ? "%s" : " %s", token(at)
        );
        if (written < 0 || static_cast<std::size_t>(written) >= sizeof wanted - length)
            break;
        length += static_cast<std::size_t>(written);
    }
}

/// Finds the player a give command names: one whose whole name it is, else the
/// slot it numbers, else the one player whose name begins with it.
///
/// @param wanted the name or slot number
/// @param count the match's player slots, at most ten
/// @param name gives a slot's player name, or null for a slot nobody plays
/// @param[out] several set when more than one name begins with it
/// @return the player slot, or `count` for none
template <class Name>
[[nodiscard]] uint8_t
find_gift_player(const char* wanted, uint8_t count, const Name& name, bool& several) noexcept {
    several = false;
    uint8_t begun = count;
    for (uint8_t slot = 0; slot < count; ++slot) {
        const char* const player = name(slot);
        if (player == nullptr)
            continue;
        if (equal_nocase(player, wanted))
            return slot;
        if (!begins_nocase(player, wanted))
            continue;
        several = several || begun != count;
        begun = slot;
    }
    if (wanted[0] >= '0' && wanted[0] <= '9' && wanted[1] == '\0') {
        several = false;
        const auto slot = static_cast<uint8_t>(wanted[0] - '0');
        return slot < count && name(slot) != nullptr ? slot : count;
    }
    return begun;
}

} // namespace oa::ui::services
