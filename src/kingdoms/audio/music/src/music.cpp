// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms menu and battle music: the call a missing service ends the program with.

#include "oa/kingdoms/audio/music.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::audio::music {

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::audio::music
