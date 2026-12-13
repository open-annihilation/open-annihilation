// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms menu and battle music. This unit declares no routine. A call
// names the routine and ends the program.

#include "oa/kingdoms/audio/music.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::audio::music {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::audio::music
