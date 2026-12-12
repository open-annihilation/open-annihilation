// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms computer players written as scripts. This check links the library.

#include "oa/kingdoms/sim/brains.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::sim::brains::module_present());
    return oa::test::check_exit_status();
}
