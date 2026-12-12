// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms options screens. This check links the library.

#include "oa/kingdoms/ui/screens_options.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::ui::screens_options::module_present());
    return oa::test::check_exit_status();
}
