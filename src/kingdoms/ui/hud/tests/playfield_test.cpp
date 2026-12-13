// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Playfield helpers that stay with the battle display.

#include "oa/kingdoms/ui/hud/playfield.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <string_view>

int main() {
    OA_CHECK(oa::kingdoms::ui::hud::not_implemented_playfield().empty());
    return oa::test::check_exit_status();
}
