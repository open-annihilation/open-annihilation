// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Squad records for every seat. None of these routines has a body yet.

#include "oa/kingdoms/sim/ai.hpp"

namespace oa::kingdoms::sim::ai {
namespace {

constexpr std::string_view k_squads[] = {
    "sim_init_squad_record",
    "sim_free_squads",
    "sim_assign_unit_squad",
    "sim_set_squad_dword",
    "sim_squad_dword",
    "sim_squad_field",
    "sim_set_squad_mark",
};

} // namespace

namespace squads {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_squads;
}

} // namespace squads
} // namespace oa::kingdoms::sim::ai
