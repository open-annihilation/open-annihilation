// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named knowledge routines have no body yet.

#include "oa/kingdoms/sim/ai.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <string_view>

namespace {

constexpr std::string_view k_knowledge[] = {
    "sim_pump_ai_callbacks",    "sim_step_ai_seat",          "sim_clear_flagged_squads",
    "sim_score_weapon_defs",    "sim_bump_weapon_score",     "sim_write_build_priority",
    "sim_store_def_byte",       "sim_store_def_limit",       "sim_def_side_count",
    "sim_def_side_limit",       "sim_apply_weight_text",     "sim_apply_second_weight_text",
    "sim_bucket_live_units",    "sim_count_live_by_def",     "sim_refresh_ai_counts",
    "sim_push_ground_unit",     "sim_command_ai_scale",      "sim_command_create_squad",
    "sim_command_select_squad", "sim_command_add_squad",     "sim_load_ai_names",
    "sim_number_ai_seats",      "sim_init_ai_reader",        "sim_read_ai_token",
    "sim_read_ai_int",          "sim_report_ai_parse_error", "sim_zero_search_block",
    "sim_reset_path_navigator", "sim_alloc_ai_search",       "sim_free_ai_search",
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
