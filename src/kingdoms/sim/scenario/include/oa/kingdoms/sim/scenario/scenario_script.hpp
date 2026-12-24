// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Scenario scripts, rule packing, unit placement and per-seat totals.
#pragma once

#include "oa/kingdoms/sim/scenario/map_script.hpp"
#include "oa/kingdoms/sim/map/areas.hpp"
#include "oa/kingdoms/sim/script/program.hpp"
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::scenario {
#pragma pack(push, 1)

/// A named map location, in whole map coordinates.
struct ScenarioMarker {
    int32_t kind{};
    int32_t id{};
    int16_t x{};
    int16_t z{};
};

OA_ASSERT_SIZE(ScenarioMarker, 12);
OA_ASSERT_OFFSET(ScenarioMarker, kind, 0);
OA_ASSERT_OFFSET(ScenarioMarker, id, 4);
OA_ASSERT_OFFSET(ScenarioMarker, x, 8);
OA_ASSERT_OFFSET(ScenarioMarker, z, 10);

/// Fields of one condition in the first list of a map rule.
struct PackedCondition {
    int32_t opcode{};
    int32_t first{};
    int32_t second{};
    uint8_t mark{};
    uint16_t unit_type{};
    int32_t region{};
};

OA_ASSERT_SIZE(PackedCondition, 19);
OA_ASSERT_OFFSET(PackedCondition, opcode, 0);
OA_ASSERT_OFFSET(PackedCondition, first, 4);
OA_ASSERT_OFFSET(PackedCondition, second, 8);
OA_ASSERT_OFFSET(PackedCondition, mark, 12);
OA_ASSERT_OFFSET(PackedCondition, unit_type, 13);
OA_ASSERT_OFFSET(PackedCondition, region, 15);

#pragma pack(pop)

/// Provides storage for map::AreaHooks::pack_rule during a seat's area load.
///
/// Each list needs at most map::area_entry_limit elements per pair and
/// map::area_pair_limit pairs per seat. Spans cover the remaining space.
/// Each reference names a byte position in the owner's corresponding store.
struct RulePackingStore {
    const map::AreaLoadRecord* seat{};
    map::AreaHooks hooks{};
    std::span<map::PackedRule> conditions{};
    std::span<map::TypedField> actions{};
    oa_ref32 next_condition{};
    oa_ref32 next_action{};
    oa_ref32 source_pair{}; ///< reference to the current input pair
};

/// Finds the first start marker with the requested id.
///
/// @param markers the mission's marker list, empty for a nonpositive count
/// @param[out] point the 16.16 map position with zero height, unchanged on a miss
/// @param index the full marker id
/// @return 1 for a match or 0 for a miss
[[nodiscard]] int32_t sim_marker_point(
    std::span<const ScenarioMarker> markers, map::CellPoint& point, int32_t index
) noexcept;

/// Packs a condition's numeric, type, mark and area arguments.
///
/// @param seat the seat whose named areas supply region indices
/// @param entry the condition opcode and its argument slots
/// @param hooks the unit type lookup, required when the condition names a type
/// @return the packed condition with unused fields zeroed
[[nodiscard]] PackedCondition sim_pack_condition(
    const map::AreaLoadRecord& seat, const map::AreaEntry& entry, const map::AreaHooks& hooks
) noexcept;

/// Enables one rule and appends its conditions before its actions.
///
/// @param[in,out] context the seat's RulePackingStore, advanced past both lists
/// @param[out] out the enabled pair with each list bounded by its last element's end
/// @param kept the two lists of clauses from the map
void sim_pack_rule(void* context, map::PackedPair* out, const map::KeptPair* kept) noexcept;

/// What a condition of a map rule asks. Codes 20 and above 26 ask nothing and fail.
enum class ConditionCode : int32_t {
    starting = 0,
    after_time = 1,
    before_time = 2,
    counter_above = 3,
    counter_below = 4,
    kills_above = 5,
    kills_below = 6,
    most_kills = 7,
    fewest_kills = 8,
    losses_above = 9,
    losses_below = 10,
    most_losses = 11,
    fewest_losses = 12,
    most_in_area = 13,
    fewest_in_area = 14,
    area_above = 15,
    area_below = 16,
    variable_above = 17,
    variable_below = 18,
    always = 19,
    enemies_below = 21,
    enemies_above = 22,
    chance = 23,
    mana_below = 24,
    mana_above = 25,
    side = 26
};

#pragma pack(push, 1)

/// Percentages and veteran level shared by units of this type.
struct ScenarioType {
    char name[32]{};
    uint16_t type_index{};
    int32_t health{};
    int32_t armor{};
    int32_t attack{};
    int32_t level{};
};

OA_ASSERT_SIZE(ScenarioType, 50);
OA_ASSERT_OFFSET(ScenarioType, name, 0);
OA_ASSERT_OFFSET(ScenarioType, type_index, 32);
OA_ASSERT_OFFSET(ScenarioType, health, 34);
OA_ASSERT_OFFSET(ScenarioType, armor, 38);
OA_ASSERT_OFFSET(ScenarioType, attack, 42);
OA_ASSERT_OFFSET(ScenarioType, level, 46);

/// One placement kept until the start of the match.
struct ScenarioUnit {
    char name[32]{};
    char instance[256]{};
    int32_t health{};
    int32_t armor{};
    int32_t attack{};
    int32_t level{};
    int32_t seat{};
    map::CellPoint position{};
};

OA_ASSERT_SIZE(ScenarioUnit, 320);
OA_ASSERT_OFFSET(ScenarioUnit, name, 0);
OA_ASSERT_OFFSET(ScenarioUnit, instance, 32);
OA_ASSERT_OFFSET(ScenarioUnit, health, 288);
OA_ASSERT_OFFSET(ScenarioUnit, armor, 292);
OA_ASSERT_OFFSET(ScenarioUnit, attack, 296);
OA_ASSERT_OFFSET(ScenarioUnit, level, 300);
OA_ASSERT_OFFSET(ScenarioUnit, seat, 304);
OA_ASSERT_OFFSET(ScenarioUnit, position, 308);

/// One placement in the file. Numeric fields are little-endian.
struct ScenarioFileUnit {
    char name[256]{};
    char instance[256]{};
    uint8_t cell_x[4]{};
    uint8_t cell_y[4]{};
    uint8_t cell_z[4]{};
    uint8_t seat[4]{};
    uint8_t health[4]{};
    uint8_t armor[4]{};
    uint8_t attack[4]{};
    uint8_t block_after_attack[4]{};
    uint8_t level[4]{};
    uint8_t tail[20]{};
};

OA_ASSERT_SIZE(ScenarioFileUnit, 568);
OA_ASSERT_OFFSET(ScenarioFileUnit, name, 0);
OA_ASSERT_OFFSET(ScenarioFileUnit, instance, 256);
OA_ASSERT_OFFSET(ScenarioFileUnit, cell_x, 512);
OA_ASSERT_OFFSET(ScenarioFileUnit, cell_y, 516);
OA_ASSERT_OFFSET(ScenarioFileUnit, cell_z, 520);
OA_ASSERT_OFFSET(ScenarioFileUnit, seat, 524);
OA_ASSERT_OFFSET(ScenarioFileUnit, health, 528);
OA_ASSERT_OFFSET(ScenarioFileUnit, armor, 532);
OA_ASSERT_OFFSET(ScenarioFileUnit, attack, 536);
OA_ASSERT_OFFSET(ScenarioFileUnit, block_after_attack, 540);
OA_ASSERT_OFFSET(ScenarioFileUnit, level, 544);
OA_ASSERT_OFFSET(ScenarioFileUnit, tail, 548);

/// One seat's running total for one unit type.
struct ScenarioCount {
    uint16_t type_index{};
    uint32_t count{};
};

OA_ASSERT_SIZE(ScenarioCount, 6);
OA_ASSERT_OFFSET(ScenarioCount, type_index, 0);
OA_ASSERT_OFFSET(ScenarioCount, count, 2);
#pragma pack(pop)

/// Match-owned storage for the scenario script. The two file lists each
/// need one slot per positive count in the file. Each of the ten seats
/// loads at most one area record. Each record has two lists per seat,
/// each with at most one count per distinct unit definition. Their list
/// words are byte positions in counts. An exhausted store ends the match.
struct ScenarioScript {
    uint8_t loaded{};
    char path[256]{};
    bool starting{};
    uint32_t last_second{};
    map::AreaLoadRecord* areas{}; ///< map::seat_record_limit records
    int32_t area_count{};
    std::span<ScenarioType> types{};
    size_t type_count{};
    std::span<ScenarioUnit> units{};
    size_t unit_count{};
    bool units_ready{};
    std::span<ScenarioCount> counts{};
    uint32_t definition_count{}; ///< space to reserve per list on first use
    size_t counts_used{};
    map::AreaHooks files{};
    map::CellHeightHooks heights{};
    /// Looks up a type by name in the match definitions, returning null for
    /// a missing type. Receives files.context. Required for each placement.
    const KingdomsUnitDef* (*find_definition)(void* context, const char* name){};
};

/// Initializes the scenario and reads its types and placements.
///
/// @param[in,out] cart script with the match's stores and file services
/// @param path terminated scenario file name, at most 255 bytes
/// @return the initialized script
ScenarioScript& sim_open_scenario_script(ScenarioScript& cart, const char* path);

/// Releases type and seat lists, including each seat's nested rule storage.
///
/// @param[in,out] cart scenario leaving play
void sim_close_scenario_script(ScenarioScript& cart) noexcept;

/// Reads the scenario's type adjustments and snaps its units to their cells.
///
/// @param[in,out] cart script with a path and storage for the file records
/// @quirk An unordered version compares equal to version one.
void sim_read_scenario_file(ScenarioScript& cart);

/// Resets both scales and applies the first matching type's percentages and level.
///
/// The integer percentages multiply the single-precision hundredth with a
/// 53-bit significand. Each result rounds once to single precision.
///
/// @param cart loaded scenario types
/// @param[in,out] unit unit receiving the scales, or null for no change
/// @param definition the unit's resolved definition
void sim_apply_scenario_scales(
    const ScenarioScript& cart, KingdomsUnit* unit, const KingdomsUnitDef& definition
) noexcept;

/// Counts a loss for the owner and a kill for a distinct credited seat in every rule set.
///
/// @param[in,out] cart seat lists and per-type totals, wrapping at 32 bits
/// @param unit unit whose type and two seats are counted
void sim_count_scenario_unit(ScenarioScript& cart, const KingdomsUnit& unit) noexcept;

/// Match services and launch options for a scripted start.
///
/// Every reached call is required. The script services supply the unit
/// environment, seat info, type ids, view, sight buffers and finish call.
struct ScenarioStartHooks {
    void* context{};
    map_script::MapScriptHooks script{};
    std::span<const ScenarioMarker> markers{};
    uint8_t test_multiscript{};
    int32_t preferred_start{};

    /// Store a given name on the unit and send it when announce is nonzero.
    /// The name is borrowed during the call only. Null ends the program.
    void (*give_name)(void* context, KingdomsUnit& unit, const char* name, uint8_t announce){};

    /// Advance the scenario clocks and run the active seats' rules once.
    /// The script is the receiver. Null ends the program.
    void (*run_rules)(void* context, ScenarioScript& cart){};
};

/// Starts the scenario in multiplayer or in a skirmish with scripts enabled.
///
/// A skirmish numbers the occupied seats and exchanges the preferred
/// start with seat zero. Each playing seat then places its units. The
/// last local start sets the camera for every local seat. Areas load in
/// seat order before the rules run with the starting mark set.
///
/// @param[in,out] cart script, type list, placements and area records, with
///        the file and packing services used to load each seat
/// @param[in,out] minstd_state generator stepped twice for a missing marker
/// @param hooks resolved mission and match services
/// @quirk Health rounds to single precision before it is bounded by zero
///        and the definition's unsigned maximum and truncated toward zero.
void sim_start_scenario(
    ScenarioScript& cart, uint32_t& minstd_state, const ScenarioStartHooks& hooks
);

#pragma pack(push, 1)

/// One campaign seat. A negative colour selects the seat's default. From
/// `mass_attack_tick` on, the seat's computer player gathers its armed mobile
/// units into the attacking squad; zero means never.
struct ScenarioSeat {
    uint8_t present{};
    uint8_t units_live{};
    uint8_t alliance{};
    int8_t side{};
    int32_t colour{};
    uint32_t mass_attack_tick{};
};

OA_ASSERT_SIZE(ScenarioSeat, 12);
OA_ASSERT_OFFSET(ScenarioSeat, present, 0);
OA_ASSERT_OFFSET(ScenarioSeat, units_live, 1);
OA_ASSERT_OFFSET(ScenarioSeat, alliance, 2);
OA_ASSERT_OFFSET(ScenarioSeat, side, 3);
OA_ASSERT_OFFSET(ScenarioSeat, colour, 4);
OA_ASSERT_OFFSET(ScenarioSeat, mass_attack_tick, 8);

/// The mission header through the campaign seat table, with terminated paths.
struct ScriptSchema {
    core::units::MissionHeader header{};
    uint8_t block_before_cob[0x300]{};
    char cob[256]{};
    char crt[256]{};
    uint8_t block_after_crt[0x845]{};
    int32_t scenario{};
    ScenarioSeat seats[OA_KINGDOMS_PLAYER_COUNT]{};
};

OA_ASSERT_SIZE(ScriptSchema, 0xdc5);
OA_ASSERT_OFFSET(ScriptSchema, header, 0);
OA_ASSERT_OFFSET(ScriptSchema, block_before_cob, 4);
OA_ASSERT_OFFSET(ScriptSchema, cob, 0x304);
OA_ASSERT_OFFSET(ScriptSchema, crt, 0x404);
OA_ASSERT_OFFSET(ScriptSchema, block_after_crt, 0x504);
OA_ASSERT_OFFSET(ScriptSchema, scenario, 0xd49);
OA_ASSERT_OFFSET(ScriptSchema, seats, 0xd4d);

#pragma pack(pop)

/// Which object receives events from the match.
enum class MapScriptKind { none, plain, scenario, cob };

/// The one active map script. The match owns the stores and the script registry.
struct ActiveMapScript {
    MapScriptKind kind{};
    ScenarioScript cart{};
    map_script::MapScriptHolder holder{}; ///< used by both plain and COB scripts
    oa::formats::cob::CobProgram* image{};
};

/// Bindings at match setup and teardown. A missing function ends the program when required.
struct ScriptLifetimeHooks {
    void* context{};
    /// Prepares and restores the COB script owner.
    map_script::MapScriptHooks owner{};
    /// Returns the signed byte count of the named file, zero for a missing or null path.
    int32_t (*file_length)(void* context, const char* path){};
    /// Supplies the entire file to the script reader. Empty on read failure.
    std::span<const uint8_t> (*file_bytes)(void* context, const char* path){};
    /// Registers the loaded image, returning its stable address until released.
    oa::formats::cob::CobProgram& (*register_image)(
        void* context, oa::formats::cob::CobProgram&& image
    ){};
    /// Destroys the script machine before its associated image is removed.
    void (*destroy_owner)(void* context, map_script::MapScript& owner){};
    /// Removes the image from the script registry and releases it.
    void (*release_image)(void* context, oa::formats::cob::CobProgram& image){};
    /// Sets up a seat and its info record. Side -1 keeps the default, name may be null.
    void (*init_seat)(
        void* context, uint8_t index, uint8_t controller, int8_t side, const char* name
    ){};
    /// Resolves the seat's current player info after setup.
    KingdomsPlayerInfo& (*player_info)(void* context, const KingdomsPlayer& player){};
    /// Resolves a nonzero mission-script reference to the bank holding its saved pieces.
    oa::data::save_bank::Bank& (*saved_bank)(void* context, oa_ref32 reference){};
};

/// Closes the active map script and then releases its COB image, if any.
///
/// @param[in,out] active match script state and storage
/// @param hooks script owner and registry
void sim_close_map_script(ActiveMapScript& active, const ScriptLifetimeHooks& hooks);

/// Chooses the map script, sets up campaign seats and restores saved script state.
///
/// A test skirmish enables the scenario even with scripts disabled. A campaign
/// with no opponents receives a computer player in the second seat.
///
/// @param[in,out] active match script state and storage
/// @param[in,out] game match receiving the campaign seats
/// @param[in,out] gods appearance marks cleared on every start, second cleared for CRT or COB
/// @param schema mission selected by the match
/// @param disabled nonzero to suppress script files
/// @param test_multiscript launch switch enabling a scenario in skirmish
/// @param hooks file access, script owner and match setup
void sim_open_map_script(
    ActiveMapScript& active,
    KingdomsGame& game,
    core::pool::GodSchedule& gods,
    const ScriptSchema& schema,
    uint8_t disabled,
    uint8_t test_multiscript,
    const ScriptLifetimeHooks& hooks
);

} // namespace oa::kingdoms::sim::scenario
