// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drive paths, the shared caret and front-end startup.

#include "oa/kingdoms/ui/frontend.hpp"

#include "oa/boneyards/toolkit.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>

namespace {

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/frontend/tests/cases/startup_test.txt"
};

enum EditPositionBuffer : int8_t { edit_position_edit };

struct EditPositionCase {
    oa::test::Ref target{};
    int32_t requested{};
    int32_t edit_length{};
    int32_t edit_caret{};
    uint8_t edit_scroll{};
    int32_t edit_first{};
    int32_t edit_last{};
    /// Index into edit_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& edit_position_cases =
    reference_file.cases<EditPositionCase, 11>("edit_position");
inline const auto& edit_position_changes = reference_file.changes<11>("edit_position");

void check_caret() {
    for (const auto& item : edit_position_cases) {
        oa::boneyards::SingleEdit field{};
        field.length = item.edit_length;
        field.caret = item.edit_caret;
        field.scroll = item.edit_scroll;
        field.first_visible = item.edit_first;
        field.last_visible = item.edit_last;
        oa::boneyards::single_edit_set_caret(&field, item.requested);

        // These short lines change only the low byte of the caret index.
        OA_CHECK(item.change_count == 1);
        const auto& change = edit_position_changes[item.first_change];
        OA_CHECK(change.buffer == item.target.buffer);
        OA_CHECK(change.offset == offsetof(oa::kingdoms::KingdomsSingleEdit, caret));
        OA_CHECK(field.caret == change.value);
        OA_CHECK(field.first_visible == item.edit_first);
        OA_CHECK(field.last_visible == item.edit_last);
        OA_CHECK(field.length == item.edit_length);
    }

    oa::boneyards::SingleEdit edit{};
    edit.length = 5;
    edit.scroll = 0;
    edit.first_visible = 1;
    edit.last_visible = 4;
    oa::boneyards::single_edit_set_caret(&edit, 3);
    OA_CHECK(edit.caret == 3);
    OA_CHECK(edit.first_visible == 1);
    OA_CHECK(edit.last_visible == 4);

    oa::boneyards::single_edit_set_caret(&edit, -1);
    OA_CHECK(edit.caret == 0);
    oa::boneyards::single_edit_set_caret(&edit, 9);
    OA_CHECK(edit.caret == 5);

    edit.length = 0;
    oa::boneyards::single_edit_set_caret(&edit, 1);
    OA_CHECK(edit.caret == 0);

    edit.length = 4;
    edit.scroll = 0;
    edit.first_visible = 0;
    edit.last_visible = 1;
    oa::boneyards::single_edit_set_caret(&edit, 4);
    OA_CHECK(edit.caret == 4);
    OA_CHECK(edit.first_visible == 0);
    OA_CHECK(edit.last_visible == 1);

    edit.length = 10;
    edit.scroll = 1;
    edit.first_visible = 2;
    edit.last_visible = 8;
    oa::boneyards::single_edit_set_caret(&edit, 4);
    OA_CHECK(edit.caret == 4);
    OA_CHECK(edit.first_visible == 2);
    OA_CHECK(edit.last_visible == 8);
}

} // namespace

void check_startup() {
    check_caret();
}
