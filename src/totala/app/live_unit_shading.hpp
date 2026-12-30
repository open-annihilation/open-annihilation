// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The unit shaders Full 3D draws with, from the installed graphics packs and
// the match's unit types.
#pragma once

#include "oa/core/world.h"
#include "oa/data/defs/categories.hpp"
#include "oa/data/match_rules.hpp"
#include "oa/present/materials.hpp"
#include "oa/present/shader_packs/unit_shading.hpp"

namespace oa::app {

/// Binds the unit shaders of the installed packs for the frame Full 3D is
/// about to build, with what the match's unit types say: each type's side,
/// name and maximum health, the categories each shader's OA_TAG names, and
/// the match's veterancy rule. The set is made again when the packs or the
/// unit types change; a shader keeps its state while neither does, so it is
/// compiled once. With no lookup, or no shader installed, it binds none.
///
/// @param lookup the installed packs the live picture bound; null for none
/// @param world the match's world, whose unit types it reads
/// @param categories the match's category registry
/// @param rules the match's rules, for the veterancy level
/// @return the bound set, or null
present::shader_packs::UnitShading* bind_live_unit_shading(
    const present::materials::Lookup* lookup,
    const World& world,
    const data::defs::CategoryRegistry& categories,
    const data::match_rules::MatchRulesView& rules
);

/// As above, over the unit types a game describes itself, for one whose
/// units carry their own veteran level.
///
/// @param lookup the installed packs the live picture bound; null for none
/// @param types the match's unit types
/// @return the bound set, or null
present::shader_packs::UnitShading* bind_live_unit_shading(
    const present::materials::Lookup* lookup, const present::shader_packs::TypeSource& types
);

/// Binds no unit shaders: Software and Hardware 2D draw none.
void unbind_live_unit_shading() noexcept;

} // namespace oa::app
