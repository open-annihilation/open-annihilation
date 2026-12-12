// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What each Kingdoms player can see. This check links the library.

#include "oa/kingdoms/sim/visibility.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::sim::visibility::module_present());
    return oa::test::check_exit_status();
}
