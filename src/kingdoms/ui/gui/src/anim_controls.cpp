// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Animated buttons, labels, and the user-chat row. A call names the routine and ends the program.

#include "oa/kingdoms/ui/gui/anim_controls.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_bind_user_chat",    // Fills the player name and message on a chat control.
    "AnimButton::construct", // Builds an animated button and clears its eight frame slots.
    "AnimButton::construct", // Builds an animated button from a description.
    "gui_init_control_slots",   // Writes one caption onto an animated button's later states.
    "AnimStatic::construct",    // Builds an animated label and sizes its frame slots.
    "gui_load_progress_widget", // Copies an animated label from another widget.
};

} // namespace

std::span<const std::string_view> not_implemented_anim_controls() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
