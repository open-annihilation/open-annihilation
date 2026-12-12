// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Music played in Kingdoms menus and battles. This check links the library.

#include "oa/kingdoms/audio/music.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::audio::music::module_present());
    return oa::test::check_exit_status();
}
