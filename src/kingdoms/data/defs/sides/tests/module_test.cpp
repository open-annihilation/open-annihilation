// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms side definitions. This check links the library.

#include "oa/kingdoms/data/defs_sides.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::data::defs_sides::module_present());
    return oa::test::check_exit_status();
}
