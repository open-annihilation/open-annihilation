// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The message list, the death line and the chat entry. A call names the routine and ends the
// program.

#include "oa/kingdoms/ui/hud/messages.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_query_desktop_slot", // Closes the chat entry line.
    "ui_hud_draw_messages",      // Draws the message list.
    "ui_hud_post_death_text",    // Posts a death line for a seat.
};

} // namespace

std::span<const std::string_view> not_implemented_messages() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
