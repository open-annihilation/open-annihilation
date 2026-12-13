// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The path cut writes one terminator. child_count takes the block and nothing else.

#include "oa/kingdoms/data/tdf.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/test/check.hpp"

#include <cstring>

namespace {

template <std::size_t N>
void expect_cut(const char (&before)[N], const char (&after)[N]) {
    char buffer[N];
    std::memcpy(buffer, before, N);
    OA_CHECK(oa::kingdoms::data::tdf::document::cut_path_at_last_dot(buffer) == buffer);
    OA_CHECK(std::memcmp(buffer, after, N) == 0);
}

void check_path_cut() {
    // No dot, and a dot sitting past the terminator, stay as they are.
    constexpr char empty_before[] = {'\0', '\xee'};
    constexpr char empty_after[] = {'\0', '\xee'};
    expect_cut(empty_before, empty_after);

    constexpr char plain_before[] = {'a', '\0', '.', 'x', '\0', '\xee'};
    constexpr char plain_after[] = {'a', '\0', '.', 'x', '\0', '\xee'};
    expect_cut(plain_before, plain_after);

    constexpr char space_before[] = {' ', '\0', '\xee'};
    constexpr char space_after[] = {' ', '\0', '\xee'};
    expect_cut(space_before, space_after);

    constexpr char noext_before[] = {'n', 'o', 'e', 'x', 't', '\0', '.', '\x01', '\xee'};
    constexpr char noext_after[] = {'n', 'o', 'e', 'x', 't', '\0', '.', '\x01', '\xee'};
    expect_cut(noext_before, noext_after);

    // The only dot is the first character, so the path becomes empty.
    constexpr char dot_before[] = {'.', '\0', '\xee'};
    constexpr char dot_after[] = {'\0', '\0', '\xee'};
    expect_cut(dot_before, dot_after);

    constexpr char hidden_before[] = {'.', 'h', 'i', 'd', 'd', 'e', 'n', '\0', '\xee'};
    constexpr char hidden_after[] = {'\0', 'h', 'i', 'd', 'd', 'e', 'n', '\0', '\xee'};
    expect_cut(hidden_before, hidden_after);

    constexpr char dot_x_before[] = {'.', 'x', '\0', '\xee'};
    constexpr char dot_x_after[] = {'\0', 'x', '\0', '\xee'};
    expect_cut(dot_x_before, dot_x_after);

    constexpr char dots_before[] = {'.', '.', '\0', '\xee'};
    constexpr char dots_after[] = {'.', '\0', '\0', '\xee'};
    expect_cut(dots_before, dots_after);

    // The last dot is the one that becomes the terminator. Earlier dots stay.
    constexpr char stem_before[] = {'a', '.', '\0', '\xee'};
    constexpr char stem_after[] = {'a', '\0', '\0', '\xee'};
    expect_cut(stem_before, stem_after);

    constexpr char pair_before[] = {'a', '.', 'b', '\0', '\xee'};
    constexpr char pair_after[] = {'a', '\0', 'b', '\0', '\xee'};
    expect_cut(pair_before, pair_after);

    constexpr char odd_before[] = {'a', '.', 'b', 'c', '\0', '\xee'};
    constexpr char odd_after[] = {'a', '\0', 'b', 'c', '\0', '\xee'};
    expect_cut(odd_before, odd_after);

    constexpr char even_before[] = {'a', 'b', '.', 'c', '\0', '\xee'};
    constexpr char even_after[] = {'a', 'b', '\0', 'c', '\0', '\xee'};
    expect_cut(even_before, even_after);

    constexpr char three_before[] = {'a', '.', 'b', '.', 'c', '\0', '\xee'};
    constexpr char three_after[] = {'a', '.', 'b', '\0', 'c', '\0', '\xee'};
    expect_cut(three_before, three_after);

    constexpr char double_before[] = {'a', '.', '.', 'b', '\0', '\xee'};
    constexpr char double_after[] = {'a', '.', '\0', 'b', '\0', '\xee'};
    expect_cut(double_before, double_after);

    constexpr char trail_before[] = {'f', 'i', 'l', 'e', '.', 't', 'x', 't', '.', '\0', '\xee'};
    constexpr char trail_after[] = {'f', 'i', 'l', 'e', '.', 't', 'x', 't', '\0', '\0', '\xee'};
    expect_cut(trail_before, trail_after);

    constexpr char file_before[] = {'f', 'i', 'l', 'e', '.', 't', 'x', 't', '\0', '\xee'};
    constexpr char file_after[] = {'f', 'i', 'l', 'e', '\0', 't', 'x', 't', '\0', '\xee'};
    expect_cut(file_before, file_after);

    constexpr char pal_before[] = {
        'a', 'r', 'a', '_', 't', 'e', 'x', 't', 'u', 'r', 'e', 's', '.', 'p', 'a', 'l', '\0', '\xee'
    };
    constexpr char pal_after[] = {
        'a',
        'r',
        'a',
        '_',
        't',
        'e',
        'x',
        't',
        'u',
        'r',
        'e',
        's',
        '\0',
        'p',
        'a',
        'l',
        '\0',
        '\xee'
    };
    expect_cut(pal_before, pal_after);

    // A dot in the directory is the cut. The separator after it is kept behind the terminator.
    constexpr char slash_before[] = {
        'd', 'i', 'r', '.', 'n', 'a', 'm', 'e', '/', 'f', 'i', 'l', 'e', '\0', '\xee'
    };
    constexpr char slash_after[] = {
        'd', 'i', 'r', '\0', 'n', 'a', 'm', 'e', '/', 'f', 'i', 'l', 'e', '\0', '\xee'
    };
    expect_cut(slash_before, slash_after);

    constexpr char back_before[] = {
        'd', 'i', 'r', '.', 'n', 'a', 'm', 'e', '\\', 'f', 'i', 'l', 'e', '\0', '\xee'
    };
    constexpr char back_after[] = {
        'd', 'i', 'r', '\0', 'n', 'a', 'm', 'e', '\\', 'f', 'i', 'l', 'e', '\0', '\xee'
    };
    expect_cut(back_before, back_after);

    constexpr char map_before[] = {
        'M', 'A', 'P', 'S', '\\', 'n', 'a', 'm', 'e', '.', 'K', 'M', 'P', '\0', '\xee'
    };
    constexpr char map_after[] = {
        'M', 'A', 'P', 'S', '\\', 'n', 'a', 'm', 'e', '\0', 'K', 'M', 'P', '\0', '\xee'
    };
    expect_cut(map_before, map_after);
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
