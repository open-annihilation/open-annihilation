// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// KingdomsGroupBox, AnimButton, BinkAnimButton, and others. These routines have no body yet.

#include "oa/kingdoms/ui/gui/anim_buttons.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_snapshot_open_panel_count",             // Snapshot open panel count.
    "gui_panels_are_open",                       // Panels are open.
    "KingdomsGroupBox::hit_self",                // KingdomsGroupBox: hit self.
    "KingdomsGroupBox::notify_parent",           // KingdomsGroupBox: notify parent.
    "KingdomsGroupBox::notify_parent_secondary", // KingdomsGroupBox: notify parent secondary.
    "KingdomsGroupBox::relay_command",           // KingdomsGroupBox: relay command.
    "AnimButton::destroy",                       // AnimButton: destroy.
    "gui_replace_row_ids",                       // Replace row ids.
    "AnimButton::set_state_frames",              // AnimButton: set state frames.
    "AnimButton::state_index_for_name",          // AnimButton: state index for name.
    "AnimButton::state_name",                    // AnimButton: state name.
    "AnimButton::class_name_is",                 // AnimButton: class name is.
    "AnimButton::press",                         // AnimButton: press.
    "AnimButton::enter_hover",                   // AnimButton: enter hover.
    "AnimButton::leave_hover",                   // AnimButton: leave hover.
    "BinkAnimButton::construct",                 // BinkAnimButton: construct.
    "BinkAnimButton::destroy",                   // BinkAnimButton: destroy.
    "BinkAnimButton::contains_point",            // BinkAnimButton: contains point.
    "BinkAnimButton::activate",                  // BinkAnimButton: activate.
    "BinkAnimButton::sync_movie",                // BinkAnimButton: sync movie.
    "BinkAnimButton::show_hot",                  // BinkAnimButton: show hot.
    "AnimProgressBar::construct",                // AnimProgressBar: construct.
    "AnimProgressBar::class_name_is",            // AnimProgressBar: class name is.
    "HelpTextStatic::destroy",                   // HelpTextStatic: destroy.
    "HelpTextStatic::refresh_hover_text",        // HelpTextStatic: refresh hover text.
    "ActiveRadioButton::construct",              // ActiveRadioButton: construct.
    "ActiveRadioButton::press",                  // ActiveRadioButton: press.
    "gui_set_cursor_on_children",                // Set cursor on children.
};

} // namespace

std::span<const std::string_view> not_implemented_anim_buttons() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
