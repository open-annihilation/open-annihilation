// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms load and save screens. This check links the library.

#include "oa/kingdoms/ui/screens_loadsave.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::ui::screens_loadsave::module_present());
    return oa::test::check_exit_status();
}
