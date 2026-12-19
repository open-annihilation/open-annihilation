// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The computer seat, its unit counts and profile, and local squad commands.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/data/tdf/reader.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/map/search.hpp"
#include "oa/kingdoms/sim/orders/build_queue.hpp"

#include <span>
#include <stdint.h>
#include <string_view>

namespace oa::kingdoms::sim::ai::knowledge {

/// Lists the operations that still need a shared implementation.
///
/// @return the names in this group
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Mutable per-definition storage for the seat's initial profile.
struct DefinitionRows {
    std::span<uint16_t> owned_counts{};
    std::span<uint16_t> finished_counts{};
    std::span<uint8_t> base_weights{};
    std::span<uint8_t> weight_percent{};
    std::span<uint32_t> weight_locked{};
    std::span<uint32_t> limits{};
    std::span<uint32_t> limit_locked{};
};

/// Resets all counts and profile rows, including definition zero.
/// @param[in,out] seat search record whose live total is cleared
/// @param definitions unit definitions in match order
/// @param[out] rows one entry per definition in each table
/// @quirk A build list adds weight even without the builder trait.
void sim_reset_def_side_rows(
    map::SeatSearch& seat, std::span<const KingdomsUnitDef> definitions, DefinitionRows rows
) noexcept;

/// The seat's order and clock services, with the match settings for this tick.
struct SeatHooks {
    void* context{};
    /// Runs the squad's first operation with that squad as its object. There
    /// is no result. An unset operation ends the program on the first due squad.
    void (*run_squad)(void*, orders::BuildSquad&){};
    orders::BuildQueueHooks orders{};
    core::phases::PhaseClockHooks clock{};
    orders::ActivateReadiness readiness{};
    int32_t units_per_player{};
    int32_t mission_kind{};
    uint32_t formation_ready_tick{};
    uint8_t enabled{};
    /// True when a script, not the original computer player, takes this seat.
    /// Null keeps the computer player. `context` is this table's `context`.
    bool (*brain_seated)(void* context, uint8_t seat){};
    /// Runs one turn of the script seated on `seat`. Null does nothing.
    void (*play_brain)(void* context, uint8_t seat){};
};

/// Removes flagged live units from their current squads in pool order.
///
/// @param[in,out] units inclusive player window
/// @param hooks assignment service that unlinks the unit and writes its new index
void sim_clear_flagged_squads(map::UnitWindow units, const orders::BuildQueueHooks& hooks);

/// Advances the order countdown and visits due squads in slot order.
///
/// @param[in,out] roster squad references and countdown
/// @param[in,out] game current tick and match state
/// @param[in,out] units inclusive player window
/// @param[in,out] random_state match random stream
/// @param hooks squad assignment, opening orders and squad operations
/// @quirk A due squad clears flagged units once even between countdown resets.
void sim_pump_ai_callbacks(
    orders::BuildSquadTable& roster,
    KingdomsGame& game,
    map::UnitWindow units,
    uint32_t& random_state,
    const SeatHooks& hooks
);

/// Steps an occupied computer seat and retargets finished units on every seat.
///
/// @param[in,out] roster squad table and retarget cursor
/// @param[in,out] game match and phase clock
/// @param[in,out] units inclusive player window
/// @param[in,out] random_state match random stream
/// @param hooks seat lookup, settings, orders and cycle clock
void sim_step_ai_seat(
    orders::BuildSquadTable& roster,
    KingdomsGame& game,
    map::UnitWindow units,
    uint32_t& random_state,
    const SeatHooks& hooks
);

/// Reads the seat's mogrium sample window without changing the pool.
struct PriorityHooks {
    void* context{};
    /// Returns the older 29 production samples summed and scaled by 30/29.
    /// The pool is the object. An unset hook ends the game.
    double (*produced)(void* context, const KingdomsPlayerPool& pool){};
    /// Returns the corresponding scaled sum of requests for the same pool.
    /// An unset hook ends the game.
    double (*requested)(void* context, const KingdomsPlayerPool& pool){};
};

/// Unit visibility from one seat. The player and definition lookups resolve
/// the references in the unit, including those of other seats.
struct PictureHooks {
    void* context{};
    /// Returns the owner of this unit. Missing lookups end the program.
    const KingdomsPlayer* (*owner)(void*, const KingdomsUnit&){};
    /// Returns the resolved definition. Missing lookups end the program.
    const KingdomsUnitDef* (*definition)(void*, const KingdomsUnit&){};
    /// Returns a full word, nonzero if the unit belongs to the viewer or a
    /// corner is in sight. An unset sight test ends the program.
    int32_t (*visible)(void*, const KingdomsPlayer&, const KingdomsUnit&){};
};

/// Storage resolved by the match for one seat. Definition spans have one
/// entry per definition, including zero. Each of the four picture lists
/// receives at most one entry per unit in the match pool after the spare.
struct Knowledge {
    map::SeatSearch& seat;
    KingdomsPlayer& player;
    std::span<uint16_t> live{};
    std::span<uint16_t> finished{};
    std::span<uint32_t> limits{};
    std::span<uint8_t> scores{};
    std::span<uint8_t> priorities{};
    std::span<const KingdomsUnitDef> definitions{};
    std::span<const int8_t> weights{};
    map::UnitWindow owned{};
    map::UnitWindow pool_units{}; ///< inclusive, beginning with the spare slot
    orders::SeatPicture* picture{};
    PictureHooks sight{};

    std::span<const KingdomsWeapon>
        weapons{};                    ///< weapon references index this table, zero is absent
    const KingdomsPlayerPool* pool{}; ///< resolved player.float_object for priority updates
    PriorityHooks priority{};
};

/// Scores a unit type from its attack trait and its three weapons.
///
/// @param def unit type being scored
/// @param weapons table indexed by the definition's weapon references, with slot zero unused
/// @return a signed threat score in the range -100 through 100
[[nodiscard]] int8_t
sim_score_weapon_defs(const KingdomsUnitDef& def, std::span<const KingdomsWeapon> weapons);

/// Adds the seat's base point to a unit type's threat score.
///
/// @param def unit type being classified
/// @param weapons table indexed by the definition's weapon references, with slot zero unused
/// @return the adjusted score, capped at 100
[[nodiscard]] int32_t
sim_bump_weapon_score(const KingdomsUnitDef& def, std::span<const KingdomsWeapon> weapons);

/// Refreshes threat scores and build priorities in definition order.
///
/// @param[in,out] data seat, pool and tables with room for one entry per definition
/// @param game match giving the number of definitions
/// @param[in,out] random_state match random stream, drawn only for costs above 500
/// @quirk Scarcity divides the bonus for a builder with a low limit by three and the others by two.
void sim_write_build_priority(Knowledge& data, const KingdomsGame& game, uint32_t& random_state);

/// Returns a seat's finished count, with its stored sign.
///
/// @param game match giving the definition count
/// @param data selected seat and definition tables
/// @param index unit definition index
/// @return zero for index zero or an index outside the definitions, otherwise the count
[[nodiscard]] int32_t
sim_def_side_count(const KingdomsGame& game, const Knowledge& data, uint16_t index);

/// Reads the live count including units still under construction.
/// @param game source of the definition count
/// @param data selected player's knowledge
/// @param type low word selects the unit definition
/// @return signed count, or zero for an invalid type
[[nodiscard]] int32_t
sim_live_type_count(const KingdomsGame& game, const Knowledge& data, uint32_t type);

/// Looks up a seat's limit on one unit type.
///
/// @param game match giving the definition count
/// @param data selected seat and definition tables
/// @param index unit definition index
/// @return zero outside the valid types, otherwise the signed limit including -1 for unlimited
[[nodiscard]] int32_t
sim_def_side_limit(const KingdomsGame& game, const Knowledge& data, uint16_t index);

/// Tests one player's live count against the signed definition limit.
/// @param game source of the active definition count
/// @param data selected player's knowledge
/// @param type low word of the requested unit type
/// @param count live units of this type
/// @return false for an invalid type, otherwise true below the limit or for an unlimited type
[[nodiscard]] bool
sim_below_type_limit(const KingdomsGame& game, const Knowledge& data, uint32_t type, int32_t count);

/// Checks a placement or build choice against the player's type limits.
/// @param game source of the player records
/// @param seats knowledge indexed by seat
/// @param seat low byte of the seat number
/// @param type requested definition
/// @param count current live count for this type
/// @return one when the seat has no active limit check or the type is allowed
[[nodiscard]] int32_t sim_seat_allows_type(
    const KingdomsGame& game,
    std::span<const Knowledge* const> seats,
    uint32_t seat,
    uint32_t type,
    int32_t count
);

/// Rebuilds the seat's lists, builder count, targeting status and weighted centre.
///
/// @param[in,out] data seat, unit pool, sight queries and four bounded lists
void sim_bucket_live_units(Knowledge& data);

/// Recounts live units and the finished subset in the seat's inclusive window.
///
/// @param[in,out] data seat and its two count tables
void sim_count_live_by_def(Knowledge& data);

/// Refreshes the local picture and occasionally priorities before counting units.
///
/// @param[in,out] data seat and its resolved tables
/// @param game match tick and definition count
/// @param[in,out] random_state match random stream
/// @quirk The seven-tick deadline wraps before the unsigned comparison.
void sim_refresh_ai_counts(Knowledge& data, const KingdomsGame& game, uint32_t& random_state);

#pragma pack(push, 1)

/// Profile scan state. Positions are byte references into the input text.
struct AiReader {
    char word[128]{};
    oa_ref32 start{};
    oa_ref32 end{};
    oa_ref32 cursor{};
    uint32_t error{};
    uint32_t cached{};
    uint32_t token{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(AiReader, 0x98);
OA_ASSERT_OFFSET(AiReader, word, 0);
OA_ASSERT_OFFSET(AiReader, start, 0x80);
OA_ASSERT_OFFSET(AiReader, end, 0x84);
OA_ASSERT_OFFSET(AiReader, cursor, 0x88);
OA_ASSERT_OFFSET(AiReader, error, 0x8c);
OA_ASSERT_OFFSET(AiReader, cached, 0x90);
OA_ASSERT_OFFSET(AiReader, token, 0x94);

/// Mission lookup for the first error in a profile.
struct ProfileHooks {
    void* context{};
    /// Returns the mission's string at the requested index or null for an
    /// empty slot. A missing lookup ends the program on the first error.
    const char* (*mission_string)(void*, oa_ref32 mission, int32_t index){};
};

/// Starts reading a profile and clears the error and token cache.
///
/// @param[out] reader scan state, with only the first byte of the word cleared
/// @param start first byte reference
/// @param length size in bytes
void sim_init_ai_reader(AiReader& reader, oa_ref32 start, uint32_t length);

/// Consumes one cached token or scans a new token from the profile.
///
/// @param[in,out] reader scan state and last word
/// @param text storage beginning at the reader's start
/// @return zero at end, the punctuation character, 256 for a word, 257 for a number or 258 on error
/// @quirk A leading dot or minus is punctuation. A dot within a number stays in the number.
[[nodiscard]] uint32_t sim_read_ai_token(AiReader& reader, std::span<const uint8_t> text);

/// Records a profile error and formats the first diagnostic only.
///
/// @param[in,out] reader scan state
/// @param game match holding the current mission
/// @param message reason for the error
/// @param hooks mission string lookup
void sim_report_ai_parse_error(
    AiReader& reader, const KingdomsGame& game, const char* message, const ProfileHooks& hooks
);

/// Reads a decimal integer prefix from the next number token.
///
/// @param[in,out] reader scan state
/// @param text storage beginning at the reader's start
/// @param game match holding the current mission
/// @param hooks mission string lookup on error
/// @return the signed low word of the decimal value, or zero after a token error
[[nodiscard]] int32_t sim_read_ai_int(
    AiReader& reader,
    std::span<const uint8_t> text,
    const KingdomsGame& game,
    const ProfileHooks& hooks
);

#pragma pack(push, 1)

/// The lobby's computer-name list and the next name to offer.
struct AiNameList {
    uint8_t lobby_fields[0x15]{};
    oa_ref32 begin{};
    oa_ref32 end{};
    oa_ref32 limit{};
    oa_ref32 cursor{};
};

/// One privately held string. A name of up to fifteen bytes fits the first
/// allocation size, with a share byte before the text and a terminator.
struct AiNameText {
    uint8_t shares{};
    char text[32]{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(AiNameList, 0x25);
OA_ASSERT_OFFSET(AiNameList, lobby_fields, 0);
OA_ASSERT_OFFSET(AiNameList, begin, 0x15);
OA_ASSERT_OFFSET(AiNameList, end, 0x19);
OA_ASSERT_OFFSET(AiNameList, limit, 0x1d);
OA_ASSERT_OFFSET(AiNameList, cursor, 0x21);
OA_ASSERT_SIZE(AiNameText, 33);
OA_ASSERT_OFFSET(AiNameText, shares, 0);
OA_ASSERT_OFFSET(AiNameText, text, 1);

/// The lobby reserves one slot and one text block per numbered key in
/// AI_NAMES. The list owns its strings exclusively. The slots run from
/// begin to limit and the first share byte is at text_begin.
struct AiNameStore {
    std::span<KingdomsStringObject> slots{};
    std::span<AiNameText> text{};
    oa_ref32 text_begin{};
};

/// File, definition and language services. A missing call ends the program
/// and names that call when the load reaches it.
struct AiNameHooks {
    void* context{};
    data::tdf::reader::OpenPathHooks file{};
    /// Returns the active variant, or null to use the base path.
    const char* (*variant)(void*){};
    /// Writes a terminated path from variant, directory, stem and extension.
    void (*build_path)(
        void*, const char*, std::span<char>, const char*, const char*, const char*
    ){};
    /// Selects the section on the document, returning 1 when found and 0 otherwise.
    int32_t (*section)(void*, data::tdf::reader::DefinitionDocument&, const char*){};
    /// Writes the terminated value into the destination or copies the fallback
    /// if absent. Returns 1 if the key exists, including for an empty value.
    int32_t (*read_text)(
        void*, data::tdf::reader::DefinitionDocument&, char*, const char*, uint32_t, const char*
    ){};
    /// Returns the localized pattern or the key itself if absent.
    const char* (*lookup)(void*, const char*){};
    /// Discards the document and clears its selection, even after a failed open.
    void (*release)(void*, data::tdf::reader::DefinitionDocument&){};
};

/// Replaces the lobby's names with the nonempty entries from AINames.tdf.
///
/// @param[in,out] list name range and selection cursor
/// @param store reserved slots and private text blocks for this list
/// @param[in,out] seed state of the fifteen-bit random stream
/// @param hooks file, definition and language services
/// @quirk Each name after the first swaps with a strictly earlier name.
/// @quirk A missing file or section empties the list but leaves the cursor alone.
void sim_load_ai_names(
    AiNameList& list, AiNameStore store, uint32_t& seed, const AiNameHooks& hooks
);

/// Names occupied computer seats in seat order, starting with AI 1.
///
/// @param[in,out] game match holding the ten seats and the spare record
void sim_number_ai_seats(KingdomsGame& game);

/// One seat's squad records, including the unnumbered slot and commands 1 to 99.
inline constexpr int32_t seat_squad_count = 100;

/// Console, selection and sound operations for the local seat. A missing
/// operation ends the program by name when the command needs it.
struct SquadCommandHooks {
    void* context{};
    /// Reads the full signed integer at the given index on the console command,
    /// returning the fallback if the token is absent.
    int32_t (*token_int)(void* context, void* console, int32_t index, int32_t fallback){};
    /// Returns a pointer to the command's token or the supplied empty string.
    const char* (*token_text)(void* context, void* console, int32_t index, const char* fallback){};
    /// Orders stores the formation choice and marks the slot dirty if it changes.
    void (*set_formation)(void* context, KingdomsPlayer& player, int32_t slot, int32_t formation){};
    /// Files the selection in this slot, clearing it on other local units.
    void (*assign_selection)(void* context, int32_t slot){};
    /// Updates the selection and its display. The byte result says whether any
    /// members were selected. Both commands play the cue even on a miss.
    uint8_t (*recall_squad)(void* context, int32_t slot, int32_t additive){};
    /// Plays the named cue at the given priority, repeat setting and volume.
    void (*play_named_sound)(
        void* context, const char* name, int32_t priority, int32_t repeat, int32_t volume
    ){};
};

/// Stores the selection in a numbered squad and plays its creation cue.
///
/// @param console local console command whose second argument may start with F or f
/// @param[in,out] game match containing the local seat and its squad table
/// @param hooks token, squad, selection and sound operations
void sim_command_create_squad(void* console, KingdomsGame& game, const SquadCommandHooks& hooks);

/// Replaces the selection with the numbered squad and plays the selection cue.
///
/// @param console local console command holding the squad number
/// @param hooks token, selection and sound operations
void sim_command_select_squad(void* console, const SquadCommandHooks& hooks);

/// Adds the numbered squad to the selection and plays the selection cue.
///
/// @param console local console command holding the squad number
/// @param hooks token, selection and sound operations
void sim_command_add_squad(void* console, const SquadCommandHooks& hooks);

/// Attaches a seat's reserved squad block and prepares each slot in order.
///
/// @param[in,out] player seat receiving the block reference before any slot is prepared
/// @param seat reference to the owning player stored in every squad
/// @param base first record's 32-bit reference, in bytes
/// @param[in,out] slots storage reserved by the match for this seat
/// @quirk Only a slot whose own reference is zero is skipped. A zero base
///        still prepares all numbered squads.
void sim_alloc_squads(
    KingdomsPlayer& player,
    oa_ref32 seat,
    oa_ref32 base,
    std::span<orders::SquadState, seat_squad_count> slots
);

} // namespace oa::kingdoms::sim::ai::knowledge
