// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/game_starts.hpp"

#include <algorithm>

namespace oa::app {

const GameStart*
find_game_start(std::span<const GameStart> starts, std::string_view word) noexcept {
    if (word.empty())
        return nullptr;
    for (const GameStart& start : starts)
        if (std::ranges::find(start.words, word) != start.words.end())
            return &start;
    return nullptr;
}

std::string game_start_ids(std::span<const GameStart> starts) {
    std::string text;
    for (std::size_t index = 0; index < starts.size(); ++index) {
        if (index > 0)
            text += index + 1 == starts.size() ? " or " : ", ";
        text += starts[index].id;
    }
    return text;
}

std::string_view first_refused_word(
    std::span<const std::string> command_words,
    std::span<const std::string_view> honoured,
    const std::function<bool(const std::string&, bool)>& accepts
) {
    for (const std::string& word : command_words) {
        const bool listed = std::ranges::find(honoured, std::string_view(word)) != honoured.end();
        if (!(accepts ? accepts(word, listed) : listed))
            return word;
    }
    return {};
}

} // namespace oa::app
