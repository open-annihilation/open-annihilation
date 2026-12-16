// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Victory and defeat checks both games share. The caller supplies the condition
// record, the players, the count that means "done", and how a unit qualifies.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace oa::sim::victory {

/// Tests both victory and defeat timers using the unsigned mission clock.
/// @param deadline first tick that meets the condition
/// @param tick current simulation tick
/// @return true from the deadline onward, including a zero deadline
[[nodiscard]] constexpr bool timer_elapsed(uint32_t deadline, uint32_t tick) noexcept {
    return tick >= deadline;
}

/// One condition kind's savegame account.
///
/// @tparam Condition the condition record
/// @tparam Kind the condition kind
template <typename Condition, typename Kind>
struct AccountRow {
    Kind kind{};
    const char* account{};          ///< account opened for this kind
    const char* counter_name{};     ///< null when the kind saves no counter
    int32_t Condition::* counter{}; ///< the field counter_name saves
};

/// Marks a condition met and plays the victory cue the first time.
///
/// @param[in,out] condition satisfied, then celebrated, are set
/// @param host context and victory_cue; a null cue still marks the condition celebrated
template <typename Condition, typename Host>
void celebrate(Condition& condition, const Host& host) {
    condition.satisfied = 1;
    if (condition.celebrated != 0)
        return;
    if (host.victory_cue != nullptr)
        host.victory_cue(host.context);
    condition.celebrated = 1;
}

/// Tells whether a cell is within reach of a line.
///
/// @param cell cell column or row
/// @param line the condition's line
/// @param reach cells either side that still count
/// @return true when the cell counts as on the line
/// @quirk A difference whose negation overflows stays negative and counts as on the line.
[[nodiscard]] inline bool cell_on_line(int16_t cell, int32_t line, int32_t reach) {
    auto distance = static_cast<int32_t>(
        static_cast<uint32_t>(static_cast<int32_t>(cell)) - static_cast<uint32_t>(line)
    );
    if (distance < 0)
        distance = static_cast<int32_t>(0u - static_cast<uint32_t>(distance));
    return distance <= reach;
}

/// Counts one qualifying unit and tells the walk whether to go on.
///
/// @param[in,out] condition units_counted goes up by one for a qualifying unit
/// @param qualifies whether this unit counts
/// @param limit the walk stops once the count passes this
/// @return true while the count is still within the limit
template <typename Condition>
[[nodiscard]] bool count_toward_limit(Condition& condition, bool qualifies, int32_t limit) {
    if (qualifies)
        ++condition.units_counted;
    return condition.units_counted <= limit;
}

/// Runs the "every mobile unit" check on a destroyed unit.
///
/// A qualifying unit of the enemy player meets the condition when the walk's
/// count of such units, itself included, is within the limit.
///
/// @param[in,out] condition the condition
/// @param[in,out] world units the walk reads
/// @param destroyed unit destroyed
/// @param host victory cue and the movement query
template <typename Rules, typename Condition, typename World, typename Unit, typename Host>
void kill_all_mobile(Condition& condition, World& world, const Unit& destroyed, const Host& host) {
    if (Rules::owner(destroyed) != Rules::enemy_player || !Rules::mobile(host, destroyed))
        return;
    condition.units_counted = 0;
    Rules::scan(world, Rules::enemy_player, [&](const auto& unit) {
        return count_toward_limit(condition, Rules::mobile(host, unit), Rules::counted_limit);
    });
    if (condition.units_counted <= Rules::counted_limit)
        celebrate(condition, host);
}

/// Runs the commander-killed victory on a destroyed unit.
///
/// @param[in,out] condition the condition
/// @param world players, sides and unit types
/// @param destroyed unit destroyed
/// @param host victory cue
template <typename Rules, typename Condition, typename World, typename Unit, typename Host>
void kill_enemy_commander(
    Condition& condition, const World& world, const Unit& destroyed, const Host& host
) {
    if (Rules::owner(destroyed) == Rules::enemy_player && Rules::side_commander(world, destroyed))
        celebrate(condition, host);
}

/// Tells whether one unit finishes the "build this type" check.
///
/// @param[in,out] condition the condition
/// @param unit walked unit
/// @param host victory cue
/// @param qualifies false when the caller refuses this unit
/// @return true while the condition is still unmet
template <typename Rules, typename Condition, typename Unit, typename Host, typename Qualifies>
[[nodiscard]] bool
finished_unit(Condition& condition, const Unit& unit, const Host& host, Qualifies qualifies) {
    if (!qualifies(unit))
        return condition.satisfied == 0;
    const float remaining = Rules::build_remaining(unit);
    const bool finished = remaining == 0.0F || std::isnan(remaining);
    if (Rules::type_index(unit) == condition.type_index && finished)
        celebrate(condition, host);
    return condition.satisfied == 0;
}

/// Runs the "build this type" query.
///
/// Once met it stays met. An unresolved type is looked up, then the local
/// player's units are searched for a finished one.
///
/// @param[in,out] condition the condition
/// @param[in,out] world units, players and types
/// @param host victory cue
/// @param qualifies false when the caller refuses a unit
/// @return true when met
template <typename Rules, typename Condition, typename World, typename Host, typename Qualifies>
[[nodiscard]] bool
build_unit_type(Condition& condition, World& world, const Host& host, Qualifies qualifies) {
    if (condition.satisfied != 0)
        return true;
    if (condition.type_index == 0)
        condition.type_index = Rules::lookup_type(world, condition.type_name);
    Rules::scan(world, Rules::local_player, [&](const auto& unit) {
        return finished_unit<Rules>(condition, unit, host, qualifies);
    });
    return condition.satisfied != 0;
}

/// Runs the capture check on a captured unit.
///
/// @param[in,out] condition the condition
/// @param world unit types
/// @param captured unit captured
/// @param host victory cue
template <typename Rules, typename Condition, typename World, typename Unit, typename Host>
void capture_unit(
    Condition& condition, const World& world, const Unit& captured, const Host& host
) {
    if (Rules::owner(captured) != Rules::enemy_player)
        return;
    if (Rules::named(world, captured, condition.type_name))
        celebrate(condition, host);
}

/// Counts a unit of the resolved type.
///
/// @param[in,out] condition units_counted goes up by one for a match the caller accepts
/// @param unit walked unit
/// @param limit the walk stops once the count passes this
/// @param qualifies false when the caller refuses this unit
/// @return true while the count is still within the limit
template <typename Rules, typename Condition, typename Unit, typename Qualifies>
[[nodiscard]] bool
count_type_match(Condition& condition, const Unit& unit, int32_t limit, Qualifies qualifies) {
    if (qualifies(unit) && Rules::type_index(unit) == condition.type_index)
        ++condition.units_counted;
    return condition.units_counted <= limit;
}

/// Runs the "every unit of this type" check on a destroyed unit.
///
/// @param[in,out] condition the condition
/// @param[in,out] world units and types
/// @param destroyed unit destroyed
/// @param host victory cue
/// @param qualifies false when the caller refuses a unit
template <
    typename Rules,
    typename Condition,
    typename World,
    typename Unit,
    typename Host,
    typename Qualifies>
void kill_all_of_type(
    Condition& condition, World& world, const Unit& destroyed, const Host& host, Qualifies qualifies
) {
    if (condition.satisfied != 0 || Rules::owner(destroyed) != Rules::enemy_player)
        return;
    if (!Rules::named(world, destroyed, condition.type_name))
        return;
    Rules::resolve_type(condition, world);
    Rules::scan(world, Rules::enemy_player, [&](const auto& unit) {
        return count_type_match<Rules>(condition, unit, Rules::counted_limit, qualifies);
    });
    if (condition.units_counted <= Rules::counted_limit)
        celebrate(condition, host);
}

/// Runs the "kill this many of a type" check on a destroyed unit.
///
/// @param[in,out] condition kills_left counts down
/// @param world unit types
/// @param destroyed unit destroyed
/// @param host victory cue
template <typename Rules, typename Condition, typename World, typename Unit, typename Host>
void kill_unit_type(
    Condition& condition, const World& world, const Unit& destroyed, const Host& host
) {
    if (condition.kills_left <= 0 || Rules::owner(destroyed) != Rules::enemy_player)
        return;
    if (!Rules::named(world, destroyed, condition.type_name))
        return;
    --condition.kills_left;
    if (condition.kills_left < 1)
        celebrate(condition, host);
}

/// Tests one unit inside a move-to-radius check.
///
/// @param[in,out] condition the condition
/// @param world unit types
/// @param unit unit inside the radius
/// @param host victory cue
template <typename Rules, typename Condition, typename World, typename Unit, typename Host>
void move_unit_inside(
    Condition& condition, const World& world, const Unit& unit, const Host& host
) {
    if (Rules::owner(unit) != Rules::local_player)
        return;
    if (condition.type_name[0] != '\0' && !Rules::named(world, unit, condition.type_name))
        return;
    if (Rules::selectable(world, unit))
        celebrate(condition, host);
}

/// Tests one unit against a pass line.
///
/// A unit of the named type, or of any type when no name is stored, that
/// qualifies and sits within reach of the line meets the condition.
///
/// @param[in,out] condition the condition
/// @param world unit types
/// @param cell the unit's cell column or row
/// @param unit walked unit
/// @param host victory cue
/// @param qualifies extra gates the caller adds; true when the unit may meet the line
/// @return true while the condition is still unmet
template <
    typename Rules,
    typename Condition,
    typename World,
    typename Unit,
    typename Host,
    typename Qualifies>
[[nodiscard]] bool unit_on_line(
    Condition& condition,
    const World& world,
    int16_t cell,
    const Unit& unit,
    const Host& host,
    Qualifies qualifies
) {
    if (condition.type_name[0] == '\0' || Rules::named(world, unit, condition.type_name)) {
        if (qualifies(unit) && cell_on_line(cell, condition.line, Rules::pass_reach))
            celebrate(condition, host);
    }
    return condition.satisfied == 0;
}

/// Runs a pass-line query over the local player's units.
///
/// @param[in,out] condition the condition
/// @param[in,out] world units
/// @param host victory cue
/// @param along_x true for the cell column, false for the cell row
/// @param qualifies extra gates the caller adds
/// @return true when met
template <typename Rules, typename Condition, typename World, typename Host, typename Qualifies>
[[nodiscard]] bool passes_line(
    Condition& condition, World& world, const Host& host, bool along_x, Qualifies qualifies
) {
    if (condition.satisfied == 0)
        Rules::scan(world, Rules::local_player, [&](const auto& unit) {
            const int16_t cell = along_x ? Rules::cell_x(unit) : Rules::cell_z(unit);
            return unit_on_line<Rules>(condition, world, cell, unit, host, qualifies);
        });
    return condition.satisfied != 0;
}

/// Marks a condition met when a cell is on its line, without a victory cue.
///
/// @param[in,out] condition satisfied is set when the cell is on the line
/// @param cell cell column or row
/// @param reach cells either side that still count
/// @return true while the condition is still unmet
template <typename Condition>
[[nodiscard]] bool satisfy_on_line(Condition& condition, int16_t cell, int32_t reach) {
    if (cell_on_line(cell, condition.line, reach))
        condition.satisfied = 1;
    return condition.satisfied == 0;
}

/// Runs the local-commander defeat on a destroyed unit.
///
/// @param[in,out] condition satisfied is set, with no cue
/// @param world players, sides and unit types
/// @param destroyed unit destroyed
template <typename Rules, typename Condition, typename World, typename Unit>
void commander_killed(Condition& condition, const World& world, const Unit& destroyed) {
    if (Rules::owner(destroyed) == Rules::local_player && Rules::side_commander(world, destroyed))
        condition.satisfied = 1;
}

/// Runs the "this many of a type died" defeat on a destroyed unit.
///
/// Every death of the type counts, and the count keeps falling after the
/// condition is met, wrapping from the lowest 32-bit value to the highest.
///
/// @param[in,out] condition kills_left counts down; satisfied is set when none remain
/// @param world unit types
/// @param destroyed unit destroyed
template <typename Rules, typename Condition, typename World, typename Unit>
void unit_type_killed(Condition& condition, const World& world, const Unit& destroyed) {
    if (!Rules::named(world, destroyed, condition.type_name))
        return;
    condition.kills_left = static_cast<int32_t>(static_cast<uint32_t>(condition.kills_left) - 1u);
    if (condition.kills_left < 1)
        condition.satisfied = 1;
}

/// Runs the "units of this type are gone" defeat on a destroyed unit.
///
/// @param[in,out] condition the condition
/// @param[in,out] world units and types
/// @param destroyed unit destroyed
/// @param qualifies false when the caller refuses a unit
template <typename Rules, typename Condition, typename World, typename Unit, typename Qualifies>
void all_of_type_killed(
    Condition& condition, World& world, const Unit& destroyed, Qualifies qualifies
) {
    if (!Rules::named(world, destroyed, condition.type_name))
        return;
    Rules::resolve_type(condition, world);
    const auto count = [&](const auto& unit) {
        return count_type_match<Rules>(condition, unit, Rules::counted_limit, qualifies);
    };
    Rules::scan(world, Rules::local_player, count);
    Rules::scan(world, Rules::enemy_player, count);
    if (condition.units_counted <= Rules::counted_limit)
        condition.satisfied = 1;
}

/// Meets DestroyAllUnits while the enemy player has no live units.
///
/// The victory cue plays the first time. The met flag is left as it was:
/// the caller treats the live-unit count as the result.
///
/// @param[in,out] condition celebrated is set the first time the count is zero
/// @param view live-unit counts
/// @param host victory cue
/// @param enemy index of the enemy player's live-unit count
/// @return true when that player has no live units
template <typename Condition, typename View, typename Host>
[[nodiscard]] bool
no_enemy_units(Condition& condition, const View& view, const Host& host, std::size_t enemy) {
    if (view.live_units[enemy] != 0)
        return false;
    if (condition.celebrated == 0) {
        if (host.victory_cue != nullptr)
            host.victory_cue(host.context);
        condition.celebrated = 1;
    }
    return true;
}

/// Tells whether the match has ended in victory.
///
/// A disabled controller is not a victory. A caller that forces the end does
/// so before the game kind is considered. Any other kind is not a victory.
///
/// @param controller enabled is read
/// @param kind the game kind
/// @param forced true when the match ends before the kind is considered
/// @param campaign_kind the kind whose arm is the campaign
/// @param skirmish_kind the kind whose arm is the offline game
/// @param multiplayer_kind the kind whose arm is the multiplayer game
/// @param campaign called for the campaign kind
/// @param offline called for the offline kind
/// @param multiplayer called for the multiplayer kind
/// @return true when that arm says the match is won
template <typename Controller, typename Campaign, typename Offline, typename Multiplayer>
[[nodiscard]] bool end_check(
    Controller& controller,
    int32_t kind,
    bool forced,
    int32_t campaign_kind,
    int32_t skirmish_kind,
    int32_t multiplayer_kind,
    Campaign&& campaign,
    Offline&& offline,
    Multiplayer&& multiplayer
) {
    if (controller.enabled == 0)
        return false;
    if (forced)
        return true;
    if (kind == campaign_kind)
        return campaign(controller);
    if (kind == skirmish_kind)
        return offline(controller);
    if (kind == multiplayer_kind)
        return multiplayer(controller);
    return false;
}

/// Writes one condition's state to the account its row names.
///
/// Opens the account and stores the counter when the row names one, then
/// Satisfied and Celebrated. A kind with no row writes nothing.
///
/// @param condition condition to save
/// @param rows the condition table
/// @param count rows in the table
/// @param[in,out] bank bank to write; the condition's account is left open
/// @param open opens an account by name
/// @param store writes an integer field of the open account
template <typename Condition, typename Row, typename Bank, typename Open, typename Store>
void save_condition(
    const Condition& condition,
    const Row* rows,
    std::size_t count,
    Bank* bank,
    Open open,
    Store store
) {
    const Row* found = nullptr;
    for (std::size_t i = 0; i < count; ++i) {
        if (rows[i].kind == condition.kind) {
            found = &rows[i];
            break;
        }
    }
    if (found == nullptr)
        return;
    open(bank, found->account);
    if (found->counter_name != nullptr)
        store(bank, found->counter_name, condition.*(found->counter));
    store(bank, "Satisfied", condition.satisfied);
    store(bank, "Celebrated", condition.celebrated);
}

/// Restores one condition's state from the account its row names.
///
/// A kind with no row reads nothing. Absent fields read as 0.
///
/// @param[in,out] condition counter, satisfied and celebrated are restored
/// @param rows the condition table
/// @param count rows in the table
/// @param[in,out] bank bank to read; the account is opened
/// @param open opens an account by name
/// @param fetch reads an integer field, or the fallback when it is absent
template <typename Condition, typename Row, typename Bank, typename Open, typename Fetch>
void load_condition(
    Condition& condition, const Row* rows, std::size_t count, Bank* bank, Open open, Fetch fetch
) {
    const Row* found = nullptr;
    for (std::size_t i = 0; i < count; ++i) {
        if (rows[i].kind == condition.kind) {
            found = &rows[i];
            break;
        }
    }
    if (found == nullptr)
        return;
    open(bank, found->account);
    if (found->counter_name != nullptr)
        condition.*(found->counter) = fetch(bank, found->counter_name, 0);
    condition.satisfied = fetch(bank, "Satisfied", 0);
    condition.celebrated = fetch(bank, "Celebrated", 0);
}

} // namespace oa::sim::victory
