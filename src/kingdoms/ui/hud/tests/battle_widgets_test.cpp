// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build-button actions, the cursor holder and the radar picture widget.

#include "oa/kingdoms/ui/hud/battle_widgets.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <string_view>

int main() {
    OA_CHECK(oa::kingdoms::ui::hud::not_implemented_battle_widgets().empty());
    return oa::test::check_exit_status();
}
