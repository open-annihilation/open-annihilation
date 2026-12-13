// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Dialogs, pointer hits, and a frame-slot string. A call names the routine and ends the program.

#include "oa/kingdoms/ui/gui/window.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "Dialog::construct",     // Builds a dialog window.
    "gui_is_hit_or_manager", // Handles a pointer move, including a miss.
    "gui_set_slot_string",   // Stores a string in one frame slot of a window.
};

} // namespace

std::span<const std::string_view> not_implemented_window() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
