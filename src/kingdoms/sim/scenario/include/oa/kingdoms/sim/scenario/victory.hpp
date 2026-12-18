// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission victories, unit events and the end of a match.
#pragma once

#include "oa/base/layout.h"
#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::scenario::victory {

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

#pragma pack(push, 1)

/// Working condition used by the shared tests and account table.
///
/// The first 64 bytes hold the complete circle condition. Other kinds keep
/// their counters separately so a type lookup cannot overwrite the point.
/// The kind selects the test and the visitor slot belongs to the unit walk.
struct alignas(4) Condition {
    Kind kind{};
    int32_t satisfied{};
    int32_t celebrated{};
    oa_ref32 visitor{};
    char type_name[32]{};
    map::CellPoint point{};
    int32_t radius{}; ///< world units, 16.16
    int32_t kills_left{};
    int32_t line{};      ///< cell column or row
    uint32_t deadline{}; ///< ticks
    uint16_t type_index{};
    uint8_t units_counted{}; ///< one as soon as a matching unit is found

    /// The common query returns the entire latch, including its high bits.
    [[nodiscard]] uint32_t result() const noexcept;

    /// The common placement event leaves both records untouched.
    void placed(const KingdomsUnit& unit) noexcept;
};

#pragma pack(pop)
OA_ASSERT_SIZE(Condition, 80);
OA_ASSERT_OFFSET(Condition, kind, 0);
OA_ASSERT_OFFSET(Condition, satisfied, 4);
OA_ASSERT_OFFSET(Condition, celebrated, 8);
OA_ASSERT_OFFSET(Condition, visitor, 12);
OA_ASSERT_OFFSET(Condition, type_name, 16);
OA_ASSERT_OFFSET(Condition, point, 48);
OA_ASSERT_OFFSET(Condition, radius, 60);
OA_ASSERT_OFFSET(Condition, kills_left, 64);
OA_ASSERT_OFFSET(Condition, line, 68);
OA_ASSERT_OFFSET(Condition, deadline, 72);
OA_ASSERT_OFFSET(Condition, type_index, 76);
OA_ASSERT_OFFSET(Condition, units_counted, 78);

/// A mission has sixteen slots in each of its two condition lists.
struct Controller {
    static constexpr std::size_t slots_per_group = 16;
    std::array<Condition, slots_per_group> victory{};
    int32_t victory_count{};
    std::array<Condition, slots_per_group> defeat{};
    int32_t defeat_count{};
    int32_t enabled{};
    int32_t scripted{};
    int32_t won{};
    bool registration_complete{};
};

struct Hooks;

/// The test the map calls for each unit it finds inside the circle.
struct RadiusVisitor {
    Condition& condition;
    const Hooks& hooks;

    /// Tests a unit, leaving the map free to visit the rest of the circle.
    ///
    /// @param unit unit in the circle
    void operator()(const KingdomsUnit& unit) const;
};

/// Match services and unit slots in increasing order, including the last slot.
/// A missing function ends the program with its name when needed.
struct Hooks {
    void* context{};
    std::span<const KingdomsUnit> local{};
    std::span<const KingdomsUnit> enemy{};
    /// Resolves the unit's definition slot. A missing definition is fatal.
    const KingdomsUnitDef* (*unit_def)(void* context, const KingdomsUnit& unit){};
    /// Resolves a nonempty carrier slot. A missing carrier is fatal.
    const KingdomsUnit* (*carrier)(void* context, const KingdomsUnit& unit){};
    /// Returns the definition's 16-bit type id, or zero for an unknown name.
    uint16_t (*type_id)(void* context, const char* name){};
    /// Plays a named cue at the requested volume without changing the unit.
    void (*play_named_sound)(
        void* context, const char* name, int32_t kind, int32_t zero, int32_t volume
    ){};
    /// Visits all units inside the radius, including carried units. The
    /// visitor may change the condition before the walk returns.
    void (*visit_area)(
        void* context, const map::CellPoint& point, int32_t radius, RadiusVisitor visit
    ){};
    /// Checks the campaign victory list in order and returns whether it passed.
    bool (*campaign_victory)(void* context, Controller& controller){};
};

/// Mission header keys are read once in condition order.
struct ConditionSource {
    void* context{};
    const char* (*read)(void*, const char*){};
};

/// Registers the active rules and adds the defaults for the mission kind.
///
/// @param[in,out] controller holds the two condition lists
/// @param mission selects campaign or ordinary play
/// @param source supplies key values or null for absent keys
/// @return true once all the conditions fit in their lists
[[nodiscard]] bool sim_bind_mission_conditions(
    Controller& controller, const core::units::MissionHeader& mission, ConditionSource source
);

/// Names of remaining victory rules without a body.
///
/// @return an empty list when all rules are available
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Checks the second player's live count and celebrates once when it reaches zero.
/// @param[in,out] condition holds the celebration latch
/// @param game supplies the live counts
/// @param hooks supplies the named victory cue
/// @return one when the second seat has no units, zero otherwise
[[nodiscard]] uint32_t
sim_test_destroy_all_units(Condition& condition, const KingdomsGame& game, const Hooks& hooks);

/// Checks the current mission tick against the saved deadline.
/// @param condition victory or defeat timer
/// @param game current simulation
/// @return one at or after the deadline and zero before it
[[nodiscard]] uint32_t
sim_test_mission_timer(const Condition& condition, const KingdomsGame& game) noexcept;

/// Visits the marked circle even if the condition was already satisfied.
///
/// @param[in,out] condition circle and the result updated by its visitor
/// @param hooks map walk and services for the unit test
/// @return the full satisfaction word after the walk
[[nodiscard]] int32_t sim_scan_move_to_radius(Condition& condition, const Hooks& hooks);

/// Marks the first live mobile unit the enemy still has.
///
/// @param[in,out] condition mark set on a match
/// @param unit unit in the enemy's slots
/// @return true to keep looking
[[nodiscard]] bool sim_note_live_mobile_unit(Condition& condition, const KingdomsUnit& unit);

/// Checks for surviving mobile units after an enemy mobile unit dies.
///
/// @param[in,out] condition mark, victory and cue state
/// @param unit destroyed unit
/// @param hooks enemy slots and cue
void sim_test_kill_all_mobile_units(
    Condition& condition, const KingdomsUnit& unit, const Hooks& hooks
);

/// Checks a live unit against the requested type and its remaining build time.
///
/// @param[in,out] condition victory and cue state
/// @param unit unit being built
/// @param hooks cue service
/// @return true to keep looking
/// @quirk An unordered build fraction counts as finished.
[[nodiscard]] bool
sim_test_build_unit_type(Condition& condition, const KingdomsUnit& unit, const Hooks& hooks);

/// Resolves the requested type on demand and checks the local slots.
///
/// @param[in,out] condition type index, victory and cue state
/// @param hooks local slots, types and cue
/// @return one if already satisfied or a completed unit was found, else zero
[[nodiscard]] int32_t sim_walk_build_unit_type(Condition& condition, const Hooks& hooks);

/// Checks whether a captured enemy has the requested name.
///
/// @param[in,out] condition victory and cue state
/// @param unit captured unit
/// @param hooks definition and cue
void sim_test_capture_unit_type(Condition& condition, const KingdomsUnit& unit, const Hooks& hooks);

/// Checks for surviving enemies of a type after a matching loss.
///
/// @param[in,out] condition type index, survivor mark, victory and cue state
/// @param unit destroyed unit
/// @param hooks enemy slots, definitions and cue
void sim_test_kill_all_of_type(Condition& condition, const KingdomsUnit& unit, const Hooks& hooks);

/// Counts one matching enemy death toward a positive kill target.
///
/// @param[in,out] condition remaining kills, victory and cue state
/// @param unit destroyed unit
/// @param hooks definition and cue
void sim_count_kill_unit_type(Condition& condition, const KingdomsUnit& unit, const Hooks& hooks);

/// Tests whether a local unit has settled inside the marked circle.
///
/// @param[in,out] condition victory and cue state
/// @param unit unit in the circle
/// @param hooks definition, carrier and cue
/// @quirk A unit aboard an airbase can count. An unordered build fraction counts as finished.
void sim_test_move_unit_settled(Condition& condition, const KingdomsUnit& unit, const Hooks& hooks);

/// Checks a unit against the marked column.
///
/// @param[in,out] condition victory and cue state
/// @param unit unit being checked
/// @param hooks definition and cue
/// @return true to keep looking
[[nodiscard]] bool
sim_test_unit_type_passes_x(Condition& condition, const KingdomsUnit& unit, const Hooks& hooks);

/// Checks a unit against the marked row.
///
/// @param[in,out] condition victory and cue state
/// @param unit unit being checked
/// @param hooks definition and cue
/// @return true to keep looking
[[nodiscard]] bool
sim_test_unit_type_passes_z(Condition& condition, const KingdomsUnit& unit, const Hooks& hooks);

/// Checks the local slots against the line on the selected axis.
///
/// @param[in,out] condition axis, line, victory and cue state
/// @param hooks local slots, definitions and cue
/// @return the full satisfaction word
[[nodiscard]] int32_t sim_walk_unit_type_pass(Condition& condition, const Hooks& hooks);

/// Checks scripted victory before consulting the active game's victory rules.
///
/// @param[in,out] controller mission lists and scripted result
/// @param mission active mission kind
/// @param game players and simulation tick
/// @param info multiplayer seat information
/// @param hooks campaign list test
/// @return false when disabled, otherwise whether the match is won
[[nodiscard]] bool sim_handle_game_end_check(
    Controller& controller,
    const core::units::MissionHeader& mission,
    const KingdomsGame& game,
    const core::session::SeatInfoHooks& info,
    const Hooks& hooks
);

/// Saves a victory or defeat condition in its own account.
///
/// KillUnitType and UnitTypeKilled save the remaining kills before Satisfied
/// and Celebrated. Every other account holds only those two flags.
///
/// @param condition victory condition to save
/// @param[in,out] bank saved game with an account table, left on this condition's account
void save_victory_condition(const Condition& condition, oa::data::save_bank::Bank* bank);

/// Restores a victory condition, reading zero for each absent field.
///
/// @param[in,out] condition victory condition whose flags and any remaining kills are restored
/// @param[in,out] bank saved game with an account table, left on this condition's account
void load_victory_condition(Condition& condition, oa::data::save_bank::Bank* bank);

} // namespace oa::kingdoms::sim::scenario::victory
