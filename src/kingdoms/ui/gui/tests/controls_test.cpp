// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The controls list is empty once the check box state query is available.

#include "oa/kingdoms/ui/gui/controls.hpp"

#include "oa/test/check.hpp"

void check_controls() {
    OA_CHECK(oa::kingdoms::ui::gui::not_implemented_controls().empty());
}
