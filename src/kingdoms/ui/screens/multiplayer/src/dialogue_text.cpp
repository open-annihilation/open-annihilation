// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "dialogue_text.hpp"

#include "oa/base/text/line_break.hpp"

#include <algorithm>
#include <utility>

namespace oa::kingdoms::ui::screens_multiplayer {
namespace {

/// Bytes of the character at the start of `text`, which is not empty.
std::size_t character(std::string_view text) {
    return oa::base::text::break_character(text).bytes;
}

/// Counts the characters of a text.
std::size_t characters(std::string_view text) {
    std::size_t count = 0;
    for (; !text.empty(); text.remove_prefix(character(text)))
        ++count;
    return count;
}

/// Tells whether a place in a text is between two characters.
bool between(std::string_view text, std::size_t at) {
    std::size_t start = 0;
    while (start < at)
        start += character(text.substr(start));
    return start == at;
}

/// Returns the bytes an entry may hold: its characters' room and the bytes past one of each.
std::size_t room(std::string_view text, std::size_t limit) {
    return limit + text.size() - characters(text);
}

} // namespace

std::vector<std::string> wrap_text(std::string_view text, int32_t width, const Measure& measure) {
    std::vector<std::string> rows(1);
    const auto fits = [&](const std::string& row) { return measure(row) <= width; };
    while (!text.empty()) {
        if (text.front() == '\n') {
            rows.emplace_back();
            text.remove_prefix(1);
            continue;
        }
        // The spaces before a word go with it, and are dropped where a row ends.
        const auto letters = text.find_first_not_of(' ');
        const auto end =
            letters == std::string_view::npos ? letters : text.find_first_of(" \n", letters);
        std::string word(text.substr(0, end));
        text.remove_prefix(word.size());
        if (fits(rows.back() + word)) {
            rows.back() += word;
            continue;
        }
        if (!rows.back().empty()) {
            rows.emplace_back();
            word.erase(0, word.find_first_not_of(' '));
        }
        while (!word.empty()) {
            const auto size = character(word);
            if (!rows.back().empty() && !fits(rows.back() + word.substr(0, size)))
                rows.emplace_back();
            rows.back() += word.substr(0, size);
            word.erase(0, size);
        }
    }
    return rows;
}

std::string fitting_start(std::string_view text, int32_t width, const Measure& measure) {
    std::string shown(text);
    if (measure(shown) <= width)
        return shown;
    shown.clear();
    while (!text.empty()) {
        const auto size = character(text);
        auto longer = shown + std::string(text.substr(0, size));
        if (measure(longer) > width)
            break;
        shown = std::move(longer);
        text.remove_prefix(size);
    }
    return shown;
}

EntryView
entry_view(std::string_view text, std::size_t caret, int32_t width, const Measure& measure) {
    caret = std::min(caret, text.size());
    std::string before(text.substr(0, caret));
    while (!before.empty() && measure(before) > width)
        before.erase(0, character(before));
    const int32_t column = measure(before);
    return {fitting_start(before + std::string(text.substr(caret)), width, measure), column};
}

void type_character(
    formats::gui::Widget& entry,
    std::string_view character,
    std::size_t limit,
    gui::panel::Caret& caret
) {
    const auto& text = entry.edit_text.text;
    if (characters(text) >= limit)
        return;
    const std::size_t bytes = room(text, limit) + character.size() - 1;
    for (const char byte : character)
        gui::panel::type(entry, static_cast<unsigned char>(byte), bytes, caret);
}

void edit_character(
    formats::gui::Widget& entry, int32_t key, std::size_t limit, gui::panel::Caret& caret
) {
    const auto& text = entry.edit_text.text;
    const std::size_t bytes = room(text, limit);
    // The caret goes to the end of a text that was not typed here.
    auto at = caret.text == text ? static_cast<std::size_t>(caret.at) : text.size();
    const std::string before = text;
    // The caret stays in place while the bytes of the character after it go.
    if (key == gui::toolkit_rules::keys().del) {
        const auto after = std::string_view(before).substr(at);
        for (auto left = after.empty() ? 0 : character(after); left > 0; --left)
            gui::panel::type(entry, key, bytes, caret);
        return;
    }
    do {
        const auto last = at;
        gui::panel::type(entry, key, bytes, caret);
        at = static_cast<std::size_t>(caret.at);
        if (at == last)
            break;
    } while (!between(before, at));
}

} // namespace oa::kingdoms::ui::screens_multiplayer
