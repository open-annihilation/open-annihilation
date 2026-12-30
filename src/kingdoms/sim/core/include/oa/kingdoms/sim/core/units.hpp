// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Placing a unit, filling its slot, spawning one from a message, and removing one.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/map/areas.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::combat {
struct ShotEnv;
}

namespace oa::kingdoms::sim::core::units {

/// The motion record the movement module pins. A unit stores a 1-based index, and 0 is none.
using UnitMotion = movement::Motion;

/// Free motion records. `free_ids` holds 1-based indexes.
///
/// Allow one record per unit slot with movement code 1. A replacement
/// normally reuses the record returned by the death handler. If the script
/// holds the old unit through the spawn, allow a spare record for the new
/// motion. Exhausting the store ends the match.
struct MotionStore {
    UnitMotion* blocks = nullptr;
    int32_t* free_ids = nullptr;
    int32_t capacity = 0;
    int32_t free_count = 0;
    /// Optional local ground path per motion. The same one-based slot
    /// names both records. With no pool the caller supplies a single offer.
    std::span<movement::Navigator> paths{};
    /// Remote ground slots follow the local range of navigator references.
    /// Each path uses the same index as its motion in the corresponding pool.
    std::span<movement::RemotePath> remote_paths{};
    /// Flying navigators follow both ground ranges, local first. Each
    /// supplied range has one slot per motion, including the spare.
    std::span<movement::LocalFlyer> local_flyers{};
    std::span<movement::RemoteFlyer> remote_flyers{};

    /// Resolves a local flying navigator in the match's combined path ranges.
    /// @param ref one-based navigator reference
    /// @return the pooled flyer, or null for another range or no navigator
    [[nodiscard]] movement::LocalFlyer* local_flyer(oa_ref32 ref) const noexcept;

    /// Resolves the navigator of a unit this machine moves, on the ground or in the air.
    /// A reference to neither ends the program.
    /// @param ref one-based navigator reference
    /// @return the navigator that takes a change of the unit's stop heading
    [[nodiscard]] movement::LocalNavigator local_navigator(oa_ref32 ref) const;
};

#pragma pack(push, 1)

/// The first word of the mission selected for this match.
struct MissionHeader {
    int32_t kind{};
};

OA_ASSERT_SIZE(MissionHeader, 4);
OA_ASSERT_OFFSET(MissionHeader, kind, 0);

/// Message that places one unit into a numbered slot. 31 bytes.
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
/// - `clear_weapon_words`: combat. Clears two words of slot 0, 1 or 2.
/// - `ready_weapon_slot`: combat. Only the low byte of the slot index counts.
/// - `assign_squad`: sim/ai. `which` is 0. It may write the squad index.
/// - `release_navigator`: movement. Releases a ground, remote or individually supplied
///   navigator with flag 1. A pooled local flyer has no owned path and is returned with
///   its motion record.
/// - `bind_script`: the script module.
/// - `seat_type_limit`: sim/ai. Zero rejects the placement. Takes the seat, of which
///   only the low byte counts, the type and the number of live units.
/// - `send_unit_spawn`: net records.
/// - `send_build_complete`: net records. Both units are the unit just placed.
/// - `mission_placed` and `mission_removed`: the mission's end conditions.
/// - `notify_placed` and `notify_removed`: the match's map script and its pointer
///   contacts.
/// - `write_log`: the log sink. Null means the log is closed. The bytes exclude the
///   terminating NUL. `length` counts them.
/// - `send_unit_death`: combat. Sends reason 0 and applies the death locally before
///   returning. A script hold can delay removal.
/// - `send_carry_link`: movement. Detaches the unit from its carrier: the values are 0
///   (no carrier), -1 (no piece), 1 and 0.
/// - `place_feature`: the features module. The four values are the corpse level, whether
///   to ask for the effect, the stone mark and the frozen mark.
/// - `notify_activity`: combat. Detonates the unit. `high_is_five` is 1 when the high
///   nibble of the step code is 5, and 0 otherwise.
/// - `release_script`: the script module. `one` is 1. The reference is then cleared.
/// - `release_script_machine`: the model, `render_free_model_object_state`. The
///   reference is then cleared.
/// - `mission_word_three`: the hud, when the mission word is 3. The value is the seat's
///   network id.
/// - `mission_word_two`: the hud, when the mission word is 2. The value is the seat.
struct UnitCalls {
    void* context = nullptr;
    void (*clear_weapon_words)(void* context, KingdomsUnit& unit, int32_t slot) = nullptr;
    void (*ready_weapon_slot)(void* context, KingdomsUnit& unit, int32_t slot) = nullptr;
    void (*assign_squad)(void* context, KingdomsUnit& unit, int32_t which) = nullptr;
    void (*release_navigator)(void* context, oa_ref32 navigator, int32_t release) = nullptr;
    void (*bind_script)(void* context, KingdomsUnit& unit) = nullptr;
    int32_t (*seat_type_limit)(void* context, uint32_t seat, uint32_t type, int32_t count) =
        nullptr;
    void (*send_unit_spawn)(void* context, KingdomsUnit& unit) = nullptr;
    void (*send_build_complete)(void* context, KingdomsUnit& unit, KingdomsUnit& same) = nullptr;
    void (*mission_placed)(void* context, KingdomsGame& game, KingdomsUnit& unit) = nullptr;
    void (*mission_removed)(void* context, KingdomsGame& game, KingdomsUnit& unit) = nullptr;
    void (*notify_placed)(void* context, KingdomsUnit& unit) = nullptr;
    void (*notify_removed)(void* context, KingdomsUnit& unit) = nullptr;
    void (*write_log)(void* context, const char* bytes, int32_t length) = nullptr;
    void (*send_unit_death)(void* context, KingdomsUnit& unit, int32_t zero) = nullptr;
    void (*send_carry_link)(
        void* context,
        KingdomsUnit& unit,
        int32_t second,
        int32_t third,
        int32_t fourth,
        int32_t fifth
    ) = nullptr;
    void (*place_feature)(
        void* context,
        KingdomsUnit& unit,
        int32_t second,
        int32_t third,
        int32_t fourth,
        int32_t fifth
    ) = nullptr;
    void (*notify_activity)(void* context, KingdomsUnit& unit, int32_t high_is_five) = nullptr;
    void (*release_script)(void* context, KingdomsUnit& unit, int32_t one) = nullptr;
    void (*release_script_machine)(void* context, oa_ref32 machine) = nullptr;
    void (*mission_word_three)(void* context, uint32_t directplay_id) = nullptr;
    void (*mission_word_two)(void* context, KingdomsPlayer& player) = nullptr;
};

/// Records and stores one placement reads. The caller owns every array.
///
/// `units` is the match array. A seat's unit range holds inclusive indexes into it.
/// `defs` is indexed by the type id. Only a received spawn may select index 0.
/// `pools` is indexed by a seat's pool reference. Reference 0 is none; any other
/// reference is 1 plus the array index.
/// `draw_state` is the match's shared generator. `slot_seed` is the caller-owned
/// seed used to pick a free slot.
/// A unit's `def` while it is live is its type index. After removal it is 0.
/// A unit's `seat` is 1 plus the player index. `credit_unit` uses the same
/// 1-based rule, and 0 means no credited unit. `motion` is a 1-based index into
/// `motion.blocks`, and 0 means none.
///
/// `mission` names the match's current mission. `offer` supplies the new motion's
/// navigator. A null pointer for the chosen kind leaves the motion without one.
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
    KingdomsMatchSettings* settings = nullptr;
    /// Single bound player map for an isolated unit operation. A live match
    /// resolves each sight record through the selected player's map instead.
    uint8_t* los_bytes = nullptr;
    uint16_t* sight_words = nullptr;
    const uint8_t* height_bytes = nullptr;
    map::SightHooks area_sight{};
    map::MapWorld map{};
    std::span<const map::MapPlot> plots{};
    map::FootprintHooks footprint{};
    map::SettleHooks settle{};
    visibility::SightQueue* sight_queue = nullptr;
    phases::PhaseClockHooks phase{};
    movement::NavigatorOffer offer{};
    movement::NavigatorHooks navigator_hooks{};
    const MissionHeader* mission = nullptr;
    orders::IssueOrderHooks* activity = nullptr;
    UnitCalls calls{};
    /// Local broadcasts also need combat records when a skirmish is being recorded.
    bool record_local{};
};

/// Visits one seat's finished live units.
///
/// The seat is walked when it is occupied and its status is 1 or 2, or when the
/// local player's team byte for this seat's index is set. Indexes 0 through 9
/// are read from that player. A larger index uses the sight hooks' team byte.
/// Shows live, finished units unless held. A range whose first index
/// is past the last index visits nothing.
///
/// @param[in,out] env match, units, and calls
/// @param player seat whose units are walked
/// @quirk An unordered build remainder counts as finished, as does either signed zero.
void walk_finished_units(UnitEnv& env, KingdomsPlayer& player);

/// Visits every occupied playing seat, then marks the phase when marks are on.
///
/// Ten seats are considered. A seat is kept when it is occupied, its status is
/// 1, 2, or 3, and its index is not the absent seat. A failed seat is skipped.
/// After a seat that was kept, and only when the phase marks are not zero,
/// slot 27 of the match phase clock is accumulated.
///
/// @param[in,out] env match and calls
void walk_occupied_seats(UnitEnv& env);

/// Fills one empty slot from the definition named by its type id.
///
/// Stores the live bit, the footprint, the position, the cell, the heading,
/// and the health. A selector of 0 leaves the unit unfinished with no health.
/// Any other selector stores no build remainder and the definition's health.
/// The heading draw is bounded by the build angle. The following draw stores
/// a word from 0 through 65535.
///
/// @param[in,out] env match, definitions, generator, and calls
/// @param[in,out] unit slot to fill; its type id is already stored
/// @param pos_x world x, in 16.16
/// @param pos_y world y, in 16.16
/// @param pos_z world z, in 16.16
/// @param selector zero leaves the unit unfinished
void fill_unit_slot(
    UnitEnv& env, KingdomsUnit& unit, int32_t pos_x, int32_t pos_y, int32_t pos_z, int32_t selector
);

/// Reserves one motion record, builds it, and stores its index on the unit.
///
/// A full store ends the program and names `unit motion`. The unit stores the
/// index of the record the builder returns. A null navigator offer for the
/// kind that is built leaves the navigator word at 0 and still stores the index.
///
/// @param[in,out] env motion store and calls
/// @param[in,out] unit unit that receives the motion
void attach_unit_motion(UnitEnv& env, KingdomsUnit& unit);

/// Writes the type id, fills the slot, binds its script, and may attach motion.
///
/// Motion is attached only when the definition's movement code is exactly 1.
///
/// @param[in,out] env match, definitions, and calls
/// @param[in,out] unit slot already chosen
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
/// Advances the generator once. Scaling adds 900 to the draw.
///
/// @param[in,out] state match generator state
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
/// @param[in,out] env match, units, definitions, pools, seeds, and calls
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
/// A dying unit is removed first. For any other live unit, the death handler
/// decides removal. The slot is then filled with selector 0. The
/// message speed is stored as the speed limit. The two low flag bits are replaced
/// from the message. The seat's unit count increases by one, and a unit that is
/// not a feature also increases the placement count.
///
/// @param[in,out] env match, units, definitions, and calls
/// @param seat seat index
/// @param message spawn message
/// @return the filled unit, or null when the seat or slot is refused
[[nodiscard]] KingdomsUnit*
net_handle_unit_spawn(UnitEnv& env, uint8_t seat, const UnitSpawnMessage& message);

/// Empties a slot that another machine gives to a new unit. A unit still held there, as one that
/// fades away is, goes at once: a new unit takes the slot's motion and model anew, and those of a
/// held one would be lost to the match.
///
/// @param[in,out] env match, units and calls
/// @param slot the slot; one outside the match array is passed over
void sim_vacate_slot(UnitEnv& env, uint16_t slot);

/// Removes one live unit from the match.
///
/// A unit that is not alive is left as it is. Otherwise the sight record is
/// hidden, the mission and the notify object are told, and a carried unit is
/// unlinked. The high nibble of the step code selects a kill credit, a loss
/// tally, or neither. High nibbles 14 and 15 also ask for a feature, and a
/// nonzero low nibble asks for one more. The heap block is cleared, then the
/// script, the model state, and the motion are released. The live bit is
/// cleared and the seat's unit count drops by one. A count that lands on 0
/// reads the mission word twice.
///
/// @param[in,out] env match, units, pools, motion store, and calls
/// @param[in,out] unit unit to remove
/// @quirk Credit seat 10 skips the seat tally but still permits credit to a unit.
void sim_remove_unit(UnitEnv& env, KingdomsUnit& unit);

/// Accepts an effect column without changing the scene.
/// @param point world location
/// @param size requested width
/// @param duration requested lifetime
/// @param layer requested layer
void sim_effect_column(
    const map::CellPoint& point, int32_t size, int32_t duration, int32_t layer
) noexcept;

} // namespace oa::kingdoms::sim::core::units
