// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "dialogue_text.hpp"

#include "oa/base/text/line_break.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"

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

/// Returns the bytes an entry may hold: its characters' room and the bytes past one of each.
std::size_t room(std::string_view text, std::size_t limit) {
    return limit + text.size() - characters(text);
}

} // namespace

std::vector<std::string> wrap_text(std::string_view text, int32_t width, const Measure& measure) {
    std::vector<std::string> rows;
    const auto fits = [&](std::string_view row) { return measure(std::string(row)) <= width; };
    for (;;) {
        const auto end = text.find('\n');
        auto line = text.substr(0, end);
        do {
            const auto row = oa::base::text::first_row(line, fits);
            rows.emplace_back(line.substr(0, row.bytes));
            line.remove_prefix(row.next);
        } while (!line.empty());
        if (end == std::string_view::npos)
            return rows;
        text.remove_prefix(end + 1);
    }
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

void type_character(
    formats::gui::Widget& entry, int32_t key, std::size_t limit, gui::panel::Caret& caret
) {
    constexpr std::size_t longest_character = 4;
    const auto& text = entry.edit_text.text;
    const bool letter = key >= ' ' && key < gui::toolkit_rules::keys().del;
    if (!letter && !gui::is_letter_key(key))
        gui::panel::type(entry, key, room(text, limit), caret);
    else if (characters(text) < limit)
        gui::panel::type(entry, key, room(text, limit) + longest_character - 1, caret);
}

} // namespace oa::kingdoms::ui::screens_multiplayer
