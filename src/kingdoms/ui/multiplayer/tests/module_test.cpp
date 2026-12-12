// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms multiplayer screens. This check links the library.

#include "oa/kingdoms/ui/multiplayer.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::ui::multiplayer::module_present());
    return oa::test::check_exit_status();
}
