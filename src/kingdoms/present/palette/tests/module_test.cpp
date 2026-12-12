// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The colours a Kingdoms frame is drawn in. This check links the library.

#include "oa/kingdoms/present/palette.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::present::palette::module_present());
    return oa::test::check_exit_status();
}
