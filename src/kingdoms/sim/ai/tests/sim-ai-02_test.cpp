// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named knowledge routines have no body yet.

#include "oa/kingdoms/sim/ai.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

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

void check_knowledge() {
    const auto names = oa::kingdoms::sim::ai::knowledge::not_implemented_routines();
    OA_CHECK(names.size() == sizeof k_knowledge / sizeof k_knowledge[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_knowledge / sizeof k_knowledge[0];
         ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_knowledge[i]);
    }
}
