// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Saved Kingdoms games. This check links the library.

#include "oa/kingdoms/data/persist.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::data::persist::module_present());
    return oa::test::check_exit_status();
}
