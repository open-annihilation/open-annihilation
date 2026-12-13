// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The selection-display reset. A call names the routine and ends the program.

#include "oa/kingdoms/ui/hud/desktop.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_query_desktop_root", // Resets the selection display.
};

} // namespace

std::span<const std::string_view> not_implemented_desktop() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
