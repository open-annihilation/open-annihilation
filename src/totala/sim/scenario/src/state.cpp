// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/scenario/state.hpp"

#include "totala_rules.hpp"

#include <cstdint>

namespace oa::sim::scenario {
namespace {

static_assert(
    static_cast<uint8_t>(DefinitionError::none) ==
    static_cast<uint8_t>(oa::sim::victory::BindError::none)
);
static_assert(
    static_cast<uint8_t>(DefinitionError::type_name_too_long) ==
    static_cast<uint8_t>(oa::sim::victory::BindError::type_name_too_long)
);
static_assert(
    static_cast<uint8_t>(DefinitionError::group_full) ==
    static_cast<uint8_t>(oa::sim::victory::BindError::group_full)
);
static_assert(
    static_cast<uint8_t>(DefinitionError::missing_unit_type) ==
    static_cast<uint8_t>(oa::sim::victory::BindError::missing_unit_type)
);
static_assert(
    static_cast<uint8_t>(DefinitionError::missing_comma) ==
    static_cast<uint8_t>(oa::sim::victory::BindError::missing_comma)
);
static_assert(
    static_cast<uint8_t>(DefinitionError::missing_integer) ==
    static_cast<uint8_t>(oa::sim::victory::BindError::missing_integer)
);
static_assert(
    static_cast<uint8_t>(DefinitionError::integer_out_of_range) ==
    static_cast<uint8_t>(oa::sim::victory::BindError::integer_out_of_range)
);
static_assert(
    static_cast<uint8_t>(DefinitionError::embedded_nul) ==
    static_cast<uint8_t>(oa::sim::victory::BindError::embedded_nul)
);

constexpr std::array<Descriptor, kind_count> descriptions{{
    {Kind::kill_enemy_commander, Group::victory, "KillEnemyCommander"},
    {Kind::destroy_all_units, Group::victory, "DestroyAllUnits"},
    {Kind::kill_all_mobile_units, Group::victory, "KillAllMobileUnits"},
    {Kind::build_unit_type, Group::victory, "BuildUnitType"},
    {Kind::capture_unit_type, Group::victory, "CaptureUnitType"},
    {Kind::kill_all_of_type, Group::victory, "KillAllOfType"},
    {Kind::kill_unit_type, Group::victory, "KillUnitType"},
    {Kind::move_unit_to_radius, Group::victory, "MoveUnitToRadius"},
    {Kind::unit_type_passes_x, Group::victory, "UnitTypePassesX"},
    {Kind::unit_type_passes_z, Group::victory, "UnitTypePassesZ"},
    {Kind::victory_timer, Group::victory, "VictoryTimerRunsOut"},
    {Kind::commander_killed, Group::defeat, "CommanderKilled"},
    {Kind::all_units_killed, Group::defeat, "AllUnitsKilled"},
    {Kind::all_units_killed_of_type, Group::defeat, "AllUnitsKilledOfType"},
    {Kind::unit_type_killed, Group::defeat, "UnitTypeKilled"},
    {Kind::death_timer, Group::defeat, "DeathTimerRunsOut"},
    {Kind::any_unit_passes_x, Group::defeat, "AnyUnitPassesX"},
    {Kind::any_unit_passes_z, Group::defeat, "AnyUnitPassesZ"},
}};

/// Tells whether every descriptor sits at its kind's index, which descriptor() relies on.
///
/// @return true when the table is in Kind order
constexpr bool descriptions_in_kind_order() {
    for (std::size_t i = 0; i < descriptions.size(); ++i)
        if (static_cast<std::size_t>(descriptions[i].kind) != i)
            return false;
    return true;
}

static_assert(descriptions_in_kind_order());

} // namespace

const char* definition_error_text(DefinitionError error) noexcept {
    switch (error) {
    case DefinitionError::none:
        return "no error";
    case DefinitionError::type_name_too_long:
        return "scenario unit type exceeds the 32-byte name field";
    case DefinitionError::group_full:
        return "scenario handler array capacity exceeded";
    case DefinitionError::missing_unit_type:
        return "scenario condition requires alphabetic unit type";
    case DefinitionError::missing_comma:
        return "scenario condition missing comma";
    case DefinitionError::missing_integer:
        return "scenario condition missing integer";
    case DefinitionError::integer_out_of_range:
        return "scenario integer outside signed 32-bit range";
    case DefinitionError::embedded_nul:
        return "embedded NUL in scenario definition";
    }
    return "unknown scenario definition error";
}

const Descriptor* descriptor(Kind kind) noexcept {
    const auto i = static_cast<std::size_t>(kind);
    return i < descriptions.size() ? &descriptions[i] : nullptr;
}

std::optional<Condition> build_unit_type_condition(std::string_view type) {
    return oa::sim::victory::named_type_condition<TotalaBind>(Kind::build_unit_type, type);
}

std::optional<Condition>
move_unit_to_radius_condition(std::string_view type, int32_t x, int32_t z, int32_t radius) {
    return oa::sim::victory::move_to_radius_condition<TotalaBind>(type, x, z, radius);
}

std::optional<Condition>
unit_type_passes_condition(Kind kind, std::string_view type, int32_t line) {
    return oa::sim::victory::pass_line_condition<TotalaBind>(kind, type, line);
}

std::optional<Condition> kill_all_of_type_condition(std::string_view type) {
    return oa::sim::victory::named_type_condition<TotalaBind>(Kind::kill_all_of_type, type);
}

std::optional<Condition> all_units_killed_of_type_condition(std::string_view type) {
    return oa::sim::victory::named_type_condition<TotalaBind>(Kind::all_units_killed_of_type, type);
}

void construct(Controller& c) {
    c = Controller{};
}

void destroy(Controller& c) {
    for (auto& condition : c.victory)
        condition.reset();
    for (auto& condition : c.defeat)
        condition.reset();
    c.victory_count = 0;
    c.defeat_count = 0;
    c.registration_complete = false;
}

void disable(Controller& c) {
    c.enabled = 0;
}

DefinitionError register_conditions(Controller& c, DefinitionHost& h) {
    struct Host {
        DefinitionHost& inner;

        int32_t integer(std::string_view key, int32_t fallback) {
            return inner.integer(key, fallback);
        }

        auto text(std::string_view key) { return inner.text(key); }
    } host{h};

    return static_cast<DefinitionError>(oa::sim::victory::register_conditions<TotalaBind>(
        c, host, descriptions.data(), descriptions.size(), true, true
    ));
}

bool condition_count_valid(int32_t count) noexcept {
    return count >= 0 && count <= static_cast<int32_t>(handler_capacity);
}

void notify_unit_created(Controller& c, UnitHandle) {
    (void)visit_conditions(c, [](Condition&) {});
}
} // namespace oa::sim::scenario
