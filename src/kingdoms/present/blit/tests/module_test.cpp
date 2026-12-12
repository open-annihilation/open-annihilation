// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Copying Kingdoms pictures onto the frame. This check links the library.

#include "oa/kingdoms/present/blit.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::present::blit::module_present());
    return oa::test::check_exit_status();
}
