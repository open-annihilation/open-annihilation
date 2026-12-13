// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The seat step, the profile reader, and the squad block.
// None of these routines has a body yet, and none has a signature yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::ai::knowledge {

/// Names of this group that have no body yet.
///
/// sim_step_ai_seat steps one computer seat.
/// sim_clear_flagged_squads clears the squad on each flagged unit.
/// sim_def_side_count returns one definition's finished count.
/// sim_def_side_limit returns one definition's limit.
/// sim_refresh_ai_counts rebuilds those counts on a timer.
/// sim_command_create_squad creates one squad for the local human seat.
/// sim_command_select_squad retrieves one squad for the local human seat.
/// sim_command_add_squad adds one squad to the local human seat's selection.
/// sim_load_ai_names loads and shuffles the computer names.
/// sim_number_ai_seats writes a name on each computer seat.
/// sim_init_ai_reader prepares the profile text.
/// sim_read_ai_token reads the next profile token.
/// sim_read_ai_int reads one integer from the profile.
/// sim_report_ai_parse_error records a profile error.
/// sim_alloc_squads allocates the hundred squad records for one seat.
///
/// @return those names, in this order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::ai::knowledge
