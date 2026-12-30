// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// child_count takes the block and nothing else.

#include "oa/kingdoms/data/tdf.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/test/check.hpp"

namespace {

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
    check_child_counts();
    return oa::test::check_exit_status();
}
