// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Panel construction and reading a list box. These routines have no body yet.

#include "oa/kingdoms/ui/gui/slider_list.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "Panel::construct",
    "gui_list_box_stream_read",
};

} // namespace

void check_slider_list() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_slider_list();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_expected / sizeof k_expected[0]; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_expected[i]);
    }
}
