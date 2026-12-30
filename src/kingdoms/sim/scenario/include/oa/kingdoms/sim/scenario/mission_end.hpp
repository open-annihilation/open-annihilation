// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission outcomes, condition events and defeat accounts.
#pragma once

#include "oa/kingdoms/sim/scenario/map_script.hpp"

namespace oa::kingdoms::sim::scenario::mission_end {

using oa::data::save_bank::Bank;
using core::units::UnitEnv;
using core::units::MissionHeader;
using map_script::MapScriptHooks;

/// The mission controller reserves sixteen references for each group.
inline constexpr int32_t group_capacity = 16;

/// Identifies the account and operations belonging to one condition.
enum class Kind : uint32_t { commander, all_killed, quota, wiped, pass_x, pass_z, timer };

#pragma pack(push, 1)

/// The state saved for every condition.
struct Condition {
    Kind kind{};
    int32_t satisfied{};
    int32_t celebrated{};
};

/// A condition with a second operation for each live unit in a seat.
struct UnitCheck {
    Condition state{};
    oa_ref32 visit{};
};

/// A line in map cells. The unit check chooses the column or the row.
struct Line {
    UnitCheck check{};
    int32_t line{};
};

/// A count of casualties of a named type, regardless of owner.
struct Quota {
    Kind kind{Kind::quota};
    int32_t satisfied{};
    int32_t celebrated{};
    char type_name[32]{};
    int32_t kills_left{};
};

/// A search for surviving units of one type across both seats.
struct TypeSearch {
    UnitCheck check{};
    char type_name[32]{};
    uint16_t type_index{};
    uint8_t found{};
    uint8_t padding{};
};

/// The current mission's two counted lists and scripted outcome.
struct EndLists {
    oa_ref32 victory[group_capacity]{};
    int32_t victory_count{};
    oa_ref32 defeat[group_capacity]{};
    int32_t defeat_count{};
    uint32_t enabled{};
    uint32_t scripted{};
    uint32_t win{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(Condition, 12);
OA_ASSERT_OFFSET(Condition, kind, 0);
OA_ASSERT_OFFSET(Condition, satisfied, 4);
OA_ASSERT_OFFSET(Condition, celebrated, 8);
OA_ASSERT_SIZE(UnitCheck, 16);
OA_ASSERT_OFFSET(UnitCheck, state, 0);
OA_ASSERT_OFFSET(UnitCheck, visit, 12);
OA_ASSERT_SIZE(Line, 20);
OA_ASSERT_OFFSET(Line, check, 0);
OA_ASSERT_OFFSET(Line, line, 16);
OA_ASSERT_SIZE(Quota, 48);
OA_ASSERT_OFFSET(Quota, kind, 0);
OA_ASSERT_OFFSET(Quota, satisfied, 4);
OA_ASSERT_OFFSET(Quota, celebrated, 8);
OA_ASSERT_OFFSET(Quota, type_name, 12);
OA_ASSERT_OFFSET(Quota, kills_left, 44);
OA_ASSERT_SIZE(TypeSearch, 52);
OA_ASSERT_OFFSET(TypeSearch, check, 0);
OA_ASSERT_OFFSET(TypeSearch, type_name, 16);
OA_ASSERT_OFFSET(TypeSearch, type_index, 48);
OA_ASSERT_OFFSET(TypeSearch, found, 50);
OA_ASSERT_OFFSET(TypeSearch, padding, 51);
OA_ASSERT_SIZE(EndLists, 148);
OA_ASSERT_OFFSET(EndLists, victory, 0);
OA_ASSERT_OFFSET(EndLists, victory_count, 64);
OA_ASSERT_OFFSET(EndLists, defeat, 68);
OA_ASSERT_OFFSET(EndLists, defeat_count, 132);
OA_ASSERT_OFFSET(EndLists, enabled, 136);
OA_ASSERT_OFFSET(EndLists, scripted, 140);
OA_ASSERT_OFFSET(EndLists, win, 144);

/// Reserves one check because a default is added only when defeat is empty.
/// The match keeps the deadline across polls until it expires.
struct EndState {
    EndLists lists{};
    UnitCheck fallback{};
    uint32_t deadline{};
};

/// Calls on the conditions registered by the mission. The match reserves
/// UINT32_MAX for the built-in defeat condition. Each missing call is fatal
/// when reached. An event can update the condition but has no result.
struct EndHooks {
    void* context{};
    /// Queries the referenced condition. Any nonzero full word means met.
    uint32_t (*query)(void*, oa_ref32){};
    /// Delivers a destroyed unit to the referenced condition.
    void (*destroyed)(void*, oa_ref32, const KingdomsUnit&){};
    /// Delivers the second unit event to the referenced condition.
    void (*second)(void*, oa_ref32, const KingdomsUnit&){};
    /// Delivers the third unit event to the referenced condition.
    void (*third)(void*, oa_ref32, const KingdomsUnit&){};
    /// Stores the referenced condition in the supplied bank.
    void (*save)(void*, oa_ref32, Bank&){};
    /// Restores the referenced condition from the supplied bank.
    void (*load)(void*, oa_ref32, Bank&){};
    /// Reads the match's timed defeat flag. Only the low byte is used.
    uint8_t (*timed)(void*){};
    /// Resolves the nonzero carrier slot to its live unit record.
    const KingdomsUnit* (*carrier)(void*, oa_ref32){};
};

/// Writes the two condition groups in campaign games, victory first.
///
/// @param state mission lists and default condition
/// @param mission selected mission
/// @param[in,out] bank destination accounts
/// @param hooks condition operations
void sim_save_end_lists(
    const EndState& state, const MissionHeader& mission, Bank& bank, const EndHooks& hooks
);

/// Restores campaign conditions in the order they were written.
///
/// @param[in,out] state mission lists and default condition
/// @param mission selected mission
/// @param[in,out] bank source accounts
/// @param hooks condition operations
void sim_load_end_lists(
    EndState& state, const MissionHeader& mission, Bank& bank, const EndHooks& hooks
);

/// Checks victory conditions until one fails.
///
/// @param lists active conditions
/// @param game match with the local seat
/// @param hooks condition queries
/// @return one for a placed seat with a nonempty group that passes, zero otherwise
[[nodiscard]] uint32_t
sim_end_list_all_pass(const EndLists& lists, const KingdomsGame& game, const EndHooks& hooks);

/// Adds the default defeat check if needed, then stops at the first defeat.
///
/// @param[in,out] state active conditions and default storage
/// @param env match and unit slots
/// @param hooks condition and carrier operations
/// @return one if a placed local seat meets any defeat condition, zero otherwise
[[nodiscard]] uint32_t
sim_ensure_all_killed(EndState& state, const UnitEnv& env, const EndHooks& hooks);

/// Checks scripted defeat, deadline and mode-specific loss in that order.
///
/// @param[in,out] state controller, deadline in ticks and default condition
/// @param env match, mission, unit slots and random stream advanced for a new deadline
/// @param hooks match flag and condition operations
/// @return one for defeat, zero to continue
[[nodiscard]] uint32_t
sim_poll_mission_end(EndState& state, const UnitEnv& env, const EndHooks& hooks);

/// Records a scripted end without enabling end checks.
///
/// @param[in,out] lists mission controller
/// @param win script result, zero for defeat
inline void sim_latch_scripted_end(EndLists& lists, uint32_t win) {
    lists.scripted = 1;
    lists.win = win;
}

/// Suspends end checks without losing the scripted outcome.
///
/// @param[in,out] lists mission controller
void sim_disable_mission_end(EndLists& lists);

/// Reports destruction to both groups, victory first.
///
/// @param lists registered conditions
/// @param unit unit being checked
/// @param hooks condition operations
void sim_fanout_end_slot1(const EndLists& lists, const KingdomsUnit& unit, const EndHooks& hooks);

/// Reports the second unit event to both groups, victory first.
///
/// @param lists registered conditions
/// @param unit unit being checked
/// @param hooks condition operations
void sim_fanout_end_slot2(const EndLists& lists, const KingdomsUnit& unit, const EndHooks& hooks);

/// Reports the third unit event to both groups, victory first.
///
/// @param lists registered conditions
/// @param unit unit being checked
/// @param hooks condition operations
void sim_fanout_end_slot3(const EndLists& lists, const KingdomsUnit& unit, const EndHooks& hooks);

/// Marks victory for the second seat's commander death and plays the cue once.
///
/// @param[in,out] condition condition to update
/// @param unit unit being checked
/// @param hooks match record lookups and sound binding
void sim_note_enemy_commander(
    Condition& condition, const KingdomsUnit& unit, const MapScriptHooks& hooks
);

/// Marks defeat for the first seat's commander death.
///
/// @param[in,out] condition condition to update
/// @param unit unit being checked
/// @param hooks match record lookups and sound binding
void sim_note_commander_dead(
    Condition& condition, const KingdomsUnit& unit, const MapScriptHooks& hooks
);

/// Clears defeat for a qualifying finished unit.
///
/// @param[in,out] condition condition to update
/// @param unit unit being checked
/// @param hooks carrier lookup
/// @return the remaining condition word
/// @quirk An unordered build remainder counts as finished. A carried unit counts only on an airbase.
[[nodiscard]] uint32_t
sim_clear_if_unit_lives(UnitCheck& condition, const KingdomsUnit& unit, const EndHooks& hooks);

/// Checks the first seat for survivors, starting with a fresh result.
///
/// @param[in,out] condition condition to update
/// @param env match and unit slots
/// @param hooks carrier lookup
/// @return one when no qualifying units remain, zero otherwise
[[nodiscard]] uint32_t
sim_test_seat_cleared(UnitCheck& condition, const UnitEnv& env, const EndHooks& hooks);

/// Counts a casualty with a matching type name.
///
/// @param[in,out] condition condition to update
/// @param unit unit being checked
/// @param hooks match record lookups and sound binding
/// @quirk The count keeps falling after defeat and wraps at the signed minimum.
void sim_note_type_killed(Quota& condition, const KingdomsUnit& unit, const MapScriptHooks& hooks);

/// Marks the first surviving unit of the requested type.
///
/// @param[in,out] condition condition to update
/// @param unit unit being checked
/// @return zero on a match, one to keep searching
[[nodiscard]] uint32_t sim_mark_live_type(TypeSearch& condition, const KingdomsUnit& unit);

/// Checks both seats for survivors when a named unit dies.
///
/// @param[in,out] condition condition to update
/// @param unit unit being checked
/// @param hooks match record lookups and sound binding
/// @quirk A match in the first seat still starts the second search.
void sim_note_type_wiped(
    TypeSearch& condition, const KingdomsUnit& unit, const MapScriptHooks& hooks
);

/// Tests a live unit within two cells of the marked column.
///
/// @param[in,out] condition condition to update
/// @param unit unit being checked
/// @return one while the condition is unmet, zero otherwise
[[nodiscard]] uint32_t sim_note_unit_crosses_x(Line& condition, const KingdomsUnit& unit);

/// Tests a live unit within two cells of the marked row.
///
/// @param[in,out] condition condition to update
/// @param unit unit being checked
/// @return one while the condition is unmet, zero otherwise
[[nodiscard]] uint32_t sim_note_unit_crosses_z(Line& condition, const KingdomsUnit& unit);

/// Walks the second seat for a line crossing while the condition is unmet.
///
/// @param[in,out] condition condition to update
/// @param env match and unit slots
/// @return the full satisfaction word
[[nodiscard]] uint32_t sim_scan_second_seat(Line& condition, const UnitEnv& env);

/// Writes the two defeat flags in the named account.
///
/// @param condition defeat state
/// @param[in,out] bank saved game bank
void save_defeat(const Condition& condition, Bank& bank);

/// Writes the casualty counter and defeat flags in the named account.
///
/// @param condition defeat state
/// @param[in,out] bank saved game bank
void save_defeat(const Quota& condition, Bank& bank);

/// Restores the two defeat flags in the named account.
///
/// @param[in,out] condition defeat state
/// @param[in,out] bank saved game bank
void load_defeat(Condition& condition, Bank& bank);

/// Restores the casualty counter and defeat flags in the named account.
///
/// @param[in,out] condition defeat state
/// @param[in,out] bank saved game bank
void load_defeat(Quota& condition, Bank& bank);

} // namespace oa::kingdoms::sim::scenario::mission_end
