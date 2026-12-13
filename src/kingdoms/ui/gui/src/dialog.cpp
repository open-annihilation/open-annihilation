// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Named screen-widget routines. These routines have no body yet.

#include "oa/kingdoms/ui/gui/dialog.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_close_window",      // Close window.
    "gui_send_left_click",   // Send left click.
    "gui_hit_test_children", // Hit test children.
};

} // namespace

std::span<const std::string_view> not_implemented_dialog() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
