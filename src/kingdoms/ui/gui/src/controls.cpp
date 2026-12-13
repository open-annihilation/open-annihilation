// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Whether a check box is checked and up. A call names the routine and ends the program.

#include "oa/kingdoms/ui/gui/controls.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_is_checked_up", // Reports a check box whose state is checked and up.
};

} // namespace

std::span<const std::string_view> not_implemented_controls() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
