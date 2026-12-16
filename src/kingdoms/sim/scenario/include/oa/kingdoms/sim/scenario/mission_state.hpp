// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Selecting a match, handling mission events and releasing mission storage.
#pragma once

#include "oa/base/rand15.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/ai/profile.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/map/areas.hpp"
#include "oa/kingdoms/sim/scenario/map_script.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"

#include <array>
#include <span>
#include <stdint.h>
#include <string_view>
#include <utility>

namespace oa::kingdoms::sim::scenario::mission_state {

/// Lists missing match operations. Session restoration belongs to the application.
///
/// @return the names of operations without a body
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

#pragma pack(push, 1)

/// The match controls before the lobby's name list.
struct LobbyFields {
    uint8_t before_delay[4]{};
    uint32_t delay{};
    uint8_t after_delay[4]{};
    uint8_t active{};
    uint8_t after_active[8]{};
};

/// The campaign's selected definition tree.
struct MissionTree {
    oa_ref32 root{};
    oa_ref32 section{};
    oa_ref32 key{};
};

/// The mission and its three arrays of placements.
struct Mission {
    core::units::MissionHeader header{};
    char campaign_name[256]{};
    char strings[9][256]{}; ///< mission paths, including the scripts and AI profile
    oa_ref32 archive{};
    oa_ref32 document{};
    int32_t mission_file_size{};
    MissionTree tree{};
    char mission_name[256]{};
    char map_name[256]{};
    oa_ref32 briefing{}; ///< the text owned by the selected mission
    int32_t mission_index{};
    uint32_t selection_flags{};
    uint8_t before_description[4]{};
    char description[128]{};
    char kingdom[128]{};
    uint8_t after_kingdom{};
    int32_t min_wind{};
    int32_t max_wind{};
    float tidal_strength{};
    int32_t lava_world{};
    int32_t no_sea_level_trigger{};
    int32_t water_does_damage{};
    int32_t water_damage{};
    int32_t has_scenario{};
    ScenarioSeat seats[OA_KINGDOMS_PLAYER_COUNT]{};
    int32_t cell_scale{};
    uint8_t before_placements[8]{};
    oa_ref32 units{};
    uint32_t unit_count{};
    oa_ref32 rules{};
    uint32_t rule_count{};
    oa_ref32 features{};
    uint32_t feature_count{};
    uint8_t after_placements[0x100]{};
};

/// A half-open array of references and the end of its reserved storage.
struct RefRange {
    oa_ref32 begin{};
    oa_ref32 end{};
    oa_ref32 limit{};
};

/// Stack storage grows in blocks. The index gives each element its own slot.
struct StackAlloc {
    oa_ref32 methods{};
    uint8_t before_blocks[4]{};
    RefRange blocks{};
    oa_ref32 index{};
    uint32_t stride{};
    uint32_t capacity{};
};

/// One list of objects updated for a seat.
struct SeatSlot {
    uint8_t tag{};
    uint8_t padding[3]{};
    RefRange objects{};
};

/// Each playing seat owns one list. The spare player has none.
struct SeatSlots {
    SeatSlot seats[OA_KINGDOMS_PLAYER_COUNT]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(LobbyFields, 0x15);
OA_ASSERT_OFFSET(LobbyFields, before_delay, 0);
OA_ASSERT_OFFSET(LobbyFields, delay, 4);
OA_ASSERT_OFFSET(LobbyFields, after_delay, 8);
OA_ASSERT_OFFSET(LobbyFields, active, 12);
OA_ASSERT_OFFSET(LobbyFields, after_active, 13);
OA_ASSERT_SIZE(MissionTree, 12);
OA_ASSERT_OFFSET(MissionTree, root, 0);
OA_ASSERT_OFFSET(MissionTree, section, 4);
OA_ASSERT_OFFSET(MissionTree, key, 8);
OA_ASSERT_SIZE(Mission, 0xee9);
OA_ASSERT_OFFSET(Mission, header, 0);
OA_ASSERT_OFFSET(Mission, campaign_name, 4);
OA_ASSERT_OFFSET(Mission, strings, 0x104);
OA_ASSERT_OFFSET(Mission, archive, 0xa04);
OA_ASSERT_OFFSET(Mission, document, 0xa08);
OA_ASSERT_OFFSET(Mission, mission_file_size, 0xa0c);
OA_ASSERT_OFFSET(Mission, tree, 0xa10);
OA_ASSERT_OFFSET(Mission, mission_name, 0xa1c);
OA_ASSERT_OFFSET(Mission, map_name, 0xb1c);
OA_ASSERT_OFFSET(Mission, briefing, 0xc1c);
OA_ASSERT_OFFSET(Mission, mission_index, 0xc20);
OA_ASSERT_OFFSET(Mission, selection_flags, 0xc24);
OA_ASSERT_OFFSET(Mission, before_description, 0xc28);
OA_ASSERT_OFFSET(Mission, description, 0xc2c);
OA_ASSERT_OFFSET(Mission, kingdom, 0xcac);
OA_ASSERT_OFFSET(Mission, after_kingdom, 0xd2c);
OA_ASSERT_OFFSET(Mission, min_wind, 0xd2d);
OA_ASSERT_OFFSET(Mission, max_wind, 0xd31);
OA_ASSERT_OFFSET(Mission, tidal_strength, 0xd35);
OA_ASSERT_OFFSET(Mission, lava_world, 0xd39);
OA_ASSERT_OFFSET(Mission, no_sea_level_trigger, 0xd3d);
OA_ASSERT_OFFSET(Mission, water_does_damage, 0xd41);
OA_ASSERT_OFFSET(Mission, water_damage, 0xd45);
OA_ASSERT_OFFSET(Mission, has_scenario, 0xd49);
OA_ASSERT_OFFSET(Mission, seats, 0xd4d);
OA_ASSERT_OFFSET(Mission, cell_scale, 0xdc5);
OA_ASSERT_OFFSET(Mission, before_placements, 0xdc9);
OA_ASSERT_OFFSET(Mission, units, 0xdd1);
OA_ASSERT_OFFSET(Mission, unit_count, 0xdd5);
OA_ASSERT_OFFSET(Mission, rules, 0xdd9);
OA_ASSERT_OFFSET(Mission, rule_count, 0xddd);
OA_ASSERT_OFFSET(Mission, features, 0xde1);
OA_ASSERT_OFFSET(Mission, feature_count, 0xde5);
OA_ASSERT_OFFSET(Mission, after_placements, 0xde9);
OA_ASSERT_SIZE(RefRange, 12);
OA_ASSERT_OFFSET(RefRange, begin, 0);
OA_ASSERT_OFFSET(RefRange, end, 4);
OA_ASSERT_OFFSET(RefRange, limit, 8);
OA_ASSERT_SIZE(StackAlloc, 32);
OA_ASSERT_OFFSET(StackAlloc, methods, 0);
OA_ASSERT_OFFSET(StackAlloc, before_blocks, 4);
OA_ASSERT_OFFSET(StackAlloc, blocks, 8);
OA_ASSERT_OFFSET(StackAlloc, index, 20);
OA_ASSERT_OFFSET(StackAlloc, stride, 24);
OA_ASSERT_OFFSET(StackAlloc, capacity, 28);
OA_ASSERT_SIZE(SeatSlot, 16);
OA_ASSERT_OFFSET(SeatSlot, tag, 0);
OA_ASSERT_OFFSET(SeatSlot, padding, 1);
OA_ASSERT_OFFSET(SeatSlot, objects, 4);
OA_ASSERT_SIZE(SeatSlots, 160);
OA_ASSERT_OFFSET(SeatSlots, seats, 0);

/// The owner's free stack has one slot per block reserved in its arena.
/// A block returned here can be reused without changing its reference.
struct FreeBlocks {
    std::span<oa_ref32> slots{};
    size_t count{};
};

/// The match reserves one table. Zero means the reservation is unavailable.
/// Each span starts at the corresponding list's first object reference.
struct SeatStore {
    oa_ref32 available{};
    SeatSlots table{};
    std::span<oa_ref32> objects[OA_KINGDOMS_PLAYER_COUNT]{};
};

/// Calls into the console and the mission-end rules. A missing call stops play by name.
struct CommandHooks {
    void* context{};
    /// Reads a signed decimal word from the tokens, or the fallback when absent.
    int32_t (*token_int)(
        void*, const ai::profile::ProfileTokens&, int32_t index, int32_t fallback
    ){};
    /// Clears the enabled word of the mission-end object.
    void (*disable_end)(void*, oa_ref32 mission_end){};
};

/// Services needed to enter a match. A missing call stops play by name.
struct MatchHooks {
    void* context{};
    /// Selects the mission of this kind on the game, replacing a different one.
    void (*select_kind)(void*, int32_t kind){};
    /// Resolves a player information reference to its writable record.
    KingdomsPlayerInfo& (*player_info)(void*, oa_ref32 info){};
    /// Opens the named campaign on the selected mission.
    void (*campaign)(void*, oa_ref32 mission, const char* name){};
    /// Resets all eleven players and their information records.
    void (*reset_roster)(void*){};
    /// Forwards the local player and its colour to the lobby.
    void (*player_colour)(void*, KingdomsPlayer& player, uint8_t colour){};
    /// Sends changed setup records after clearing the roster.
    void (*send_setup)(void*){};
    ai::knowledge::AiNameHooks names{};
    map::MapListHooks maps{};
};

/// Mission owners. A missing call stops play by name when reached.
struct MissionHooks {
    void* context{};
    /// Releases both sets of lists on the mission-end object.
    void (*free_end_lists)(void*, oa_ref32 mission_end){};
    /// Releases the placements and mission file, clearing their slots.
    void (*clear_placements)(void*, Mission&){};
    /// Removes the mission archive from the mounted files.
    void (*unmount)(void*, oa_ref32 archive){};
    /// Destroys the campaign tree and clears its selection.
    void (*close_tree)(void*, MissionTree&){};
};

/// Object-specific cleanup for the per-seat lists.
struct SeatHooks {
    void* context{};
    /// Destroys the object, releasing its storage when requested. Null stops play by name.
    void (*destroy)(void*, oa_ref32 object, uint32_t release){};
};

/// Removes all live units or those of the selected player, then disables the end check.
///
/// @param[in,out] match unit pool and death handling
/// @param tokens command and optional player number
/// @param hooks word reader and mission-end control
void sim_command_kill_side(
    combat::Announcements& match,
    const ai::profile::ProfileTokens& tokens,
    const CommandHooks& hooks
);

/// Selects the mission kind and resets seat colours before loading the lobby names.
///
/// @param[in,out] game match with eleven player records
/// @param[in,out] lobby match controls and list of computer names
/// @param kind campaign, skirmish or multiplayer selector
/// @param[in,out] roster setup words for the ten players and the spare player
/// @param names reserved computer-name storage
/// @param[in,out] seed match random stream
/// @param hooks mission, lobby and file services
void sim_open_match_kind(
    KingdomsGame& game,
    ai::knowledge::AiNameList& lobby,
    int32_t kind,
    std::span<uint32_t, OA_KINGDOMS_PLAYER_RECORD_COUNT> roster,
    ai::knowledge::AiNameStore names,
    uint32_t& seed,
    const MatchHooks& hooks
);

/// Releases the end checks, placements, archive and campaign tree in that order.
///
/// @param[in,out] game match whose end checks are cleared
/// @param[in,out] mission mission being closed
/// @param[in,out] free blocks available to the match
/// @param hooks owners of the lists, files and tree
void sim_release_mission_blocks(
    KingdomsGame& game, Mission& mission, FreeBlocks& free, const MissionHooks& hooks
);

/// Closes the active mission and clears its reference.
///
/// @param[in,out] game match holding the mission
/// @param[in,out] mission resolved active mission, unused if the game holds none
/// @param[in,out] free blocks available to the match
/// @param hooks owners of the lists, files and tree
void sim_free_mission(
    KingdomsGame& game, Mission& mission, FreeBlocks& free, const MissionHooks& hooks
);

/// Passes a newly created unit to the holder's script.
///
/// @param[in,out] holder map script and load state
/// @param[in,out] unit unit whose trigger bits may change
/// @param hooks script calls
void sim_forward_unit_created(
    map_script::MapScriptHolder& holder, KingdomsUnit& unit, const map_script::MapScriptHooks& hooks
);

/// Shuffles the start numbers in place using one draw per entry after the first.
///
/// @param[in,out] numbers start numbers in seat order
/// @param[in,out] seed match random stream
/// @quirk Each swap chooses a strictly earlier entry.
inline void sim_shuffle_dword_span(std::span<int32_t> numbers, uint32_t& seed) noexcept {
    constexpr uint32_t draw_bits = 15;
    constexpr uint32_t mask = oa::base::rand15::kRand15Max;
    for (uint32_t i = 1; i < numbers.size(); ++i) {
        uint32_t draw = static_cast<uint32_t>(oa::base::rand15::rand15_step(&seed));
        for (uint32_t range = mask; range < i; range = (range << draw_bits) | mask)
            draw = (draw << draw_bits) | mask;
        std::swap(numbers[i], numbers[draw % i]);
    }
}

/// Releases the index and removes blocks from the front of the stack's list.
///
/// @param[in,out] stack stack whose block range shrinks
/// @param entries writable references starting at the first block
/// @param[in,out] free blocks available to the match
void sim_free_stack_blocks(StackAlloc& stack, std::span<oa_ref32> entries, FreeBlocks& free);

/// Restores the stack's own methods, drains the stack and releases the list buffer.
///
/// @param[in,out] stack stack being closed
/// @param methods reference to the base stack operations
/// @param entries writable references starting at the first block
/// @param[in,out] free blocks available to the match
void sim_teardown_stack_alloc(
    StackAlloc& stack, oa_ref32 methods, std::span<oa_ref32> entries, FreeBlocks& free
);

/// Initializes ten empty seat lists without touching their padding.
///
/// @param[out] table reserved table of seat lists
/// @param reference table reference whose upper byte tags the lists
/// @return the table reference
[[nodiscard]] oa_ref32 sim_clear_seat_slots(SeatSlots& table, oa_ref32 reference) noexcept;

/// Destroys seat objects in list order and returns their buffers in reverse seat order.
///
/// @param[in,out] store seat table and its list buffers
/// @param[in,out] free blocks available to the match
/// @param hooks object destruction
void sim_release_seat_slots(SeatStore& store, FreeBlocks& free, const SeatHooks& hooks);

/// Takes the match's seat table and clears the game slot if none is available.
///
/// @param[in,out] game match receiving the table reference
/// @param[in,out] store reserved seat table
void sim_alloc_seat_objects(KingdomsGame& game, SeatStore& store) noexcept;

/// Clears the game slot after releasing its seat lists and returning the table.
///
/// @param[in,out] game match holding the table reference
/// @param[in,out] store reserved seat table and its buffers
/// @param[in,out] free blocks available to the match
/// @param hooks object destruction
void sim_free_seat_objects(
    KingdomsGame& game, SeatStore& store, FreeBlocks& free, const SeatHooks& hooks
);

/// Virtual operations of the particle objects in the match's ten lists.
struct EffectSteps {
    SeatHooks lifetime{};
    /// Checks the expiry flag before a tick.
    int32_t (*expired)(void*, oa_ref32){};
    /// Advances a surviving object.
    void (*advance)(void*, oa_ref32){};
};

/// Advances the live objects, releasing expired ones in place.
/// @param game current owner of the ten lists
/// @param[in,out] store ranges and arrays for this match
/// @param hooks operations selected by each object's type
void render_forward_effect_prune(
    const KingdomsGame& game, SeatStore& store, const EffectSteps& hooks
);

} // namespace oa::kingdoms::sim::scenario::mission_state
