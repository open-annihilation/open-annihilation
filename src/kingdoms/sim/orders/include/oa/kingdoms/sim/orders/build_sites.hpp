// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Issuing a building and seeking a site, and the module's squad records.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/vtol_build.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> build_sites_not_implemented = {};

/// Squad slots on a seat's squad table. Slot 0 is the first entry and holds no
/// squad. The game places squads in slots 1 through 0x62.
inline constexpr int32_t squad_table_slot_count = 0x63;

/// Builder-band squad slots, inclusive, stepped by two.
inline constexpr int32_t builder_slot_first = 0x15;
inline constexpr int32_t builder_slot_last = 0x31;

/// High-band squad slots, inclusive, stepped by two.
inline constexpr int32_t high_slot_first = 0x33;
inline constexpr int32_t high_slot_last = 0x4f;

/// Scatter samples taken while placing a building away from other units.
inline constexpr int32_t scatter_attempts = 0x14;

/// Bytes of one entry of a squad's unit list. List positions step by this.
inline constexpr uint32_t squad_list_entry_bytes = 4;

/// Words of a squad's state that the squad's kind gives a meaning. They follow
/// the squad's number and one word after it.
inline constexpr int32_t squad_value_count = 8;

/// Words of a build-site squad, the kind these routines drive.
///
/// The squad whose slot is counted together with this one.
inline constexpr int32_t squad_value_paired_slot = 0;
/// Progress at which the commander seeks a site instead of building.
inline constexpr int32_t squad_value_threshold = 1;
/// Units the paired count must stay below for the squad to be chosen.
inline constexpr int32_t squad_value_quota = 3;
/// Pool slot of the unit last remembered, or zero when none is.
inline constexpr int32_t squad_value_saved_slot = 4;
/// Cleared when the squad is taken as an empty builder slot.
inline constexpr int32_t squad_value_cleared = 5;

/// Words of a builder squad.
///
/// Its build site: 0 is none, a positive value is one past a primary index, a
/// negative value is the ones' complement of an alternate index.
inline constexpr int32_t builder_value_site = 0;
/// The first of its four quotas. The others follow it.
inline constexpr int32_t builder_value_quota_first = 1;
/// The first of its three budgets. The others follow it.
inline constexpr int32_t builder_value_budget_first = 5;

#pragma pack(push, 1)

/// The state of one squad, 0xc4 bytes. A seat keeps one per squad slot, in
/// slot order. References are 32-bit.
///
/// The unit list holds four-byte unit references. Its begin and end are list
/// positions (see `SquadLinks::list_entry`). A begin of zero is an empty list,
/// and the end is exclusive.
struct SquadState {
    /// Seat that owns the squad (`KingdomsPlayer`).
    oa_ref32 seat{};
    /// The squad's number. Squad 1 draws the wider builder quotas.
    int32_t number{};
    int32_t formation{}; ///< ? value selected for the formation
    /// Words the squad's kind gives a meaning; see the `squad_value_` and
    /// `builder_value_` indices.
    int32_t values[squad_value_count]{};
    int32_t occupied{};
    uint8_t movement_tallies[0x80]{};
    int32_t dirty{};    ///< set when the formation, occupancy or a top speed changes
    uint8_t list_tag{}; ///< high byte of the seat reference at creation
    uint8_t carried_after_tag[3]{};
    /// First list position of the squad's units, or zero for an empty list.
    oa_ref32 units_begin{};
    /// List position one past the last unit.
    oa_ref32 units_end{};
    oa_ref32 units_limit{}; ///< one past the reserved list positions
};

OA_ASSERT_SIZE(SquadState, 0xc4);
OA_ASSERT_OFFSET(SquadState, seat, 0x0);
OA_ASSERT_OFFSET(SquadState, number, 0x4);
OA_ASSERT_OFFSET(SquadState, formation, 0x8);
OA_ASSERT_OFFSET(SquadState, values, 0xc);
OA_ASSERT_OFFSET(SquadState, occupied, 0x2c);
OA_ASSERT_OFFSET(SquadState, movement_tallies, 0x30);
OA_ASSERT_OFFSET(SquadState, dirty, 0xb0);
OA_ASSERT_OFFSET(SquadState, list_tag, 0xb4);
OA_ASSERT_OFFSET(SquadState, carried_after_tag, 0xb5);
OA_ASSERT_OFFSET(SquadState, units_begin, 0xb8);
OA_ASSERT_OFFSET(SquadState, units_end, 0xbc);
OA_ASSERT_OFFSET(SquadState, units_limit, 0xc0);

/// One squad, 0x14 bytes: the object a squad-table slot names. Every kind of
/// squad has this layout. The kind is the operation table.
struct BuildSquad {
    /// Operation table. The kind of squad is read from it, and the squad's
    /// position call is its third entry.
    oa_ref32 operations{};
    /// Squad table that holds this squad (`BuildSquadTable`).
    oa_ref32 table{};
    /// State of this squad (`SquadState`).
    oa_ref32 state{};
    /// Simulation tick on which a builder squad next wakes. Zero when the
    /// squad is made.
    uint32_t wake_tick{};
    /// The table's seat index, widened from its byte when the squad is made.
    uint32_t seat_index{};
};

OA_ASSERT_SIZE(BuildSquad, 0x14);
OA_ASSERT_OFFSET(BuildSquad, operations, 0x0);
OA_ASSERT_OFFSET(BuildSquad, table, 0x4);
OA_ASSERT_OFFSET(BuildSquad, state, 0x8);
OA_ASSERT_OFFSET(BuildSquad, wake_tick, 0xc);
OA_ASSERT_OFFSET(BuildSquad, seat_index, 0x10);

/// A seat's squad table, 0x1a7 bytes: the squads of one computer seat by slot.
struct BuildSquadTable {
    /// Seat whose squads these are (`KingdomsPlayer`).
    oa_ref32 seat{};
    /// The seat's index byte.
    uint8_t seat_index{};
    /// Ticks until the next opening assignment. Starts at 30.
    uint32_t order_countdown{};
    /// Cleared when the table is made.
    uint32_t after_countdown{};
    /// Simulation tick from which a commander builds plainly.
    uint32_t ready_tick{};
    /// Squad in each slot (`BuildSquad`). Slot 0 is zero.
    oa_ref32 squads[squad_table_slot_count]{};
    /// Cleared with the slots when the table is made. No squad is placed here.
    uint32_t after_squads{};
    /// Unit the finished-unit walk visits next. The seat's last unit when the
    /// table is made.
    oa_ref32 cursor{};
    /// Returned when the activate gate is not open. 1 when the seat's status
    /// is 2 at creation.
    uint8_t gate_fallback{};
    /// Set after the opening assignment has run once.
    uint8_t opening_done{};
};

OA_ASSERT_SIZE(BuildSquadTable, 0x1a7);
OA_ASSERT_OFFSET(BuildSquadTable, seat, 0x0);
OA_ASSERT_OFFSET(BuildSquadTable, seat_index, 0x4);
OA_ASSERT_OFFSET(BuildSquadTable, order_countdown, 0x5);
OA_ASSERT_OFFSET(BuildSquadTable, after_countdown, 0x9);
OA_ASSERT_OFFSET(BuildSquadTable, ready_tick, 0xd);
OA_ASSERT_OFFSET(BuildSquadTable, squads, 0x11);
OA_ASSERT_OFFSET(BuildSquadTable, after_squads, 0x19d);
OA_ASSERT_OFFSET(BuildSquadTable, cursor, 0x1a1);
OA_ASSERT_OFFSET(BuildSquadTable, gate_fallback, 0x1a5);
OA_ASSERT_OFFSET(BuildSquadTable, opening_done, 0x1a6);

#pragma pack(pop)

/// Finds the records that the squad records' 32-bit references name.
///
/// A call that is unset ends the program and names the call. So does a
/// reference that names nothing.
struct SquadLinks {
    void* context{};

    /// Seat a table or a state names.
    KingdomsPlayer* (*seat_at)(void* context, oa_ref32 seat){};

    /// Squad table a squad names.
    BuildSquadTable* (*table_at)(void* context, oa_ref32 table){};

    /// Squad a table slot names.
    BuildSquad* (*squad_at)(void* context, oa_ref32 squad){};

    /// State a squad names.
    SquadState* (*state_at)(void* context, oa_ref32 state){};

    /// Unit reference stored at a list position. Positions are byte positions:
    /// the next entry of a list is four further on.
    oa_ref32 (*list_entry)(void* context, oa_ref32 position){};

    /// Unit a unit reference names.
    KingdomsUnit* (*unit_at)(void* context, oa_ref32 unit){};
};

/// Units on a squad's list. A zero begin counts nothing. The difference of the
/// two positions wraps and is shifted down arithmetically, as entries of four
/// bytes.
///
/// @param state squad state
/// @return the number of entries
[[nodiscard]] inline int32_t squad_list_count(const SquadState& state) noexcept {
    if (state.units_begin == 0)
        return 0;
    return static_cast<int32_t>(state.units_end - state.units_begin) >> 2;
}

/// True when a squad's list holds no whole entry. A zero begin is empty.
///
/// @param state squad state
/// @return true when the list is empty
[[nodiscard]] inline bool squad_list_empty(const SquadState& state) noexcept {
    if (state.units_begin == 0)
        return true;
    return ((state.units_end - state.units_begin) & 0xfffffffcu) == 0u;
}

/// Calls these routines make into other units, and what the routines of other
/// units that they call directly need. An unset call ends the program and names
/// the call. It does not skip.
///
/// Results that the callers test in the low byte are `uint8_t`. Results they
/// test in the whole register are `int32_t`. The random draw is not a call
/// here: the caller owns that state.
struct BuildSiteHooks {
    void* context{};

    /// The squad records' references. The caller binds them.
    SquadLinks links{};

    /// Order a reference names. The order-queue unit binds this.
    KingdomsOrder* (*order_at)(void* context, oa_ref32 order){};

    /// Definition a unit's definition reference names.
    const KingdomsUnitDef* (*unit_definition)(void* context, oa_ref32 definition){};

    /// First entry of the match's definition array. A piece index selects an
    /// entry of it.
    const KingdomsUnitDef* (*definition_array)(void* context, oa_ref32 definitions){};

    /// Weapon a weapon slot's reference names. Zero is not passed.
    const KingdomsWeapon* (*weapon_at)(void* context, oa_ref32 weapon){};

    /// Production pool a seat's pool reference names.
    const KingdomsPlayerPool* (*pool_at)(void* context, oa_ref32 pool){};

    /// The word at motion plus four, as the object a yard probe takes. Null
    /// means that word is zero, and the cell is then accepted without a probe.
    void* (*motion_probe)(void* context, oa_ref32 motion){};

    /// Squad position: the third operation of the squad's table, dispatched on
    /// the squad's kind. The low byte is the result. On success the three
    /// words are written. X is the first, Z is the third.
    uint8_t (*squad_position)(void* context, const BuildSquad& squad, map::CellPoint& point){};

    /// Position used when the squad position call returns zero: the seat's
    /// stored build position. The result register is ignored. Unit 08 of the
    /// orders module binds this.
    void (*query_position)(void* context, uint32_t seat_index, map::CellPoint& point){};

    /// Whole-register measure whose square root becomes a search radius.
    /// `which` is 1. The builder-squad tallies bind this.
    int32_t (*site_measure)(void* context, const BuildSquad& squad, int32_t which){};

    /// Whole-register count. Callers compare it with zero and with values
    /// above zero. `which` is 4. The builder-squad tallies bind this.
    int32_t (*order_count)(void* context, const BuildSquad& squad, int32_t which){};

    /// Whole-register progress, compared with the squad threshold. `which` is
    /// 2. The builder-squad tallies bind this.
    int32_t (*build_progress)(void* context, const BuildSquad& squad, int32_t which){};

    /// Script record named by an order's kind byte. A code of 1 or 2 stops
    /// the issue.
    const ScriptKind* (*order_kind)(void* context, uint8_t kind){};

    /// Order id written for a name. The low byte is the id.
    uint8_t (*order_id)(void* context, const char* name){};

    /// Piece index. The low 16 bits are the definition index. A zero low half
    /// means there is no piece. `flag` is 0 or 1. The whole register is kept
    /// for the class query. Unit 08 of the orders module binds this.
    uint32_t (*piece_index)(
        void* context, uint32_t seat_index, const KingdomsUnit& unit, int32_t flag
    ){};

    /// Whole-register count of the seat's units of a piece's type. Compared
    /// with 4, and also folded to 0 or 1. The computer player binds this.
    int32_t (*piece_class)(void* context, uint32_t seat_index, uint32_t piece){};

    /// Places a footprint. The low byte is the result. On success X and Z of
    /// `out_point` are written. Y is left as the caller passed it. Unit 08 of
    /// the orders module binds this.
    uint8_t (*place_footprint)(
        void* context,
        uint32_t seat_index,
        const map::CellPoint& position,
        int32_t radius,
        const KingdomsUnitDef& definition,
        map::CellPoint& out_point
    ){};

    /// Yard probe. The low byte is the result. Nonzero accepts the cell.
    /// Called only when the motion probe is non-null. The six integers are the
    /// unit cell, a pair of ones, the adjusted cell, the adjusted footprint,
    /// one, and zero. The placement unit binds this.
    uint8_t (*probe_cell)(
        void* context,
        void* probe,
        int32_t origin_cell,
        int32_t ones,
        int32_t target_cell,
        int32_t footprint_pair,
        int32_t one,
        int32_t water
    ){};

    /// Phase sample. Called with 0x21 before a probe and 0x22 after it, and
    /// only when phase marks are enabled. The result is ignored. The phase
    /// clock of the core binds this.
    void (*phase_mark)(void* context, KingdomsPhaseTimer& timer, int32_t mark){};

    /// Float left by the third weapon's cost query. `weapon` is that weapon.
    /// The unit is the stack argument. Combat binds this.
    float (*shot_cost)(void* context, const KingdomsWeapon& weapon, const KingdomsUnit& unit){};

    /// Whole-register reach of the first weapon against another unit. A value
    /// above zero keeps the unit. Combat binds this.
    int32_t (*weapon_reach)(
        void* context, const KingdomsWeapon& weapon, const KingdomsUnit& other
    ){};

    /// Low byte of the first weapon's behavior query. No further argument.
    /// Combat binds this.
    uint8_t (*weapon_behavior)(void* context, const KingdomsWeapon& weapon){};

    /// Records an empty builder slot: the table's seat, the slot, and zero.
    /// The result is ignored. The placement unit binds this.
    void (*note_empty_slot)(void* context, oa_ref32 seat, int32_t slot, int32_t zero){};

    /// Queues a script. Only the script byte is read: a zero byte makes the
    /// queue return without writing. The result is ignored. The order-queue
    /// unit binds this.
    void (*queue_script)(
        void* context,
        uint8_t script,
        int32_t second,
        KingdomsUnit* unit,
        int32_t fourth,
        const map::CellPoint* point,
        int32_t sixth,
        int32_t seventh,
        int32_t eighth,
        int32_t ninth,
        int32_t tenth,
        int32_t eleventh
    ){};

    /// What the order-script choice reads. The HUD's mode byte is `assist`.
    const OrderChoiceHooks* choice{};
    OrderChoiceView choice_view{};
    uint8_t assist{};

    /// Nearby-unit pictures of the ten seats, for the gather.
    SeatPicture* const* seat_pictures{};

    /// Piece store and calls, for dropping a unit's order pieces.
    OrderPieceEnv* pieces{};

    /// Yard bytes, plots and the calls the footprint test makes.
    const uint8_t* yard{};
    const map::MapWorld* map_world{};
    const map::FootprintHooks* footprint{};

    /// Calls the build-by-name issue makes.
    const VtolBuildHooks* build_by_name{};
};

/// True when a squad unit is busy building a piece whose yard cell is solid.
///
/// Walks the squad's unit list from begin to end. A unit counts when its first
/// order is set, the order's low mark byte has bit 0x8 set, and the piece
/// definition has the yard-solid capability. The result is the low byte.
///
/// @param squad squad whose units are walked
/// @param definitions definition array indexed by the order's piece index
/// @param hooks references and the order lookup
/// @return 1 when such a piece is present, otherwise 0
[[nodiscard]] uint8_t squad_has_yard_solid_piece(
    const BuildSquad& squad, const KingdomsUnitDef* definitions, const BuildSiteHooks& hooks
);

/// Spacing for a build mode.
///
/// Modes 0, 1, 2 and 3 are 14, 10, 7 and 5. Any other mode, including a mode
/// above 3 and a negative mode, is 1.
///
/// @param mode build mode
/// @return the spacing
[[nodiscard]] int32_t build_spacing(int32_t mode) noexcept;

/// Five times the spacing of a build mode.
///
/// @param mode build mode
/// @return five times `build_spacing`
[[nodiscard]] int32_t build_spacing_scaled(int32_t mode) noexcept;

/// Search radius for a build mode, in world units.
///
/// The squad position is queried first. When that returns zero, this returns
/// zero and does not write `radius`. Otherwise the radius is the square root
/// of the site measure, times the mode's spacing, truncated toward zero,
/// halved toward zero, and raised to five times the spacing when that is
/// larger. The stored value is that length shifted left by 4. The result is
/// the low byte, and it is 1 when the radius is stored.
///
/// @param squad squad being measured
/// @param mode build mode
/// @param radius written only when the position query succeeds
/// @param hooks position and measure calls
/// @return 1 when `radius` is written, otherwise 0
[[nodiscard]] uint8_t build_search_radius(
    const BuildSquad& squad, int32_t mode, int32_t& radius, const BuildSiteHooks& hooks
);

/// Remembers a unit's pool slot, or clears it.
///
/// A null unit, or a unit whose alive bit is clear, stores zero. Any other
/// unit stores its pool slot as a 32-bit value.
///
/// @param squad squad that keeps the slot
/// @param unit unit to remember, or null
/// @param links references
void remember_build_unit(BuildSquad& squad, const KingdomsUnit* unit, const SquadLinks& links);

/// Unit remembered on the squad, when it is still an alive unit in the pool.
///
/// A saved slot of zero returns null. The address is the pool base plus the
/// slot times the unit size. An address below the base, above the inclusive
/// end, or a unit whose alive bit is clear, returns null.
///
/// @param squad squad that keeps the slot
/// @param pool first unit of the pool
/// @param pool_end last address that is still inside the pool
/// @param links references
/// @return the unit, or null
[[nodiscard]] KingdomsUnit* saved_build_unit(
    const BuildSquad& squad, KingdomsUnit* pool, KingdomsUnit* pool_end, const SquadLinks& links
);

/// Units on this squad plus units on the squad its paired slot names.
///
/// A zero list begin contributes zero. The paired squad is the squad at that
/// slot of this squad's table. Its list is counted the same way.
///
/// @param squad squad being counted
/// @param links references
/// @return the sum of the two counts
[[nodiscard]] int32_t paired_squad_count(const BuildSquad& squad, const SquadLinks& links);

/// First empty builder-band slot, or zero when every slot is in use.
///
/// Slots run from 0x15 through 0x31, stepping by two. An empty list stores
/// zero at the squad's cleared word and notes the slot with the table's seat
/// and zero.
///
/// @param table squad table
/// @param hooks references and the empty-slot call
/// @return the slot, or zero
[[nodiscard]] int32_t open_builder_slot(BuildSquadTable& table, const BuildSiteHooks& hooks);

/// First empty high-band slot, or zero when every slot is in use.
///
/// Slots run from 0x33 through 0x4f, stepping by two. Nothing is written.
///
/// @param table squad table
/// @param links references
/// @return the slot, or zero
[[nodiscard]] int32_t
find_empty_high_squad_slot(const BuildSquadTable& table, const SquadLinks& links);

/// Builder-band slot closest to a point, or zero when none reports a position.
///
/// Empty lists are skipped. The distance keeps the high half of each squared
/// axis and adds those halves. The first squad that reports a position wins,
/// and a later squad replaces it only when its sum is strictly smaller.
///
/// @param table squad table
/// @param point point being measured. Y is not read
/// @param hooks references and the position call
/// @return the slot, or zero
[[nodiscard]] int32_t nearest_builder_squad(
    const BuildSquadTable& table, const map::CellPoint& point, const BuildSiteHooks& hooks
);

/// Closest builder-band slot whose paired count is below its quota.
///
/// The distance rule is the same as `nearest_builder_squad`. A squad at or
/// above its quota is skipped before its position is read.
///
/// @param table squad table
/// @param point point being measured. Y is not read
/// @param hooks references and the position call
/// @return the slot, or zero
[[nodiscard]] int32_t nearest_builder_squad_under_quota(
    const BuildSquadTable& table, const map::CellPoint& point, const BuildSiteHooks& hooks
);

/// Issues a building for one unit, then seeks a site.
///
/// @param squad squad giving the order
/// @param unit unit that will build
/// @param commit low byte selects the commit path. The whole word is passed on
///        to the seek
/// @param game match, for the tick, the definitions and the phase timer
/// @param random_state generator the caller owns
/// @param hooks calls this routine makes
void sim_issue_building_build(
    BuildSquad& squad,
    KingdomsUnit& unit,
    uint32_t commit,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuildSiteHooks& hooks
);

/// Drops a build order on a scattered point around the squad.
///
/// Twenty samples are drawn. A flying unit keeps every sample. Any other unit
/// keeps a sample whose footprint cell is legal. The kept point farthest from
/// the gathered units is queued. When none is legal, nothing is queued.
///
/// @param squad squad giving the order
/// @param unit unit that will build
/// @param game match, for the order-script choice
/// @param random_state generator the caller owns
/// @param hooks calls this routine makes
void issue_scattered_build(
    BuildSquad& squad,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    uint32_t& random_state,
    const BuildSiteHooks& hooks
);

/// Seeks a place to build, and queues the order when two sites are accepted.
///
/// @param squad squad giving the order
/// @param unit unit that will build
/// @param commit low byte, together with the armed flag, selects the early draw
///        and the radius mode
/// @param game match, for the map size
/// @param random_state generator the caller owns
/// @param hooks calls this routine makes
void sim_seek_build_site(
    BuildSquad& squad,
    KingdomsUnit& unit,
    uint32_t commit,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuildSiteHooks& hooks
);

/// Gates a building order and may issue it by the definition's unit name.
///
/// The pace is the seat's production ratio. A pace below seven tenths of one
/// third returns. An order already named for the upper-case build order
/// returns. A missing piece returns. A pace below seven tenths and a cost above
/// 500 draws once, and a nonzero draw takes a second draw that can return. The
/// issue passes the definition's unit name, the unit, and 1.
///
/// @param squad squad giving the order
/// @param unit unit that would build
/// @param game match, for the definitions and the issue
/// @param random_state generator the caller owns
/// @param hooks calls this routine makes
void sim_gate_building_build(
    const BuildSquad& squad,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    uint32_t& random_state,
    const BuildSiteHooks& hooks
);

} // namespace oa::kingdoms::sim::orders
