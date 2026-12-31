// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/player_mutes.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace oa::ui::player_mutes {
namespace {

constexpr std::string_view blanks = " \t\r\n";

char lower(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool starts_with(std::string_view text, std::string_view start) noexcept {
    if (text.size() < start.size())
        return false;
    for (std::size_t i = 0; i < start.size(); ++i)
        if (lower(text[i]) != lower(start[i]))
            return false;
    return true;
}

bool same(std::string_view a, std::string_view b) noexcept {
    return a.size() == b.size() && starts_with(a, b);
}

std::string_view trimmed(std::string_view text) noexcept {
    const auto first = text.find_first_not_of(blanks);
    if (first == std::string_view::npos)
        return {};
    return text.substr(first, text.find_last_not_of(blanks) - first + 1);
}

/// Takes a word off the front of a text, when it starts with that whole word.
///
/// @param[in,out] text the text; past the word and the blanks after it on success
/// @param word the word
/// @return true when it did
bool take_word(std::string_view& text, std::string_view word) noexcept {
    if (!starts_with(text, word))
        return false;
    const auto rest = text.substr(word.size());
    if (!rest.empty() && blanks.find(rest.front()) == std::string_view::npos)
        return false;
    text = trimmed(rest);
    return true;
}

std::string describe(std::string_view name, uint8_t bits) {
    std::string line = "[mute] " + std::string(name) + ":";
    if (bits == 0)
        return line + " nothing muted";
    if ((bits & mute_chat) != 0)
        line += " chat";
    if ((bits & mute_pings) != 0)
        line += " pings";
    if ((bits & mute_drawings) != 0)
        line += " drawings";
    return line;
}

/// Finds the player a name means.
///
/// @param[out] problem why there is none
/// @return the slot, or nothing
std::optional<std::size_t>
find_player(std::string_view name, std::span<const std::string> names, std::string& problem) {
    std::optional<std::size_t> found;
    std::size_t starting = 0;
    for (std::size_t slot = 0; slot < names.size(); ++slot) {
        if (names[slot].empty())
            continue;
        if (same(names[slot], name))
            return slot;
        if (starts_with(names[slot], name)) {
            found = slot;
            ++starting;
        }
    }
    if (starting == 1)
        return found;
    problem = starting > 1 ? "[mute] that name matches more than one player"
                           : "[mute] no player called '" + std::string(name) + "'";
    return std::nullopt;
}

} // namespace

std::optional<std::vector<std::string>>
run_mute_line(std::string_view line, std::span<const std::string> names, std::span<uint8_t> mutes) {
    auto text = trimmed(line);
    if (text.empty() || text.front() != '.')
        return std::nullopt;
    text.remove_prefix(1);
    std::vector<std::string> shown;
    std::string problem;
    if (take_word(text, "unmute")) {
        if (text.empty() || same(text, "all")) {
            std::ranges::fill(mutes, uint8_t{0});
            shown.emplace_back("[mute] all mutes cleared");
        } else if (const auto slot = find_player(text, names, problem)) {
            mutes[*slot] = 0;
            shown.push_back(describe(names[*slot], 0));
        } else {
            shown.push_back(std::move(problem));
        }
        return shown;
    }
    if (!take_word(text, "mute"))
        return std::nullopt;
    if (text.empty()) {
        for (std::size_t slot = 0; slot < std::min(mutes.size(), names.size()); ++slot)
            if (mutes[slot] != 0)
                shown.push_back(describe(names[slot], mutes[slot]));
        if (shown.empty())
            shown.emplace_back("[mute] nobody is muted");
        return shown;
    }
    uint8_t bits = mute_all;
    if (take_word(text, "chat"))
        bits = mute_chat;
    else if (take_word(text, "ping") || take_word(text, "pings"))
        bits = mute_pings;
    else if (take_word(text, "draw") || take_word(text, "drawings"))
        bits = mute_drawings;
    if (text.empty()) {
        shown.emplace_back("[mute] usage: .mute <name>  |  .mute chat|ping|draw <name>");
    } else if (const auto slot = find_player(text, names, problem)) {
        mutes[*slot] = static_cast<uint8_t>(mutes[*slot] | bits);
        shown.push_back(describe(names[*slot], mutes[*slot]));
    } else {
        shown.push_back(std::move(problem));
    }
    return shown;
}

} // namespace oa::ui::player_mutes
