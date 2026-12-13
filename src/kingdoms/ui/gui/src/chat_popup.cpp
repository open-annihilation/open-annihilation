// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The chat-line popup and a pane widget value. A call names the routine and ends the program.

#include "oa/kingdoms/ui/gui/chat_popup.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_load_chat_line",            // Builds the chat-line popup and places it on the desktop.
    "gui_disable_pane_whisper_icon", // Sets one pane widget's value to 2.
};

} // namespace

std::span<const std::string_view> not_implemented_chat_popup() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
