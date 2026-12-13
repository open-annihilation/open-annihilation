// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The chat-line popup and a pane widget value. These routines have no body yet.

#include "oa/kingdoms/ui/gui/chat_popup.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "gui_load_chat_line",
    "gui_disable_pane_whisper_icon",
};

} // namespace

void check_chat_popup() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_chat_popup();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_expected / sizeof k_expected[0]; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_expected[i]);
    }
}
