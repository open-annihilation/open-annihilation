// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace oa::base::text {

/// The last Unicode code point.
inline constexpr char32_t last_code_point = 0x10FFFF;
/// The surrogate code points, which UTF-8 never encodes.
inline constexpr char32_t first_surrogate = 0xD800;
inline constexpr char32_t last_surrogate = 0xDFFF;
/// The smallest code point of a two-, three- and four-byte sequence.
inline constexpr char32_t smallest_two_byte = 0x80;
inline constexpr char32_t smallest_three_byte = 0x800;
inline constexpr char32_t smallest_four_byte = 0x10000;
/// Payload bits of a continuation byte.
inline constexpr uint32_t continuation_bits = 6;
/// The longest UTF-8 sequence.
inline constexpr std::size_t longest_sequence = 4;
/// The first byte above ASCII.
inline constexpr uint8_t first_high_byte = 0x80;

/// The characters of the game's code page at 0x80-0x9F; the five it leaves
/// undefined stand for the control characters of the same value.
inline constexpr std::array<char32_t, 32> code_page_marks{
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
    0x2039, 0x0152, 0x008D, 0x017D, 0x008F, 0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
    0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
};

/// Reads a well-formed multibyte UTF-8 sequence at the start of text.
///
/// @param text bytes to read
/// @param[out] character the Unicode scalar value, unchanged on failure
/// @return two to four bytes consumed, or zero for ASCII, empty or malformed input
[[nodiscard]] constexpr std::size_t
utf8_sequence(std::string_view text, char32_t& character) noexcept {
    if (text.empty())
        return 0;
    const auto lead = static_cast<uint8_t>(text[0]);
    std::size_t length = 0;
    char32_t code_point = 0;
    char32_t smallest = 0;
    if ((lead & 0xE0U) == 0xC0U) {
        length = 2;
        code_point = lead & 0x1FU;
        smallest = smallest_two_byte;
    } else if ((lead & 0xF0U) == 0xE0U) {
        length = 3;
        code_point = lead & 0x0FU;
        smallest = smallest_three_byte;
    } else if ((lead & 0xF8U) == 0xF0U) {
        length = longest_sequence;
        code_point = lead & 0x07U;
        smallest = smallest_four_byte;
    } else {
        return 0;
    }
    if (text.size() < length)
        return 0;
    for (std::size_t index = 1; index < length; ++index) {
        const auto byte = static_cast<uint8_t>(text[index]);
        if ((byte & 0xC0U) != 0x80U)
            return 0;
        code_point = (code_point << continuation_bits) | (byte & 0x3FU);
    }
    if (code_point < smallest || code_point > last_code_point ||
        (code_point >= first_surrogate && code_point <= last_surrogate))
        return 0;
    character = code_point;
    return length;
}

/// Decodes one Windows-1252 byte.
///
/// @param byte the encoded byte
/// @return the character, retaining the five undefined bytes as controls
[[nodiscard]] constexpr char32_t code_page_character(uint8_t byte) noexcept {
    if (byte >= first_high_byte && byte < first_high_byte + code_page_marks.size())
        return code_page_marks[byte - first_high_byte];
    return byte;
}

/// Looks up a character in Windows-1252.
///
/// @param character the Unicode character
/// @return the byte or no value if the character cannot be represented
[[nodiscard]] constexpr std::optional<uint8_t> code_page_byte(char32_t character) noexcept {
    if (character < first_high_byte ||
        (character >= first_high_byte + code_page_marks.size() && character <= 0xFF))
        return static_cast<uint8_t>(character);
    for (std::size_t index = 0; index < code_page_marks.size(); ++index)
        if (code_page_marks[index] == character)
            return static_cast<uint8_t>(first_high_byte + index);
    return std::nullopt;
}

/// Appends a Unicode scalar value as UTF-8.
///
/// @param[in,out] text the destination accepting bytes through push_back
/// @param character the code point, ignored for surrogates and values past U+10FFFF
template <class Text>
void append_utf8(Text& text, char32_t character) {
    const auto push = [&text](uint32_t value) { text.push_back(static_cast<char>(value)); };
    const auto value = static_cast<uint32_t>(character);
    if (value < smallest_two_byte) {
        push(value);
    } else if (value < smallest_three_byte) {
        push(0xC0U | (value >> 6));
        push(0x80U | (value & 0x3FU));
    } else if (value < smallest_four_byte) {
        if (value >= first_surrogate && value <= last_surrogate)
            return;
        push(0xE0U | (value >> 12));
        push(0x80U | ((value >> 6) & 0x3FU));
        push(0x80U | (value & 0x3FU));
    } else if (value <= last_code_point) {
        push(0xF0U | (value >> 18));
        push(0x80U | ((value >> 12) & 0x3FU));
        push(0x80U | ((value >> 6) & 0x3FU));
        push(0x80U | (value & 0x3FU));
    }
}

} // namespace oa::base::text
