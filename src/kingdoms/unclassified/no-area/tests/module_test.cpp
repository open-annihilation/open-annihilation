// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms behaviour that has no group yet. This check links the library.

#include "oa/kingdoms/unclassified/no_area.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::unclassified::no_area::module_present());
    return oa::test::check_exit_status();
}
