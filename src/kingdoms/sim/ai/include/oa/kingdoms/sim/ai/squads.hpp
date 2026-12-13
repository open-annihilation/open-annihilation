// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Squad records for every seat: construction, release, assignment, and the
// stored dwords. Human commands, unit state and orders use the same table.
// None of these routines has a body yet, and none has a signature yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::ai::squads {

/// Names of this group that have no body yet.
///
/// sim_init_squad_record prepares one squad record.
/// sim_free_squads frees the squad block.
/// sim_assign_unit_squad moves a unit into a squad.
/// sim_set_squad_dword writes one of eight stored dwords.
/// sim_squad_dword reads one of those dwords.
/// sim_squad_field reads the squad's stored field.
/// sim_set_squad_mark stores a squad value and notes when it changes.
///
/// @return those names, in this order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::ai::squads
