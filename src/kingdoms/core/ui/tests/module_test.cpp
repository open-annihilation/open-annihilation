// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms interface records shared by the screens. This check links the library.

#include "oa/kingdoms/core/ui.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::core::ui::module_present());
    return oa::test::check_exit_status();
}
