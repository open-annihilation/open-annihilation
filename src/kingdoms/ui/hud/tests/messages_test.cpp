// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The message list and the death line.

#include "oa/kingdoms/ui/hud/messages.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <string_view>

int main() {
    OA_CHECK(oa::kingdoms::ui::hud::not_implemented_messages().empty());
    return oa::test::check_exit_status();
}
