// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A text area's lines, caret and editing keys (text_area.hpp). A line is
// edited as a text field's text, so typing and the keys inside a line take
// whole characters as a field does.

#include "oa/ui/kit/text_area.hpp"

#include "oa/ui/kit/looks.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::ui::kit {
namespace {

/// Tells whether a byte continues a UTF-8 character.
///
/// @param byte the byte
/// @return true for 0x80 to 0xBF
[[nodiscard]] bool continues(char byte) noexcept {
    return (static_cast<unsigned char>(byte) & 0xC0U) == 0x80U;
}

/// Returns a line's caret as a field, edits it with `work`, and puts the
/// field's text and caret back.
///
/// @param[in,out] area the area
/// @param work what is done to the field; returns whether it changed
/// @return what `work` returned
template <typename Work>
bool in_line(TextArea& area, Work work) {
    std::string& line = area.lines[area.caret.line];
    TextField field{std::move(line), area.caret.column};
    const bool changed = work(field);
    line = std::move(field.text);
    area.caret.column = field.caret;
    return changed;
}

/// Holds the caret to the text.
///
/// @param[in,out] area the area
void settle(TextArea& area) noexcept {
    if (area.lines.empty())
        area.lines.emplace_back();
    area.caret.line = std::min(area.caret.line, area.lines.size() - 1);
    const std::string& line = area.lines[area.caret.line];
    area.caret.column = std::min(area.caret.column, line.size());
    while (area.caret.column > 0 && area.caret.column < line.size() &&
           continues(line[area.caret.column]))
        --area.caret.column;
}

/// Notes the caret's shown column as the one Up and Down keep.
///
/// @param[in,out] area the area
void keep_goal(TextArea& area) noexcept {
    area.goal = shown_column(area.lines[area.caret.line], area.caret.column);
}

/// Lower-cases an ASCII letter.
///
/// @param byte the byte
/// @return the byte, lower-cased when it is A to Z
[[nodiscard]] char folded(char byte) noexcept {
    return byte >= 'A' && byte <= 'Z' ? static_cast<char>(byte - 'A' + 'a') : byte;
}

/// Tells whether words start at a byte of a line, ignoring ASCII case.
///
/// @param line the line
/// @param at the byte
/// @param words the words
/// @return true when they do
[[nodiscard]] bool
words_at(std::string_view line, std::size_t at, std::string_view words) noexcept {
    if (at > line.size() || line.size() - at < words.size())
        return false;
    for (std::size_t index = 0; index < words.size(); ++index)
        if (folded(line[at + index]) != folded(words[index]))
            return false;
    return true;
}

} // namespace

TextArea text_area(std::string_view text) {
    TextArea area;
    area.lines.clear();
    bool first_break = true;
    std::size_t start = 0;
    for (std::size_t at = 0; at < text.size(); ++at) {
        if (text[at] != '\n')
            continue;
        std::size_t end = at;
        const bool returned = end > start && text[end - 1] == '\r';
        if (returned)
            --end;
        if (first_break)
            area.crlf = returned;
        first_break = false;
        area.lines.emplace_back(text.substr(start, end - start));
        start = at + 1;
    }
    area.lines.emplace_back(text.substr(start));
    return area;
}

std::string area_text(const TextArea& area) {
    std::string text;
    const std::string_view line_break = area.crlf ? "\r\n" : "\n";
    for (std::size_t index = 0; index < area.lines.size(); ++index) {
        if (index > 0)
            text += line_break;
        text += area.lines[index];
    }
    return text;
}

std::size_t shown_column(std::string_view line, std::size_t column) noexcept {
    std::size_t shown = 0;
    const std::size_t end = std::min(column, line.size());
    for (std::size_t at = 0; at < end; ++at) {
        if (line[at] == '\t')
            shown += tab_width - shown % tab_width;
        else if (!continues(line[at]))
            ++shown;
    }
    return shown;
}

std::size_t column_at(std::string_view line, std::size_t shown) noexcept {
    std::size_t reached = 0;
    for (std::size_t at = 0; at < line.size();) {
        const std::size_t width = line[at] == '\t' ? tab_width - reached % tab_width : 1;
        if (shown < reached + width)
            return at;
        reached += width;
        ++at;
        while (at < line.size() && continues(line[at]))
            ++at;
    }
    return line.size();
}

std::string shown_line(std::string_view line) {
    std::string shown;
    shown.reserve(line.size());
    std::size_t column = 0;
    for (const char byte : line) {
        if (byte == '\t') {
            const std::size_t spaces = tab_width - column % tab_width;
            shown.append(spaces, ' ');
            column += spaces;
            continue;
        }
        shown.push_back(byte);
        if (!continues(byte))
            ++column;
    }
    return shown;
}

void area_place(TextArea& area, AreaPlace at) noexcept {
    area.caret = at;
    settle(area);
    keep_goal(area);
}

bool area_type(TextArea& area, std::string_view utf8) {
    settle(area);
    const bool typed = in_line(area, [&](TextField& field) { return insert_text(field, utf8); });
    keep_goal(area);
    return typed;
}

bool area_paste(TextArea& area, std::string_view utf8) {
    // Each piece between line breaks must be text a field takes, with its
    // tabs as spaces; one piece that is not refuses the whole paste.
    std::vector<std::string> pieces(1);
    for (std::size_t at = 0; at < utf8.size(); ++at) {
        const char byte = utf8[at];
        if (byte == '\r' || byte == '\n') {
            if (byte == '\r' && at + 1 < utf8.size() && utf8[at + 1] == '\n')
                ++at;
            pieces.emplace_back();
        } else if (byte == '\t') {
            pieces.back().append(tab_width, ' ');
        } else {
            pieces.back().push_back(byte);
        }
    }
    for (const std::string& piece : pieces) {
        TextField probe;
        if (!piece.empty() && !insert_text(probe, piece))
            return false;
    }
    if (pieces.size() == 1 && pieces.front().empty())
        return false;
    settle(area);
    std::string& line = area.lines[area.caret.line];
    std::string after = line.substr(area.caret.column);
    line.erase(area.caret.column);
    line += pieces.front();
    std::size_t at_line = area.caret.line;
    for (std::size_t index = 1; index < pieces.size(); ++index) {
        ++at_line;
        area.lines.insert(area.lines.begin() + static_cast<std::ptrdiff_t>(at_line), pieces[index]);
    }
    area.caret = {at_line, area.lines[at_line].size()};
    area.lines[at_line] += after;
    keep_goal(area);
    return true;
}

void area_break(TextArea& area) {
    settle(area);
    std::string& line = area.lines[area.caret.line];
    std::size_t indent = 0;
    while (indent < line.size() && indent < area.caret.column &&
           (line[indent] == ' ' || line[indent] == '\t'))
        ++indent;
    std::string next = line.substr(0, indent) + line.substr(area.caret.column);
    line.erase(area.caret.column);
    area.lines.insert(
        area.lines.begin() + static_cast<std::ptrdiff_t>(area.caret.line + 1), std::move(next)
    );
    area.caret = {area.caret.line + 1, indent};
    keep_goal(area);
}

void area_tab(TextArea& area) {
    settle(area);
    const std::size_t shown = shown_column(area.lines[area.caret.line], area.caret.column);
    std::ignore = area_type(area, std::string(tab_width - shown % tab_width, ' '));
}

bool area_edit(TextArea& area, Key pressed, std::size_t page) {
    settle(area);
    const AreaPlace was = area.caret;
    const std::size_t was_lines = area.lines.size();
    const auto vertical = [&](std::size_t lines, bool down) {
        if (down)
            area.caret.line = std::min(area.caret.line + lines, area.lines.size() - 1);
        else
            area.caret.line -= std::min(lines, area.caret.line);
        area.caret.column = column_at(area.lines[area.caret.line], area.goal);
    };
    switch (pressed) {
    case Key::backspace:
        if (area.caret.column == 0 && area.caret.line > 0) {
            std::string joined = std::move(area.lines[area.caret.line]);
            area.lines.erase(area.lines.begin() + static_cast<std::ptrdiff_t>(area.caret.line));
            --area.caret.line;
            area.caret.column = area.lines[area.caret.line].size();
            area.lines[area.caret.line] += joined;
            keep_goal(area);
            return true;
        }
        break;
    case Key::delete_forward:
        if (area.caret.column == area.lines[area.caret.line].size() &&
            area.caret.line + 1 < area.lines.size()) {
            area.lines[area.caret.line] += area.lines[area.caret.line + 1];
            area.lines.erase(area.lines.begin() + static_cast<std::ptrdiff_t>(area.caret.line + 1));
            return true;
        }
        break;
    case Key::left:
        if (area.caret.column == 0 && area.caret.line > 0) {
            --area.caret.line;
            area.caret.column = area.lines[area.caret.line].size();
            keep_goal(area);
            return true;
        }
        break;
    case Key::right:
        if (area.caret.column == area.lines[area.caret.line].size() &&
            area.caret.line + 1 < area.lines.size()) {
            area.caret = {area.caret.line + 1, 0};
            keep_goal(area);
            return true;
        }
        break;
    case Key::up:
        vertical(1, false);
        return area.caret != was;
    case Key::down:
        vertical(1, true);
        return area.caret != was;
    case Key::page_up:
        vertical(std::max<std::size_t>(page, 1), false);
        return area.caret != was;
    case Key::page_down:
        vertical(std::max<std::size_t>(page, 1), true);
        return area.caret != was;
    default:
        break;
    }
    const std::string before = area.lines[area.caret.line];
    std::ignore = in_line(area, [&](TextField& field) { return edit_text(field, pressed); });
    keep_goal(area);
    return area.caret != was || area.lines.size() != was_lines ||
           area.lines[area.caret.line] != before;
}

void area_end(TextArea& area, bool last) noexcept {
    settle(area);
    if (last)
        area.caret = {area.lines.size() - 1, area.lines.back().size()};
    else
        area.caret = {};
    keep_goal(area);
}

void area_show(TextArea& area, std::size_t rows) noexcept {
    if (rows == 0)
        return;
    settle(area);
    if (area.caret.line < area.top)
        area.top = area.caret.line;
    else if (area.caret.line >= area.top + rows)
        area.top = area.caret.line + 1 - rows;
    area.top = std::min(area.top, area.lines.size() - 1);
}

std::optional<AreaPlace>
area_find(const TextArea& area, std::string_view words, AreaPlace from, bool forward) {
    if (words.empty() || area.lines.empty())
        return std::nullopt;
    const std::size_t count = area.lines.size();
    from.line = std::min(from.line, count - 1);
    from.column = std::min(from.column, area.lines[from.line].size());
    // Each line once, from the starting line round to it again; the starting
    // line is searched twice, on its side of the start and then its other.
    for (std::size_t step = 0; step <= count; ++step) {
        const std::size_t line_index =
            forward ? (from.line + step) % count : (from.line + count - step % count) % count;
        const std::string_view line = area.lines[line_index];
        if (forward) {
            const std::size_t first = step == 0 ? from.column : 0;
            const std::size_t last = step == count ? from.column : line.size();
            for (std::size_t at = first; at <= last && at <= line.size(); ++at)
                if (words_at(line, at, words))
                    return AreaPlace{line_index, at};
        } else {
            const std::size_t last = step == 0 ? from.column : line.size() + 1;
            const std::size_t first = step == count ? from.column : 0;
            for (std::size_t at = last; at-- > first;)
                if (words_at(line, at, words))
                    return AreaPlace{line_index, at};
        }
    }
    return std::nullopt;
}

} // namespace oa::ui::kit
