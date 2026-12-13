// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms_UI. The activity label and the shutdown live with the other
// interface routines. Nothing in this file is still waiting.

#include "oa/kingdoms/ui/gui/gui_host.hpp"

namespace oa::kingdoms::ui::gui {

std::span<const std::string_view> not_implemented_gui_host() noexcept {
    return {};
}

} // namespace oa::kingdoms::ui::gui
