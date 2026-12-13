// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Laying out one line of ticking text. A call names the routine and ends the program.

#include "oa/kingdoms/ui/gui/text_ticker.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_layout_text_line", // Places and scrolls one queued line of text.
};

} // namespace

std::span<const std::string_view> not_implemented_text_ticker() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
