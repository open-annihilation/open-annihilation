// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms camera and what it shows. This check links the library.

#include "oa/kingdoms/present/view.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::present::view::module_present());
    return oa::test::check_exit_status();
}
