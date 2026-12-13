// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// No routine of this unit is named. not_implemented prints the name it is
// given and ends the program.

#include "oa/kingdoms/data/tdf.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::data::tdf {
namespace quickstart {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace quickstart

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::data::tdf
