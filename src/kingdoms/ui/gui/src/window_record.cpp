// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window. These routines have no body yet.

#include "oa/kingdoms/ui/gui/window_record.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_sum_flagged_links",     // Sum flagged links.
    "gui_find_id_for_name",      // Find id for name.
    "gui_clear_brush",           // Clear brush.
    "gui_set_widget_cursor",     // Set widget cursor.
    "gui_set_widget_font",       // Set widget font.
    "gui_set_named_state_frame", // Set named state frame.
    "gui_set_named_state_text",  // Set named state text.
    "gui_set_widget_text",       // Set widget text.
    "gui_set_state_sample",      // Set state sample.
    "Window::load_from_stream",  // Window: load from stream.
};

} // namespace

std::span<const std::string_view> not_implemented_window_record() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
