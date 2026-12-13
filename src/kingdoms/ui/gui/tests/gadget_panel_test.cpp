// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Gadget and panel drawing call the shared paint. This part's list is empty.

#include "oa/kingdoms/ui/gui/gadget_panel.hpp"

#include "oa/test/check.hpp"

void check_gadget_panel() {
    OA_CHECK(oa::kingdoms::ui::gui::not_implemented_gadget_panel().empty());
}
