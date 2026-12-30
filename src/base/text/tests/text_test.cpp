// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// copy_padded, copy_terminated, append_terminated and cut_at_last_dot with text shorter than,
// as long as and longer than the field, and the bytes each leaves after the
// text; convert_escaped_newlines on a written line break.

#include "oa/base/text.hpp"
#include "oa/base/text/encoding.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstring>
#include <span>
#include <string_view>

namespace {

using oa::base::text::append_terminated;
using oa::base::text::convert_escaped_newlines;
using oa::base::text::copy_padded;
using oa::base::text::copy_terminated;
using oa::base::text::cut_at_last_dot;
using oa::base::text::iequals;
using oa::base::text::whole_characters;

/// Returns whether a field holds exactly the given bytes.
///
/// @param field the field
/// @param bytes the bytes it should hold, as many as the field is long
template <std::size_t size>
bool holds(const std::array<char, size>& field, std::string_view bytes) {
    return bytes.size() == size && std::memcmp(field.data(), bytes.data(), size) == 0;
}

void padded_copies() {
    std::array<char, 6> field{};
    field.fill('x');
    copy_padded(field.data(), "ab", field.size());
    OA_CHECK(holds(field, std::string_view("ab\0\0\0\0", 6)));

    field.fill('x');
    copy_padded(field.data(), "abcdef", field.size());
    OA_CHECK(holds(field, "abcdef"));

    // Longer text fills the field and is read no further than the field.
    const char unterminated[8] = {'1', '2', '3', '4', '5', '6', '7', '8'};
    field.fill('x');
    copy_padded(field.data(), unterminated, field.size());
    OA_CHECK(holds(field, "123456"));

    // A size short of the field leaves the bytes beyond it.
    field.fill('x');
    copy_padded(field.data(), "abc", 5);
    OA_CHECK(holds(field, std::string_view("abc\0\0x", 6)));

    field.fill('x');
    copy_padded(field.data(), "", 0);
    OA_CHECK(holds(field, "xxxxxx"));
}

void terminated_copies() {
    std::array<char, 6> field{};
    field.fill('x');
    copy_terminated(field, "ab");
    OA_CHECK(holds(field, std::string_view("ab\0xxx", 6)));

    field.fill('x');
    copy_terminated(field, "abcde");
    OA_CHECK(holds(field, std::string_view("abcde\0", 6)));

    field.fill('x');
    copy_terminated(field, "abcdefgh");
    OA_CHECK(holds(field, std::string_view("abcde\0", 6)));

    field.fill('x');
    copy_terminated(std::span(field.data(), 0), "ab");
    OA_CHECK(holds(field, "xxxxxx"));

    field.fill('x');
    copy_terminated(std::span(field.data() + 2, 3), "abc");
    OA_CHECK(holds(field, std::string_view("xxab\0x", 6)));
}

void appends() {
    std::array<char, 8> field{};
    field.fill('x');
    copy_terminated(field, "ab");
    append_terminated(field, "cd");
    OA_CHECK(holds(field, std::string_view("abcd\0xxx", 8)));

    append_terminated(field, "efghij");
    OA_CHECK(holds(field, std::string_view("abcdefg\0", 8)));

    // A full field takes nothing more.
    append_terminated(field, "k");
    OA_CHECK(holds(field, std::string_view("abcdefg\0", 8)));

    // Nor does one whose text has no terminating zero.
    field.fill('x');
    append_terminated(field, "k");
    OA_CHECK(holds(field, "xxxxxxxx"));
}

} // namespace

void cuts_between_characters() {
    // U+65E5 is three bytes and U+1F600 four.
    const std::string_view sun = "ab\xE6\x97\xA5";
    OA_CHECK(whole_characters(sun, 5) == 5);
    OA_CHECK(whole_characters(sun, 9) == 5);
    OA_CHECK(whole_characters(sun, 4) == 2);
    OA_CHECK(whole_characters(sun, 3) == 2);
    OA_CHECK(whole_characters(sun, 2) == 2);
    const std::string_view grin = "a\xF0\x9F\x98\x80"
                                  "b";
    OA_CHECK(whole_characters(grin, 4) == 1);
    OA_CHECK(whole_characters(grin, 5) == 5);
    OA_CHECK(whole_characters("abc", 2) == 2);
    OA_CHECK(whole_characters("", 0) == 0);
    // Bytes of an 8-bit code page are cut at the limit.
    OA_CHECK(whole_characters("caf\xE9\xE9", 4) == 4);
    OA_CHECK(whole_characters("\xE6\x97x", 1) == 1);
    // An overlong form is no character.
    OA_CHECK(whole_characters("a\xC1\x81", 2) == 2);
}

void cuts_at_the_last_dot() {
    char path[] = {'a', '.', 'b', '.', 'c', '\0', '.', '\xee'};
    OA_CHECK(cut_at_last_dot(path) == path);
    OA_CHECK(std::memcmp(path, "a.b\0c\0.\xee", 8) == 0);
    char plain[] = {'a', 'b', '\0', '.', '\xee'};
    OA_CHECK(cut_at_last_dot(plain) == plain);
    OA_CHECK(std::memcmp(plain, "ab\0.\xee", 5) == 0);
    char first[] = {'.', 'x', '\0'};
    OA_CHECK(cut_at_last_dot(first) == first);
    OA_CHECK(std::memcmp(first, "\0x\0", 3) == 0);
    char directory[] = "maps\\v1.0\\thing";
    cut_at_last_dot(directory);
    OA_CHECK(std::strcmp(directory, "maps\\v1") == 0);
    char empty[] = {'\0', '\xee'};
    OA_CHECK(cut_at_last_dot(empty) == empty);
    OA_CHECK(std::memcmp(empty, "\0\xee", 2) == 0);
}

void converts_escaped_newlines() {
    char text[] = "Line one\\nLine two";
    convert_escaped_newlines(text);
    OA_CHECK(std::strcmp(text, "Line one\r\nLine two") == 0);
}

void compares_without_case() {
    OA_CHECK(iequals("", ""));
    OA_CHECK(iequals("abc", "abc"));
    OA_CHECK(iequals("AbC", "aBc"));
    OA_CHECK(iequals("OAMOD.YAML", "oamod.yaml"));
    OA_CHECK(iequals("a1_\\Z", "A1_\\z"));
    OA_CHECK(iequals("z", "Z"));
    OA_CHECK(iequals("Z", "z"));
    // Nothing past each text is read: the bytes after these views differ.
    const char left_bytes[] = {'a', 'b', 'X'};
    const char right_bytes[] = {'a', 'b', 'Y'};
    OA_CHECK(iequals(std::string_view(left_bytes, 2), std::string_view(right_bytes, 2)));
    OA_CHECK(!iequals("abc", "abd"));
    OA_CHECK(!iequals("abc", "ab"));
    OA_CHECK(!iequals("ab", "abc"));
    OA_CHECK(!iequals("", "a"));
    // Only A-Z fold: the byte after 'Z' and bytes past ASCII do not.
    OA_CHECK(!iequals("Z", "["));
    OA_CHECK(!iequals("[", "{"));
    OA_CHECK(!iequals("\xC0", "\xE0"));
    OA_CHECK(iequals("\xC0", "\xC0"));
}

/// Checks each direction independently against Windows-1252.
void windows_1252_bytes() {
    // The five unassigned bytes retain their control characters.
    constexpr std::u32string_view marks = U"€\x81‚ƒ„…†‡ˆ‰Š‹Œ\x8DŽ\x8F\x90‘’“”•–—˜™š›œ\x9DžŸ";
    static_assert(marks.size() == 32);
    for (unsigned index = 0; index < 256; ++index) {
        const auto byte = static_cast<uint8_t>(index);
        const char32_t expected = index >= 128 && index < 160 ? marks[index - 128] : index;
        OA_CHECK(oa::base::text::code_page_character(byte) == expected);
        OA_CHECK(oa::base::text::code_page_byte(expected) == byte);
    }
    OA_CHECK(!oa::base::text::code_page_byte(0x80));
    OA_CHECK(!oa::base::text::code_page_byte(0x100));
}

int main() {
    windows_1252_bytes();
    compares_without_case();
    converts_escaped_newlines();
    cuts_at_the_last_dot();
    cuts_between_characters();
    padded_copies();
    terminated_copies();
    appends();
    return oa::test::check_exit_status();
}
