// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Placing a unit, filling its slot, spawning one from a message, and removing one.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::combat {
struct ShotEnv;
}

namespace oa::kingdoms::sim::visibility {
struct SightHooks;
}

namespace oa::kingdoms::sim::core::units {

/// Bytes in the motion record stored for a unit whose movement code is 1.
inline constexpr std::size_t unit_motion_bytes = 0x38;

/// One motion record. The caller owns the array; a unit stores a 1-based index, and 0 is none.
struct UnitMotion {
    uint8_t bytes[unit_motion_bytes]{};
};

/// Free motion records. `free_ids` holds 1-based indexes. A full store ends the program.
struct MotionStore {
    UnitMotion* blocks = nullptr;
    int32_t* free_ids = nullptr;
    int32_t capacity = 0;
    int32_t free_count = 0;
};

/// Message that places one unit into a numbered slot. 31 bytes.
#pragma pack(push, 1)

struct UnitSpawnMessage {
    uint8_t message_type{};
    uint16_t type{};
    uint16_t slot{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    uint16_t bank{};
    uint16_t heading{};
    uint16_t pitch{};
    int32_t speed{};
    uint32_t flag_bits{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(UnitSpawnMessage, 31);
OA_ASSERT_OFFSET(UnitSpawnMessage, message_type, 0);
OA_ASSERT_OFFSET(UnitSpawnMessage, type, 1);
OA_ASSERT_OFFSET(UnitSpawnMessage, slot, 3);
OA_ASSERT_OFFSET(UnitSpawnMessage, pos_x, 5);
OA_ASSERT_OFFSET(UnitSpawnMessage, pos_y, 9);
OA_ASSERT_OFFSET(UnitSpawnMessage, pos_z, 13);
OA_ASSERT_OFFSET(UnitSpawnMessage, bank, 17);
OA_ASSERT_OFFSET(UnitSpawnMessage, heading, 19);
OA_ASSERT_OFFSET(UnitSpawnMessage, pitch, 21);
OA_ASSERT_OFFSET(UnitSpawnMessage, speed, 23);
OA_ASSERT_OFFSET(UnitSpawnMessage, flag_bits, 27);

/// Calls this module does not own. An unset call ends the program and names it.
/// A null log is the one skip: the line is not written.
///
/// Who binds each one:
/// - `show_finished_unit`: visibility. Copies the unit position into its sight record.
/// - `mark_phase`: the phase-timer owner. The phase id is the whole second value.
/// - `clear_weapon_words`: orders. Slot index 0, 1, or 2. It does not write the
///   aim words of the slot record this module can see.
/// - `ready_weapon_slot`: orders. The slot index is the whole second value.
/// - `assign_squad`: sim/ai. The second value is 0. It may write the squad index.
/// - `construct_motion`: the motion owner. Given the reserved block and the unit.
///   A null return stores no motion and does not return the block to the store.
/// - `destroy_motion`: the motion owner. Called before the block returns to the store.
/// - `bind_script`: the script module.
/// - `note_unit_ready`: no owner yet. It writes nothing.
/// - `seat_type_limit`: sim/ai. The whole result is tested. Zero rejects the placement.
///   Arguments are the seat, the type, and the counted live units, each the whole value.
/// - `note_unit_motion` and `note_unit_footprint`: no owner yet. The result is ignored.
/// - `send_unit_spawn`: net records.
/// - `send_build_complete`: the network session, once that code is shared. Both
///   arguments are the unit just placed.
/// - `send_unit_activity`: orders. Both extra values are 1.
/// - `mission_placed` and `mission_removed`: the mission-end object named by the match.
/// - `notify_placed` and `notify_removed`: the match's unit-notify object. No owner yet.
/// - `write_log`: the log sink. Null means the log is closed. The bytes exclude the
///   terminating NUL. The length is the whole second value.
/// - `send_unit_death`: combat. The extra value is 0. The result is ignored.
/// - `hide_owner_sight`: visibility, when the owner's index is the periodic seat.
///   The extra value is 60. The object is the unit's own sight record.
/// - `hide_other_sight`: visibility, for every other owner. Both extra values are 0.
/// - `note_unit_released`: no owner yet. It writes nothing.
/// - `send_carry_link`: no owner yet. Values are 0, -1, 1, 0. Do not call the
///   shared carry link; it has no record-type argument yet.
/// - `note_flying_release`: no owner yet.
/// - `place_feature`: the features module. Five values: the unit, then four integers.
/// - `notify_activity`: combat. The extra value is 1 when the high nibble of the
///   step code is 5, and 0 otherwise.
/// - `release_heap`: the block owner. The reference is not deleted here. The field
///   is then cleared.
/// - `release_script`: the script module. The extra value is 1. The reference is
///   then cleared.
/// - `release_script_machine`: the script module. The reference is then cleared.
/// - `mission_word`: the first word of the object the match's mission slot names.
///   Called twice when a removal drops the seat's unit count to 0. The whole
///   result is tested.
/// - `mission_word_three`: the hud, when a mission word is 3. The value is the
///   seat's network id.
/// - `mission_word_two`: the hud, when a mission word is 2. The value is the seat.
struct UnitCalls {
    void* context = nullptr;
    void (*show_finished_unit)(void* context, KingdomsUnit& unit) = nullptr;
    void (*mark_phase)(void* context, KingdomsPhaseTimer& timer, int32_t phase) = nullptr;
    void (*clear_weapon_words)(void* context, KingdomsUnit& unit, int32_t slot) = nullptr;
    void (*ready_weapon_slot)(void* context, KingdomsUnit& unit, int32_t slot) = nullptr;
    void (*assign_squad)(void* context, KingdomsUnit& unit, int32_t which) = nullptr;
    void* (*construct_motion)(void* context, void* block, KingdomsUnit& unit) = nullptr;
    void (*destroy_motion)(void* context, void* block, KingdomsUnit& unit) = nullptr;
    void (*bind_script)(void* context, KingdomsUnit& unit) = nullptr;
    void (*note_unit_ready)(void* context, KingdomsUnit& unit) = nullptr;
    int32_t (*seat_type_limit)(void* context, uint32_t seat, uint32_t type, int32_t count) =
        nullptr;
    void (*note_unit_motion)(void* context, KingdomsUnit& unit) = nullptr;
    void (*note_unit_footprint)(void* context, KingdomsUnit& unit) = nullptr;
    void (*send_unit_spawn)(void* context, KingdomsUnit& unit) = nullptr;
    void (*send_build_complete)(void* context, KingdomsUnit& unit, KingdomsUnit& same) = nullptr;
    void (*send_unit_activity)(void* context, KingdomsUnit& unit, int32_t first, int32_t second) =
        nullptr;
    void (*mission_placed)(void* context, KingdomsGame& game, KingdomsUnit& unit) = nullptr;
    void (*mission_removed)(void* context, KingdomsGame& game, KingdomsUnit& unit) = nullptr;
    void (*notify_placed)(void* context, KingdomsUnit& unit) = nullptr;
    void (*notify_removed)(void* context, KingdomsUnit& unit) = nullptr;
    void (*write_log)(void* context, const char* bytes, int32_t length) = nullptr;
    void (*send_unit_death)(void* context, KingdomsUnit& unit, int32_t zero) = nullptr;
    void (*hide_owner_sight)(void* context, KingdomsUnit& unit, int32_t code) = nullptr;
    void (*hide_other_sight)(void* context, KingdomsUnit& unit, int32_t zero, int32_t zero_b) =
        nullptr;
    void (*note_unit_released)(void* context, KingdomsUnit& unit) = nullptr;
    void (*send_carry_link)(
        void* context,
        KingdomsUnit& unit,
        int32_t second,
        int32_t third,
        int32_t fourth,
        int32_t fifth
    ) = nullptr;
    void (*note_flying_release)(void* context, KingdomsUnit& unit) = nullptr;
    void (*place_feature)(
        void* context,
        KingdomsUnit& unit,
        int32_t second,
        int32_t third,
        int32_t fourth,
        int32_t fifth
    ) = nullptr;
    void (*notify_activity)(void* context, KingdomsUnit& unit, int32_t high_is_five) = nullptr;
    void (*release_heap)(void* context, oa_ref32 heap) = nullptr;
    void (*release_script)(void* context, KingdomsUnit& unit, int32_t one) = nullptr;
    void (*release_script_machine)(void* context, oa_ref32 machine) = nullptr;
    int32_t (*mission_word)(void* context, KingdomsGame& game) = nullptr;
    void (*mission_word_three)(void* context, uint32_t directplay_id) = nullptr;
    void (*mission_word_two)(void* context, KingdomsPlayer& player) = nullptr;
};

/// Records and stores one placement reads. The caller owns every array.
///
/// `units` is the match array. A seat's unit range holds inclusive indexes into it.
/// `defs` is indexed by the type id. Index 0 is not a live type.
/// `pools` is indexed by a seat's pool reference. Reference 0 is none; any other
/// reference is 1 plus the array index.
/// `draw_state` is the match's shared generator. `slot_seed` is the caller-owned
/// seed used to pick a free slot.
/// A unit's `def` while it is live is its type index. After removal it is 0.
/// A unit's `seat` is 1 plus the player index. `credit_unit` uses the same
/// 1-based rule, and 0 means no credited unit. `motion` is a 1-based index into
/// `motion.blocks`, and 0 means none.
struct UnitEnv {
    KingdomsGame* game = nullptr;
    KingdomsUnit* units = nullptr;
    int32_t unit_count = 0;
    const KingdomsUnitDef* defs = nullptr;
    int32_t def_count = 0;
    KingdomsPlayerPool* pools = nullptr;
    int32_t pool_count = 0;
    uint32_t* draw_state = nullptr;
    uint32_t* slot_seed = nullptr;
    MotionStore motion{};
    combat::ShotEnv* shots = nullptr;
    visibility::SightHooks* sight = nullptr;
    UnitCalls calls{};
};

/// Names the unit routines that have no body yet. Empty once the routines are written.
///
/// @return those names
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Visits one seat's finished live units.
///
/// The seat is walked when it is occupied and its status is 1 or 2, or when the
/// local player's team byte for this seat's index is set. Indexes 0 through 9
/// are read from that player. A larger index uses the sight hooks' team byte.
/// Each unit that is
/// alive, not held, and finished building is shown. A range whose first index
/// is past the last index visits nothing.
///
/// @param env match, units, and calls
/// @param player seat whose units are walked
void walk_finished_units(UnitEnv& env, KingdomsPlayer& player);

/// Visits every occupied playing seat, then marks the phase when marks are on.
///
/// Ten seats are considered. A seat is kept when it is occupied, its status is
/// 1, 2, or 3, and its index is not the absent seat. A failed seat is skipped.
/// The phase id is passed to `mark_phase` only after a seat that was kept, and
/// only when the phase marks are not zero.
///
/// @param env match and calls
void walk_occupied_seats(UnitEnv& env);

/// Fills one empty slot from the definition named by its type id.
///
/// Stores the live bit, the footprint, the position, the cell, the heading,
/// and the health. A selector of 0 leaves the unit unfinished with no health.
/// Any other selector stores no build remainder and the definition's health.
/// The heading draw is bounded by the build angle. The following draw stores
/// a word from 0 through 65535.
///
/// @param env match, definitions, generator, and calls
/// @param unit slot to fill; its type id is already stored
/// @param pos_x world x, in 16.16
/// @param pos_y world y, in 16.16
/// @param pos_z world z, in 16.16
/// @param selector zero leaves the unit unfinished
void fill_unit_slot(
    UnitEnv& env, KingdomsUnit& unit, int32_t pos_x, int32_t pos_y, int32_t pos_z, int32_t selector
);

/// Reserves one motion record, constructs it, and stores its index on the unit.
///
/// A full store ends the program and names `unit motion`. A constructor that
/// returns null stores no motion and does not return the record to the store.
///
/// @param env motion store and calls
/// @param unit unit that receives the motion
void attach_unit_motion(UnitEnv& env, KingdomsUnit& unit);

/// Writes the type id, fills the slot, binds its script, and may attach motion.
///
/// Motion is attached only when the definition's movement code is exactly 1.
///
/// @param env match, definitions, and calls
/// @param unit slot already chosen
/// @param type type id; the low 16 bits are stored
/// @param pos_x world x, in 16.16
/// @param pos_y world y, in 16.16
/// @param pos_z world z, in 16.16
/// @param selector zero leaves the unit unfinished
void prepare_placed_unit(
    UnitEnv& env,
    KingdomsUnit& unit,
    uint32_t type,
    int32_t pos_x,
    int32_t pos_y,
    int32_t pos_z,
    int32_t selector
);

/// Turns a scaled spread back toward the value that was scaled.
///
/// The result is the sign-extended high 16 bits of the 32-bit sum.
///
/// @param scaled value previously scaled
/// @return the signed spread
[[nodiscard]] int32_t unscale_spread(int32_t scaled) noexcept;

/// Scales one signed spread.
///
/// Adds 900, keeps the low 32 bits, shifts those left by 16, multiplies by
/// the double nearest to one thousandth, and truncates toward zero. Only the
/// low 32 bits of that truncation are kept.
///
/// @param spread signed spread
/// @return the scaled value
[[nodiscard]] int32_t scale_spread(int32_t spread) noexcept;

/// Draws a spread from 0 through 200 and scales it.
///
/// The 900 is added once, inside the scaling. The generator state advances
/// unless the bound would not advance it.
///
/// @param state match generator state
/// @return the scaled draw
[[nodiscard]] int32_t draw_scaled_spread(uint32_t& state) noexcept;

/// Places one unit for a seat, or returns null when the seat cannot take it.
///
/// Rejects a type of 0, a type at or past the definition count, and a definition
/// that is not kept. When the definition's limit is not the all-ones word, a
/// live count at or above that limit rejects the placement. The all-ones limit
/// skips the count when the count gate is 0, the seat index is at least 10, or
/// the seat's live-unit byte is 0. Otherwise a nonzero count gate asks the seat
/// limit, and a zero result rejects the placement. An equal per-player limit
/// and live count also rejects it; a live count above the per-player limit does
/// not, by itself.
///
/// A slot word of 0 picks a free slot. Any other slot word is an index in the
/// low 16 bits, and index 0 cannot be requested. The chosen slot must lie in
/// the match array and in the seat's inclusive range, and it must not be alive.
/// The two low flag bits are then replaced from `flag_merge`. A positive top
/// speed stores the scaled draw times that speed, shifted down by 16. Any other
/// top speed is stored as it is.
///
/// The seat argument's unit count increases by one. A unit that is not a feature
/// also increases that seat's placement count. A nonzero `pool_flag` adds the
/// definition's stored mogrium to the pool of the seat already written on the
/// unit: the same value is added to the level, the total, and the cap.
///
/// @param env match, units, definitions, pools, seeds, and calls
/// @param seat seat index; the low 8 bits select the player
/// @param type type id
/// @param pos_x world x, in 16.16
/// @param pos_y world y, in 16.16
/// @param pos_z world z, in 16.16
/// @param selector zero leaves the unit unfinished; nonzero may activate it
/// @param flag_merge low two bits replace the unit's low two flag bits
/// @param slot zero picks a free slot; otherwise the low 16 bits are the index
/// @param count_gate nonzero asks the seat limit when the count is not skipped
/// @param pool_flag nonzero adds the stored mogrium to the unit's seat pool
/// @return the placed unit, or null when the placement is rejected
[[nodiscard]] KingdomsUnit* sim_place_unit(
    UnitEnv& env,
    uint32_t seat,
    uint32_t type,
    int32_t pos_x,
    int32_t pos_y,
    int32_t pos_z,
    int32_t selector,
    uint32_t flag_merge,
    uint32_t slot,
    int32_t count_gate,
    int32_t pool_flag
);

/// Places one unit from a spawn message, or returns null when the seat or slot is refused.
///
/// The seat index must be below 10, the seat occupied, its status 1, 2, or 3,
/// and its index not the absent seat. A slot word of 0 is refused. The slot
/// must lie in the match array. It is not checked against the seat's own range.
/// A live dying unit is removed first. A live unit that is not dying is told
/// to die, and is not removed. The slot is then filled with selector 0. The
/// message speed is stored as the speed limit. The two low flag bits are replaced
/// from the message. The seat's unit count increases by one, and a unit that is
/// not a feature also increases the placement count.
///
/// @param env match, units, definitions, and calls
/// @param seat seat index
/// @param message spawn message
/// @return the filled unit, or null when the seat or slot is refused
[[nodiscard]] KingdomsUnit*
net_handle_unit_spawn(UnitEnv& env, uint8_t seat, const UnitSpawnMessage& message);

/// Removes one live unit from the match.
///
/// A unit that is not alive is left as it is. Otherwise the sight record is
/// hidden, the mission and the notify object are told, and a carried unit is
/// unlinked. The high nibble of the step code selects a kill credit, a loss
/// tally, or neither. High nibbles 14 and 15 also ask for a feature, and a
/// nonzero low nibble asks for one more. The script, the motion, and a heap
/// block are released. The live bit is cleared and the seat's unit count drops
/// by one. A count that lands on 0 reads the mission word twice.
///
/// @param env match, units, pools, motion store, and calls
/// @param unit unit to remove
void sim_remove_unit(UnitEnv& env, KingdomsUnit& unit);

} // namespace oa::kingdoms::sim::core::units
