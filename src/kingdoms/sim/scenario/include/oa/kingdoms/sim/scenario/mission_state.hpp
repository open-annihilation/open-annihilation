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
#include <utility>

namespace oa::kingdoms::sim::scenario::mission_state {

#pragma pack(push, 1)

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
OA_ASSERT_SIZE(SeatSlot, 16);
OA_ASSERT_OFFSET(SeatSlot, tag, 0);
OA_ASSERT_OFFSET(SeatSlot, padding, 1);
OA_ASSERT_OFFSET(SeatSlot, objects, 4);
OA_ASSERT_SIZE(SeatSlots, 160);
OA_ASSERT_OFFSET(SeatSlots, seats, 0);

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

/// Initializes ten empty seat lists without touching their padding.
///
/// @param[out] table reserved table of seat lists
/// @param reference table reference whose upper byte tags the lists
/// @return the table reference
[[nodiscard]] oa_ref32 sim_clear_seat_slots(SeatSlots& table, oa_ref32 reference) noexcept;

/// Takes the match's seat table and clears the game slot if none is available.
///
/// @param[in,out] game match receiving the table reference
/// @param[in,out] store reserved seat table
void sim_alloc_seat_objects(KingdomsGame& game, SeatStore& store) noexcept;

/// Operations of the particle objects in the match's ten lists.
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
