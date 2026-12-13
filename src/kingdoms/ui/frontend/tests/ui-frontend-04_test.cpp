// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named options routines have no body yet.

#include "oa/kingdoms/ui/frontend.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace {

using std::string_view;

constexpr string_view k_options[] = {
    "ui_bind_visual_options",
    "ui_format_screen_size",
    "ui_apply_visual_defaults",
    "ui_select_visual_page",
    "ui_open_options",
    "ui_open_options_section",
};

} // namespace

void check_options() {
    const auto names = oa::kingdoms::ui::frontend::options::not_implemented_routines();
    OA_CHECK(names.size() == sizeof k_options / sizeof k_options[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_options / sizeof k_options[0]; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_options[i]);
    }
}
