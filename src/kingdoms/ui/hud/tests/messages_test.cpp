// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The message list and the death line.

#include "oa/kingdoms/ui/hud/messages.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <string_view>

int main() {
    constexpr std::string_view expected[] = {
        "ui_hud_query_desktop_slot",
        "ui_hud_draw_messages",
        "ui_hud_post_death_text",
    };
    const auto names = oa::kingdoms::ui::hud::not_implemented_messages();
    OA_CHECK(names.size() == std::size(expected));
    for (std::size_t i = 0; i < names.size(); ++i)
        OA_CHECK(names[i] == expected[i]);
    return oa::test::check_exit_status();
}
