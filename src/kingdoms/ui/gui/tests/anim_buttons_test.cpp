// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// KingdomsGroupBox, AnimButton, BinkAnimButton, and others. These routines have no body yet.

#include "oa/kingdoms/ui/gui/anim_buttons.hpp"

#include "oa/test/check.hpp"

#include <string_view>

namespace {

constexpr std::string_view k_expected[] = {
    "gui_snapshot_open_panel_count",
    "gui_panels_are_open",
    "KingdomsGroupBox::hit_self",
    "KingdomsGroupBox::notify_parent",
    "KingdomsGroupBox::notify_parent_secondary",
    "KingdomsGroupBox::relay_command",
    "AnimButton::destroy",
    "gui_replace_row_ids",
    "AnimButton::set_state_frames",
    "AnimButton::state_index_for_name",
    "AnimButton::state_name",
    "AnimButton::class_name_is",
    "AnimButton::press",
    "AnimButton::enter_hover",
    "AnimButton::leave_hover",
    "BinkAnimButton::construct",
    "BinkAnimButton::destroy",
    "BinkAnimButton::contains_point",
    "BinkAnimButton::activate",
    "BinkAnimButton::sync_movie",
    "BinkAnimButton::show_hot",
    "AnimProgressBar::construct",
    "AnimProgressBar::class_name_is",
    "HelpTextStatic::destroy",
    "HelpTextStatic::refresh_hover_text",
    "ActiveRadioButton::construct",
    "ActiveRadioButton::press",
    "gui_set_cursor_on_children",
};

} // namespace

void check_anim_buttons() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_anim_buttons();
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        OA_CHECK(names[i] == k_expected[i]);
    }
}
