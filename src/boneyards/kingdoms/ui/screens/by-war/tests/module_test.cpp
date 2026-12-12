// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// War Room battles, gatherings and the locator. This check links the library.

#include "oa/boneyards/kingdoms_ui_screens_by_war.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::boneyards::kingdoms_ui_screens_by_war::module_present());
    return oa::test::check_exit_status();
}
