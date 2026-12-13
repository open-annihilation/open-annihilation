// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This unit declares no routine.

#include "oa/kingdoms/audio/sound.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::audio::sound::not_implemented_order_steps().empty());
    return oa::test::check_exit_status();
}
