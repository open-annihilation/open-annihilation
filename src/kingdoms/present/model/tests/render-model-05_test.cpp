// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Selection and the range of faces ordered by height.
#include "oa/kingdoms/present/model/faces.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <string_view>

int main() {
    namespace model = oa::kingdoms::present::model;
    constexpr std::string_view expected[] = {"render_pick_model_piece"};
    OA_CHECK(std::ranges::equal(model::faces_not_implemented(), expected));
    OA_CHECK(model::no_selection_face == -1);
    OA_CHECK(model::selection_slot == 0);
    OA_CHECK(model::first_sorted_face == 1);
    return oa::test::check_exit_status();
}
