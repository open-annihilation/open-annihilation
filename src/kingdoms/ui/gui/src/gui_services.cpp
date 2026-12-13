// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Named screen-widget routines. These routines have no body yet.

#include "oa/kingdoms/ui/gui/gui_services.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_add_desktop_window", // Add desktop window.
    "gui_read_frame_id",      // Read frame id.
    "gui_read_text_id",       // Read text id.
};

} // namespace

std::span<const std::string_view> not_implemented_gui_services() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
