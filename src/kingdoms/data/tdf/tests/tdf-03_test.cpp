// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This unit names no routine. child_count takes the block and nothing else.

#include "oa/kingdoms/data/tdf.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/test/check.hpp"

namespace {

void check_shared_reader() {
    namespace text = oa::formats::tdf;
    text::OwnedDocument document;
    OA_CHECK(document.parse("[Profile]\n{\nMission=1;\n}\n"));
    const text::Block* root = document.root();
    OA_CHECK(root != nullptr);
    if (root == nullptr)
        return;
    // child_count takes the block and nothing else.
    OA_CHECK(text::child_count(root) == 1);
    const text::Block* section = text::child_at(root, 0);
    OA_CHECK(section != nullptr);
    OA_CHECK(text::child_count(section) == 0);
}

} // namespace

int main() {
    OA_CHECK(oa::kingdoms::data::tdf::document::not_implemented_routines().empty());
    check_shared_reader();
    return oa::test::check_exit_status();
}
