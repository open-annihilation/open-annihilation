// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms game shell: startup, the running game and how it stops. This check links the
// library.

#include "oa/kingdoms/app/module.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::app::module_present());
    return oa::test::check_exit_status();
}
