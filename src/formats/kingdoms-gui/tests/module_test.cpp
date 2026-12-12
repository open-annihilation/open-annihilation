// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms screen descriptions. This check links the library.

#include "oa/formats/kingdoms_gui.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::formats::kingdoms_gui::module_present());
    return oa::test::check_exit_status();
}
