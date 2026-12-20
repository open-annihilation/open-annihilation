// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The dialogs a screen's controls belong to (controls.hpp). It reads the
// controls alone, so the OA layer uses it without the rest of the automation.
#include "controls.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace oa::app::automation {

std::vector<std::string> dialog_names(const std::vector<AutomationControl>& controls) {
    std::vector<std::string> dialogs;
    for (const AutomationControl& control : controls)
        if (!control.dialog.empty() &&
            std::find(dialogs.begin(), dialogs.end(), control.dialog) == dialogs.end())
            dialogs.push_back(control.dialog);
    return dialogs;
}

} // namespace oa::app::automation
