// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// List every missing routine once across the three parts of the view.
#include "oa/kingdoms/present/view.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <set>
#include <string_view>

int main() {
    namespace view = oa::kingdoms::present::view;
    std::set<std::string_view> names;
    for (const auto unit :
         {view::start_and_cursor_not_implemented(),
          view::camera_not_implemented(),
          view::projection_not_implemented()}) {
        for (const auto name : unit) {
            OA_CHECK(names.insert(name).second);
            std::printf("not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
        }
    }
    OA_CHECK(names.size() == 21);
    return oa::test::check_exit_status();
}
