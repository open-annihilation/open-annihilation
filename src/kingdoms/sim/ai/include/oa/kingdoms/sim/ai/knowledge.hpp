// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Per-definition weights, build priority, the profile reader, the search
// object, and the squad block. None of these routines has a body yet, and
// none has a signature yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::ai::knowledge {

/// Names of this group that have no body yet.
///
/// sim_pump_ai_callbacks counts down a timer and calls each due slot.
/// sim_step_ai_seat steps one computer seat.
/// sim_clear_flagged_squads clears the squad on each flagged unit.
/// sim_score_weapon_defs scores a definition from its three weapons.
/// sim_bump_weapon_score adds one to that score and clamps it.
/// sim_write_build_priority writes each definition's build priority.
/// sim_store_def_byte stores a clamped weight byte.
/// sim_store_def_limit stores a per-definition limit.
/// sim_def_side_count returns one definition's finished count.
/// sim_def_side_limit returns one definition's limit.
/// sim_apply_weight_text runs each definition's weight text.
/// sim_apply_second_weight_text runs that text against the other lock.
/// sim_bucket_live_units sorts live units and records their centre.
/// sim_count_live_by_def counts live units by definition.
/// sim_refresh_ai_counts rebuilds those counts on a timer.
/// sim_push_ground_unit appends one ground unit.
/// sim_command_ai_scale sets the search scale from a console token.
/// sim_command_create_squad creates one squad from a console token.
/// sim_command_select_squad selects one squad.
/// sim_command_add_squad adds one squad to the selection.
/// sim_load_ai_names loads and shuffles the computer names.
/// sim_number_ai_seats numbers each computer seat.
/// sim_init_ai_reader prepares the profile text.
/// sim_read_ai_token reads the next profile token.
/// sim_read_ai_int reads one integer from the profile.
/// sim_report_ai_parse_error records a profile error.
/// sim_zero_search_block clears the ten search counts.
/// sim_reset_path_navigator releases the search object.
/// sim_alloc_ai_search allocates the search object.
/// sim_free_ai_search frees the search object.
/// sim_alloc_squads allocates the hundred squad records.
///
/// @return those names, in this order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::ai::knowledge
