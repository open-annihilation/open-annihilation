// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The saved-game bank. Nothing here is declared. A call names the routine
// and ends the program.

#include "oa/kingdoms/data/persist.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::data::persist {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::data::persist
