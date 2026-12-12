// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms unit scripts. This check links the library.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::sim::script::module_present());
    return oa::test::check_exit_status();
}
