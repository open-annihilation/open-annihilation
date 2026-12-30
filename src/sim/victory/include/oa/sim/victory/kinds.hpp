// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The condition kinds a mission header can name, with their keys and their
// savegame accounts. Both games have the same ones.
#pragma once

#include "oa/sim/victory/apply.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace oa::sim::victory {

/// Each mission key selects one test for victory or defeat.
enum class Kind : uint32_t {
    kill_enemy_commander,
    destroy_all_units,
    kill_all_mobile_units,
    build_unit_type,
    capture_unit_type,
    kill_all_of_type,
    kill_unit_type,
    move_unit_to_radius,
    unit_type_passes_x,
    unit_type_passes_z,
    victory_timer,
    commander_killed,
    all_units_killed,
    all_units_killed_of_type,
    unit_type_killed,
    death_timer,
    any_unit_passes_x,
    any_unit_passes_z
};

/// One per Kind; the kind tables are indexed by Kind.
inline constexpr std::size_t kind_count = 18;
static_assert(kind_count == static_cast<std::size_t>(Kind::any_unit_passes_z) + 1);

/// What a met condition brings.
enum class Group { victory, defeat };

/// A condition kind with its names.
struct Descriptor {
    Kind kind{};
    Group group{};
    std::string_view key{}; ///< the GlobalHeader key that registers the kind; ends in a NUL
    const char* account{};  ///< the savegame account of the kind

    /// Names a kind. The group and the key are parts of the account's name.
    ///
    /// @param named the kind
    /// @param full `VictoryCondition_` or `DefeatCondition_`, then the key
    constexpr Descriptor(Kind named, std::string_view full)
        : kind{named}, group{full.front() == 'V' ? Group::victory : Group::defeat},
          key{full.substr(full.find('_') + 1)}, account{full.data()} {}
};

/// Every kind, in Kind order.
inline constexpr std::array<Descriptor, kind_count> descriptors{{
    {Kind::kill_enemy_commander, "VictoryCondition_KillEnemyCommander"},
    {Kind::destroy_all_units, "VictoryCondition_DestroyAllUnits"},
    {Kind::kill_all_mobile_units, "VictoryCondition_KillAllMobileUnits"},
    {Kind::build_unit_type, "VictoryCondition_BuildUnitType"},
    {Kind::capture_unit_type, "VictoryCondition_CaptureUnitType"},
    {Kind::kill_all_of_type, "VictoryCondition_KillAllOfType"},
    {Kind::kill_unit_type, "VictoryCondition_KillUnitType"},
    {Kind::move_unit_to_radius, "VictoryCondition_MoveUnitToRadius"},
    {Kind::unit_type_passes_x, "VictoryCondition_UnitTypePassesX"},
    {Kind::unit_type_passes_z, "VictoryCondition_UnitTypePassesZ"},
    {Kind::victory_timer, "VictoryCondition_VictoryTimerRunsOut"},
    {Kind::commander_killed, "DefeatCondition_CommanderKilled"},
    {Kind::all_units_killed, "DefeatCondition_AllUnitsKilled"},
    {Kind::all_units_killed_of_type, "DefeatCondition_AllUnitsKilledOfType"},
    {Kind::unit_type_killed, "DefeatCondition_UnitTypeKilled"},
    {Kind::death_timer, "DefeatCondition_DeathTimerRunsOut"},
    {Kind::any_unit_passes_x, "DefeatCondition_AnyUnitPassesX"},
    {Kind::any_unit_passes_z, "DefeatCondition_AnyUnitPassesZ"},
}};

/// Makes the account table of a game's condition record, in Kind order.
///
/// The two kinds that wait for a number of deaths save what is left of it. A
/// game that saves more adds it to its copy.
///
/// @tparam Condition the condition record
/// @return one row for each kind
template <typename Condition>
[[nodiscard]] constexpr std::array<AccountRow<Condition, Kind>, kind_count> account_rows() {
    std::array<AccountRow<Condition, Kind>, kind_count> rows{};
    for (std::size_t i = 0; i < kind_count; ++i) {
        const Kind kind = descriptors[i].kind;
        rows[i].kind = kind;
        rows[i].account = descriptors[i].account;
        if (kind == Kind::kill_unit_type || kind == Kind::unit_type_killed) {
            rows[i].counter_name = "NumLeftToKill";
            rows[i].counter = &Condition::kills_left;
        }
    }
    return rows;
}

/// Tells whether every descriptor sits at its kind's index, which the tables rely on.
///
/// @return true when the table is in Kind order
constexpr bool descriptors_in_kind_order() {
    for (std::size_t i = 0; i < kind_count; ++i)
        if (static_cast<std::size_t>(descriptors[i].kind) != i)
            return false;
    return true;
}

static_assert(descriptors_in_kind_order());

} // namespace oa::sim::victory
