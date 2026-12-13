// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Progress, GroupBox. These routines have no body yet.

#include "oa/kingdoms/ui/gui/progress_group.hpp"

#include "oa/test/check.hpp"

#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "Progress::construct",
    "Progress::load_from_stream",
    "Progress::write_to_stream",
    "GroupBox::child_at_point",
    "GroupBox::draw",
    "GroupBox::load_from_stream",
    "GroupBox::write_to_stream",
    "gui_property_name",
    "gui_destroy_child_vector",
    "gui_set_top_and_width",
    "gui_find_window_by_name",
};

} // namespace

void check_progress_group() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_progress_group();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        OA_CHECK(names[i] == k_expected[i]);
    }
}
