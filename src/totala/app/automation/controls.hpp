// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The controls of the screen shown, as the automation endpoint reports
// them: the built-in screens' and the match's through the automation host
// (automation_host.hpp), the multiplayer screens' from their own panel
// (oa/ui/frontend_multiplayer/screens.hpp). control_report.hpp writes them.
#pragma once

#include "control_report.hpp"

#include "oa/app/automation_host.hpp"
#include "oa/app/check_host.hpp"

#include <vector>

namespace oa::app::automation {

/// Collects the controls of the windows extensions show, then of the screen
/// shown and of the dialog over it, the dialog's first among the screen's.
///
/// @param check the check host, which names the screen
/// @param host the automation host, which lists the controls
/// @param[out] controls replaced by the controls
void collect_controls(
    const oa::app::CheckHost& check,
    const oa::app::AutomationHost& host,
    std::vector<AutomationControl>& controls
);

/// Marks the focused control after the controls have been listed.
///
/// The automation core does not know the runtime. The app sets this once,
/// and collect_controls calls it with the host's context. A null function,
/// which is what is set until then, marks nothing.
using FamilyFocusStamp = void (*)(void* context, std::vector<AutomationControl>& controls);

/// Sets the function collect_controls calls once the controls are listed.
///
/// @param stamp the function; null marks nothing
void set_family_focus_stamp(FamilyFocusStamp stamp) noexcept;

} // namespace oa::app::automation
