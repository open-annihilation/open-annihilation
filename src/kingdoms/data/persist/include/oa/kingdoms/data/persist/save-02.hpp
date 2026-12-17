// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms saved missions, player scores and live units.
#pragma once

#include "oa/base/bytes.hpp"
#include "oa/base/layout.h"
#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <cstdint>
#include <memory>
#include <span>

namespace oa::kingdoms::data::persist {

/// Owns a complete bank and releases all its accounts when closed.
using SavedGame = std::unique_ptr<oa::data::save_bank::Bank, void (*)(oa::data::save_bank::Bank*)>;

/// Opens every account of a Kingdoms saved game.
///
/// @param path terminated path in the file source
/// @param files required source for the whole file
/// @return the loaded bank, or an empty owner on failure
[[nodiscard]] SavedGame
save_open_kingdoms_saved_game(const char* path, const oa::data::save_bank::FileSource& files);

/// Saves the current mana of a unit in its own named blob.
///
/// @param[in,out] bank open unit account
/// @param unit unit supplying its slot and current mana
void save_write_unit_acc(oa::data::save_bank::Bank& bank, const KingdomsUnit& unit);

/// Reads the current mana of a unit from its named blob.
///
/// @param[in,out] bank open unit account
/// @param[in,out] unit unit supplying its slot and receiving the available mana bytes
/// @quirk A short record replaces only its own bytes. An empty one leaves mana alone.
void save_read_unit_acc(oa::data::save_bank::Bank& bank, KingdomsUnit& unit);

#pragma pack(push, 1)

/// Little-endian movement fields kept with a unit. The navigator, class
/// and last movement tick belong to the live match alone.
struct SavedMotion {
    uint8_t along[4]{};
    uint8_t cross[4]{};
    uint8_t lateral[4]{};
    uint8_t damped_x[4]{};
    uint8_t damped_y[4]{};
    uint8_t damped_z[4]{};
    uint8_t speed[4]{};
    uint8_t turn[2]{};
    uint8_t started_degrees[2]{};
    uint8_t stamp[4]{};
    uint8_t due[4]{};
    uint8_t rest_heading[2]{};
    uint8_t flags[2]{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(SavedMotion, 44);
OA_ASSERT_OFFSET(SavedMotion, along, 0);
OA_ASSERT_OFFSET(SavedMotion, cross, 4);
OA_ASSERT_OFFSET(SavedMotion, lateral, 8);
OA_ASSERT_OFFSET(SavedMotion, damped_x, 12);
OA_ASSERT_OFFSET(SavedMotion, damped_y, 16);
OA_ASSERT_OFFSET(SavedMotion, damped_z, 20);
OA_ASSERT_OFFSET(SavedMotion, speed, 24);
OA_ASSERT_OFFSET(SavedMotion, turn, 28);
OA_ASSERT_OFFSET(SavedMotion, started_degrees, 30);
OA_ASSERT_OFFSET(SavedMotion, stamp, 32);
OA_ASSERT_OFFSET(SavedMotion, due, 36);
OA_ASSERT_OFFSET(SavedMotion, rest_heading, 40);
OA_ASSERT_OFFSET(SavedMotion, flags, 42);

/// Movement bits through the underwater flag.
inline constexpr uint16_t saved_motion_flags = 0x1fff;

namespace detail {
/// Opens a movement blob and rewinds it even when empty.
///
/// @param[in,out] bank open unit account
/// @param slot unit slot used in the name
void rewind_motion(oa::data::save_bank::Bank& bank, uint16_t slot);
} // namespace detail

/// Saves the movement of a mobile unit at the start of its motion blob.
///
/// @param[in,out] bank open unit account
/// @param unit unit supplying the slot in the blob name
/// @param motion movement module's Motion for this unit
template <class Motion>
void save_write_unit_mobility(
    oa::data::save_bank::Bank& bank, const KingdomsUnit& unit, const Motion& motion
) {
    using oa::base::bytes::store_le16;
    using oa::base::bytes::store_le32;
    SavedMotion saved{};
    store_le32(saved.along, static_cast<uint32_t>(motion.along));
    store_le32(saved.cross, static_cast<uint32_t>(motion.cross));
    store_le32(saved.lateral, static_cast<uint32_t>(motion.lateral));
    store_le32(saved.damped_x, static_cast<uint32_t>(motion.damped_x));
    store_le32(saved.damped_y, static_cast<uint32_t>(motion.damped_y));
    store_le32(saved.speed, static_cast<uint32_t>(motion.speed));
    store_le32(saved.damped_z, static_cast<uint32_t>(motion.damped_z));
    store_le16(saved.started_degrees, static_cast<uint16_t>(motion.started_degrees));
    store_le16(saved.turn, static_cast<uint16_t>(motion.turn));
    store_le32(saved.due, motion.due);
    store_le32(saved.stamp, motion.stamp);
    store_le16(saved.rest_heading, static_cast<uint16_t>(motion.rest_heading));
    store_le16(saved.flags, motion.flags & saved_motion_flags);
    detail::rewind_motion(bank, unit.slot_index);
    oa::data::save_bank::bank_blob_write(&bank, &saved, sizeof saved);
}

/// Restores movement while keeping the three high flags and the last movement tick.
///
/// @param[in,out] bank open unit account
/// @param unit unit supplying the slot in the blob name
/// @param[in,out] motion movement module's Motion for this unit
/// @quirk The movement fields are assigned even for an empty blob. Missing bytes are zero.
template <class Motion>
void save_read_unit_mobility(
    oa::data::save_bank::Bank& bank, const KingdomsUnit& unit, Motion& motion
) {
    using oa::base::bytes::load_le16;
    using oa::base::bytes::load_le32;
    SavedMotion saved{};
    detail::rewind_motion(bank, unit.slot_index);
    oa::data::save_bank::bank_blob_read(&bank, &saved, sizeof saved);
    motion.along = static_cast<int32_t>(load_le32(saved.along));
    motion.cross = static_cast<int32_t>(load_le32(saved.cross));
    motion.lateral = static_cast<int32_t>(load_le32(saved.lateral));
    motion.damped_x = static_cast<int32_t>(load_le32(saved.damped_x));
    motion.damped_y = static_cast<int32_t>(load_le32(saved.damped_y));
    motion.speed = static_cast<int32_t>(load_le32(saved.speed));
    motion.damped_z = static_cast<int32_t>(load_le32(saved.damped_z));
    motion.started_degrees = static_cast<int16_t>(load_le16(saved.started_degrees));
    motion.turn = static_cast<int16_t>(load_le16(saved.turn));
    motion.rest_heading = static_cast<int16_t>(load_le16(saved.rest_heading));
    motion.stamp = load_le32(saved.stamp);
    motion.due = load_le32(saved.due);
    motion.flags = static_cast<uint16_t>(
        (motion.flags & ~saved_motion_flags) | (load_le16(saved.flags) & saved_motion_flags)
    );
}

#pragma pack(push, 1)

/// One row of the saved missions for a player.
struct SavedMissionRecord {
    KingdomsStringObject filename{};
    KingdomsStringObject label{};
    KingdomsStringObject campaign{};
    KingdomsStringObject mission{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(SavedMissionRecord, 0x40);
OA_ASSERT_OFFSET(SavedMissionRecord, filename, 0);
OA_ASSERT_OFFSET(SavedMissionRecord, label, 0x10);
OA_ASSERT_OFFSET(SavedMissionRecord, campaign, 0x20);
OA_ASSERT_OFFSET(SavedMissionRecord, mission, 0x30);

/// The catalogue owner supplies the space for its strings, including file names.
/// Each allocation starts with a share count, followed by the text and its
/// terminator. Dropped blocks are reclaimed with the catalogue as a whole.
struct SavedMissionText {
    oa_ref32 first{}; ///< nonzero reference of the first share count
    std::span<uint8_t> bytes{};
    uint32_t used{}; ///< end of all allocated blocks, in bytes
};

/// A summary account with the release function supplied by the menu.
using MissionSummary = SavedGame;

/// Access to the load menu's reader for a single summary.
struct MissionSummaryHooks {
    void* context{};
    /// Opens the Summary account for path, returning an empty owner on failure.
    /// The reader binds ui_read_saved_game_header. An unset call ends the program.
    MissionSummary (*open_summary)(void* context, const char* path){};
};

/// Makes an unoccupied mission row, named Empty and labelled Blank.
///
/// @param[out] row destination record with no owned text
/// @param[in,out] text storage for the two names
/// @return the destination record
SavedMissionRecord& save_init_empty_blank_record(SavedMissionRecord& row, SavedMissionText& text);

/// Fills a saved mission row from the player's file under SavedGames.
///
/// An unavailable summary leaves both campaign and mission empty. The label
/// remains Blank whether or not the file opens.
///
/// @param[out] row destination record with no owned text
/// @param[in,out] text storage for all four strings, including the incoming name
/// @param filename counted file name whose ownership the call consumes
/// @param player player folder, or null for the empty folder name
/// @param hooks load menu's summary reader
/// @return the destination record
SavedMissionRecord& save_read_campaign_mission(
    SavedMissionRecord& row,
    SavedMissionText& text,
    KingdomsStringObject filename,
    const char* player,
    const MissionSummaryHooks& hooks
);

/// Resolves the player records and team operations used by score accounts.
/// An unset call ends the program and names the operation.
struct PlayerScoreHooks {
    void* context{};
    /// Returns the information block named by the player's reference. Required.
    KingdomsPlayerInfo& (*info)(void*, oa_ref32){};
    /// Returns the resource pool named by the player's reference. Required.
    KingdomsPlayerPool& (*pool)(void*, oa_ref32){};
    /// Returns the full mission kind for the match's mission reference. Required.
    int32_t (*mission_kind)(void*, oa_ref32){};
    /// Assigns the team byte and refreshes diplomacy without clearing teams first.
    /// Required when loading a player outside mission kind one.
    void (*set_team)(void*, KingdomsPlayer&, uint8_t){};
    /// Reads the player's team byte without clearing teams first.
    /// Required when saving a player outside mission kind one.
    uint8_t (*team)(void*, const KingdomsPlayer&){};
};

/// Restores the local seat, scoring mode, clock and ten player accounts.
///
/// Clears the pause bit even with no clock data. A missing account closes the
/// seat. An existing account keeps the current controller and allies with itself.
/// @param[in,out] game match whose clock, players and linked resources are restored
/// @param[in,out] bank bank containing the score accounts
/// @param hooks required record access and diplomacy calls
/// @quirk A resource level above one replaces the cap with the loaded level.
void save_read_player_scores(
    KingdomsGame& game, oa::data::save_bank::Bank& bank, const PlayerScoreHooks& hooks
);

/// Stores the local seat, scoring mode, clock and each active player's score.
///
/// Player accounts include the resource pool, side, logo and alliance row.
/// Mission kind two saves names for controller two. Kind one omits teams.
/// @param game match with resolved player references available through the hooks
/// @param[in,out] bank bank to receive the accounts
/// @param hooks required record access and diplomacy calls
/// @quirk Kills and losses are widened as signed words.
void save_write_player_scores(
    const KingdomsGame& game, oa::data::save_bank::Bank& bank, const PlayerScoreHooks& hooks
);

#pragma pack(push, 1)

/// Carries the timing, aim and low three flag bits for one slot.
struct SavedWeaponSlot {
    uint8_t reload_state[4]{};
    uint8_t reserved[4]{};
    uint8_t switch_reload[2]{};
    uint8_t aim_a[2]{};
    uint8_t aim_b[2]{};
    uint8_t empty{};
    uint8_t flags{};
};

OA_ASSERT_SIZE(SavedWeaponSlot, 0x10);
OA_ASSERT_OFFSET(SavedWeaponSlot, reload_state, 0x0);
OA_ASSERT_OFFSET(SavedWeaponSlot, reserved, 0x4);
OA_ASSERT_OFFSET(SavedWeaponSlot, switch_reload, 0x8);
OA_ASSERT_OFFSET(SavedWeaponSlot, aim_a, 0xa);
OA_ASSERT_OFFSET(SavedWeaponSlot, aim_b, 0xc);
OA_ASSERT_OFFSET(SavedWeaponSlot, empty, 0xe);
OA_ASSERT_OFFSET(SavedWeaponSlot, flags, 0xf);

/// Stores one numbered unit in a saved game. All multi-byte fields are little-endian.
struct SavedUnit {
    char unitname[32]{};
    uint8_t seat{};
    uint8_t slot[2]{};
    uint8_t order_count[4]{};
    uint8_t has_motion[4]{};
    uint8_t pos_x[4]{};
    uint8_t pos_y[4]{};
    uint8_t pos_z[4]{};
    uint8_t bank[2]{};
    uint8_t heading[2]{};
    uint8_t pitch[2]{};
    uint8_t health[2]{};
    uint8_t kill_count[2]{};
    uint8_t experience[4]{};
    uint8_t level_override[4]{};
    uint8_t trigger_bits[4]{};
    SavedWeaponSlot weapons[3]{};
    uint8_t carrier[2]{};
    uint8_t credit_unit[2]{};
    int8_t attach_piece{};
    uint8_t credit_seat{};
    uint8_t cell_x[2]{};
    uint8_t cell_z[2]{};
    uint8_t footprint_x[2]{};
    uint8_t footprint_z[2]{};
    uint8_t squad_index[4]{};
    uint8_t callback_cleared[4]{};
    uint8_t build_remaining[4]{};
    uint8_t credit_state{};
    uint8_t place_mark_a{};
    uint8_t place_mark_b{};
    uint8_t dirty_bits[4]{};
    uint8_t attach_extra{};
    uint8_t activity[2]{};
    int8_t activity_gate{};
    uint8_t step_code{};
    uint8_t speed_limit[4]{};
    int8_t track_count{};
    uint8_t track_unit[7][2]{};
    uint8_t saved_cell_x[2]{};
    uint8_t saved_cell_z[2]{};
    int8_t stage{};
    uint8_t squad_values[8][4]{};
    uint8_t attack_scale[4]{};
    uint8_t armor_scale[4]{};
    uint8_t flags[4]{};
    uint8_t extra_flags[4]{};
};

OA_ASSERT_SIZE(SavedUnit, 0xeb);
OA_ASSERT_OFFSET(SavedUnit, unitname, 0x0);
OA_ASSERT_OFFSET(SavedUnit, seat, 0x20);
OA_ASSERT_OFFSET(SavedUnit, slot, 0x21);
OA_ASSERT_OFFSET(SavedUnit, order_count, 0x23);
OA_ASSERT_OFFSET(SavedUnit, has_motion, 0x27);
OA_ASSERT_OFFSET(SavedUnit, pos_x, 0x2b);
OA_ASSERT_OFFSET(SavedUnit, pos_y, 0x2f);
OA_ASSERT_OFFSET(SavedUnit, pos_z, 0x33);
OA_ASSERT_OFFSET(SavedUnit, bank, 0x37);
OA_ASSERT_OFFSET(SavedUnit, heading, 0x39);
OA_ASSERT_OFFSET(SavedUnit, pitch, 0x3b);
OA_ASSERT_OFFSET(SavedUnit, health, 0x3d);
OA_ASSERT_OFFSET(SavedUnit, kill_count, 0x3f);
OA_ASSERT_OFFSET(SavedUnit, experience, 0x41);
OA_ASSERT_OFFSET(SavedUnit, level_override, 0x45);
OA_ASSERT_OFFSET(SavedUnit, trigger_bits, 0x49);
OA_ASSERT_OFFSET(SavedUnit, weapons, 0x4d);
OA_ASSERT_OFFSET(SavedUnit, carrier, 0x7d);
OA_ASSERT_OFFSET(SavedUnit, credit_unit, 0x7f);
OA_ASSERT_OFFSET(SavedUnit, attach_piece, 0x81);
OA_ASSERT_OFFSET(SavedUnit, credit_seat, 0x82);
OA_ASSERT_OFFSET(SavedUnit, cell_x, 0x83);
OA_ASSERT_OFFSET(SavedUnit, cell_z, 0x85);
OA_ASSERT_OFFSET(SavedUnit, footprint_x, 0x87);
OA_ASSERT_OFFSET(SavedUnit, footprint_z, 0x89);
OA_ASSERT_OFFSET(SavedUnit, squad_index, 0x8b);
OA_ASSERT_OFFSET(SavedUnit, callback_cleared, 0x8f);
OA_ASSERT_OFFSET(SavedUnit, build_remaining, 0x93);
OA_ASSERT_OFFSET(SavedUnit, credit_state, 0x97);
OA_ASSERT_OFFSET(SavedUnit, place_mark_a, 0x98);
OA_ASSERT_OFFSET(SavedUnit, place_mark_b, 0x99);
OA_ASSERT_OFFSET(SavedUnit, dirty_bits, 0x9a);
OA_ASSERT_OFFSET(SavedUnit, attach_extra, 0x9e);
OA_ASSERT_OFFSET(SavedUnit, activity, 0x9f);
OA_ASSERT_OFFSET(SavedUnit, activity_gate, 0xa1);
OA_ASSERT_OFFSET(SavedUnit, step_code, 0xa2);
OA_ASSERT_OFFSET(SavedUnit, speed_limit, 0xa3);
OA_ASSERT_OFFSET(SavedUnit, track_count, 0xa7);
OA_ASSERT_OFFSET(SavedUnit, track_unit, 0xa8);
OA_ASSERT_OFFSET(SavedUnit, saved_cell_x, 0xb6);
OA_ASSERT_OFFSET(SavedUnit, saved_cell_z, 0xb8);
OA_ASSERT_OFFSET(SavedUnit, stage, 0xba);
OA_ASSERT_OFFSET(SavedUnit, squad_values, 0xbb);
OA_ASSERT_OFFSET(SavedUnit, attack_scale, 0xdb);
OA_ASSERT_OFFSET(SavedUnit, armor_scale, 0xdf);
OA_ASSERT_OFFSET(SavedUnit, flags, 0xe3);
OA_ASSERT_OFFSET(SavedUnit, extra_flags, 0xe7);

#pragma pack(pop)

/// A carrier uses a pool address. A credit link is one plus the slot number.
enum class SavedLink { carrier, credit };

/// Connects the unit section with the simulation. Each missing call ends
/// the program and names the call when the save or load reaches it.
struct UnitSaveHooks {
    void* context{};
    /// Restores a slot from the open account, returning the live unit or null.
    /// A zero slot resolves to null. This pass ignores the returned unit.
    KingdomsUnit* (*restore)(void*, uint16_t slot, oa::data::save_bank::Bank&){};
    /// Writes the named script machine's state to the open script blob.
    void (*write_script)(void*, oa_ref32 script, oa::data::save_bank::Bank&){};
    /// Writes one order by reference through sim_lookup_build_script and
    /// returns the order's next link, even if the order was skipped.
    oa_ref32 (*write_order)(
        void*, oa_ref32 order, const KingdomsUnit&, oa::data::save_bank::Bank&, const char* name
    ){};
    /// Resolves the motion and calls save_write_unit_mobility for this unit.
    void (*write_mobility)(void*, oa::data::save_bank::Bank&, const KingdomsUnit&){};
    /// Resolves a unit's type to its definition.
    const KingdomsUnitDef& (*definition)(void*, oa_ref32){};
    /// Resolves a nonzero carrier or credit link.
    const KingdomsUnit& (*linked_unit)(void*, oa_ref32, SavedLink){};
    /// Reads a squad value through sim_squad_dword, zero for a missing squad.
    int32_t (*squad_value)(void*, oa_ref32 seat, int32_t squad, int32_t slot){};
    /// Reads the squad's formation through sim_squad_field, zero for a missing squad.
    int32_t (*formation)(void*, oa_ref32 seat, int32_t squad){};
    /// Resolves a dying unit's nonzero model reference.
    const KingdomsModelObject& (*model)(void*, oa_ref32){};
    /// Reads the slot's 32-bit reload state from the unit owner.
    uint32_t (*reload_state)(void*, const KingdomsWeaponSlot&){};
};

/// Opens Units and restores each numbered unit in order for version 44.
///
/// @param[in,out] bank saved game whose open account and blob change
/// @param hooks unit resolver for each complete record
/// @quirk A 233-byte record resolves slot zero. Other short records are skipped.
void save_read_units(oa::data::save_bank::Bank& bank, const UnitSaveHooks& hooks);

/// Writes the live units in pool order with consecutive blob numbers.
///
/// @param[in,out] bank saved game receiving the Units account
/// @param game match whose unit range includes both endpoints
/// @param units storage starting at the match's first unit
/// @param hooks unit links and calls into the simulation
/// @quirk No count or version is written for an empty set. A shorter
///        unit name retains the preceding name's bytes beyond its terminator.
void save_write_units(
    oa::data::save_bank::Bank& bank,
    const KingdomsGame& game,
    std::span<const KingdomsUnit> units,
    const UnitSaveHooks& hooks
);

/// Reports whether the Resume account matches this build.
///
/// An absent account is acceptable. A present account is refused when Version
/// is missing or not 1, when PlayerBytes, PoolBytes, ShotBytes or UnitBytes
/// differ from the records, or when a player, pool, shot or unit blob length
/// does not match those sizes. The call does not change the match.
///
/// @param[in,out] bank saved game
/// @return false when Resume is present and does not match
bool resume_layout_matches(oa::data::save_bank::Bank& bank);

/// Writes the generator, wind and live records a resumed match must keep.
///
/// The account is separate from the sections a saved game already carries.
/// It records Version and the four record sizes beside the generator.
/// A reader that does not know it leaves the account unread.
///
/// @param[in,out] bank saved game receiving the Resume account
/// @param game match supplying seats and wind
/// @param generator shared generator after the saved tick
/// @param runtime_seed runtime generator after the saved tick
/// @param impact_seed copy of the runtime generator taken when the match loaded
/// @param units live units, including empty slots in the walked range
/// @param pools resource pools indexed with the seats
/// @param shots projectiles in use, which may be empty
void save_write_resume_state(
    oa::data::save_bank::Bank& bank,
    const KingdomsGame& game,
    uint32_t generator,
    uint32_t runtime_seed,
    uint32_t impact_seed,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsPlayerPool> pools,
    std::span<const KingdomsShot> shots
);

/// Reads a Resume account written by save_write_resume_state.
///
/// Instance links on a unit (its script, motion and orders) stay as the
/// caller placed them. Scalar words are replaced from the account.
///
/// @param[in,out] bank saved game
/// @param[in,out] game match receiving wind
/// @param[out] generator restored shared generator
/// @param[out] runtime_seed restored runtime generator
/// @param[out] impact_seed restored load-time generator copy
/// @param[in,out] units live units already placed from the unit section
/// @param[in,out] pools resource pools
/// @param[out] shots projectile slots
/// @param[out] shot_count projectiles in use
/// @param[out] refused set when Resume is present and its layout does not match;
///        left unchanged when the account is absent. May be null.
/// @return false when the account is absent or its layout does not match.
///        A mismatch writes nothing.
bool save_read_resume_state(
    oa::data::save_bank::Bank& bank,
    KingdomsGame& game,
    uint32_t& generator,
    uint32_t& runtime_seed,
    uint32_t& impact_seed,
    std::span<KingdomsUnit> units,
    std::span<KingdomsPlayerPool> pools,
    std::span<KingdomsShot> shots,
    int32_t& shot_count,
    bool* refused = nullptr
);

} // namespace oa::kingdoms::data::persist
