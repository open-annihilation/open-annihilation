// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Dialog. These routines have no body yet.

#include "oa/kingdoms/ui/gui/window.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "Dialog::construct", // Dialog: construct.
};

} // namespace

std::span<const std::string_view> not_implemented_window() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
