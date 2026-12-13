// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drawing a control and stepping a slider button. A call names the routine and ends the program.

#include "oa/kingdoms/ui/gui/widget_draw.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_draw_control_icons", // Draws a control's frame and caption when its parent is enabled.
    "gui_step_slider_button", // Steps a slider when its decrease or increase button fires.
};

} // namespace

std::span<const std::string_view> not_implemented_widget_draw() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
