// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms data that has no group yet. This check links the library.

#include "oa/kingdoms/data/unclassified.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::data::unclassified::module_present());
    return oa::test::check_exit_status();
}
