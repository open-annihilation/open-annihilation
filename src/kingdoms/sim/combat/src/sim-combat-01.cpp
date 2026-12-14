// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A unit's death told to the other players, and the shot this machine creates.
// A call names the routine and ends the program. Nothing here answers as if
// the routine had run.

#include "oa/kingdoms/sim/combat.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::combat {

namespace {

constexpr std::string_view k_not_implemented[] = {
    "net_send_unit_death",
    "net_send_projectile",
    "weapon_damage",
};

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_not_implemented;
}

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::sim::combat
