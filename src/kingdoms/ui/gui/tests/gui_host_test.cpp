// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms_UI. The activity label and the shutdown have bodies.

#include "oa/kingdoms/ui/gui/gui_host.hpp"

#include "oa/test/check.hpp"

void check_gui_host() {
    OA_CHECK(oa::kingdoms::ui::gui::not_implemented_gui_host().empty());
}
