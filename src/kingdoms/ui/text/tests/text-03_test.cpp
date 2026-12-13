// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Text startup and the calls that forward to the font handler are not
// named yet. This unit declares no routine.

#include "oa/kingdoms/ui/text.hpp"

#include "oa/test/check.hpp"

void check_startup() {
    OA_CHECK(oa::kingdoms::ui::text::startup::not_implemented_routines().empty());
}
