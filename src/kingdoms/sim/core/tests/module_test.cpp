// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared state of a Kingdoms battle. This check links the library.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::sim::core::module_present());
    return oa::test::check_exit_status();
}
