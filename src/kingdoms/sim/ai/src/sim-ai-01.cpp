// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The computer profile. A call names the routine and ends the program.
// Nothing here answers as if the routine had run.

#include "oa/kingdoms/sim/ai.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::ai {
namespace {

constexpr std::string_view k_profile[] = {
    "sim_load_default_ai",
};

} // namespace

namespace profile {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_profile;
}

} // namespace profile

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::sim::ai
