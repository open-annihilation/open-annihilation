// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map script, its triggers, and the mission-script commands.
#pragma once

#include "oa/base/layout.h"
#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::scenario::mission_end {
struct EndLists;
}

namespace oa::kingdoms::sim::scenario::map_script {

/// Trigger slots on one map script. A full list refuses another trigger.
inline constexpr int32_t trigger_slot_count = 16;

/// Flag on a unit the mission commands and the create callback skip.
///
/// It is not one of the named unit flags. A unit with this bit set is left
/// out of UnitCreated, TriggerHit, SetMission, Attack and Capture. SetAttribute
/// does not read it.
inline constexpr uint32_t mission_skip = 0x1000;

/// What the corner a script puts the view at follows from.
enum class ViewOrigin : uint8_t {
    start,       ///< a start point, which the window is centred on
    half_window, ///< no start point: half the window's size on each axis
    map_corner,  ///< no start point: the map's own corner
};

/// One map trigger.
///
/// A radius of 0 is an inclusive rectangle from the origin to the far corner.
/// A nonzero radius is an octagon around the origin, and the far corner is
/// then not read. Sixteen of these sit on the map script.
struct TriggerRect {
    int16_t origin_x{};
    int16_t origin_z{};
    int16_t far_x{};
    int16_t far_z{};
    int32_t radius{};
};

OA_ASSERT_SIZE(TriggerRect, 12);
OA_ASSERT_OFFSET(TriggerRect, origin_x, 0);
OA_ASSERT_OFFSET(TriggerRect, origin_z, 2);
OA_ASSERT_OFFSET(TriggerRect, far_x, 4);
OA_ASSERT_OFFSET(TriggerRect, far_z, 6);
OA_ASSERT_OFFSET(TriggerRect, radius, 8);

/// Words of one mission command.
///
/// The command line is split into at most command_word_limit words. The count
/// is how many of `words` are filled. SetAttribute runs only when the count is
/// 2. A word index outside that count is the empty fallback, not a word.
inline constexpr int32_t command_word_limit = 128;

struct CommandWords {
    int32_t count{};
    std::array<const char*, command_word_limit> words{};
};

/// The map script: its triggers and how many sections were stored.
///
/// Each slot has its own rectangle. `trigger_filled` is nonzero when that
/// slot holds one. `trigger_count` counts stores, including a store into a
/// slot that was already empty of a previous rectangle. The count stops at
/// trigger_slot_count.
struct MapScript {
    std::array<TriggerRect, trigger_slot_count> triggers{};
    std::array<uint8_t, trigger_slot_count> trigger_filled{};
    int32_t trigger_count{};
    /// Height at which the last Create in this run of the script placed a
    /// building. Create finds no height for a unit that moves, and hands it
    /// this one. SetMission clears it, and every tick starts from zero.
    int32_t create_height{};
};

/// The holder a match keeps for its map script.
///
/// `loaded` is set when a map script is read and cleared when the holder is
/// prepared. The start callback and the skirmish start placement both do
/// nothing while it is set.
struct MapScriptHolder {
    uint8_t loaded{};
    MapScript script{};
};

/// An eight-byte value the mission script reads or writes.
struct ScriptValue {
    uint32_t first{};
    uint32_t second{};
};

/// Calls the map script makes into the rest of the match.
///
/// A function pointer that is null ends the program and names the call. The
/// program has no path that skips a call it has reached. Results are the
/// whole register unless the comment says the low byte.
struct MapScriptHooks {
    void* context{};

    /// Match units, mission header, runtime seed and sight state.
    core::units::UnitEnv* units{};
    /// Resolved per-seat sight maps and the shared word grid.
    const visibility::SightBuffers* sight_buffers{};
    /// Death notifications for Kill.
    const core::pool::DeathHooks* deaths{};
    /// Footprint heights for Create.
    const map::CellHeightHooks* heights{};
    /// Order choice and queue state for Attack.
    orders::OrderQueueEnv* queue{};
    /// Order reader and its mission coordinate scale for SetMission.
    const orders::OrderTextHooks* order_text{};
    /// Optional return channel for the command interpreter to halt a missing service.
    const char** missing_command{};
    int32_t mission_scale{};
    /// Resolved build lists indexed by unit type.
    std::span<const std::span<const int16_t>> build_lists{};

    /// Prepares the script owner with the title.
    void (*init_script)(void* context, MapScript& script, const char* title){};

    /// Attaches the script to the match's script registry.
    void (*alloc_script_state)(void* context, MapScript& script, void* registry){};

    /// Runs one named script entry.
    ///
    /// The three numbers after the name are the fixed prefix. The four that
    /// follow are the entry's own arguments. The result is not used.
    void (*invoke)(
        void* context,
        MapScript& script,
        const char* name,
        int32_t prefix_a,
        int32_t prefix_b,
        int32_t prefix_c,
        int32_t arg0,
        int32_t arg1,
        int32_t arg2,
        int32_t arg3
    ){};

    /// Writes the script's piece state into the account.
    void (*save_pieces)(void* context, MapScript& script, oa::data::save_bank::Bank* account){};

    /// Reads the script's piece state from the account.
    void (*load_pieces)(void* context, MapScript& script, oa::data::save_bank::Bank* account){};

    /// Writes the marker `index` into `point` and returns nonzero when it exists.
    ///
    /// The point is three whole numbers, horizontal, height, vertical.
    int32_t (*marker_point)(
        void* context, const KingdomsGame& game, map::CellPoint& point, int32_t index
    ){};

    /// Moves the view to whole map coordinates. A zero glide moves immediately.
    void (*set_view)(void* context, int32_t x, int32_t y, int32_t glide, ViewOrigin origin){};

    /// The seat a unit's seat slot refers to, or null when it has none.
    KingdomsPlayer* (*unit_seat)(void* context, const KingdomsUnit& unit){};

    /// The definition a unit's definition slot refers to, or null.
    const KingdomsUnitDef* (*unit_def)(void* context, const KingdomsUnit& unit){};

    /// The info block a seat's info slot refers to, or null.
    const KingdomsPlayerInfo* (*player_info)(void* context, const KingdomsPlayer& player){};

    /// Unit-type id of a name. The low 16 bits are the id. Zero means no such type.
    uint32_t (*type_id)(void* context, const char* name){};

    /// Definition of a unit name, or null when the name is unknown.
    const KingdomsUnitDef* (*find_def)(void* context, const char* name){};

    /// Shows the missing-start sentence. The process then ends with status 1.
    void (*show_start_error)(void* context, const char* text){};

    /// Nonnegative difference of two audio fields on the mission object.
    ///
    /// The object is the reference at KingdomsGame::mission_object.
    /// A zero gap drops a cue whose kind is 0 or 1.
    int32_t (*sound_gap)(void* context, const KingdomsGame& game){};

    /// Plays a named sound. `kind` is the low 3 bits of the cue. The third
    /// argument is 0 and the fourth is the volume 0x7f.
    void (*play_named_sound)(
        void* context, const char* name, int32_t kind, int32_t zero, int32_t volume
    ){};

    /// Opens a mission-script value. `mode` is 0 for a write and 1 for a read.
    void (*open_value)(void* context, ScriptValue& value, int32_t mode, const char* name){};

    /// Writes or reads one named value.
    ///
    /// A write passes the argument pointer as `slot` and 0 as `extra`. A read
    /// passes the address of the argument count as `slot` and the first
    /// argument as `extra`, and stores the value through `slot`.
    void (*transfer_value)(
        void* context, ScriptValue& value, const char* token, void* slot, int32_t extra
    ){};

    /// Closes the mission-script value.
    void (*close_value)(void* context, ScriptValue& value){};

    /// Blends the saved view toward a shake. The second number is
    /// (argument * 30) / 1000, the product kept to 32 bits before the division.
    void (*blend_view)(void* context, int32_t first, int32_t frames){};

    /// Gives the unit to another seat. The third argument is 0. The low 16
    /// bits of the result are returned.
    uint32_t (*convert_unit)(
        void* context, KingdomsUnit& unit, KingdomsPlayer& seat, int32_t zero
    ){};

    /// Finishes multiplayer start placement. The arguments are 6 and 3.
    void (*finish_starts)(void* context, int32_t first, int32_t second){};

    /// Splits `line` into words. A null `end` stops at the terminating NUL.
    void (*tokenize)(void* context, CommandWords& words, const char* line, const char* end){};
};

/// Names of the map-script routines declared here that have no body yet.
///
/// @return an empty list; every routine of this unit has a body
[[nodiscard]] inline std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

/// Stores a rectangle and clears the radius.
///
/// The low half of `origin` is origin_x and the high half is origin_z. `far`
/// is stored the same way into the far corner. The radius becomes 0.
///
/// @param rect trigger to write
/// @param origin packed origin cell
/// @param far packed far cell
void store_trigger_rectangle(TriggerRect& rect, uint32_t origin, uint32_t far) noexcept;

/// Stores an origin and a radius. The far corner is left as it was.
///
/// @param rect trigger to write
/// @param origin packed origin cell
/// @param radius radius; zero means the far corner is the test instead
void store_trigger_radius(TriggerRect& rect, uint32_t origin, int32_t radius) noexcept;

/// Reports whether the unit's cell lies in the trigger.
///
/// A nonzero radius asks the octagon distance of the cell minus the origin
/// and keeps the unit when that distance is less than or equal to the radius.
/// A zero radius keeps the unit when its cell is inside the origin and the
/// far corner, inclusive, compared as signed cells.
///
/// @param rect trigger
/// @param unit unit whose cell is tested
/// @return true when the unit is inside
[[nodiscard]] bool unit_in_trigger(const TriggerRect& rect, const KingdomsUnit& unit);

/// Reads PosX, PosZ, FarCornerX, FarCornerZ and Radius, in that order.
///
/// Each missing key reads as 0. The four corners keep the low 16 bits. The
/// radius keeps the whole value.
///
/// @param rect trigger to fill
/// @param account save account
/// @return `rect`
TriggerRect& sim_load_trigger_rect(TriggerRect& rect, oa::data::save_bank::Bank* account);

/// Writes PosX, PosZ, FarCornerX, FarCornerZ and Radius, in that order.
///
/// Each corner is widened from its signed cell. The radius is written whole.
///
/// @param rect trigger to write
/// @param account save account
void sim_save_trigger_rect(const TriggerRect& rect, oa::data::save_bank::Bank* account);

/// Prepares the map script: the title is stored, and every trigger slot is cleared.
///
/// @param script script to prepare
/// @param title title text
/// @param hooks script-owner preparation
/// @return `script`
MapScript& prepare_map_script(MapScript& script, const char* title, const MapScriptHooks& hooks);

/// Prepares a holder and attaches its script to `registry`.
///
/// The loaded mark is cleared. The script is the one inside the holder, so
/// there is no separate allocation and no failed allocation.
///
/// @param holder holder to prepare
/// @param registry script registry
/// @param hooks title preparation and the registry attach
/// @return `holder`
MapScriptHolder&
sim_create_map_script(MapScriptHolder& holder, void* registry, const MapScriptHooks& hooks);

/// Writes the MapScript section, the MapScriptData blob, the piece state and
/// the triggers. Neither open result is checked.
///
/// @param holder holder whose script is written
/// @param account save account
/// @param hooks piece state writer
void sim_save_map_script(
    MapScriptHolder& holder, oa::data::save_bank::Bank* account, const MapScriptHooks& hooks
);

/// Marks the holder loaded. When both MapScript and MapScriptData exist,
/// reads the piece state and the triggers.
///
/// @param holder holder to fill
/// @param account save account
/// @param hooks piece state reader
void sim_load_map_script(
    MapScriptHolder& holder, oa::data::save_bank::Bank* account, const MapScriptHooks& hooks
);

/// Tells the map script that a unit was destroyed.
///
/// The entry is UnitDestroyed. The prefix is 0, 1, 1 and the first argument
/// is the unit's slot. The other three arguments are 0.
///
/// @param holder holder whose script is called
/// @param unit destroyed unit
/// @param hooks script call
void sim_script_unit_destroyed(
    MapScriptHolder& holder, const KingdomsUnit& unit, const MapScriptHooks& hooks
);

/// Runs the map script's Start entry and recenters the view, unless the
/// holder is already loaded.
///
/// The prefix is 0, 1, 1. The first argument is the local seat's roster mark.
/// The view is the marker for that mark, its high halves minus half of the
/// map origin's stored bits, or 0, 0, 0 when the marker is missing.
///
/// @param holder holder whose script is called
/// @param game match
/// @param hooks script call, marker and view
void sim_script_map_start(MapScriptHolder& holder, KingdomsGame& game, const MapScriptHooks& hooks);

/// Places one player's starting unit.
///
/// The start number selects the marker. A missing marker shows
/// "Error: Could not find start position number %i on the map!" and ends the
/// process with status 1. After finding the marker, the seat's current player
/// info selects the side and its commander. The low byte of the start number
/// becomes the roster mark before placement. For the local seat, the view
/// moves to the high halves minus half of the map origin's stored bits.
///
/// @param game match
/// @param player_index seat index
/// @param start_number marker number
/// @param hooks marker, type, placement, the error, and the view
void sim_place_player_start(
    KingdomsGame& game, int32_t player_index, int32_t start_number, const MapScriptHooks& hooks
);

/// Places the starting units for a multiplayer match or a skirmish.
///
/// Kind 3 walks the ten seats. A seat that is in use, whose status is 1 or 2,
/// and whose info does not have the open bit, takes the marker in its roster
/// mark. A missing marker is a random cell inset by 160 from the map size and
/// then by 80, with the height 0. Once the point is known, the seat's current
/// player info selects the commander. A seat whose status is 1 replaces the
/// remembered view point; the last such seat wins. The local seat's open bit
/// then either turns mapping and line of sight off and looks from half the
/// map origin, or looks from the remembered point. The view move is followed
/// by the finish call with 6 and 3.
///
/// Kind 2 does nothing when the holder is loaded. Otherwise each seat that is
/// in use, whose status is 1, 2 or 3, and whose index is not 10, receives the
/// next start number. The numbers are 0, 1, 2, ... in seat order. When random
/// starts are on, those numbers are shuffled whenever more than two seats
/// qualify, and otherwise when a random draw times 2, divided by 32768 toward
/// zero, is not 0. Each number after the first swaps with an earlier one,
/// selected by a fresh runtime draw modulo the current index. Other kinds
/// place nothing.
///
/// @param holder holder; its loaded mark gates a skirmish
/// @param game match
/// @param settings match settings
/// @param minstd_state generator word stepped for a missing multiplayer marker
/// @param hooks the calls listed above
/// @quirk When no seat has status 1, the remembered view point is started at
///        zero. The match leaves that point uninitialized.
void place_match_starts(
    MapScriptHolder& holder,
    KingdomsGame& game,
    KingdomsMatchSettings& settings,
    uint32_t& minstd_state,
    const MapScriptHooks& hooks
);

/// Tells the map script that a unit appeared, and that it entered a trigger.
///
/// The unit must be alive, must lack the mission-skip bit, and its build
/// remainder must be zero of either sign or not a number. The first time
/// those hold, the armed trigger bit is set and UnitCreated runs with prefix
/// 0, 1, 2, the slot, the seat byte, and two zeros. Each filled trigger whose
/// bit is clear and whose area contains the unit sets that bit and runs
/// TriggerHit with prefix 0, 1, 3, the slot index, the unit slot, the seat
/// byte, and a zero. Empty slots do not consume the remaining count. The walk
/// stops at the sixteenth slot or when the remaining count of filled slots
/// reaches 0.
///
/// @param script map script
/// @param unit unit that appeared
/// @param hooks script calls
void sim_script_unit_created(MapScript& script, KingdomsUnit& unit, const MapScriptHooks& hooks);

/// Writes each filled trigger as section Trigger%i, with i the slot index.
///
/// An empty slot is skipped. The section open's result is not checked.
///
/// @param script map script
/// @param account save account
void sim_save_map_triggers(const MapScript& script, oa::data::save_bank::Bank* account);

/// Reads Trigger0 through Trigger15.
///
/// The count is cleared first. A missing section leaves that slot as it was
/// and does not count it. A present section fills the slot and counts it.
///
/// @param script map script
/// @param account save account
void sim_load_map_triggers(MapScript& script, oa::data::save_bank::Bank* account);

/// Plays a mission cue, or drops it.
///
/// When the low 3 bits of `kind` are 0 or 1 and the sound gap is 0, nothing
/// is played. Otherwise the name is played with those 3 bits, a zero, and
/// volume 0x7f. The result is always 0.
///
/// @param game match, read for the sound gap
/// @param name sound name
/// @param kind cue kind
/// @param hooks sound gap and the player
/// @return 0
int32_t play_mission_cue(
    const KingdomsGame& game, const char* name, int32_t kind, const MapScriptHooks& hooks
);

/// Applies a map script's result, sight setting or custom score.
/// @param[in,out] game the match and its player scores
/// @param[in,out] settings current mapping and line of sight
/// @param[in,out] lists victory and defeat state for this mission
/// @param selector setting requested by the map
/// @param value result, switch or score
/// @param hooks unit pool and sight services
void cob_set_mission_value(
    KingdomsGame& game,
    KingdomsMatchSettings& settings,
    mission_end::EndLists& lists,
    int32_t selector,
    int32_t value,
    const MapScriptHooks& hooks
);

/// Reads a map script value from the live match.
/// @param game match clock, seats and map size
/// @param settings sight and mapping options
/// @param units slot zero through the last allowable slot
/// @param selector value requested by the map
/// @param first player, marker or unit number
/// @param hooks marker and player information
/// @return the requested word or zero, except a missing unit's seat is ten
[[nodiscard]] uint32_t cob_get_mission_value(
    KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    std::span<KingdomsUnit> units,
    int32_t selector,
    int32_t first,
    const MapScriptHooks& hooks
);

/// Runs one mission-script command.
///
/// The command word is the first word of `command`. An unknown command
/// returns 0. Create returns the new unit's slot, or 0. ReadValue returns the
/// value written over `argc`. GetUtype returns the type id. Capture returns
/// the convert result. SetTrigger returns the slot index. Every other command
/// returns 0.
///
/// @param script map script
/// @param game match
/// @param units units from the first live unit through the last, inclusive
/// @param command command line
/// @param argc argument count; ReadValue replaces it with the value it read
/// @param argv argument words
/// @param hooks the calls the command reaches
/// @return the command's result
/// @quirk Create passes height 0 when the snap leaves the point unwritten.
///        The match leaves that height uninitialized.
[[nodiscard]] uint32_t sim_exec_mission_command(
    MapScript& script,
    KingdomsGame& game,
    std::span<KingdomsUnit> units,
    const char* command,
    int32_t& argc,
    uint32_t* argv,
    const MapScriptHooks& hooks
);

} // namespace oa::kingdoms::sim::scenario::map_script
