// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms_UI. These routines have no body yet.

#include "oa/kingdoms/ui/gui/gui_host.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_label_activity_level", // Label activity level.
    "Kingdoms_UI::destroy",     // Kingdoms_UI: destroy.
};

} // namespace

std::span<const std::string_view> not_implemented_gui_host() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
