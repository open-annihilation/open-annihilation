// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Enhanced Kingdoms graphics through the same lookup as the other game. This check links the
// library.

#include "oa/kingdoms/present/live.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::present::live::module_present());
    return oa::test::check_exit_status();
}
