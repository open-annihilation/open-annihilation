// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Gadget, Panel. These routines have no body yet.

#include "oa/kingdoms/ui/gui/gadget_panel.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_load_font_stream",     // Load font stream.
    "gui_load_color_stream",    // Load color stream.
    "gui_load_cursor_by_name",  // Load cursor by name.
    "gui_load_cursor_stream",   // Load cursor stream.
    "gui_forward_draw",         // Forward draw.
    "Gadget::draw",             // Gadget: draw.
    "gui_read_anchor_keys",     // Read anchor keys.
    "gui_read_delay_and_layer", // Read delay and layer.
    "Panel::draw",              // Panel: draw.
    "Panel::load_from_stream",  // Panel: load from stream.
};

} // namespace

std::span<const std::string_view> not_implemented_gadget_panel() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
