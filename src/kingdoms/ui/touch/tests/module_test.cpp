// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms controls for a touch screen. This check links the library.

#include "oa/kingdoms/ui/touch.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::ui::touch::module_present());
    return oa::test::check_exit_status();
}
