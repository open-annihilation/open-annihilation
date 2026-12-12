// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms map features in the battle. This check links the library.

#include "oa/kingdoms/sim/features.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::sim::features::module_present());
    return oa::test::check_exit_status();
}
