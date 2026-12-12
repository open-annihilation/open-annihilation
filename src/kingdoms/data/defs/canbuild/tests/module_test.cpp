// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What each Kingdoms unit is allowed to build. This check links the library.

#include "oa/kingdoms/data/defs_canbuild.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::data::defs_canbuild::module_present());
    return oa::test::check_exit_status();
}
