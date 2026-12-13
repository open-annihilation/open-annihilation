// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Showing and hiding a window's children. A call names the routine and ends the program.

#include "oa/kingdoms/ui/gui/child_visibility.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_show_children", // Shows every child of a window.
    "gui_hide_children", // Hides every child of a window.
};

} // namespace

std::span<const std::string_view> not_implemented_child_visibility() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
