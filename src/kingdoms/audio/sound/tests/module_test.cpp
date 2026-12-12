// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sound effects and speech in Kingdoms. This check links the library.

#include "oa/kingdoms/audio/sound.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::audio::sound::module_present());
    return oa::test::check_exit_status();
}
