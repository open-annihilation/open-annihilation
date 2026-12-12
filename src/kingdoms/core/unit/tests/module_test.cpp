// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms unit record shared by the simulation. This check links the library.

#include "oa/kingdoms/core/unit.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::core::unit::module_present());
    return oa::test::check_exit_status();
}
