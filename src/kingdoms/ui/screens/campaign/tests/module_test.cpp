// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms campaign, briefing and loading screens. This check links the library.

#include "oa/kingdoms/ui/screens_campaign.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::ui::screens_campaign::module_present());
    return oa::test::check_exit_status();
}
