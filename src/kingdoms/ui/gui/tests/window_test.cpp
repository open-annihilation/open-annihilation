// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/gui/window.hpp"

#include "oa/test/check.hpp"

void check_window() {
    OA_CHECK(oa::kingdoms::ui::gui::not_implemented_window().empty());
}
