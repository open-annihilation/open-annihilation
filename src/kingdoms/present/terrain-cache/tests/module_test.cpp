// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms terrain kept ready to draw. This check links the library.

#include "oa/kingdoms/present/terrain_cache.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::present::terrain_cache::module_present());
    return oa::test::check_exit_status();
}
