// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads the text of the keys file in use, and changes one key of such a text
// while every other byte stays as it was.

#include "oa/base/text.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_misc.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace oa::kingdoms::data::defs_misc {
namespace {

/// Tells whether a byte can stand in a key's name: an ASCII letter, a digit
/// or an underscore.
bool key_name_char(char byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') ||
           (byte >= '0' && byte <= '9') || byte == '_';
}

/// Skips the comments that start at a place.
///
/// @param text the file
/// @param at the place
/// @return the place, or where the comments there end: a line comment at its
///         line end, and one that never ends at the end of the text
size_t past_comments(std::string_view text, size_t at) {
    while (at + 1 < text.size() && text[at] == '/' &&
           (text[at + 1] == '/' || text[at + 1] == '*')) {
        const bool line = text[at + 1] == '/';
        const size_t end = text.find(line ? "\n" : "*/", at + 2);
        if (end == std::string_view::npos)
            return text.size();
        at = line ? end : end + 2;
    }
    return at;
}

/// Finds the first of some bytes outside comments.
///
/// @param text the file
/// @param at where to look from
/// @param bytes the bytes
/// @return its place, or the end of the text
size_t find_outside_comments(std::string_view text, size_t at, std::string_view bytes) {
    for (at = past_comments(text, at); at < text.size(); at = past_comments(text, at + 1))
        if (bytes.find(text[at]) != std::string_view::npos)
            return at;
    return text.size();
}

/// Finds the opening brace of `[CUSTOMKEYS]`.
///
/// @param text the file
/// @return its place, or the end of the text
size_t find_key_section(std::string_view text) {
    size_t at = find_outside_comments(text, 0, "[");
    while (at < text.size()) {
        const size_t end = text.find_first_of("]\n", at + 1);
        if (end == std::string_view::npos || text[end] == '\n') {
            at = find_outside_comments(text, at + 1, "[");
            continue;
        }
        std::string_view name = text.substr(at + 1, end - (at + 1));
        name.remove_prefix(std::min(name.find_first_not_of(" \t"), name.size()));
        name = name.substr(0, name.find_last_not_of(" \t") + 1);
        if (base::text::iequals(name, "customkeys"))
            return find_outside_comments(text, end + 1, "{");
        at = find_outside_comments(text, end + 1, "[");
    }
    return text.size();
}

} // namespace

std::string installed_key_text(const AssetStore& store) {
    auto file = store.read_if_present("Keys.tdf", LoosePolicy::prefer_loose);
    if (!file || file->bytes.empty())
        file = store.read_if_present("gamedata/keys.tdf");
    if (!file)
        return {};
    return {reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size()};
}

bool write_key_command(std::string& text, std::string_view name, std::string_view command) {
    const size_t count = text.size();
    const size_t open = find_key_section(text);
    if (open == count)
        return false;

    size_t equals = std::string::npos;
    size_t semicolon = std::string::npos;
    int depth = 1;
    size_t i = open + 1;
    while ((i = past_comments(text, i)) < count) {
        if (text[i] == '{')
            ++depth;
        else if (text[i] == '}' && --depth == 0)
            break;
        if (depth != 1 || !key_name_char(text[i])) {
            ++i;
            continue;
        }
        const size_t begin = i;
        while (i < count && key_name_char(text[i]))
            ++i;
        const size_t end = i;
        while (i < count && (text[i] == ' ' || text[i] == '\t'))
            ++i;
        if (i >= count || text[i] != '=')
            continue;
        const size_t mark = i;
        i = find_outside_comments(text, mark + 1, ";\n");
        if (i >= count || text[i] != ';')
            continue;
        if (base::text::iequals(std::string_view(text).substr(begin, end - begin), name)) {
            equals = mark;
            semicolon = i;
        }
        ++i;
    }
    if (i >= count)
        return false;
    if (equals != std::string::npos) {
        text.replace(equals + 1, semicolon - (equals + 1), " " + std::string(command));
        return true;
    }
    text.insert(i, "\n\t" + std::string(name) + " = " + std::string(command) + ";");
    return true;
}

} // namespace oa::kingdoms::data::defs_misc
