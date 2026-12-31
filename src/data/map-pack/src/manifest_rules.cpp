// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "manifest_rules.hpp"

#include <string>
#include <utility>

namespace oa::data::map_pack::rules {

namespace {

/// The first code point that is not a C0 control character.
constexpr char32_t first_printable = 0x20;

/// The delete character, and the last C1 control character.
constexpr char32_t delete_character = 0x7F;
constexpr char32_t last_c1_control = 0x9F;

/// The line separator and the paragraph separator.
constexpr char32_t line_separator = 0x2028;
constexpr char32_t paragraph_separator = 0x2029;

/// Decodes UTF-8 into its code points.
///
/// The manifest reader has already refused bytes that are not UTF-8.
///
/// @param text the text
/// @return its code points
std::u32string code_points(std::string_view text) {
    std::u32string characters;
    std::size_t at = 0;
    while (at < text.size()) {
        const auto lead = static_cast<unsigned char>(text[at]);
        char32_t code_point = lead;
        std::size_t length = 1;
        if (lead >= 0xF0) {
            code_point = lead & 0x07;
            length = 4;
        } else if (lead >= 0xE0) {
            code_point = lead & 0x0F;
            length = 3;
        } else if (lead >= 0xC0) {
            code_point = lead & 0x1F;
            length = 2;
        }
        for (std::size_t index = 1; index < length && at + index < text.size(); ++index) {
            code_point = (code_point << 6) | (static_cast<unsigned char>(text[at + index]) & 0x3F);
        }
        at += length;
        characters.push_back(code_point);
    }
    return characters;
}

/// Lowers ASCII letters.
///
/// @param character a byte
/// @return the byte, A-Z made a-z
char ascii_lower(unsigned char character) {
    if (character >= 'A' && character <= 'Z')
        return static_cast<char>(character - 'A' + 'a');
    return static_cast<char>(character);
}

/// Tells whether a character breaks a line of plain text.
///
/// A control character (C0, delete or C1), a line separator or a paragraph
/// separator, as a mod's description refuses them.
///
/// @param character the code point
/// @return true when a one-line text may not hold it
bool breaks_line(char32_t character) {
    return character < first_printable ||
           (character >= delete_character && character <= last_c1_control) ||
           character == line_separator || character == paragraph_separator;
}

/// Tells whether a byte is a hexadecimal digit, ignoring ASCII case.
///
/// @param character the byte
/// @return true when it is 0-9 or a-f
bool hex_digit(unsigned char character) {
    const unsigned char folded = ascii_lower(character);
    return (folded >= '0' && folded <= '9') || (folded >= 'a' && folded <= 'f');
}

} // namespace

void add_problem(
    std::vector<Problem>& problems,
    oamod::TextPosition position,
    std::string key,
    std::string message
) {
    problems.push_back(Problem{position.line, position.column, std::move(key), std::move(message)});
}

bool one_line(std::string_view text) {
    const std::u32string characters = code_points(text);
    for (const char32_t character : characters)
        if (breaks_line(character))
            return false;
    return true;
}

std::size_t character_count(std::string_view text) {
    return code_points(text).size();
}

std::string folded(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (const unsigned char character : text)
        out.push_back(ascii_lower(character));
    return out;
}

bool same_ascii(std::string_view left, std::string_view right) {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index)
        if (ascii_lower(static_cast<unsigned char>(left[index])) !=
            ascii_lower(static_cast<unsigned char>(right[index])))
            return false;
    return true;
}

bool ends_ascii(std::string_view text, std::string_view suffix) {
    if (text.size() < suffix.size())
        return false;
    return same_ascii(text.substr(text.size() - suffix.size()), suffix);
}

bool under_folder(std::string_view path, std::string_view folder) {
    if (path.size() <= folder.size() || path[folder.size()] != '/')
        return false;
    return same_ascii(path.substr(0, folder.size()), folder);
}

bool one_line_text(
    const oamod::Node& node,
    const std::string& key,
    std::size_t most,
    std::vector<Problem>& problems,
    std::string& text
) {
    if (node.kind != oamod::NodeKind::string) {
        add_problem(problems, node.position, key, key + " must be a string");
        return false;
    }
    text = node.text;
    bool ok = true;
    if (!one_line(node.text)) {
        add_problem(problems, node.position, key, key + " must be one line");
        ok = false;
    }
    const std::size_t count = character_count(node.text);
    if (count < 1 || count > most) {
        add_problem(
            problems,
            node.position,
            key,
            key + " must be 1 to " + std::to_string(most) + " characters (it has " +
                std::to_string(count) + ")"
        );
        ok = false;
    }
    return ok;
}

void path_shape(
    std::string_view path,
    const std::string& key,
    oamod::TextPosition position,
    std::vector<Problem>& problems
) {
    bool backslash = false;
    bool colon = false;
    bool control = false;
    for (const unsigned char character : path) {
        if (character == '\\')
            backslash = true;
        else if (character == ':')
            colon = true;
        else if (character < 0x20 || character == 0x7F)
            control = true;
    }
    if (backslash)
        add_problem(problems, position, key, "a path contains a backslash");
    if (colon)
        add_problem(problems, position, key, "a path contains a colon");
    if (control)
        add_problem(problems, position, key, "a path contains a control character");
    bool bad_part = path.empty();
    std::size_t start = 0;
    while (!bad_part && start <= path.size()) {
        const std::size_t cut = path.find('/', start);
        const std::size_t end = cut == std::string_view::npos ? path.size() : cut;
        const std::string_view part = path.substr(start, end - start);
        if (part.empty() || part == "." || part == "..")
            bad_part = true;
        if (cut == std::string_view::npos)
            break;
        start = cut + 1;
    }
    if (bad_part)
        add_problem(
            problems, position, key, "a path must be relative, with no empty, '.' or '..' part"
        );
}

bool terrain_picture(std::string_view path) {
    constexpr std::string_view folder = "terrain/";
    if (path.size() != folder.size() + 8 + 4 || !under_folder(path, "terrain") ||
        !ends_ascii(path, ".jpg"))
        return false;
    if (path.find('/', folder.size()) != std::string_view::npos)
        return false;
    for (std::size_t index = 0; index < 8; ++index)
        if (!hex_digit(static_cast<unsigned char>(path[folder.size() + index])))
            return false;
    return true;
}

bool feature_or_model(std::string_view path) {
    if (under_folder(path, "features") && ends_ascii(path, ".tdf"))
        return true;
    if (under_folder(path, "anims") && ends_ascii(path, ".gaf"))
        return true;
    return under_folder(path, "objects3d") && ends_ascii(path, ".3do");
}

void read_preview(
    const oamod::Node& node,
    const std::string& key,
    std::string& preview,
    std::vector<Problem>& problems
) {
    if (node.kind != oamod::NodeKind::string) {
        add_problem(problems, node.position, key, "preview must be a path");
        return;
    }
    preview = node.text;
    path_shape(node.text, key, node.position, problems);
    if (!under_folder(node.text, "previews") || !ends_ascii(node.text, ".png")) {
        add_problem(
            problems, node.position, key, "preview must be under previews/ and end in .png"
        );
    }
}

} // namespace oa::data::map_pack::rules
