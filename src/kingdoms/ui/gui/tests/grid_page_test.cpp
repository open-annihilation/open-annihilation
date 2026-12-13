// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GridBox, DockBar, PageControl, and others. These routines have no body yet.

#include "oa/kingdoms/ui/gui/grid_page.hpp"

#include "oa/test/check.hpp"

#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "GridBox::create",           "DockBar::write_to_stream",      "GridBox::construct",
    "gui_replace_frame_id",      "gui_replace_page_child_id",     "gui_append_grid_node",
    "gui_append_named_frames",   "gui_release_named_frame",       "GridBox::load_from_stream",
    "GridBox::write_to_stream",  "PageControl::construct",        "PageControl::destroy",
    "gui_contains_object",       "gui_append_page_pair",          "gui_remove_page",
    "PageControl::cycle_focus",  "PageControl::load_from_stream", "PageControl::write_to_stream",
    "IWindow::load_from_stream", "IWnd::load_from_stream",        "IWnd::write_to_stream",
    "gui_init_blank_mainframe",
};

} // namespace

void check_grid_page() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_grid_page();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        OA_CHECK(names[i] == k_expected[i]);
    }
}
