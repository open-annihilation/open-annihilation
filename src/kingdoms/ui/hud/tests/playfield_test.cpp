// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Playfield helpers that stay with the battle display.

#include "oa/kingdoms/ui/hud/playfield.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <string_view>

int main() {
    constexpr std::string_view expected[] = {
        "ui_hud_release_radar",
    };
    const auto names = oa::kingdoms::ui::hud::not_implemented_playfield();
    OA_CHECK(names.size() == std::size(expected));
    for (std::size_t i = 0; i < names.size(); ++i)
        OA_CHECK(names[i] == expected[i]);
    return oa::test::check_exit_status();
}
