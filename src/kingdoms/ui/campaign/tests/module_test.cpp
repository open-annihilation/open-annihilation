// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choosing and walking a Kingdoms campaign. This check links the library.

#include "oa/kingdoms/ui/campaign.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::ui::campaign::module_present());
    return oa::test::check_exit_status();
}
