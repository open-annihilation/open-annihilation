// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a unit of this game hands a graphics pack's shader, read from its
// record and never written back.
#pragma once

#include "oa/core/unit.h"
#include "oa/present/shader_packs/unit_shading.hpp"

namespace oa::app {

/// Reads what a unit's shader is handed from the unit's record.
///
/// @param unit the unit as it is drawn
/// @return its state for UnitShading
[[nodiscard]] inline present::shader_packs::UnitState pack_unit_state(const Unit& unit) noexcept {
    present::shader_packs::UnitState state;
    state.type_index = unit.type_index;
    state.health = unit.health;
    state.build_remaining = unit.build_remaining;
    state.damage_countdown = unit.damage_countdown;
    state.kills = unit.veteran_level;
    const uint8_t state_flags = unit.state_flags;
    state.cloaked = (state_flags & OA_UNIT_STATE_CLOAKED) != 0;
    return state;
}

/// Whether the bound unit shaders draw a unit, for the planners that keep
/// such a unit on its full path as they keep a cloaked one.
///
/// @param unit the unit
/// @return true when a ready shader draws it
[[nodiscard]] inline bool drawn_by_pack_shader(const Unit& unit) noexcept {
    return present::shader_packs::drawn_by_pack_shader(pack_unit_state(unit));
}

} // namespace oa::app
