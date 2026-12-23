// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/scenario/condition_persist.hpp"

#include "oa/sim/victory/apply.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace oa::sim::scenario {
namespace {

// Map kind of the single-player map list, the only one whose saves hold conditions.
constexpr int32_t campaign_map_kind = 1;

constexpr std::array<oa::sim::victory::AccountRow<Condition, Kind>, kind_count> persisted{{
    {Kind::kill_enemy_commander, "VictoryCondition_KillEnemyCommander", nullptr, nullptr},
    {Kind::destroy_all_units, "VictoryCondition_DestroyAllUnits", nullptr, nullptr},
    {Kind::kill_all_mobile_units,
     "VictoryCondition_KillAllMobileUnits",
     "NumUnits",
     &Condition::units_counted},
    {Kind::build_unit_type, "VictoryCondition_BuildUnitType", nullptr, nullptr},
    {Kind::capture_unit_type, "VictoryCondition_CaptureUnitType", nullptr, nullptr},
    {Kind::kill_all_of_type, "VictoryCondition_KillAllOfType", nullptr, nullptr},
    {Kind::kill_unit_type,
     "VictoryCondition_KillUnitType",
     "NumLeftToKill",
     &Condition::kills_left},
    {Kind::move_unit_to_radius, "VictoryCondition_MoveUnitToRadius", nullptr, nullptr},
    {Kind::unit_type_passes_x, "VictoryCondition_UnitTypePassesX", nullptr, nullptr},
    {Kind::unit_type_passes_z, "VictoryCondition_UnitTypePassesZ", nullptr, nullptr},
    {Kind::victory_timer, "VictoryCondition_VictoryTimerRunsOut", nullptr, nullptr},
    {Kind::commander_killed, "DefeatCondition_CommanderKilled", nullptr, nullptr},
    {Kind::all_units_killed, "DefeatCondition_AllUnitsKilled", nullptr, nullptr},
    {Kind::all_units_killed_of_type, "DefeatCondition_AllUnitsKilledOfType", nullptr, nullptr},
    {Kind::unit_type_killed,
     "DefeatCondition_UnitTypeKilled",
     "NumLeftToKill",
     &Condition::kills_left},
    {Kind::death_timer, "DefeatCondition_DeathTimerRunsOut", nullptr, nullptr},
    {Kind::any_unit_passes_x, "DefeatCondition_AnyUnitPassesX", nullptr, nullptr},
    {Kind::any_unit_passes_z, "DefeatCondition_AnyUnitPassesZ", nullptr, nullptr},
}};

/// Tells whether every account sits at its kind's index, which entry() relies on.
///
/// @return true when the table is in Kind order
constexpr bool persisted_in_kind_order() {
    for (std::size_t i = 0; i < persisted.size(); ++i)
        if (static_cast<std::size_t>(persisted[i].kind) != i)
            return false;
    return true;
}

static_assert(persisted_in_kind_order());

/// Returns the savegame entry of a condition kind.
///
/// @param kind condition kind
/// @return its account name and counter, or null for a kind outside the table
const oa::sim::victory::AccountRow<Condition, Kind>* entry(Kind kind) noexcept {
    const auto index = static_cast<std::size_t>(kind);
    return index < persisted.size() ? &persisted[index] : nullptr;
}

} // namespace

const char* condition_record_name(Kind kind) noexcept {
    const auto* p = entry(kind);
    return p ? p->account : nullptr;
}

void save_condition(const Condition& condition, data::persist::Bank* bank) {
    oa::sim::victory::save_condition(
        condition,
        persisted.data(),
        persisted.size(),
        bank,
        [](data::persist::Bank* opened, const char* name) {
            data::persist::bank_open_account(opened, name);
        },
        [](data::persist::Bank* opened, const char* name, int32_t value) {
            data::persist::bank_set_int(opened, name, value);
        }
    );
}

void load_condition(Condition& condition, data::persist::Bank* bank) {
    oa::sim::victory::load_condition(
        condition,
        persisted.data(),
        persisted.size(),
        bank,
        [](data::persist::Bank* opened, const char* name) {
            data::persist::bank_open_account(opened, name);
        },
        [](data::persist::Bank* opened, const char* name, int32_t fallback) {
            return data::persist::bank_get_int(opened, name, fallback);
        }
    );
}

bool save_conditions(Controller& controller, data::persist::Bank* bank, int32_t map_kind) {
    if (map_kind != campaign_map_kind)
        return true;
    return visit_conditions(controller, [bank](Condition& condition) {
        save_condition(condition, bank);
    });
}

bool load_conditions(Controller& controller, data::persist::Bank* bank, int32_t map_kind) {
    if (map_kind != campaign_map_kind)
        return true;
    return visit_conditions(controller, [bank](Condition& condition) {
        load_condition(condition, bank);
    });
}

} // namespace oa::sim::scenario
