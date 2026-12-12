// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms campaign data: missions and the order they are offered. This check links the library.

#include "oa/kingdoms/data/campaign.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::data::campaign::module_present());
    return oa::test::check_exit_status();
}
