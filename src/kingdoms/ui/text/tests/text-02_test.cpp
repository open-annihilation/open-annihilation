// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The build menu, animated controls, the cursor restore, and the online
// login are other screens. This unit declares no routine.

#include "oa/kingdoms/ui/text.hpp"

#include "oa/test/check.hpp"

void check_screens() {
    OA_CHECK(oa::kingdoms::ui::text::screens::not_implemented_routines().empty());
}
