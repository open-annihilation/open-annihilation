// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Named screen-widget routines. These routines have no body yet.

#include "oa/kingdoms/ui/gui/child_visibility.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_show_children", // Show children.
    "gui_hide_children", // Hide children.
};

} // namespace

std::span<const std::string_view> not_implemented_child_visibility() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
