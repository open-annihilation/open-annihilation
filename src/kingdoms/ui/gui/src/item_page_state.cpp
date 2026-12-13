// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Disabled controls and notify ids. A call names the routine and ends the program.

#include "oa/kingdoms/ui/gui/item_page_state.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_is_disabled",   // Reports a control whose state is disabled.
    "gui_has_notify_id", // Reports whether a page list contains a notify id.
};

} // namespace

std::span<const std::string_view> not_implemented_item_page_state() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
