// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms skirmish setup screens. This check links the library.

#include "oa/kingdoms/ui/screens_skirmish.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::ui::screens_skirmish::module_present());
    return oa::test::check_exit_status();
}
