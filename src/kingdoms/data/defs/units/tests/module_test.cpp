// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms unit definitions. This check links the library.

#include "oa/kingdoms/data/defs_units.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::data::defs_units::module_present());
    return oa::test::check_exit_status();
}
