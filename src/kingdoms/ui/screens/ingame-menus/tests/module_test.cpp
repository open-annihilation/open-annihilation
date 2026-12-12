// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms menu screens opened during a battle. This check links the library.

#include "oa/kingdoms/ui/screens_ingame_menus.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::ui::screens_ingame_menus::module_present());
    return oa::test::check_exit_status();
}
