// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Panel construction and reading a list box. A call names the routine and ends the program.

#include "oa/kingdoms/ui/gui/slider_list.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "Panel::construct",         // Builds a panel window.
    "gui_list_box_stream_read", // Reads a list box's colours, selection, and children.
};

} // namespace

std::span<const std::string_view> not_implemented_slider_list() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
