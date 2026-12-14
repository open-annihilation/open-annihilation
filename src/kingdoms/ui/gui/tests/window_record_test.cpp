// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window records. The routines in this part now have bodies.

#include "oa/kingdoms/ui/gui/window_record.hpp"

#include "oa/test/check.hpp"

void check_window_record() {
    const auto names = oa::kingdoms::ui::gui::not_implemented_window_record();
    OA_CHECK(names.empty());
}
