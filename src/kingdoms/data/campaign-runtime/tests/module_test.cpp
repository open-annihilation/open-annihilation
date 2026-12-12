// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms campaign while a mission is being played. This check links the library.

#include "oa/kingdoms/data/campaign_runtime.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::data::campaign_runtime::module_present());
    return oa::test::check_exit_status();
}
