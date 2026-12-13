// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/scenario/conditions.hpp"

#include "totala_rules.hpp"

#include <array>

namespace oa::sim::scenario {
namespace {

using UnitEventHandler = void (*)(
    Condition& condition, oa::World& world, const oa::Unit& unit, const ConditionHost& host
);

// The unit events one kind reacts to; null where it ignores the event. No
// kind reacts to a unit's creation.
struct UnitEventHandlers {
    Kind kind{};
    UnitEventHandler destroyed{};
    UnitEventHandler captured{};
};

/// Runs KillEnemyCommander from the handler table.
///
/// @param[in,out] c the condition
/// @param world units, players and types
/// @param unit unit destroyed
/// @param host victory cue
void kill_enemy_commander_handler(
    Condition& c, oa::World& world, const oa::Unit& unit, const ConditionHost& host
) {
    kill_enemy_commander_destroyed(c, world, unit, host);
}

/// Runs KillUnitType from the handler table.
///
/// @param[in,out] c the condition
/// @param world units, players and types
/// @param unit unit destroyed
/// @param host victory cue
void kill_unit_type_handler(
    Condition& c, oa::World& world, const oa::Unit& unit, const ConditionHost& host
) {
    kill_unit_type_destroyed(c, world, unit, host);
}

/// Runs CommanderKilled from the handler table.
///
/// @param[in,out] c the condition
/// @param world units, players and types
/// @param unit unit destroyed
/// @param host unused: the defeat plays no cue
void commander_killed_handler(
    Condition& c, oa::World& world, const oa::Unit& unit, const ConditionHost& host
) {
    (void)host;
    commander_killed_destroyed(c, world, unit);
}

/// Runs UnitTypeKilled from the handler table.
///
/// @param[in,out] c the condition
/// @param world units, players and types
/// @param unit unit destroyed
/// @param host unused: the defeat plays no cue
void unit_type_killed_handler(
    Condition& c, oa::World& world, const oa::Unit& unit, const ConditionHost& host
) {
    (void)host;
    unit_type_killed_destroyed(c, world, unit);
}

/// Runs AllUnitsKilledOfType from the handler table.
///
/// @param[in,out] c the condition
/// @param world units, players and types
/// @param unit unit destroyed
/// @param host unused: the defeat plays no cue
void all_units_killed_of_type_handler(
    Condition& c, oa::World& world, const oa::Unit& unit, const ConditionHost& host
) {
    (void)host;
    all_units_killed_of_type_destroyed(c, world, unit);
}

/// Runs CaptureUnitType from the handler table.
///
/// @param[in,out] c the condition
/// @param world units, players and types
/// @param unit unit captured
/// @param host victory cue
void capture_unit_type_handler(
    Condition& c, oa::World& world, const oa::Unit& unit, const ConditionHost& host
) {
    capture_unit_type_captured(c, world, unit, host);
}

constexpr bool always_qualifies(const oa::Unit&) {
    return true;
}

constexpr std::array<UnitEventHandlers, kind_count> unit_event_handlers{{
    {Kind::kill_enemy_commander, kill_enemy_commander_handler, nullptr},
    {Kind::destroy_all_units, nullptr, nullptr},
    {Kind::kill_all_mobile_units, kill_all_mobile_units_destroyed, nullptr},
    {Kind::build_unit_type, nullptr, nullptr},
    {Kind::capture_unit_type, nullptr, capture_unit_type_handler},
    {Kind::kill_all_of_type, kill_all_of_type_destroyed, nullptr},
    {Kind::kill_unit_type, kill_unit_type_handler, nullptr},
    {Kind::move_unit_to_radius, nullptr, nullptr},
    {Kind::unit_type_passes_x, nullptr, nullptr},
    {Kind::unit_type_passes_z, nullptr, nullptr},
    {Kind::victory_timer, nullptr, nullptr},
    {Kind::commander_killed, commander_killed_handler, nullptr},
    {Kind::all_units_killed, nullptr, nullptr},
    {Kind::all_units_killed_of_type, all_units_killed_of_type_handler, nullptr},
    {Kind::unit_type_killed, unit_type_killed_handler, nullptr},
    {Kind::death_timer, nullptr, nullptr},
    {Kind::any_unit_passes_x, nullptr, nullptr},
    {Kind::any_unit_passes_z, nullptr, nullptr},
}};

/// Tells whether every table entry sits at its kind's index, which handler() relies on.
///
/// @return true when the table is in Kind order
constexpr bool unit_event_handlers_in_kind_order() {
    for (std::size_t i = 0; i < unit_event_handlers.size(); ++i)
        if (static_cast<std::size_t>(unit_event_handlers[i].kind) != i)
            return false;
    return true;
}

static_assert(unit_event_handlers_in_kind_order());

/// Returns a kind's handler for a unit event.
///
/// @param kind condition kind
/// @param event unit event
/// @return the handler, or null when the kind ignores the event or either value
///         lies outside its enumeration
UnitEventHandler handler(Kind kind, Event event) noexcept {
    const auto index = static_cast<std::size_t>(kind);
    if (index >= unit_event_handlers.size())
        return nullptr;
    const UnitEventHandlers& handlers = unit_event_handlers[index];
    switch (event) {
    case Event::unit_destroyed:
        return handlers.destroyed;
    case Event::unit_captured:
        return handlers.captured;
    case Event::unit_created:
        return nullptr;
    }
    return nullptr;
}

} // namespace

bool reacts_to(Kind kind, Event event) noexcept {
    return handler(kind, event) != nullptr;
}

bool dispatch(
    Controller& controller,
    Event event,
    oa::World& world,
    const oa::Unit& unit,
    const ConditionHost& host
) {
    if (event != Event::unit_destroyed && event != Event::unit_captured &&
        event != Event::unit_created)
        return false;
    return visit_conditions(controller, [&](Condition& condition) {
        if (const UnitEventHandler run = handler(condition.kind, event))
            run(condition, world, unit, host);
    });
}

bool cell_on_line(int16_t cell, int32_t line) {
    return oa::sim::victory::cell_on_line(cell, line, TotalaRules::pass_reach);
}

void kill_enemy_commander_destroyed(
    Condition& c, const oa::World& world, const oa::Unit& destroyed, const ConditionHost& host
) {
    oa::sim::victory::kill_enemy_commander<TotalaRules>(c, world, destroyed, host);
}

void kill_all_mobile_units_destroyed(
    Condition& c, oa::World& world, const oa::Unit& destroyed, const ConditionHost& host
) {
    oa::sim::victory::kill_all_mobile<TotalaRules>(c, world, destroyed, host);
}

bool count_mobile_unit(Condition& c, bool unit_has_movement) {
    return oa::sim::victory::count_toward_limit(c, unit_has_movement, TotalaRules::counted_limit);
}

bool build_unit_type_met(Condition& c, oa::World& world, const ConditionHost& host) {
    return oa::sim::victory::build_unit_type<TotalaRules>(c, world, host, always_qualifies);
}

bool finished_unit_of_type(Condition& c, const oa::Unit& unit, const ConditionHost& host) {
    return oa::sim::victory::finished_unit<TotalaRules>(c, unit, host, always_qualifies);
}

void capture_unit_type_captured(
    Condition& c, const oa::World& world, const oa::Unit& captured, const ConditionHost& host
) {
    oa::sim::victory::capture_unit<TotalaRules>(c, world, captured, host);
}

void kill_all_of_type_destroyed(
    Condition& c, oa::World& world, const oa::Unit& destroyed, const ConditionHost& host
) {
    oa::sim::victory::kill_all_of_type<TotalaRules>(c, world, destroyed, host, always_qualifies);
}

bool count_type_match(Condition& c, const oa::Unit& unit) {
    return oa::sim::victory::count_type_match<TotalaRules>(
        c, unit, TotalaRules::counted_limit, always_qualifies
    );
}

void kill_unit_type_destroyed(
    Condition& c, const oa::World& world, const oa::Unit& destroyed, const ConditionHost& host
) {
    oa::sim::victory::kill_unit_type<TotalaRules>(c, world, destroyed, host);
}

void move_unit_to_radius_unit(
    Condition& c, const oa::World& world, const oa::Unit& unit, const ConditionHost& host
) {
    oa::sim::victory::move_unit_inside<TotalaRules>(c, world, unit, host);
}

bool unit_type_passes_x_met(Condition& c, oa::World& world, const ConditionHost& host) {
    return oa::sim::victory::passes_line<TotalaRules>(c, world, host, true, always_qualifies);
}

bool unit_type_passes_x_unit(
    Condition& c, const oa::World& world, const oa::Unit& unit, const ConditionHost& host
) {
    return oa::sim::victory::unit_on_line<TotalaRules>(
        c, world, unit.cell_x, unit, host, always_qualifies
    );
}

bool unit_type_passes_z_met(Condition& c, oa::World& world, const ConditionHost& host) {
    return oa::sim::victory::passes_line<TotalaRules>(c, world, host, false, always_qualifies);
}

bool unit_type_passes_z_unit(
    Condition& c, const oa::World& world, const oa::Unit& unit, const ConditionHost& host
) {
    return oa::sim::victory::unit_on_line<TotalaRules>(
        c, world, unit.cell_z, unit, host, always_qualifies
    );
}

void commander_killed_destroyed(Condition& c, const oa::World& world, const oa::Unit& destroyed) {
    oa::sim::victory::commander_killed<TotalaRules>(c, world, destroyed);
}

void unit_type_killed_destroyed(Condition& c, const oa::World& world, const oa::Unit& destroyed) {
    oa::sim::victory::unit_type_killed<TotalaRules>(c, world, destroyed);
}

void all_units_killed_of_type_destroyed(Condition& c, oa::World& world, const oa::Unit& destroyed) {
    oa::sim::victory::all_of_type_killed<TotalaRules>(c, world, destroyed, always_qualifies);
}

} // namespace oa::sim::scenario
