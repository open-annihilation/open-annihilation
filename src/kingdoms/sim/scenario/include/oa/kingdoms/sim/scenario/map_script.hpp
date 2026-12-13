// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map script, its triggers, and the mission-script commands.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::scenario::map_script {

/// Trigger slots on one map script. A full list refuses another trigger.
inline constexpr int32_t trigger_slot_count = 16;

/// Flag on a unit the mission commands and the create callback skip.
///
/// It is not one of the named unit flags. A unit with this bit set is left
/// out of UnitCreated, TriggerHit, SetMission, Attack and Capture. SetAttribute
/// does not read it.
inline constexpr uint32_t mission_skip = 0x1000;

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

/// A world point in 16.16. y is the height.
struct WorldPoint {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// The small note handed to the order-text parser.
///
/// The lead byte is the byte of the argument pointer at bits 24..31. The
/// block is whatever the parser stores there; it is released afterwards,
/// including when the parser leaves it null.
struct OrderNote {
    uint8_t lead{};
    void* block{};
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

    /// Nonzero when the named section exists.
    int32_t (*open_section)(void* context, void* account, const char* name){};

    /// Nonzero when the named blob exists.
    int32_t (*open_blob)(void* context, void* account, const char* name){};

    /// Writes one signed number under `key`.
    void (*write_number)(void* context, void* account, const char* key, int32_t value){};

    /// Reads one signed number. `fallback` is the result when the key is absent.
    int32_t (*read_number)(void* context, void* account, const char* key, int32_t fallback){};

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
    void (*save_pieces)(void* context, MapScript& script, void* account){};

    /// Reads the script's piece state from the account.
    void (*load_pieces)(void* context, MapScript& script, void* account){};

    /// First dword of the mission record. 2 is a skirmish and 3 is a
    /// multiplayer match. Any other value places nothing.
    int32_t (*mission_kind)(void* context, const KingdomsGame& game){};

    /// Writes the marker `index` into `point` and returns nonzero when it exists.
    ///
    /// The point is three whole numbers, horizontal, height, vertical.
    int32_t (*marker_point)(
        void* context, const KingdomsGame& game, WorldPoint& point, int32_t index
    ){};

    /// Moves the view to a 16.16 point. The third number is the height and is 0
    /// for every call made here.
    void (*set_view)(void* context, int32_t x, int32_t y, int32_t z){};

    /// Octagon distance of a horizontal step and a vertical step.
    ///
    /// Both steps are signed. The result is the larger absolute step plus the
    /// smaller absolute step shifted right by 2. The whole register is compared
    /// with the radius.
    int32_t (*octagon)(void* context, int32_t step_x, int32_t step_z){};

    /// The seat a unit's seat slot refers to, or null when it has none.
    KingdomsPlayer* (*unit_seat)(void* context, const KingdomsUnit& unit){};

    /// The definition a unit's definition slot refers to, or null.
    const KingdomsUnitDef* (*unit_def)(void* context, const KingdomsUnit& unit){};

    /// The info block a seat's info slot refers to, or null.
    const KingdomsPlayerInfo* (*player_info)(void* context, const KingdomsPlayer& player){};

    /// Side number stored in the info block, used to pick the commander name.
    ///
    /// A number at or above the side-slot count ends the program. The byte
    /// sits in the unnamed run before the colour and is not read by index.
    uint8_t (*side_index)(void* context, const KingdomsPlayerInfo& info){};

    /// Unit-type id of a name. The low 16 bits are the id. Zero means no such type.
    uint32_t (*type_id)(void* context, const char* name){};

    /// Definition of a unit name, or null when the name is unknown.
    const KingdomsUnitDef* (*find_def)(void* context, const char* name){};

    /// Places one unit and returns it, or null when it cannot.
    ///
    /// The player argument is a seat index in the low byte. The type argument
    /// is a unit-type id in the low 16 bits. The five trailing numbers are
    /// 1, 1, 0, 0, 1 for every place made here.
    KingdomsUnit* (*place_unit)(
        void* context,
        uint8_t player,
        uint16_t type_id,
        int32_t x,
        int32_t y,
        int32_t z,
        int32_t mark_a,
        int32_t mark_b,
        int32_t mark_c,
        int32_t mark_d,
        int32_t mark_e
    ){};

    /// Shows the missing-start sentence. The process then ends with status 1.
    void (*show_start_error)(void* context, const char* text){};

    /// Shuffles the dwords in [begin, end). The third argument is 0.
    ///
    /// The walk starts at the second dword. Each step draws a random index
    /// among the dwords up to and including the step and swaps them.
    void (*shuffle_starts)(void* context, int32_t* begin, int32_t* end, int32_t unused){};

    /// Nonnegative difference of two audio fields on the mission object.
    ///
    /// The object is the reference at KingdomsGame::mission_object. The
    /// result is the dword at byte 0x10 minus the dword at byte 0x14, or 0
    /// when that difference is negative. A 0 drops a cue whose kind is 0 or 1.
    int32_t (*sound_gap)(void* context, const KingdomsGame& game){};

    /// Plays a named sound. `kind` is the low 3 bits of the cue. The third
    /// argument is 0 and the fourth is the volume 0x7f.
    void (*play_named_sound)(
        void* context, const char* name, int32_t kind, int32_t zero, int32_t volume
    ){};

    /// Snaps an immobile footprint onto a cell and stores the height.
    ///
    /// When the definition's movement code is not 0, the point is left as it
    /// stands. Otherwise each horizontal 16.16 position is pulled back by the
    /// footprint times half a cell, pushed forward by half a cell, and shifted
    /// down by one cell. The stored position is the footprint plus twice that
    /// cell, times half a cell. The height becomes the footprint height with
    /// the height byte in the integer half.
    void (*snap_immobile)(void* context, const KingdomsUnitDef& def, WorldPoint& point){};

    /// Kills the units on seats that are still playing. No arguments.
    void (*kill_units)(void* context){};

    /// Parses the order text that follows the command word.
    void (*parse_order)(void* context, KingdomsUnit& unit, const char* text, OrderNote& note){};

    /// Chooses an order script. The first byte of the returned text is the
    /// order mark. A null return ends the program. `lead` points at the byte
    /// taken from the argument pointer.
    const uint8_t* (*choose_order)(
        void* context,
        uint8_t* lead,
        int32_t kind,
        KingdomsUnit* attacker,
        KingdomsUnit* target,
        int32_t zero_a,
        int32_t zero_b
    ){};

    /// Issues the chosen order when the order mark is nonzero.
    ///
    /// `lead` is that mark. The number after it is 1. Six zeros follow the target.
    void (*issue_order)(
        void* context,
        uint8_t lead,
        int32_t one,
        KingdomsUnit* attacker,
        KingdomsUnit* target,
        int32_t zero_a,
        int32_t zero_b,
        int32_t zero_c,
        int32_t zero_d,
        int32_t zero_e,
        int32_t zero_f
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

    /// Stores `value` into `current`, then replaces it with `limit` when the
    /// value compares greater and the compare is ordered. An unordered value
    /// keeps the stored bits.
    void (*clamp_current)(void* context, float& current, float limit, float value){};

    /// Rebuilds line of sight after the map view is turned off.
    void (*refresh_sight)(void* context){};

    /// Finishes multiplayer start placement. The arguments are 6 and 3.
    void (*finish_starts)(void* context, int32_t first, int32_t second){};

    /// Clears the command words. The count becomes 0.
    void (*clear_tokens)(void* context, CommandWords& words){};

    /// Splits `line` into words. A null `end` stops at the terminating NUL.
    void (*tokenize)(void* context, CommandWords& words, const char* line, const char* end){};

    /// Word `index`, or `fallback` when the index is outside the count.
    const char* (*token)(
        void* context, const CommandWords& words, int32_t index, const char* fallback
    ){};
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
/// @param hooks octagon distance, used only when the radius is nonzero
/// @return true when the unit is inside
[[nodiscard]] bool
unit_in_trigger(const TriggerRect& rect, const KingdomsUnit& unit, const MapScriptHooks& hooks);

/// Reads PosX, PosZ, FarCornerX, FarCornerZ and Radius, in that order.
///
/// Each missing key reads as 0. The four corners keep the low 16 bits. The
/// radius keeps the whole value.
///
/// @param rect trigger to fill
/// @param account save account
/// @param hooks number reader
/// @return `rect`
TriggerRect& sim_load_trigger_rect(TriggerRect& rect, void* account, const MapScriptHooks& hooks);

/// Writes PosX, PosZ, FarCornerX, FarCornerZ and Radius, in that order.
///
/// Each corner is widened from its signed cell. The radius is written whole.
///
/// @param rect trigger to write
/// @param account save account
/// @param hooks number writer
void sim_save_trigger_rect(const TriggerRect& rect, void* account, const MapScriptHooks& hooks);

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
/// @param hooks section, blob, piece and trigger writers
void sim_save_map_script(MapScriptHolder& holder, void* account, const MapScriptHooks& hooks);

/// Marks the holder loaded. When both MapScript and MapScriptData exist,
/// reads the piece state and the triggers.
///
/// @param holder holder to fill
/// @param account save account
/// @param hooks section, blob, piece and trigger readers
void sim_load_map_script(MapScriptHolder& holder, void* account, const MapScriptHooks& hooks);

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
/// process with status 1. A found marker stores the low byte of the start
/// number as that seat's roster mark and places the seat's commander. When
/// the seat is the local seat, the view moves to the marker's high halves
/// minus half of the map origin's stored bits.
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
/// then by 80, with the height 0. A seat whose status is 1 replaces the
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
/// zero, is not 0. Kind is anything else places nothing.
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
/// @param hooks script calls and the octagon test
void sim_script_unit_created(MapScript& script, KingdomsUnit& unit, const MapScriptHooks& hooks);

/// Writes each filled trigger as section Trigger%i, with i the slot index.
///
/// An empty slot is skipped. The section open's result is not checked.
///
/// @param script map script
/// @param account save account
/// @param hooks section opener and the rectangle writer
void sim_save_map_triggers(const MapScript& script, void* account, const MapScriptHooks& hooks);

/// Reads Trigger0 through Trigger15.
///
/// The count is cleared first. A missing section leaves that slot as it was
/// and does not count it. A present section fills the slot and counts it.
///
/// @param script map script
/// @param account save account
/// @param hooks section opener and the rectangle reader
void sim_load_map_triggers(MapScript& script, void* account, const MapScriptHooks& hooks);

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
/// @quirk SetMission's note starts with bits 24..31 of the argument pointer.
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
