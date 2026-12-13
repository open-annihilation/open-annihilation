// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This game's records and numbers for the shared victory checks and the
// shared condition binder. Not a public header.
#pragma once

#include "oa/sim/scenario/conditions.hpp"
#include "oa/sim/victory/apply.hpp"
#include "oa/sim/victory/bind.hpp"

#include "oa/core/player_setup.h"
#include "oa/data/defs/unit_records.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/sim/simulation_state.hpp"

namespace oa::sim::scenario {

struct TotalaRules {
    static constexpr int32_t counted_limit = 1;
    static constexpr int32_t pass_reach = 2;
    static constexpr oa::sim::victory::LineMeasure line_measure =
        oa::sim::victory::LineMeasure::wrapping;
    static constexpr bool nan_counts_finished = true;
    static constexpr uint8_t enemy_player = 1;
    static constexpr uint8_t local_player = 0;

    /// The unit's owner index.
    static uint8_t owner(const oa::Unit& unit) { return unit.owner_index; }

    /// The unit's type index.
    static uint16_t type_index(const oa::Unit& unit) { return unit.type_index; }

    /// The unit's remaining build fraction.
    static float build_remaining(const oa::Unit& unit) { return unit.build_remaining; }

    /// The unit's cell column.
    static int16_t cell_x(const oa::Unit& unit) { return unit.cell_x; }

    /// The unit's cell row.
    static int16_t cell_z(const oa::Unit& unit) { return unit.cell_z; }

    /// The unit definition's name, or null when the unit has no definition.
    static const char* def_name(const oa::World& world, const oa::Unit& unit) {
        const oa::UnitDef* def = oa::world_unit_def_of(&world, &unit);
        return def != nullptr ? def->unit_name : nullptr;
    }

    /// Whether the unit's definition name matches, ignoring ASCII case.
    static bool named(const oa::World& world, const oa::Unit& unit, const char* name) {
        const char* type = def_name(world, unit);
        return type != nullptr && formats::tdf::compare_nocase(name, type) == 0;
    }

    /// Whether the unit is its owner's side commander.
    static bool side_commander(const oa::World& world, const oa::Unit& unit) {
        const oa::Player* owner = oa::world_player_ref(&world, unit.owner);
        const oa::PlayerSetupInfo* info =
            owner != nullptr ? oa::world_player_info(&world, owner) : nullptr;
        const oa::Side* side = info != nullptr ? oa::world_side(&world, info->side) : nullptr;
        if (info == nullptr || side == nullptr)
            return false;
        return named(world, unit, side->commander);
    }

    /// Whether the unit can move, as the match's movement query says.
    static bool mobile(const ConditionHost& host, const oa::Unit& unit) {
        return host.has_movement != nullptr && host.has_movement(host.context, unit);
    }

    /// Whether the player can select the unit.
    static bool selectable(const oa::World& world, const oa::Unit& unit) {
        return sim::simulation_state::unit_selectable(world, unit);
    }

    /// The type index of a unit name in the loaded definitions.
    static auto lookup_type(const oa::World& world, const char* name) {
        return oa::data::defs::unit_defs_type_id(world.unit_defs, world.unit_def_count, name);
    }

    /// Clears the counted units and stores the type index of the condition's name.
    static void resolve_type(Condition& condition, const oa::World& world) {
        condition.units_counted = 0;
        condition.type_index = lookup_type(world, condition.type_name);
    }

    /// Visits one player's units.
    template <typename Matcher>
    static void scan(oa::World& world, uint8_t player, Matcher&& matcher) {
        scan_player_units(world, player, static_cast<Matcher&&>(matcher));
    }
};

struct TotalaBind {
    using Kind = oa::sim::scenario::Kind;
    using Group = oa::sim::scenario::Group;
    using Condition = oa::sim::scenario::Condition;
    static constexpr Group victory = Group::victory;
    static constexpr Group defeat = Group::defeat;
    static constexpr Kind empty_victory = Kind::destroy_all_units;
    static constexpr Kind empty_defeat = Kind::all_units_killed;
    static constexpr Kind build_unit_type = Kind::build_unit_type;
    static constexpr Kind kill_all_of_type = Kind::kill_all_of_type;
    static constexpr Kind all_units_killed_of_type = Kind::all_units_killed_of_type;
    static constexpr Kind capture_unit_type = Kind::capture_unit_type;
    static constexpr Kind kill_unit_type = Kind::kill_unit_type;
    static constexpr Kind unit_type_killed = Kind::unit_type_killed;
    static constexpr Kind move_unit_to_radius = Kind::move_unit_to_radius;
    static constexpr Kind unit_type_passes_x = Kind::unit_type_passes_x;
    static constexpr Kind unit_type_passes_z = Kind::unit_type_passes_z;
    static constexpr Kind victory_timer = Kind::victory_timer;
    static constexpr Kind death_timer = Kind::death_timer;
    static constexpr Kind any_unit_passes_x = Kind::any_unit_passes_x;
    static constexpr Kind any_unit_passes_z = Kind::any_unit_passes_z;
    static constexpr uint32_t ticks_per_second = 30;
    static constexpr unsigned line_shift = 4;
    static constexpr unsigned position_shift = 0;
    static constexpr unsigned radius_shift = 16;
    static constexpr int32_t unplaced_height = unplaced_point_height;
    static constexpr bool letters_only = true;
    static constexpr bool stop_on_bad_text = true;
    static constexpr bool fill_empty_groups = true;
    static constexpr std::size_t name_capacity = type_name_capacity;
};

} // namespace oa::sim::scenario
