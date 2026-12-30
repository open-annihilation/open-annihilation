// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// UTF-8 helpers, the estimated width, the stand-in characters, and the one
// wrap checked against copies of the six wraps it replaces; fit and
// fitting_start against the Game files screen's copies, path_break against
// the folder chooser's, the modern fonts' measure through its hooks, and the
// modern look's Barlow lines.

#include "oa/base/text/line_break.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/chrome.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/paint/painter.hpp"

#include <algorithm>
#include <cstdio>
#include <functional>
#include <stdint.h>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "oa/platform/preferences/identity.hpp"

namespace {

namespace kit = oa::ui::kit;
namespace paint = oa::ui::paint;
namespace text_font = oa::platform::text_font;

/// The ellipsis the painter and the Game files screen end a shortened line with.
constexpr std::string_view ellipsis = "\xE2\x80\xA6";
/// The three full stops a mod question ends a shortened line with.
constexpr std::string_view dots = "...";

// Copies of the six wraps as they were before the kit, compared with the
// kit's wrap.
namespace before_kit {

using Measure = std::function<int32_t(std::string_view)>;

/// Returns the bytes of the UTF-8 character a text starts with, by the bytes
/// that continue it.
///
/// @param text the text, not empty
/// @return 1 to 4; 1 for a byte that starts no sequence
std::size_t continued_bytes(std::string_view text) noexcept {
    std::size_t bytes = 1;
    while (bytes < text.size() && bytes < 4 &&
           (static_cast<unsigned char>(text[bytes]) & 0xC0U) == 0x80U)
        ++bytes;
    return bytes;
}

/// Tells whether a byte continues a UTF-8 character rather than starting one.
///
/// @param byte the byte
/// @return true for 10xxxxxx
bool continuing(char byte) noexcept {
    return (static_cast<unsigned char>(byte) & 0xC0U) == 0x80U;
}

/// Returns the place after the UTF-8 character that starts at a place, by the
/// lead byte's length.
///
/// @param text the text
/// @param at the character's first byte
/// @return the place after the character
std::size_t next_character(std::string_view text, std::size_t at) noexcept {
    if (at >= text.size())
        return text.size();
    const auto lead = static_cast<unsigned char>(text[at]);
    std::size_t length = 1;
    if ((lead & 0xe0u) == 0xc0u)
        length = 2;
    else if ((lead & 0xf0u) == 0xe0u)
        length = 3;
    else if ((lead & 0xf8u) == 0xf0u)
        length = 4;
    return std::min(text.size(), at + length);
}

/// Returns the length in bytes of the UTF-8 character a byte starts.
///
/// @param lead the first byte
/// @return 1 to 4
std::size_t utf8_length(uint8_t lead) noexcept {
    if (lead >= 0xF0U)
        return 4;
    if (lead >= 0xE0U)
        return 3;
    if (lead >= 0xC0U)
        return 2;
    return 1;
}

/// Breaks a text that is wider than a line between its characters.
///
/// @param text the text
/// @param width the room
/// @param measure a text's width
/// @param[in,out] lines receives every line but the last
/// @return the last line, which may take more after it
std::string break_characters(
    std::string_view text, int32_t width, const Measure& measure, std::vector<std::string>& lines
) {
    std::string line;
    for (std::size_t at = 0; at < text.size();) {
        const std::size_t bytes = continued_bytes(text.substr(at));
        const std::string_view character = text.substr(at, bytes);
        if (!line.empty() && measure(line + std::string(character)) > width) {
            lines.push_back(line);
            line.clear();
        }
        line += character;
        at += bytes;
    }
    return line;
}

/// Breaks a text at spaces, and a wide script between its characters.
///
/// @param text the text
/// @param width the room
/// @param measure a text's width
/// @return the lines
std::vector<std::string> notice_wrap(std::string_view text, int32_t width, const Measure& measure) {
    std::vector<std::string> lines;
    if (oa::base::text::has_wide_script(text)) {
        const auto fits = [&](std::string_view start) { return measure(start) <= width; };
        for (;;) {
            while (!text.empty() && text.front() == ' ')
                text.remove_prefix(1);
            if (text.empty())
                break;
            const auto row = oa::base::text::first_row(text, fits);
            lines.emplace_back(text.substr(0, row.bytes));
            text.remove_prefix(row.next);
        }
        return lines;
    }
    std::string line;
    std::size_t at = 0;
    while (at < text.size()) {
        if (text[at] == ' ') {
            ++at;
            continue;
        }
        const auto end = std::min(text.find(' ', at), text.size());
        const std::string_view word = text.substr(at, end - at);
        at = end;
        const std::string joined =
            line.empty() ? std::string(word) : line + " " + std::string(word);
        if (measure(joined) <= width) {
            line = joined;
            continue;
        }
        if (!line.empty())
            lines.push_back(line);
        line = measure(word) <= width ? std::string(word)
                                      : break_characters(word, width, measure, lines);
    }
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

/// Breaks a path after each separator, a wide component between its characters.
///
/// @param path the path
/// @param width the room
/// @param measure a text's width
/// @return the lines
std::vector<std::string> notice_path(std::string_view path, int32_t width, const Measure& measure) {
    std::vector<std::string> lines;
    std::string line;
    std::size_t at = 0;
    while (at < path.size()) {
        const auto separator = path.find_first_of("/\\", at);
        const auto end = separator == std::string_view::npos ? path.size() : separator + 1;
        const std::string_view piece = path.substr(at, end - at);
        at = end;
        if (measure(line + std::string(piece)) <= width) {
            line += piece;
            continue;
        }
        if (!line.empty())
            lines.push_back(line);
        line = measure(piece) <= width ? std::string(piece)
                                       : break_characters(piece, width, measure, lines);
    }
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

/// Shortens a word to a width, ending it with three full stops.
///
/// @param text the word
/// @param width the room
/// @param measure a text's width
/// @return the word when it fits, else its longest start that fits with the stops
std::string cut_text(std::string_view text, int32_t width, const Measure& measure) {
    if (measure(text) <= width)
        return std::string(text);
    std::size_t end = text.size();
    while (end > 0) {
        --end;
        while (end > 0 && continuing(text[end]))
            --end;
        const std::string shown = std::string(text.substr(0, end)) + std::string(dots);
        if (measure(shown) <= width)
            return shown;
    }
    return std::string(dots);
}

/// Breaks a text as a mod question does: a wide script between characters, a
/// wide word shortened with three full stops.
///
/// @param text the text
/// @param width the room
/// @param measure a text's width
/// @return the lines
std::vector<std::string> mods_wrap(std::string_view text, int32_t width, const Measure& measure) {
    std::vector<std::string> lines;
    if (oa::base::text::has_wide_script(text)) {
        const auto fits = [&](std::string_view start) { return measure(start) <= width; };
        for (;;) {
            while (!text.empty() && text.front() == ' ')
                text.remove_prefix(1);
            if (text.empty())
                break;
            const auto row = oa::base::text::first_row(text, fits);
            lines.emplace_back(text.substr(0, row.bytes));
            text.remove_prefix(row.next);
        }
        return lines;
    }
    std::string line;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t space = text.find(' ', at);
        const std::size_t end = space == std::string_view::npos ? text.size() : space;
        const std::string_view word = text.substr(at, end - at);
        at = end == text.size() ? end : end + 1;
        if (word.empty())
            continue;
        const std::string longer =
            line.empty() ? std::string(word) : line + ' ' + std::string(word);
        if (measure(longer) <= width) {
            line = longer;
            continue;
        }
        if (!line.empty())
            lines.push_back(line);
        line = cut_text(word, width, measure);
    }
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

/// Shortens a word to a width, ending it with the painter's ellipsis.
///
/// @param text the word
/// @param width the room
/// @param measure a text's width
/// @return the word when it fits; empty when not even the ellipsis fits
std::string paint_fit(std::string_view text, int32_t width, const Measure& measure) {
    if (measure(text) <= width)
        return std::string(text);
    std::vector<std::size_t> starts;
    for (std::size_t at = 0; at < text.size(); at += utf8_length(static_cast<uint8_t>(text[at])))
        starts.push_back(at);
    std::size_t low = 0;
    std::size_t high = starts.size();
    while (low < high) {
        const std::size_t mid = (low + high + 1) / 2;
        std::string candidate(text.substr(0, mid < starts.size() ? starts[mid] : text.size()));
        while (!candidate.empty() && candidate.back() == ' ')
            candidate.pop_back();
        candidate += ellipsis;
        if (measure(candidate) <= width)
            low = mid;
        else
            high = mid - 1;
    }
    if (low == 0)
        return measure(ellipsis) <= width ? std::string(ellipsis) : std::string{};
    std::string kept(text.substr(0, low < starts.size() ? starts[low] : text.size()));
    while (!kept.empty() && kept.back() == ' ')
        kept.pop_back();
    return kept + std::string(ellipsis);
}

/// Breaks a text as the painter does: no wide-script branch, a wide word
/// shortened with the ellipsis.
///
/// @param text the text
/// @param width the room
/// @param measure a text's width
/// @return the lines
std::vector<std::string> paint_wrap(std::string_view text, int32_t width, const Measure& measure) {
    std::vector<std::string> lines;
    std::string current;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t space = text.find(' ', at);
        const std::size_t end = space == std::string_view::npos ? text.size() : space;
        const std::string_view word = text.substr(at, end - at);
        at = end == text.size() ? end : end + 1;
        if (word.empty())
            continue;
        std::string joined =
            current.empty() ? std::string(word) : current + " " + std::string(word);
        if (measure(joined) <= width) {
            current = std::move(joined);
            continue;
        }
        if (!current.empty())
            lines.push_back(std::move(current));
        current = paint_fit(word, width, measure);
    }
    if (!current.empty())
        lines.push_back(std::move(current));
    return lines;
}

/// Shortens a line to a width, ending it with the ellipsis.
///
/// @param text the line
/// @param width the room
/// @param measure a text's width
/// @return the line when it fits; empty when not even the ellipsis fits
std::string files_fit(std::string_view text, int32_t width, const Measure& measure) {
    if (measure(text) <= width)
        return std::string(text);
    if (measure(ellipsis) > width)
        return {};
    std::vector<std::size_t> ends;
    for (std::size_t at = 0; at < text.size();)
        ends.push_back(at = next_character(text, at));
    std::size_t low = 0;
    std::size_t high = ends.size();
    std::string best(ellipsis);
    while (low < high) {
        const std::size_t middle = (low + high + 1) / 2;
        std::string candidate(text.substr(0, ends[middle - 1]));
        while (!candidate.empty() && candidate.back() == ' ')
            candidate.pop_back();
        candidate += ellipsis;
        if (measure(candidate) <= width) {
            best = std::move(candidate);
            low = middle;
        } else {
            high = middle - 1;
        }
    }
    return best;
}

/// Takes the longest start of a word that fits a width, at least one character.
///
/// @param word the word
/// @param width the room
/// @param measure a text's width
/// @return the bytes of the start
std::size_t fitting_start(std::string_view word, int32_t width, const Measure& measure) {
    std::size_t fits = next_character(word, 0);
    for (std::size_t at = fits; at < word.size();) {
        const std::size_t next = next_character(word, at);
        if (measure(word.substr(0, next)) > width)
            break;
        fits = next;
        at = next;
    }
    return fits;
}

/// Finds where to break a word wider than a line: after the last path separator
/// that fits, else after the last character that fits, at least one character.
///
/// @param word the word
/// @param width the room
/// @param measure a text's width
/// @return the bytes of the first piece
std::size_t breaking_point(std::string_view word, int32_t width, const Measure& measure) {
    std::size_t fits = next_character(word, 0);
    std::size_t separator = 0;
    for (std::size_t at = fits; at < word.size();) {
        const std::size_t next = next_character(word, at);
        if (measure(word.substr(0, next)) > width)
            break;
        fits = next;
        if (word[next - 1] == '/' || word[next - 1] == '\\')
            separator = next;
        at = next;
    }
    if (fits < word.size() && separator > 0)
        return separator;
    return fits;
}

/// Breaks a text as the Game files screen does: a new line starts a paragraph,
/// a wide word breaks between characters, and the lines kept are limited.
///
/// @param text the text
/// @param width the room
/// @param measure a text's width
/// @param most_lines the most lines; 0 keeps every line
/// @return the lines
std::vector<std::string>
files_wrap(std::string_view text, int32_t width, const Measure& measure, int32_t most_lines) {
    std::vector<std::string> lines;
    if (width <= 0 || text.empty())
        return lines;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        const std::string_view paragraph = text.substr(start, end - start);
        std::string current;
        std::size_t at = 0;
        while (at < paragraph.size()) {
            const std::size_t space = std::min(paragraph.find(' ', at), paragraph.size());
            std::string_view word = paragraph.substr(at, space - at);
            at = space + 1;
            if (word.empty())
                continue;
            if (!current.empty()) {
                const std::string joined = current + " " + std::string(word);
                if (measure(joined) <= width) {
                    current = joined;
                    continue;
                }
                lines.push_back(current);
                current.clear();
            }
            while (measure(word) > width) {
                const std::size_t piece = fitting_start(word, width, measure);
                lines.emplace_back(word.substr(0, piece));
                word.remove_prefix(piece);
            }
            current = std::string(word);
        }
        if (!current.empty())
            lines.push_back(current);
        if (end >= text.size())
            break;
        start = end + 1;
    }
    if (most_lines > 0 && lines.size() > static_cast<std::size_t>(most_lines)) {
        std::string rest = lines[static_cast<std::size_t>(most_lines) - 1];
        for (std::size_t index = static_cast<std::size_t>(most_lines); index < lines.size();
             ++index)
            rest += " " + lines[index];
        lines.resize(static_cast<std::size_t>(most_lines));
        lines.back() = files_fit(rest + std::string(ellipsis), width, measure);
    }
    return lines;
}

/// Breaks a text as the folder chooser does: as the Game files screen, with a
/// wide word broken at a path separator when one fits.
///
/// @param text the text
/// @param width the room
/// @param measure a text's width
/// @param most_lines the most lines; 0 keeps every line
/// @return the lines
std::vector<std::string>
chooser_wrap(std::string_view text, int32_t width, const Measure& measure, int32_t most_lines) {
    std::vector<std::string> lines;
    if (width <= 0 || text.empty())
        return lines;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        const std::string_view paragraph = text.substr(start, end - start);
        std::string current;
        std::size_t at = 0;
        while (at < paragraph.size()) {
            const std::size_t space = std::min(paragraph.find(' ', at), paragraph.size());
            std::string_view word = paragraph.substr(at, space - at);
            at = space + 1;
            if (word.empty())
                continue;
            if (!current.empty()) {
                std::string joined = current + " " + std::string(word);
                if (measure(joined) <= width) {
                    current = std::move(joined);
                    continue;
                }
                lines.push_back(std::move(current));
                current.clear();
            }
            while (measure(word) > width) {
                const std::size_t piece = breaking_point(word, width, measure);
                lines.emplace_back(word.substr(0, piece));
                word.remove_prefix(piece);
            }
            current = std::string(word);
        }
        if (!current.empty())
            lines.push_back(std::move(current));
        if (end >= text.size())
            break;
        start = end + 1;
    }
    if (most_lines > 0 && lines.size() > static_cast<std::size_t>(most_lines)) {
        std::string rest = lines[static_cast<std::size_t>(most_lines) - 1];
        for (std::size_t index = static_cast<std::size_t>(most_lines); index < lines.size();
             ++index)
            rest += " " + lines[index];
        lines.resize(static_cast<std::size_t>(most_lines));
        lines.back() = files_fit(rest + std::string(ellipsis), width, measure);
    }
    return lines;
}

// The closing line stays as written so this file names the namespace once.
// clang-format off
} // the six wraps copied above
// clang-format on

/// Prints two wraps that disagree, then records the failed check.
///
/// @param site which wrap
/// @param measure_name which measure
/// @param width the room
/// @param most_lines the line limit, 0 for the wraps that have none
/// @param text the text
/// @param got the kit's lines
/// @param expected the old wrap's lines
void report_mismatch(
    const char* site,
    const char* measure_name,
    int32_t width,
    int32_t most_lines,
    std::string_view text,
    const std::vector<std::string>& got,
    const std::vector<std::string>& expected
) {
    if (got == expected)
        return;
    std::fprintf(
        stderr,
        "mismatch site %s measure %s width %d most %d text bytes %zu\n",
        site,
        measure_name,
        static_cast<int>(width),
        static_cast<int>(most_lines),
        text.size()
    );
    std::fprintf(stderr, "  kit:\n");
    for (const auto& line : got)
        std::fprintf(stderr, "    [%s]\n", line.c_str());
    std::fprintf(stderr, "  old:\n");
    for (const auto& line : expected)
        std::fprintf(stderr, "    [%s]\n", line.c_str());
    OA_CHECK(got == expected);
}

/// Returns a text's width at 6 columns a byte, and 12 for a wide character.
///
/// @param text the text
/// @return the width
int32_t columns_width(std::string_view text) {
    int32_t width = 0;
    for (std::size_t at = 0; at < text.size();) {
        const auto read = oa::base::text::break_character(text.substr(at));
        if (oa::base::text::is_wide_script(read.character))
            width += 12;
        else
            width += 6 * static_cast<int32_t>(read.bytes);
        at += read.bytes;
    }
    return width;
}

/// Returns a text's width with narrow letters at 3, wide Latin letters at 9,
/// a wide-script character at 12 and every other character at 6.
///
/// @param text the text
/// @return the width
int32_t proportional_width(std::string_view text) {
    int32_t width = 0;
    for (std::size_t at = 0; at < text.size();) {
        const auto read = oa::base::text::break_character(text.substr(at));
        if (oa::base::text::is_wide_script(read.character))
            width += 12;
        else if (
            read.character == U'i' || read.character == U'l' || read.character == U'.' ||
            read.character == U','
        )
            width += 3;
        else if (read.character == U'W' || read.character == U'M')
            width += 9;
        else
            width += 6;
        at += read.bytes;
    }
    return width;
}

/// Counts a text's characters, one each, the measure the notice's own check uses.
///
/// @param text the text
/// @return the characters
int32_t one_each(std::string_view text) {
    int32_t count = 0;
    for (const char byte : text)
        if ((static_cast<unsigned char>(byte) & 0xC0U) != 0x80U)
            ++count;
    return count;
}

/// Checks the UTF-8 helpers and the estimated width.
void characters_and_estimates() {
    OA_CHECK(kit::character_bytes("") == 0);
    OA_CHECK(kit::character_bytes("A") == 1);
    OA_CHECK(kit::character_bytes("\xC3\xA9") == 2);
    OA_CHECK(kit::character_bytes("\xE2\x80\xA6") == 3);
    OA_CHECK(kit::character_bytes("\x80") == 1);
    OA_CHECK(kit::continuation_byte(static_cast<char>(0x80)));
    OA_CHECK(kit::continuation_byte(static_cast<char>(0xBF)));
    OA_CHECK(!kit::continuation_byte('A'));
    OA_CHECK(!kit::continuation_byte(static_cast<char>(0xC0)));
    OA_CHECK(kit::character_count("") == 0);
    OA_CHECK(kit::character_count("Hello") == 5);
    OA_CHECK(kit::character_count("a\u2026b") == 3);
    OA_CHECK(kit::character_count("建造完成，单位已就绪") == 10);

    OA_CHECK(kit::estimated_width("") == 0);
    OA_CHECK(kit::estimated_width("Hello") == 35);
    OA_CHECK(kit::estimated_width("建造完成，单位已就绪") == 140);
    OA_CHECK(kit::estimated_character_width == 7);
}

/// Checks that a game font lacking the ellipsis and the folder mark draws the
/// characters that stand in for them, and a font with no glyphs does not.
void stand_ins_replace_what_the_font_lacks() {
    kit::Fonts empty;
    OA_CHECK(kit::with_stand_ins(empty, kit::FontRole::regular, "a\u2026b") == "a\u2026b");
    OA_CHECK(kit::with_stand_ins(empty, kit::FontRole::small, "x\u203Ay") == "x\u203Ay");

    kit::Fonts fonts;
    auto glyph = [](uint16_t width) {
        oa::formats::fnt::Glyph drawn;
        drawn.width = width;
        drawn.height = 8;
        return drawn;
    };
    fonts.regular.font.glyphs[static_cast<unsigned char>('a')] = glyph(4);
    fonts.regular.font.glyphs[static_cast<unsigned char>('b')] = glyph(5);
    fonts.regular.font.glyphs[static_cast<unsigned char>('.')] = glyph(2);
    fonts.regular.font.glyphs[static_cast<unsigned char>('>')] = glyph(3);
    fonts.regular.font.nominal_height = 11;
    OA_CHECK(kit::with_stand_ins(fonts, kit::FontRole::regular, "a\u2026b") == "a...b");
    OA_CHECK(kit::with_stand_ins(fonts, kit::FontRole::regular, "a\u203Ab") == "a>b");
    OA_CHECK(kit::text_width(fonts, kit::FontRole::regular, "a\u2026b") == 15);
    OA_CHECK(kit::text_width(fonts, kit::FontRole::regular, "a\u203Ab") == 12);
    OA_CHECK(kit::tracked_width(fonts, kit::FontRole::regular, "a\u2026b", 1) == 17);
    OA_CHECK(kit::capitals(fonts, kit::FontRole::regular) == 11);
    OA_CHECK(kit::with_stand_ins(fonts, kit::FontRole::small, "a\u2026b") == "a\u2026b");

    // A no-break space is drawn and measured as the font's own space, so it
    // keeps the gap between the words it joins.
    fonts.regular.font.glyphs[static_cast<unsigned char>(' ')] = glyph(3);
    OA_CHECK(kit::with_stand_ins(fonts, kit::FontRole::regular, "a\u00a0b") == "a b");
    OA_CHECK(kit::text_width(fonts, kit::FontRole::regular, "a\u00a0b") == 12);
    OA_CHECK(
        kit::text_width(fonts, kit::FontRole::regular, "a\u00a0b") ==
        kit::text_width(fonts, kit::FontRole::regular, "a b")
    );
    // A line the modern fonts draw whole, as one with a letter the font
    // lacks, keeps its own marks, which those fonts draw.
    OA_CHECK(
        kit::with_stand_ins(fonts, kit::FontRole::regular, "\u0436\u00a0a\u203Ab") ==
        "\u0436\u00a0a\u203Ab"
    );
    // A wrap never breaks a line at a no-break space, and measures the words
    // it joins with it: "b\u00a0a" goes whole to the next line.
    const kit::Measure measure = [&fonts](std::string_view text) {
        return kit::text_width(fonts, kit::FontRole::regular, text);
    };
    const auto lines = kit::wrap("a a b\u00a0a", 16, measure);
    OA_CHECK(lines.size() == 2);
    if (lines.size() == 2) {
        OA_CHECK(lines[0] == "a a");
        OA_CHECK(lines[1] == "b\u00a0a");
    }
    for (const std::string& line : lines)
        OA_CHECK(measure(line) <= 16);
}

/// Checks the notice lines the dialog's test already names.
void the_known_notice_lines_stay() {
    const auto measure = [](std::string_view text) { return one_each(text); };
    const std::string deep = "/home/player/" + std::string(25, 'x') + "/Open Annihilation/Saves";
    const auto lines = kit::wrap_path(deep, 20, measure);
    std::string joined;
    for (const auto& line : lines) {
        OA_CHECK(one_each(line) <= 20);
        joined += line;
    }
    OA_CHECK(joined == deep);
    OA_CHECK(lines.size() >= 4 && lines[0] == "/home/player/");
    OA_CHECK(before_kit::notice_path(deep, 20, measure) == lines);

    const auto words = kit::wrap("Screenshots, films and mods now go here.", 16, measure);
    OA_CHECK(words.size() == 3);
    OA_CHECK(
        words[0] == "Screenshots," && words[1] == "films and mods" && words[2] == "now go here."
    );
    OA_CHECK(
        before_kit::notice_wrap("Screenshots, films and mods now go here.", 16, measure) == words
    );
    OA_CHECK(kit::wrap("", 16, measure).empty());
    const std::string wides(40, 'w');
    OA_CHECK(kit::wrap(wides, 16, measure).size() == 3);
    OA_CHECK(
        (kit::wrap("建造完成，单位已就绪", 4, measure) ==
         std::vector<std::string>{"建造完", "成，单位", "已就绪"})
    );
    OA_CHECK(
        before_kit::notice_wrap("建造完成，单位已就绪", 4, measure) ==
        kit::wrap("建造完成，单位已就绪", 4, measure)
    );
    // Korean, as Settings' hints show it, breaks at its spaces and keeps
    // each word whole, where Chinese would fill the row: "반드시 살" fits
    // five, but 살아남아야 is one word.
    OA_CHECK(
        (kit::wrap("스파이더 한 대는 반드시 살아남아야", 5, measure) ==
         std::vector<std::string>{"스파이더", "한 대는", "반드시", "살아남아야"})
    );
    // A word wider than the line still breaks inside.
    OA_CHECK(
        (kit::wrap("커맨더를 제외한", 3, measure) ==
         std::vector<std::string>{"커맨더", "를", "제외한"})
    );
}

/// The rules a site's call passes to the one wrap.
struct Site {
    const char* name{};      ///< which wrap
    bool wide_scripts{true}; ///< a wide script breaks between characters
    bool newlines{};         ///< a new line starts a paragraph
    bool shorten{};          ///< a wide word is shortened
    bool path_break{};       ///< a wide word breaks at a separator
    bool limit_lines{};      ///< the lines kept are limited
    std::vector<std::string> (*word_wrap)(std::string_view, int32_t, const before_kit::Measure&){};
    std::vector<std::string> (*limited)(
        std::string_view, int32_t, const before_kit::Measure&, int32_t
    ){};
};

/// Checks the one wrap against each of the six old wraps, over the corpus.
void the_wrap_matches_every_old_wrap() {
    const std::string wides(40, 'w');
    const std::string home_saves = std::string("/home/player/Documents/Open Annihilation/Saves");
    const std::string_view texts[] = {
        "",
        " ",
        "word",
        "Screenshots, films and mods now go here.",
        wides,
        "建造完成，单位已就绪",
        "mixed 中文 text with words",
        "Open Annihilation \u203A Total Annihilation",
        "C:\\Users\\player\\Documents\\Open Annihilation\\Saves",
        home_saves,
        "line one\nline two three",
        "  leading and  double  spaces ",
        "a\u2026b",
    };
    const before_kit::Measure measures[] = {columns_width, proportional_width};
    const char* measure_names[] = {"columns", "proportional"};
    const int32_t widths[] = {1, 5, 12, 30, 60, 120, 400};
    const Site sites[] = {
        {"notice", true, false, false, false, false, before_kit::notice_wrap, nullptr},
        {"mods", true, false, true, false, false, before_kit::mods_wrap, nullptr},
        {"paint", false, false, true, false, false, before_kit::paint_wrap, nullptr},
        {"files", false, true, false, false, true, nullptr, before_kit::files_wrap},
        {"chooser", false, true, false, true, true, nullptr, before_kit::chooser_wrap},
    };

    for (const Site& site : sites) {
        for (std::size_t measure_index = 0; measure_index < 2; ++measure_index) {
            const before_kit::Measure& measure = measures[measure_index];
            for (const int32_t width : widths) {
                for (const std::string_view text : texts) {
                    const int32_t limits[] = {0, 1, 2};
                    const int32_t limit_count = site.limit_lines ? 3 : 1;
                    for (int32_t index = 0; index < limit_count; ++index) {
                        const int32_t most = limits[index];
                        kit::WrapRules rules;
                        rules.wide_scripts = site.wide_scripts;
                        rules.newlines = site.newlines;
                        rules.most_lines = static_cast<std::size_t>(most);
                        if (site.shorten && site.name[0] == 'm') {
                            rules.shorten_word = [&](std::string_view word) {
                                return before_kit::cut_text(word, width, measure);
                            };
                        } else if (site.shorten) {
                            rules.shorten_word = [&](std::string_view word) {
                                return before_kit::paint_fit(word, width, measure);
                            };
                        }
                        if (site.path_break) {
                            rules.break_word = [&](std::string_view word) {
                                return kit::path_break(word, width, measure);
                            };
                        }
                        if (site.limit_lines) {
                            rules.shorten_last = [&](std::string_view joined) {
                                return before_kit::files_fit(
                                    std::string(joined) + std::string(ellipsis), width, measure
                                );
                            };
                        }
                        const std::vector<std::string> got = kit::wrap(text, width, measure, rules);
                        const std::vector<std::string> expected =
                            site.limited != nullptr ? site.limited(text, width, measure, most)
                                                    : site.word_wrap(text, width, measure);
                        report_mismatch(
                            site.name,
                            measure_names[measure_index],
                            width,
                            most,
                            text,
                            got,
                            expected
                        );
                    }
                }
            }
        }
    }

    const before_kit::Measure measure = columns_width;
    for (const std::string_view text : texts) {
        for (const int32_t width : widths) {
            report_mismatch(
                "path",
                "columns",
                width,
                0,
                text,
                kit::wrap_path(text, width, measure),
                before_kit::notice_path(text, width, measure)
            );
            report_mismatch(
                "path",
                "proportional",
                width,
                0,
                text,
                kit::wrap_path(text, width, proportional_width),
                before_kit::notice_path(text, width, proportional_width)
            );
        }
    }
}

/// Checks the painter's two wrap checks, at the same size, weight and room.
void the_paint_wrap_keeps_its_lines() {
    auto fonts = text_font::FontStack::open(text_font::bundled_font_directory());
    if (!fonts) {
        std::printf("ui-kit: no fonts beside the test, so the paint wrap was not checked\n");
        return;
    }
    const auto measure = [&](std::string_view text) {
        return paint::text_width(*fonts, text, 16, true);
    };
    kit::WrapRules rules;
    rules.wide_scripts = false;
    rules.shorten_word = [&](std::string_view word) {
        return paint::fit_text(*fonts, word, 16, true, 120);
    };
    const auto lines = kit::wrap("Hold to self-destruct the selected units", 120, measure, rules);
    OA_CHECK(lines.size() >= 2);
    for (const auto& wrapped : lines)
        OA_CHECK(paint::text_width(*fonts, wrapped, 16, true) <= 120);
    OA_CHECK(kit::wrap("", 120, measure, rules).empty());
    OA_CHECK(
        lines == before_kit::paint_wrap("Hold to self-destruct the selected units", 120, measure)
    );
}

/// Checks fit and fitting_start against the Game files screen's own copies, which they
/// replace, over the wrap's texts and rooms with both measures.
void fit_matches_the_screens_copies() {
    const std::string wides(40, 'w');
    const std::string_view texts[] = {
        "",
        " ",
        "word",
        "Screenshots, films and mods now go here.",
        wides,
        "建造完成，单位已就绪",
        "trailing spaces   before the cut",
        "Open Annihilation \u203A Total Annihilation",
        "a\u2026b",
    };
    const before_kit::Measure measures[] = {columns_width, proportional_width};
    const int32_t widths[] = {-5, 0, 1, 5, 6, 12, 30, 60, 120, 400};
    for (const before_kit::Measure& measure : measures) {
        for (const int32_t width : widths) {
            for (const std::string_view text : texts) {
                OA_CHECK(
                    kit::fit(text, width, measure) == before_kit::files_fit(text, width, measure)
                );
                const std::string ended = std::string(text) + std::string(ellipsis);
                OA_CHECK(
                    kit::fit(ended, width, measure) == before_kit::files_fit(ended, width, measure)
                );
                OA_CHECK(
                    kit::fitting_start(text, width, measure) ==
                    before_kit::fitting_start(text, width, measure)
                );
            }
        }
    }
    // A line that fits is whole; one too long keeps no space before its ellipsis.
    OA_CHECK(kit::fit("word", 24, columns_width) == "word");
    OA_CHECK(kit::fit("ab cd", 20, proportional_width) == "ab\u2026");
    OA_CHECK(kit::fit("abcd", 5, columns_width).empty());
    OA_CHECK(kit::ellipsis == ellipsis);
}

/// A sentence too wide for its room shortens the name in it and keeps its other words.
void a_name_is_shortened_before_its_sentence() {
    // Six pixels a character.
    const std::string_view line = "Getting Ridge Isles: 45%";
    const auto fitted = [&](int32_t letters) {
        return kit::fit_name(line, "Ridge Isles", letters * 6, columns_width);
    };
    OA_CHECK(fitted(24) == line);
    OA_CHECK(fitted(23) == "Getting Ridge I...: 45%");
    // No space is left before the points.
    OA_CHECK(fitted(22) == "Getting Ridge...: 45%");
    OA_CHECK(fitted(18) == "Getting Ri...: 45%");
    // The first character stays, whatever the room.
    OA_CHECK(fitted(17) == "Getting R...: 45%");
    OA_CHECK(fitted(3) == "Getting R...: 45%");
    // Whole characters only, and the name may come first.
    OA_CHECK(
        kit::fit_name("尾根の島を入手中 45%", "尾根の島", 6 * 19, columns_width) ==
        "尾根...を入手中 45%"
    );
    // A sentence without the name is left to its caller.
    OA_CHECK(kit::fit_name(line, "Tidewater", 6, columns_width) == line);
    OA_CHECK(kit::fit_name(line, "", 6, columns_width) == line);
}

/// Checks path_break: where it breaks a path, at a separator that fits and not at the one the
/// path starts with, and that it breaks every word as the folder chooser's own copy, which it
/// replaces, did, over the wrap's texts and rooms with both measures.
void a_path_breaks_after_a_separator() {
    // Six pixels a character: the room of ten characters holds "/home/deck".
    OA_CHECK(kit::path_break("/home/deck/Games", 60, columns_width) == 6);
    OA_CHECK(kit::path_break("C:\\Games\\TA", 54, columns_width) == 9);
    // No separator, or only the one it starts with: the characters that fit.
    OA_CHECK(kit::path_break("abcdefghij", 30, columns_width) == 5);
    OA_CHECK(kit::path_break("/abcdefgh", 30, columns_width) == 5);
    // A path that fits is whole; the first character is kept however narrow the room.
    OA_CHECK(kit::path_break("/a/b", 60, columns_width) == 4);
    OA_CHECK(kit::path_break("/abc", 3, columns_width) == 1);
    OA_CHECK(kit::path_break("", 30, columns_width) == 0);
    const kit::WordBreak rule = kit::path_break;
    OA_CHECK(rule("/home/deck/Games", 60, columns_width) == 6);

    const std::string wides(40, 'w');
    const std::string_view words[] = {
        "",
        "/",
        "word",
        wides,
        "建造完成/单位已就绪",
        "C:\\Users\\player\\Documents\\Open_Annihilation\\Saves",
        "/home/player/Documents/Open_Annihilation/Saves",
        "/run/media/deck/SD/SteamLibrary/steamapps/common/Total_Annihilation",
        "//double//separators//",
        "a\u2026b/c\u203Ad",
    };
    const before_kit::Measure measures[] = {columns_width, proportional_width};
    const int32_t widths[] = {-5, 0, 1, 5, 6, 12, 30, 60, 120, 400};
    for (const before_kit::Measure& measure : measures)
        for (const int32_t width : widths)
            for (const std::string_view word : words)
                OA_CHECK(
                    kit::path_break(word, width, measure) ==
                    before_kit::breaking_point(word, width, measure)
                );
}

/// A width hook that counts its calls: 10 pixels a character, 12 in bold.
int measured_calls = 0;

/// Measures a line for the hooks' check.
///
/// @param context unused
/// @param text the line
/// @param pixel_size unused
/// @param bold the weight
/// @return pixels
int counted_width(void* context, std::string_view text, int pixel_size, bool bold) {
    static_cast<void>(context);
    static_cast<void>(pixel_size);
    ++measured_calls;
    return static_cast<int>(text.size()) * (bold ? 12 : 10);
}

/// Gives a line's height for the hooks' check: the size less 20, so a small size gives 0 or less.
///
/// @param context unused
/// @param pixel_size the size
/// @param bold unused
/// @return pixels
int short_line(void* context, int pixel_size, bool bold) {
    static_cast<void>(context);
    static_cast<void>(bold);
    return pixel_size - 20;
}

/// Checks the fit record: a text wider than its box, and a text whose ink
/// crosses another, are named; a text that fits and stays clear is not; the
/// same text drawn again in the same box is named once a frame; and a new
/// frame drops what the last one kept. A release build records nothing.
void a_text_wider_than_its_box_or_across_another_is_recorded() {
    kit::set_text_fit_screen("language");
    kit::begin_text_fit_frame();
#if defined(NDEBUG)
    kit::note_text_fit("Benutzeroberfläche", 126, 0, 20, 116, 12, 0);
    OA_CHECK(kit::text_fit_records().empty());
#else
    kit::note_text_fit("fits", 40, 0, 0, 80, 12, 0);
    OA_CHECK(kit::text_fit_records().empty());
    kit::note_text_fit("Benutzeroberfläche", 126, 0, 20, 116, 12, 0);
    OA_CHECK(kit::text_fit_records().size() == 1);
    const kit::TextFitRecord& wider = kit::text_fit_records().front();
    OA_CHECK(wider.screen == "language");
    OA_CHECK(wider.text == "Benutzeroberfläche");
    OA_CHECK(wider.wider);
    OA_CHECK(!wider.across);
    OA_CHECK(wider.text_width == 126 && wider.box_width == 116);
    OA_CHECK(wider.box_x == 0 && wider.box_y == 20);
    // The next line starts where the wide one ends, so the edges meet and it is clear.
    kit::note_text_fit("beside", 40, 126, 20, 40, 12, 126);
    OA_CHECK(kit::text_fit_records().size() == 1);
    // This one sits on the wide one's ink.
    kit::note_text_fit("across", 40, 100, 20, 80, 12, 100);
    OA_CHECK(kit::text_fit_records().size() == 2);
    OA_CHECK(kit::text_fit_records().back().across);
    OA_CHECK(!kit::text_fit_records().back().wider);
    // A new paint keeps the records and forgets the ink, so the same place is clear.
    kit::text_fit_begin_paint();
    kit::note_text_fit("again", 40, 100, 20, 80, 12, 100);
    OA_CHECK(kit::text_fit_records().size() == 2);
    // The wide text drawn again in a later paint, as every frame of a match
    // draws it, is the record already kept; in another box it is a new one.
    for (int32_t paint = 0; paint < 3; ++paint) {
        kit::text_fit_begin_paint();
        kit::note_text_fit("Benutzeroberfläche", 126, 0, 20, 116, 12, 0);
    }
    OA_CHECK(kit::text_fit_records().size() == 2);
    kit::text_fit_begin_paint();
    kit::note_text_fit("Benutzeroberfläche", 126, 0, 40, 116, 12, 0);
    OA_CHECK(kit::text_fit_records().size() == 3);
    // A new frame records it again.
    kit::begin_text_fit_frame();
    kit::note_text_fit("Benutzeroberfläche", 126, 0, 20, 116, 12, 0);
    OA_CHECK(kit::text_fit_records().size() == 1);
    kit::begin_text_fit_frame();
    OA_CHECK(kit::text_fit_records().empty());
    kit::note_text_fit("", 20, 0, 0, 4, 12, 0);
    OA_CHECK(kit::text_fit_records().empty());
#endif
}

/// The columns of a surface that hold a pixel other than its ground.
struct InkColumns {
    int32_t first{};
    int32_t end{};
};

InkColumns ink_columns(const oa::ui::frontend_renderer::Surface& surface) {
    InkColumns ink{static_cast<int32_t>(surface.width), 0};
    for (uint32_t row = 0; row < surface.height; ++row)
        for (uint32_t column = 0; column < surface.width; ++column)
            if (surface.rgb[(static_cast<std::size_t>(row) * surface.width + column) * 3U] != 0) {
                ink.first = std::min(ink.first, static_cast<int32_t>(column));
                ink.end = std::max(ink.end, static_cast<int32_t>(column) + 1);
            }
    return ink;
}

/// Checks the modern look: each role's type, Barlow's measure in points at
/// every scale, a tracked line in Barlow Condensed, the faces after Barlow
/// for what it lacks, no stand-ins, and a boxed line drawn within its box
/// at 2x as wide as its measure.
void the_modern_look_draws_in_barlow() {
    auto stack = text_font::FontStack::open(text_font::bundled_font_directory());
    OA_CHECK(stack != nullptr);
    if (!stack)
        return;
    kit::Fonts classic;
    kit::Fonts modern;
    modern.modern = stack.get();
    OA_CHECK(!kit::modern_look(classic));
    OA_CHECK(kit::modern_look(modern));
    using text_font::Family;
    using text_font::Weight;
    const kit::ModernType label = kit::modern_type(kit::FontRole::regular, false);
    const kit::ModernType small = kit::modern_type(kit::FontRole::small, false);
    const kit::ModernType title = kit::modern_type(kit::FontRole::regular, true);
    const kit::ModernType heading = kit::modern_type(kit::FontRole::small, true);
    OA_CHECK(label.points == 14 && label.weight == Weight::semibold);
    OA_CHECK(label.family == Family::interface);
    OA_CHECK(small.points == 12 && small.weight == Weight::regular);
    OA_CHECK(small.family == Family::interface);
    OA_CHECK(title.points == 14 && title.weight == Weight::bold);
    OA_CHECK(title.family == Family::interface_condensed);
    OA_CHECK(heading.points == 12 && heading.weight == Weight::semibold);
    OA_CHECK(heading.family == Family::interface_condensed);

    constexpr std::string_view words = "Restore defaults";
    const int32_t barlow = kit::text_width(modern, kit::FontRole::regular, words);
    OA_CHECK(barlow == kit::modern_width(*stack, words, label, 0));
    OA_CHECK(barlow > 0 && barlow < paint::text_width(*stack, words, 14, true));
    OA_CHECK(
        kit::text_width(modern, kit::FontRole::small, words) ==
        kit::modern_width(*stack, words, small, 0)
    );
    // A tracked line takes the condensed type, tracking after each
    // character but the last.
    constexpr std::string_view caps = "SETTINGS";
    OA_CHECK(
        kit::tracked_width(modern, kit::FontRole::regular, caps, 1) ==
        kit::modern_width(*stack, caps, title, 0) + 7
    );
    OA_CHECK(
        kit::tracked_width(modern, kit::FontRole::regular, caps, 0) ==
        kit::text_width(modern, kit::FontRole::regular, caps)
    );
    OA_CHECK(
        kit::modern_tracked_width(modern, kit::FontRole::small, caps, 1, 3) ==
        kit::tracked_width(modern, kit::FontRole::small, caps, 1)
    );
    // Barlow and the faces after it draw the ellipsis and the folder mark.
    OA_CHECK(kit::with_stand_ins(modern, kit::FontRole::regular, "a…b") == "a…b");
    const int32_t rows = kit::capitals(modern, kit::FontRole::regular);
    OA_CHECK(rows == kit::modern_capitals(*stack, label, 100));
    OA_CHECK(rows >= 9 && rows <= 11);
    OA_CHECK(kit::modern_capitals(*stack, label, 200) >= 2 * rows - 2);

    // At a scale of 1 without tracking the line is one drawing; at 2x each
    // character stands at twice its pen, and the measure is the same.
    const kit::ModernLine once = kit::modern_line(*stack, "Ab", label, 0, 100);
    OA_CHECK(once.glyphs.size() == 1);
    const kit::ModernLine twice = kit::modern_line(*stack, "Ab", label, 0, 200);
    OA_CHECK(twice.glyphs.size() == 2 && twice.width == once.width);
    if (twice.glyphs.size() == 2)
        OA_CHECK(twice.glyphs[1].pen == 2 * kit::modern_width(*stack, "A", label, 0));
    const kit::ModernLine spaced = kit::modern_line(*stack, "Ab", label, 2, 150);
    if (spaced.glyphs.size() == 2)
        OA_CHECK(
            spaced.glyphs[1].pen == (3 * (kit::modern_width(*stack, "A", label, 0) + 2) + 1) / 2
        );
    // Cyrillic and Chinese still draw.
    OA_CHECK(kit::text_width(modern, kit::FontRole::regular, "\xD0\x96\xD0\xB4") > 0);
    OA_CHECK(kit::modern_line(*stack, "\xD0\x96\xD0\xB4", label, 0, 200).glyphs.size() == 2);
    OA_CHECK(kit::text_width(modern, kit::FontRole::regular, "\xE4\xB8\xAD") > 0);
    OA_CHECK(kit::modern_line(*stack, "", label, 0, 200).glyphs.empty());
    // Bengali's own name is one piece at every scale, the picture the fonts
    // shape of it whole; the words beside it keep their pens.
    constexpr std::string_view bengali =
        "\xE0\xA6\xAC\xE0\xA6\xBE\xE0\xA6\x82\xE0\xA6\xB2\xE0\xA6\xBE";
    if (stack->shape(bengali, {.pixel_size = 14}).has_value()) {
        for (const int32_t percent : {150, 200}) {
            const kit::ModernLine name = kit::modern_line(*stack, bengali, label, 0, percent);
            text_font::Style whole{};
            whole.pixel_size = 14 * percent / 100;
            whole.weight = label.weight;
            whole.rendering = text_font::Rendering::antialiased;
            const auto shaped = stack->draw(bengali, whole);
            OA_CHECK(shaped.has_value() && name.glyphs.size() == 1);
            if (shaped && name.glyphs.size() == 1) {
                OA_CHECK(name.glyphs[0].pen == 0);
                OA_CHECK(name.glyphs[0].coverage.width == shaped->width);
                OA_CHECK(name.glyphs[0].coverage.alpha == shaped->alpha);
            }
        }
        const std::string between = "a " + std::string(bengali) + " b";
        const kit::ModernLine line = kit::modern_line(*stack, between, label, 0, 200);
        OA_CHECK(line.glyphs.size() == 5);
        if (line.glyphs.size() == 5)
            OA_CHECK(
                line.glyphs[4].pen ==
                2 * kit::modern_width(*stack, "a " + std::string(bengali) + " ", label, 0)
            );
    }

    // A boxed line at 2x lies inside its box, as wide as its measure twice.
    oa::ui::frontend_renderer::Surface surface;
    surface.width = 300;
    surface.height = 60;
    surface.rgb.assign(static_cast<std::size_t>(surface.width) * surface.height * 3U, 0);
    const oa::ui::frontend_renderer::Placement placement{0, 0, 2, {}};
    const oa::ui::frontend_renderer::SourceRect box{10, 4, 120, 20};
    kit::draw_boxed_text(
        surface,
        placement,
        modern,
        kit::FontRole::regular,
        words,
        box,
        kit::Align::left,
        {255, 255, 255}
    );
    const InkColumns ink = ink_columns(surface);
    OA_CHECK(ink.first >= box.x * 2 && ink.first <= box.x * 2 + 2);
    OA_CHECK(ink.end <= (box.x + barlow) * 2 + 2 && ink.end >= (box.x + barlow) * 2 - 4);
    // A clip keeps the ink inside it.
    surface.rgb.assign(surface.rgb.size(), 0);
    const oa::ui::frontend_renderer::Placement clipped{0, 0, 2, {10, 0, 30, 30}};
    kit::draw_boxed_text(
        surface,
        clipped,
        modern,
        kit::FontRole::regular,
        words,
        box,
        kit::Align::left,
        {255, 255, 255}
    );
    const InkColumns kept = ink_columns(surface);
    OA_CHECK(kept.first >= 20 && kept.end <= 80 && kept.end > kept.first);
    // draw_text moves the pen by the measure.
    OA_CHECK(
        kit::draw_text(
            surface, placement, modern, kit::FontRole::small, words, 5, 30, {255, 255, 255}
        ) == 5 + kit::text_width(modern, kit::FontRole::small, words)
    );
}

/// Checks that a space is never narrower than its font draws it, at every
/// size and scale, so that two words do not read as one: the largest size
/// the fonts draw gives the space's own width.
void a_space_is_as_wide_as_its_font_draws_it() {
    auto stack = text_font::FontStack::open(text_font::bundled_font_directory());
    OA_CHECK(stack != nullptr);
    if (!stack)
        return;
    int32_t rounded_up = 0;
    for (const kit::SizeClass size_class :
         {kit::SizeClass::compact, kit::SizeClass::regular, kit::SizeClass::large}) {
        for (const kit::FontRole role : {kit::FontRole::regular, kit::FontRole::small}) {
            for (const bool tracked : {false, true}) {
                const kit::ModernType type = kit::modern_type(role, tracked, size_class);
                text_font::Style largest{};
                largest.family = type.family;
                largest.weight = type.weight;
                largest.rendering = text_font::Rendering::antialiased;
                largest.pixel_size = text_font::max_pixel_size;
                const auto own = stack->layout(" ", largest);
                OA_CHECK(own.has_value() && own->size() == 1);
                if (!own || own->size() != 1)
                    continue;
                const int32_t space = kit::modern_width(*stack, "a b", type, 0) -
                                      kit::modern_width(*stack, "a", type, 0) -
                                      kit::modern_width(*stack, "b", type, 0);
                OA_CHECK(space * text_font::max_pixel_size >= own->front().advance * type.points);
                if (own->front().advance * type.points % text_font::max_pixel_size != 0)
                    ++rounded_up;
                // The second word starts where the measure says, at each scale.
                for (const int32_t percent : {150, 200}) {
                    const kit::ModernLine line = kit::modern_line(*stack, "a b", type, 0, percent);
                    OA_CHECK(line.glyphs.size() == 3);
                    if (line.glyphs.size() == 3)
                        OA_CHECK(
                            line.glyphs[2].pen ==
                            (kit::modern_width(*stack, "a ", type, 0) * percent + 50) / 100
                        );
                }
            }
        }
    }
    OA_CHECK(rounded_up > 0);
}

/// Checks that the modern look takes its fonts' size class: each role's
/// type at that class's steps on the type scale, the measure, the capitals
/// and a drawn line growing with it, and the classic look the same at every
/// class.
void the_modern_look_takes_the_class_steps() {
    using text_font::Family;
    using text_font::Weight;
    // Regular: label 15, small 12, window title 16. Large: 16, 13, 17.
    constexpr kit::ModernType regular_label =
        kit::modern_type(kit::FontRole::regular, false, kit::SizeClass::regular);
    static_assert(regular_label.points == 15 && regular_label.weight == Weight::semibold);
    static_assert(
        kit::modern_type(kit::FontRole::small, false, kit::SizeClass::regular).points == 12
    );
    static_assert(
        kit::modern_type(kit::FontRole::regular, true, kit::SizeClass::regular).points == 16
    );
    static_assert(
        kit::modern_type(kit::FontRole::small, true, kit::SizeClass::regular).points == 12
    );
    constexpr kit::ModernType large_title =
        kit::modern_type(kit::FontRole::regular, true, kit::SizeClass::large);
    static_assert(large_title.points == 17 && large_title.weight == Weight::bold);
    static_assert(large_title.family == Family::interface_condensed);
    static_assert(
        kit::modern_type(kit::FontRole::regular, false, kit::SizeClass::large).points == 16
    );
    static_assert(
        kit::modern_type(kit::FontRole::small, false, kit::SizeClass::large).points == 13
    );
    static_assert(kit::modern_type(kit::FontRole::small, true, kit::SizeClass::large).points == 13);
    // Unnamed, the class is Compact's.
    static_assert(kit::modern_type(kit::FontRole::regular, false).points == 14);
    OA_CHECK(kit::Fonts{}.size_class == kit::SizeClass::compact);

    auto stack = text_font::FontStack::open(text_font::bundled_font_directory());
    OA_CHECK(stack != nullptr);
    if (!stack)
        return;
    kit::Fonts compact;
    compact.modern = stack.get();
    kit::Fonts regular = compact;
    regular.size_class = kit::SizeClass::regular;
    kit::Fonts large = compact;
    large.size_class = kit::SizeClass::large;
    constexpr std::string_view words = "Restore defaults";
    constexpr std::string_view caps = "SETTINGS";
    for (const kit::Fonts* fonts : {&compact, &regular, &large}) {
        for (const kit::FontRole role : {kit::FontRole::regular, kit::FontRole::small}) {
            OA_CHECK(
                kit::text_width(*fonts, role, words) ==
                kit::modern_width(
                    *stack, words, kit::modern_type(role, false, fonts->size_class), 0
                )
            );
            OA_CHECK(
                kit::tracked_width(*fonts, role, caps, 1) ==
                kit::modern_width(*stack, caps, kit::modern_type(role, true, fonts->size_class), 1)
            );
        }
    }
    const auto regular_width = [&](const kit::Fonts& fonts) {
        return kit::text_width(fonts, kit::FontRole::regular, words);
    };
    OA_CHECK(regular_width(compact) < regular_width(regular));
    OA_CHECK(regular_width(regular) < regular_width(large));
    OA_CHECK(
        kit::tracked_width(compact, kit::FontRole::regular, caps, 1) <
        kit::tracked_width(large, kit::FontRole::regular, caps, 1)
    );
    OA_CHECK(
        kit::capitals(compact, kit::FontRole::regular) <=
        kit::capitals(large, kit::FontRole::regular)
    );
    OA_CHECK(
        kit::modern_capitals(
            *stack, kit::modern_type(kit::FontRole::regular, true, kit::SizeClass::compact), 100
        ) <
        kit::modern_capitals(
            *stack, kit::modern_type(kit::FontRole::regular, true, kit::SizeClass::large), 100
        )
    );
    // A boxed line at Large is drawn as wide as its Large measure.
    oa::ui::frontend_renderer::Surface surface;
    surface.width = 200;
    surface.height = 30;
    surface.rgb.assign(static_cast<std::size_t>(surface.width) * surface.height * 3U, 0);
    const oa::ui::frontend_renderer::Placement placement{0, 0, 1, {}};
    const oa::ui::frontend_renderer::SourceRect box{10, 4, 180, 22};
    kit::draw_boxed_text(
        surface,
        placement,
        large,
        kit::FontRole::regular,
        words,
        box,
        kit::Align::left,
        {255, 255, 255}
    );
    const InkColumns ink = ink_columns(surface);
    OA_CHECK(ink.first >= box.x && ink.first <= box.x + 2);
    OA_CHECK(ink.end <= box.x + regular_width(large) + 1);
    OA_CHECK(ink.end > box.x + regular_width(compact) + 1);
    // The classic look keeps one size at every class.
    kit::Fonts classic_large;
    classic_large.size_class = kit::SizeClass::large;
    OA_CHECK(
        kit::text_width(classic_large, kit::FontRole::regular, words) ==
        kit::text_width(kit::Fonts{}, kit::FontRole::regular, words)
    );
}

/// Checks that a window's header in the modern look gives its title and its
/// second word their tracked width at the fonts' class: at Large both are
/// wider than the columns a screen keeps, and neither is drawn wider than
/// its box nor across the other.
void the_modern_header_takes_its_words_width() {
    auto stack = text_font::FontStack::open(text_font::bundled_font_directory());
    OA_CHECK(stack != nullptr);
    if (!stack)
        return;
    kit::Fonts large;
    large.modern = stack.get();
    large.size_class = kit::SizeClass::large;
    kit::HeaderLook look;
    look.width = 960;
    look.title = "OPEN ANNIHILATION";
    look.title_width = 100;
    look.tracking = 1;
    look.second = "SETTINGS";
    look.second_width = 40;
    look.height = 36;
    OA_CHECK(
        kit::tracked_width(large, kit::FontRole::regular, look.title, look.tracking) >
        look.title_width
    );
    oa::ui::frontend_renderer::Surface surface;
    surface.width = 960;
    surface.height = 40;
    surface.rgb.assign(static_cast<std::size_t>(surface.width) * surface.height * 3U, 0);
    const kit::Canvas canvas{&surface, {0, 0, 1, {}}, &large, {}, &kit::olive_tones};
    kit::set_text_fit_screen("header");
    kit::begin_text_fit_frame();
    kit::text_fit_begin_paint();
    kit::draw_header(canvas, look);
    OA_CHECK(kit::text_fit_records().empty());
    kit::begin_text_fit_frame();
}

/// Checks that a header in the classic look starts its second word past a
/// title a wide game font draws beyond the columns kept for it.
void the_classic_header_clears_a_wide_title() {
    constexpr uint16_t side = 12;
    constexpr uint8_t ink = 255;
    kit::Fonts wide;
    auto& font = wide.regular;
    font.font.nominal_height = side;
    for (const char letter : {'A', 'B'}) {
        auto& glyph = font.font.glyphs[static_cast<unsigned char>(letter)].emplace();
        glyph.width = glyph.height = side;
        glyph.pixels.assign(std::size_t{side} * side, ink);
        glyph.coverage.assign(std::size_t{side} * side, 1);
    }
    font.ink[ink] = 256;
    wide.small = font;
    const auto drawn = [&](std::string_view second) {
        kit::HeaderLook look;
        look.width = 300;
        look.mark = false;
        look.title = "AAAA";
        look.title_width = 10;
        look.second = second;
        look.second_width = 20;
        oa::ui::frontend_renderer::Surface surface;
        surface.width = 300;
        surface.height = 60;
        surface.rgb.assign(std::size_t{300} * 60 * 3, 0);
        kit::draw_header({&surface, {0, 0, 1, {}}, &wide, {}, &kit::olive_tones}, look);
        return surface.rgb;
    };
    const auto title = drawn("");
    const auto both = drawn("B");
    std::size_t first = 300;
    for (std::size_t at = 0; at < both.size(); ++at)
        if (both[at] != title[at])
            first = std::min(first, at / 3 % 300);
    const auto title_end = static_cast<std::size_t>(kit::compact_metrics.padding) + 4U * side;
    OA_CHECK(first >= title_end && first < 300);
}

/// Checks the modern fonts' measure: the hooks when they are set, an estimate when not, and
/// an empty line measured as nothing without asking the hook.
void the_measure_uses_its_hooks() {
    const kit::TextMeasureHooks none{};
    OA_CHECK(kit::measured_width(none, "", 10, false) == 0);
    OA_CHECK(kit::measured_width(none, "abc", 10, false) == 17);
    OA_CHECK(kit::measured_width(none, "a\u2026b", 20, true) == 33);
    OA_CHECK(kit::measured_line(none, 10, false) == 13);
    OA_CHECK(kit::measured_line(none, 8, true) == 10);
    kit::TextMeasureHooks hooks{};
    hooks.width = counted_width;
    hooks.line_height = short_line;
    measured_calls = 0;
    OA_CHECK(kit::measured_width(hooks, "", 10, false) == 0);
    OA_CHECK(measured_calls == 0);
    OA_CHECK(kit::measured_width(hooks, "abc", 10, false) == 30);
    OA_CHECK(kit::measured_width(hooks, "abc", 10, true) == 36);
    OA_CHECK(measured_calls == 2);
    OA_CHECK(kit::measured_line(hooks, 30, false) == 10);
    OA_CHECK(kit::measured_line(hooks, 12, false) == 1);
}

/// Checks Kit 2's TextLevel overloads on modern_type, text_width,
/// draw_boxed_text, box_text and measure_text: all levels stay in one
/// interface family with title larger than label and small smaller than both,
/// on both crisp and smooth canvases at 1x and 2x.
void text_levels_scale_in_one_family() {
    using oa::platform::text_font::Family;
    using oa::platform::text_font::Weight;
    const auto title = kit::modern_type(kit::TextLevel::title, kit::SizeClass::large);
    const auto label = kit::modern_type(kit::TextLevel::label, kit::SizeClass::large);
    const auto body = kit::modern_type(kit::TextLevel::body, kit::SizeClass::large);
    const auto small = kit::modern_type(kit::TextLevel::small, kit::SizeClass::large);
    OA_CHECK(title.family == Family::interface);
    OA_CHECK(label.family == Family::interface);
    OA_CHECK(body.family == Family::interface);
    OA_CHECK(small.family == Family::interface);
    OA_CHECK(title.weight == Weight::bold);
    OA_CHECK(label.weight == Weight::semibold);
    OA_CHECK(body.weight == Weight::regular);
    OA_CHECK(small.weight == Weight::regular);
    OA_CHECK(title.points == 24 && label.points == 16 && body.points == 15 && small.points == 13);
    OA_CHECK(kit::modern_type(kit::TextLevel::title, kit::SizeClass::compact).points == 17);
    OA_CHECK(kit::modern_type(kit::TextLevel::title, kit::SizeClass::regular).points == 20);

    auto stack = text_font::FontStack::open(text_font::bundled_font_directory());
    OA_CHECK(stack != nullptr);
    if (!stack)
        return;
    kit::Fonts large;
    large.modern = stack.get();
    large.size_class = kit::SizeClass::large;
    constexpr std::string_view sample = "Choose a game";
    const int32_t w_title = kit::text_width(large, kit::TextLevel::title, sample);
    const int32_t w_label = kit::text_width(large, kit::TextLevel::label, sample);
    const int32_t w_small = kit::text_width(large, kit::TextLevel::small, sample);
    OA_CHECK(w_title > w_label);
    OA_CHECK(w_label > w_small);
    OA_CHECK(w_small > 0);

    // Classic fallback matches classic_font(level).
    const kit::Fonts classic;
    OA_CHECK(
        kit::text_width(classic, kit::TextLevel::title, sample) ==
        kit::text_width(classic, kit::FontRole::regular, sample)
    );
    OA_CHECK(
        kit::text_width(classic, kit::TextLevel::small, sample) ==
        kit::text_width(classic, kit::FontRole::small, sample)
    );

    // Crisp canvas draw_boxed_text and box_text draw visible ink matching the level width.
    oa::ui::frontend_renderer::Surface surface;
    surface.width = 240;
    surface.height = 40;
    surface.rgb.assign(static_cast<std::size_t>(surface.width) * surface.height * 3U, 0);
    const kit::Canvas crisp{&surface, {0, 0, 1, {}}, &large, {}, &kit::olive_tones};
    OA_CHECK(kit::measure_text(crisp, kit::TextLevel::title, sample) == w_title);
    kit::box_text(
        crisp, kit::TextLevel::title, sample, {10, 4, 220, 32}, kit::Align::left, {255, 255, 255}
    );
    const InkColumns ink = ink_columns(surface);
    OA_CHECK(ink.first >= 10 && ink.end > 10 + w_label);
    // Untracked by default: the ink spans the measured width, within the
    // letters' side bearings.
    OA_CHECK(ink.end - ink.first <= w_title + 2);
    OA_CHECK(ink.end - ink.first >= w_title - 4);

    // Smooth canvas at 2x draws sharp 2x glyphs and measures in points.
    auto pixels = oa::ui::paint::make_canvas(480, 80);
    oa::ui::paint::Painter painter(pixels);
    kit::Canvas smooth{.tones = &kit::olive_tones};
    smooth.fonts = &large;
    smooth.smooth.painter = &painter;
    smooth.smooth.fonts = stack.get();
    smooth.smooth.scale_percent = 200;
    OA_CHECK(kit::measure_text(smooth, kit::TextLevel::title, sample) == w_title);
    OA_CHECK(kit::measure_text(smooth, kit::TextLevel::small, sample) == w_small);
    kit::box_text(
        smooth, kit::TextLevel::title, sample, {10, 4, 220, 32}, kit::Align::centre, {255, 255, 255}
    );
    int lit = 0;
    int lit_first = static_cast<int>(pixels.width);
    int lit_end = 0;
    for (std::size_t i = 0; i < pixels.rgba.size(); i += 4) {
        if (pixels.rgba[i] > 128) {
            ++lit;
            const int column = static_cast<int>((i / 4U) % static_cast<std::size_t>(pixels.width));
            lit_first = std::min(lit_first, column);
            lit_end = std::max(lit_end, column + 1);
        }
    }
    OA_CHECK(lit > 100);
    // Untracked by default at 2x too: the ink spans twice the measure.
    OA_CHECK(lit_end - lit_first <= w_title * 2 + 4);
    OA_CHECK(lit_end - lit_first >= w_title * 2 - 8);
}

} // namespace

int main() {
    characters_and_estimates();
    stand_ins_replace_what_the_font_lacks();
    the_known_notice_lines_stay();
    the_wrap_matches_every_old_wrap();
    the_paint_wrap_keeps_its_lines();
    fit_matches_the_screens_copies();
    a_name_is_shortened_before_its_sentence();
    a_path_breaks_after_a_separator();
    the_measure_uses_its_hooks();
    a_text_wider_than_its_box_or_across_another_is_recorded();
    the_modern_look_draws_in_barlow();
    a_space_is_as_wide_as_its_font_draws_it();
    the_modern_look_takes_the_class_steps();
    the_modern_header_takes_its_words_width();
    the_classic_header_clears_a_wide_title();
    text_levels_scale_in_one_family();
    return oa::test::check_exit_status();
}
