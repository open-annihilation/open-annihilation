// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Optional Kingdoms features plugged into the game shell. This check links the library.

#include "oa/kingdoms/app/extension.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::app::extension::module_present());
    return oa::test::check_exit_status();
}
