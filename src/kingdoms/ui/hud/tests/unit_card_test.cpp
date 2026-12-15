// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Bottom bar, unit card and the selection display.

#include "oa/kingdoms/ui/hud/unit_card.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::ui::hud::not_implemented_unit_card().empty());
    return oa::test::check_exit_status();
}
