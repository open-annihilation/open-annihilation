// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The path cut is the shared one and writes one terminator. child_count takes the block and nothing else.

#include "oa/kingdoms/data/tdf.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>

namespace {

// Reference cases, generated: set jqvqsgjynh, 20 cases. Do not edit by hand.
enum CutPathBuffer : int8_t { cut_path_bytes };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CutPathRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CutPathCase {
    const char* name{};
    CutPathRef path{};
    CutPathRef result{};
    /// Index into cut_path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CutPathCase cut_path_cases[] = {
    {"empty", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 0, 0},
    {"plain", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 0, 0},
    {"space", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 0, 0},
    {"noext", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 0, 0},
    {"dot", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 0, 1},
    {"hidden", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 1, 1},
    {"dot_x", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 2, 1},
    {"dots", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 3, 1},
    {"stem", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 4, 1},
    {"pair", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 5, 1},
    {"odd", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 6, 1},
    {"even", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 7, 1},
    {"three", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 8, 1},
    {"double", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 9, 1},
    {"trail", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 10, 1},
    {"file", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 11, 1},
    {"pal", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 12, 1},
    {"slash", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 13, 1},
    {"back", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 14, 1},
    {"map", {cut_path_bytes, 0}, {cut_path_bytes, 0}, 15, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CutPathChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CutPathChange cut_path_changes[] = {
    {cut_path_bytes, 0, 0x00},
    {cut_path_bytes, 0, 0x00},
    {cut_path_bytes, 0, 0x00},
    {cut_path_bytes, 1, 0x00},
    {cut_path_bytes, 1, 0x00},
    {cut_path_bytes, 1, 0x00},
    {cut_path_bytes, 1, 0x00},
    {cut_path_bytes, 2, 0x00},
    {cut_path_bytes, 3, 0x00},
    {cut_path_bytes, 2, 0x00},
    {cut_path_bytes, 8, 0x00},
    {cut_path_bytes, 4, 0x00},
    {cut_path_bytes, 12, 0x00},
    {cut_path_bytes, 3, 0x00},
    {cut_path_bytes, 3, 0x00},
    {cut_path_bytes, 9, 0x00},
};
// End of reference cases jqvqsgjynh.

constexpr std::size_t path_capacity = 24;

void check_path_cut() {
    // The bytes each case starts with. The buffer past them holds 0xee.
    // No dot, and a dot sitting past the terminator, stay as they are.
    constexpr char empty_before[] = {'\0', '\xee'};

    constexpr char plain_before[] = {'a', '\0', '.', 'x', '\0', '\xee'};

    constexpr char space_before[] = {' ', '\0', '\xee'};

    constexpr char noext_before[] = {'n', 'o', 'e', 'x', 't', '\0', '.', '\x01', '\xee'};

    // The only dot is the first character, so the path becomes empty.
    constexpr char dot_before[] = {'.', '\0', '\xee'};

    constexpr char hidden_before[] = {'.', 'h', 'i', 'd', 'd', 'e', 'n', '\0', '\xee'};

    constexpr char dot_x_before[] = {'.', 'x', '\0', '\xee'};

    constexpr char dots_before[] = {'.', '.', '\0', '\xee'};

    // The last dot is the one that becomes the terminator. Earlier dots stay.
    constexpr char stem_before[] = {'a', '.', '\0', '\xee'};

    constexpr char pair_before[] = {'a', '.', 'b', '\0', '\xee'};

    constexpr char odd_before[] = {'a', '.', 'b', 'c', '\0', '\xee'};

    constexpr char even_before[] = {'a', 'b', '.', 'c', '\0', '\xee'};

    constexpr char three_before[] = {'a', '.', 'b', '.', 'c', '\0', '\xee'};

    constexpr char double_before[] = {'a', '.', '.', 'b', '\0', '\xee'};

    constexpr char trail_before[] = {'f', 'i', 'l', 'e', '.', 't', 'x', 't', '.', '\0', '\xee'};

    constexpr char file_before[] = {'f', 'i', 'l', 'e', '.', 't', 'x', 't', '\0', '\xee'};

    constexpr char pal_before[] = {
        'a', 'r', 'a', '_', 't', 'e', 'x', 't', 'u', 'r', 'e', 's', '.', 'p', 'a', 'l', '\0', '\xee'
    };

    // A dot in the directory is the cut. The separator after it is kept behind the terminator.
    constexpr char slash_before[] = {
        'd', 'i', 'r', '.', 'n', 'a', 'm', 'e', '/', 'f', 'i', 'l', 'e', '\0', '\xee'
    };

    constexpr char back_before[] = {
        'd', 'i', 'r', '.', 'n', 'a', 'm', 'e', '\\', 'f', 'i', 'l', 'e', '\0', '\xee'
    };

    constexpr char map_before[] = {
        'M', 'A', 'P', 'S', '\\', 'n', 'a', 'm', 'e', '.', 'K', 'M', 'P', '\0', '\xee'
    };

    struct Before {
        const char* name;
        const char* bytes;
        std::size_t size;
    };

    const Before before[] = {
        {"empty", empty_before, sizeof empty_before},
        {"plain", plain_before, sizeof plain_before},
        {"space", space_before, sizeof space_before},
        {"noext", noext_before, sizeof noext_before},
        {"dot", dot_before, sizeof dot_before},
        {"hidden", hidden_before, sizeof hidden_before},
        {"dot_x", dot_x_before, sizeof dot_x_before},
        {"dots", dots_before, sizeof dots_before},
        {"stem", stem_before, sizeof stem_before},
        {"pair", pair_before, sizeof pair_before},
        {"odd", odd_before, sizeof odd_before},
        {"even", even_before, sizeof even_before},
        {"three", three_before, sizeof three_before},
        {"double", double_before, sizeof double_before},
        {"trail", trail_before, sizeof trail_before},
        {"file", file_before, sizeof file_before},
        {"pal", pal_before, sizeof pal_before},
        {"slash", slash_before, sizeof slash_before},
        {"back", back_before, sizeof back_before},
        {"map", map_before, sizeof map_before},
    };
    OA_CHECK(sizeof before / sizeof before[0] == std::size(cut_path_cases));
    for (std::size_t index = 0; index < std::size(cut_path_cases); ++index) {
        const CutPathCase& expected = cut_path_cases[index];
        OA_CHECK(std::strcmp(before[index].name, expected.name) == 0);
        char buffer[path_capacity];
        std::memset(buffer, 0xee, sizeof buffer);
        std::memcpy(buffer, before[index].bytes, before[index].size);
        char want[path_capacity];
        std::memcpy(want, buffer, sizeof want);
        for (uint32_t change = 0; change < expected.change_count; ++change) {
            const CutPathChange& written = cut_path_changes[expected.first_change + change];
            want[written.offset] = static_cast<char>(written.value);
        }
        OA_CHECK(oa::kingdoms::data::tdf::document::cut_path_at_last_dot(buffer) == buffer);
        OA_CHECK(std::memcmp(buffer, want, sizeof buffer) == 0);
    }
}

// A null child pointer is 0. An empty span is 0. One, two and three child pointers are 1, 2 and 3.
// The stored count is that number. The capacity is not.
void check_child_counts() {
    namespace text = oa::formats::tdf;

    text::Block none{};
    OA_CHECK(text::child_count(&none) == 0);

    text::Block* slot = nullptr;
    text::Block empty_span{};
    empty_span.children = &slot;
    empty_span.child_count = 0;
    empty_span.child_capacity = 4;
    OA_CHECK(text::child_count(&empty_span) == 0);

    text::Block two{};
    two.children = &slot;
    two.child_count = 2;
    two.child_capacity = 8;
    OA_CHECK(text::child_count(&two) == 2);

    text::OwnedDocument empty_text;
    OA_CHECK(empty_text.parse(""));
    OA_CHECK(empty_text.root() != nullptr);
    OA_CHECK(text::child_count(empty_text.root()) == 0);

    text::OwnedDocument one;
    OA_CHECK(one.parse("[Profile]\n{\nMission=1;\n}\n"));
    const text::Block* root = one.root();
    OA_CHECK(root != nullptr);
    if (root == nullptr)
        return;
    OA_CHECK(text::child_count(root) == 1);
    const text::Block* section = text::child_at(root, 0);
    OA_CHECK(section != nullptr);
    OA_CHECK(text::child_count(section) == 0);

    text::OwnedDocument three;
    OA_CHECK(three.parse("[A] {}\n[B] {}\n[C] {}\n"));
    OA_CHECK(three.root() != nullptr);
    OA_CHECK(text::child_count(three.root()) == 3);
}

} // namespace

int main() {
    OA_CHECK(oa::kingdoms::data::tdf::document::not_implemented_routines().empty());
    check_path_cut();
    check_child_counts();
    return oa::test::check_exit_status();
}
