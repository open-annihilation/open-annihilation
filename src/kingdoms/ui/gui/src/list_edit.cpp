// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// ListBox, SingleEdit. These routines have no body yet.

#include "oa/kingdoms/ui/gui/list_edit.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_select_list_index",            // Select list index.
    "gui_first_child_hit",              // First child hit.
    "ListBox::on_key",                  // ListBox: on key.
    "gui_write_widget_type_and_fields", // Write widget type and fields.
    "gui_draw_inset_centered",          // Draw inset centered.
    "SingleEdit::focus_byte",           // SingleEdit: focus byte.
};

} // namespace

std::span<const std::string_view> not_implemented_list_edit() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
