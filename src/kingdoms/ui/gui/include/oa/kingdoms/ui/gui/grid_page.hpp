// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GridBox, DockBar, PageControl, and others. These routines have no body yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_grid_page() noexcept;

} // namespace oa::kingdoms::ui::gui
