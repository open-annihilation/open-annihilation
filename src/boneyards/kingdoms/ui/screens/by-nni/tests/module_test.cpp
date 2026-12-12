// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// War Room news, ladders and help. This check links the library.

#include "oa/boneyards/kingdoms_ui_screens_by_nni.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::boneyards::kingdoms_ui_screens_by_nni::module_present());
    return oa::test::check_exit_status();
}
