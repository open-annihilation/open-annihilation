// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The seat step, the profile reader, and the squad block.
// None of these routines has a body yet.

#include "oa/kingdoms/sim/ai.hpp"

namespace oa::kingdoms::sim::ai {
namespace {

constexpr std::string_view k_knowledge[] = {
    "sim_step_ai_seat",
    "sim_clear_flagged_squads",
    "sim_def_side_count",
    "sim_def_side_limit",
    "sim_refresh_ai_counts",
    "sim_command_create_squad",
    "sim_command_select_squad",
    "sim_command_add_squad",
    "sim_load_ai_names",
    "sim_number_ai_seats",
    "sim_init_ai_reader",
    "sim_read_ai_token",
    "sim_read_ai_int",
    "sim_report_ai_parse_error",
    "sim_alloc_squads",
};

} // namespace

namespace knowledge {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_knowledge;
}

} // namespace knowledge
} // namespace oa::kingdoms::sim::ai
