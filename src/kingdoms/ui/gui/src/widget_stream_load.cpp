// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Named screen-widget routines. These routines have no body yet.

#include "oa/kingdoms/ui/gui/widget_stream_load.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_add_slider_child",   // Add slider child.
    "gui_switch_state_index", // Switch state index.
};

} // namespace

std::span<const std::string_view> not_implemented_widget_stream_load() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
