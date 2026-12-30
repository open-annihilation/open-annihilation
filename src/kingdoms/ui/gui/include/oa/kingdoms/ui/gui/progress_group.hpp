// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Progress bars and group boxes.
#pragma once

#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/gui/toolkit_store.hpp"

#include <cstdint>

namespace oa::kingdoms::ui::gui {

class ToolkitAccess;
struct ToolkitHooks;
struct WindowNotify;

/// Operations a progress bar asks for while it is built.
/// An operation that is missing ends the program and names the call.
struct ProgressGroupServices {
    void* context{};

    /// Builds the gadget under the progress bar. Required first while constructing.
    /// Returns the same progress bar and writes none of its bytes.
    KingdomsProgress& (*gadget_construct)(void*, KingdomsProgress&){};
    /// Resolves ancestors and owns the state rows.
    ToolkitStore store{};
};

/// Progress::construct. Builds a progress bar: value 0, the stored block 1,
/// range 100, direction clear, four states, state 1, and not hittable.
/// The call-table slot is left as the caller filled it.
///
/// @param self progress bar to build
/// @param services gadget construction and record storage
/// @param hooks services for state handles
/// @return `self`
KingdomsProgress& progress_construct(
    KingdomsProgress& self, const ProgressGroupServices& services, const ToolkitHooks& hooks
);

/// Changes the amount shown by a bar only within its current range.
///
/// @param[in,out] self bar whose range is already set
/// @param amount requested value, from zero through the upper limit
void progress_set_value(KingdomsProgress& self, int32_t amount) noexcept;

/// Progress::class_name_is. True for the exact class name.
[[nodiscard]] bool progress_class_name_is(const char* name) noexcept;

/// GroupBox::forward_message. Sends a child event to the parent when both exist.
///
/// @param box group box receiving the event
/// @param note event to forward unchanged, or null
/// @param access the screen's records and notification handler
void group_box_forward_message(
    KingdomsGroupBox& box, const WindowNotify* note, const ToolkitAccess& access
);

} // namespace oa::kingdoms::ui::gui
