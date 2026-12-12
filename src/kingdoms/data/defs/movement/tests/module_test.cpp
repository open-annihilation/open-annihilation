// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms movement-class definitions. This check links the library.

#include "oa/kingdoms/data/defs_movement.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::data::defs_movement::module_present());
    return oa::test::check_exit_status();
}
