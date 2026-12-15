// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// List missing operations and reject duplicate registrations.
#include "oa/kingdoms/present/model.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <set>
#include <string_view>

int main() {
    namespace model = oa::kingdoms::present::model;
    std::set<std::string_view> names;
    for (const auto unit :
         {model::geometry_not_implemented(),
          model::faces_not_implemented(),
          model::pieces_not_implemented()}) {
        for (const auto name : unit) {
            OA_CHECK(names.insert(name).second);
            std::printf("not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
        }
    }
    OA_CHECK(names.size() == 11);
    return oa::test::check_exit_status();
}
