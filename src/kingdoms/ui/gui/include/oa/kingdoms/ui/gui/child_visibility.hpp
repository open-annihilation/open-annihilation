// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Showing and hiding a control's children by its enabled byte.
#pragma once

#include "oa/kingdoms/core/ui.h"

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

/// Names in this part of the screen widgets that have no body yet.
[[nodiscard]] std::span<const std::string_view> not_implemented_child_visibility() noexcept;

/// Sets each child's enabled byte to 1.
///
/// Children are the pointers from `children_begin` to `children_end`. The
/// bytes are left unchanged when `children_begin` is 0, when it equals
/// `children_end`, or when clearing the low two bits of the byte distance
/// leaves 0. A child pointer of 0 is skipped. `slots` is the pointer stored
/// at `children_begin`; later pointers follow every four bytes. It is read
/// only when that span is walked. A restored frame uses this so its children
/// are enabled again.
///
/// @param[in,out] window parent whose children become enabled
/// @param slots first child pointer of the span
void gui_show_children(KingdomsWindow& window, KingdomsWindow** slots);

/// Clears each child's enabled byte.
///
/// The span rules are the same as for `gui_show_children`. A minimised frame
/// uses this so its children are no longer enabled.
///
/// @param[in,out] window parent whose children become disabled
/// @param slots first child pointer of the span
void gui_hide_children(KingdomsWindow& window, KingdomsWindow** slots);

} // namespace oa::kingdoms::ui::gui
