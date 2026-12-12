// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms screen shell around a battle. This check links the library.

#include "oa/kingdoms/ui/shell.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::ui::shell::module_present());
    return oa::test::check_exit_status();
}
