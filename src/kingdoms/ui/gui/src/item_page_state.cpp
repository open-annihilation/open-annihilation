// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Named screen-widget routines. These routines have no body yet.

#include "oa/kingdoms/ui/gui/item_page_state.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_is_disabled",   // Is disabled.
    "gui_has_notify_id", // Has notify id.
};

} // namespace

std::span<const std::string_view> not_implemented_item_page_state() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
