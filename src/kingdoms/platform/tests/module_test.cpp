// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms services the game asks of the machine it runs on. This check links the library.

#include "oa/kingdoms/platform/module.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::platform::module_present());
    return oa::test::check_exit_status();
}
