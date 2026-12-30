// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Words the player reads. A 3.1c translation wins. Otherwise the Boneyards
// catalogue speaks, and otherwise the English in the source is shown.
#pragma once

#include "oa/boneyards/utf8.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/languages/translation.hpp"

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

namespace oa::boneyards {

/// A GUI caption holds this many bytes. A longer translation is not shown.
inline constexpr std::size_t k_shown_text_limit = 127;

/// Translates one line for a screen file.
///
/// A 3.1c translation is used when it fits a caption. Otherwise the catalogue
/// is used when it has this line. Nothing means the English stays.
///
/// @param english the line as the screen file writes it
/// @return the line to show, or nothing to keep `english`
[[nodiscard]] inline std::optional<std::string> translate_line(std::string_view english) {
    if (english.empty())
        return std::nullopt;
    if (auto game = oa::data::languages::translation_of(english)) {
        if (game->size() <= k_shown_text_limit)
            return std::move(*game);
    }
    const std::string_view own = oa::data::languages::interface_text(english);
    if (own != english)
        return std::string(own);
    return std::nullopt;
}

/// The words a player sees for one English line.
///
/// The pointer stays valid until the next call on this thread. Copy it before
/// calling again. A null or empty line is returned as it is.
///
/// @param english the line as the source writes it; may be null
/// @return the line to show; never null
inline const char* shown_text(const char* english) {
    static thread_local std::string storage;
    if (english == nullptr || english[0] == '\0')
        return english != nullptr ? english : "";
    // Copy first: `english` may point into `storage` from the previous call.
    const std::string source(english);
    if (auto game = oa::data::languages::translation_of(source)) {
        storage = std::move(*game);
        return storage.c_str();
    }
    const std::string_view own = oa::data::languages::interface_text(source);
    if (own != source) {
        storage.assign(own.begin(), own.end());
        return storage.c_str();
    }
    return english;
}

/// A mark of a sentence, such as `{player}`, and what stands in its place.
struct Place {
    std::string_view mark{};
    std::string_view text{};
};

/// The words of a text that only a language pack replaces.
///
/// A screen whose words no installed language ever changed asks here, and not
/// shown_text, so those languages keep showing what they always did.
/// A text of several lines is worded line by line, each without the square
/// brackets around it.
///
/// @param english the text as the source writes it; a pack's id of each line
/// @param places what stands for each of the line's marks
/// @return the pack's words, or `english`, with every mark filled in
[[nodiscard]] inline std::string
worded(std::string_view english, std::initializer_list<Place> places = {}) {
    std::string line;
    for (std::string_view left = english;;) {
        const std::size_t end = std::min(left.find('\n'), left.size());
        std::string_view one = left.substr(0, end);
        // A table's id cannot hold the brackets some lines stand in.
        const bool bracketed = one.size() > 2 && one.front() == '[' && one.back() == ']';
        if (bracketed)
            one = one.substr(1, one.size() - 2);
        const std::string words =
            oa::data::languages::translation_of(one).value_or(std::string(one));
        line += bracketed ? '[' + words + ']' : words;
        if (end == left.size())
            break;
        line += '\n';
        left.remove_prefix(end + 1);
    }
    std::string filled;
    std::size_t at = 0;
    while (at < line.size()) {
        const std::string_view rest = std::string_view(line).substr(at);
        const auto* const place = std::find_if(places.begin(), places.end(), [&](const Place& p) {
            return rest.starts_with(p.mark);
        });
        if (place != places.end()) {
            filled += place->text;
            at += place->mark.size();
        } else
            filled += line[at++];
    }
    return filled;
}

/// Copies a line into a field in the language the player is reading.
///
/// @param[out] out field receiving the line; null is ignored
/// @param capacity size of the field, terminator included
/// @param english the line as the source writes it; may be null
inline void copy_shown(char* out, std::size_t capacity, const char* english) {
    utf8::copy(out, capacity, shown_text(english), 0);
}

/// The printf conversions a template holds, in order, flags and width kept.
///
/// "%s, %d:%02d" gives "s|d|02d|". `%%` is text and is left out. A lone `%`
/// at the end is kept as `!`, so it never matches a whole template.
///
/// @param pattern a printf template
/// @return the conversions, each ended by `|`
[[nodiscard]] inline std::string printf_conversions(std::string_view pattern) {
    std::string kinds;
    for (std::size_t at = 0; at < pattern.size(); ++at) {
        if (pattern[at] != '%')
            continue;
        std::size_t end = at + 1;
        while (end < pattern.size() && pattern[end] != '\0' &&
               std::strchr("-+ #0123456789.*hljztL", pattern[end]) != nullptr)
            ++end;
        if (end >= pattern.size()) {
            kinds += '!';
            break;
        }
        if (pattern[end] != '%') {
            kinds.append(pattern.substr(at + 1, end - at));
            kinds += '|';
        }
        at = end;
    }
    return kinds;
}

/// Copies a printf template into a field in the language the player is reading.
///
/// A translation is used only when it takes the same arguments as the English,
/// after it is cut to the field. A language pack's mistake shows the English.
///
/// @param[out] out field receiving the template; null is ignored
/// @param capacity size of the field, terminator included
/// @param english the template as the source writes it; may be null
inline void copy_shown_pattern(char* out, std::size_t capacity, const char* english) {
    if (out == nullptr || capacity == 0)
        return;
    copy_shown(out, capacity, english);
    const char* source = english != nullptr ? english : "";
    if (printf_conversions(out) != printf_conversions(source))
        utf8::copy(out, capacity, source, 0);
}

} // namespace oa::boneyards
