// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms online play that has no screen of its own yet. This check links the library.

#include "oa/boneyards/kingdoms_online_unclassified.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::boneyards::kingdoms_online_unclassified::module_present());
    return oa::test::check_exit_status();
}
