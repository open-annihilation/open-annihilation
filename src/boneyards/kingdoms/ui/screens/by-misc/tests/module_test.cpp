// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// War Room pages that are not part of another screen family. This check links the library.

#include "oa/boneyards/kingdoms_ui_screens_by_misc.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::boneyards::kingdoms_ui_screens_by_misc::module_present());
    return oa::test::check_exit_status();
}
