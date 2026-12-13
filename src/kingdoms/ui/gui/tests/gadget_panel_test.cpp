// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Gadget, Panel. These routines have no body yet.

#include "oa/kingdoms/ui/gui/gadget_panel.hpp"

#include "oa/test/check.hpp"

#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "gui_load_font_stream",
    "gui_load_color_stream",
    "gui_load_cursor_by_name",
    "gui_load_cursor_stream",
    "gui_forward_draw",
    "Gadget::draw",
    "gui_read_anchor_keys",
    "gui_read_delay_and_layer",
    "Panel::draw",
    "Panel::load_from_stream",
};

} // namespace

void check_gadget_panel() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_gadget_panel();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        OA_CHECK(names[i] == k_expected[i]);
    }
}
