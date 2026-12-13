// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Issuing a building and seeking a site.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> build_sites_not_implemented = {};

/// Builder-band squad slots, inclusive, stepped by two.
inline constexpr int32_t builder_slot_first = 0x15;
inline constexpr int32_t builder_slot_last = 0x31;

/// High-band squad slots, inclusive, stepped by two.
inline constexpr int32_t high_slot_first = 0x33;
inline constexpr int32_t high_slot_last = 0x4f;

/// Scatter samples taken while placing a building away from other units.
inline constexpr int32_t scatter_attempts = 0x14;

/// Units one gather will hold. A match keeps at most the unit modulus on each
/// of the ten seats. A full store ends the program and names the list.
inline constexpr int32_t nearby_unit_limit =
    OA_KINGDOMS_PLAYER_COUNT * OA_KINGDOMS_UNIT_MODULUS_MAX;

/// World point. X and Z are the ground axes. Y is height.
using SitePoint = oa::kingdoms::sim::map::CellPoint;

/// Order node on a unit. The next node is the following order.
#pragma pack(push, 1)

struct BuildOrderNode {
    uint8_t carried_head[0x4];
    /// Order id compared with the id of a build order.
    uint8_t command{};
    uint8_t carried_after_command[0x11];
    /// Unit this order is aimed at.
    KingdomsUnit* target_unit{};
    uint8_t carried_after_target[0x4];
    int32_t target_x{};
    uint8_t carried_after_x[0x4];
    int32_t target_z{};
    uint8_t carried_mid[0x20];
    /// Definition index of the piece the order builds.
    int32_t piece_index{};
    uint8_t carried_after_piece[0x8];
    /// Busy, aimed-at-a-unit, aimed-at-a-point, and not-blocking bits.
    uint32_t flags{};
    uint8_t carried_after_flags[0x8];
    BuildOrderNode* next{};
};

OA_ASSERT_OFFSET(BuildOrderNode, command, 0x4);
OA_ASSERT_OFFSET(BuildOrderNode, target_unit, 0x16);
OA_ASSERT_OFFSET(BuildOrderNode, target_x, 0x22);
OA_ASSERT_OFFSET(BuildOrderNode, target_z, 0x2a);
OA_ASSERT_OFFSET(BuildOrderNode, piece_index, 0x4e);
OA_ASSERT_OFFSET(BuildOrderNode, flags, 0x5a);
OA_ASSERT_OFFSET(BuildOrderNode, next, 0x66);

/// Kind byte of an order, read from the record named by the node's command.
struct BuildOrderKind {
    uint8_t carried[0x10];
    uint8_t code{};
};

OA_ASSERT_OFFSET(BuildOrderKind, code, 0x10);

/// Float the build gate compares with seven tenths.
struct SquadPace {
    uint8_t carried[0x8];
    float level{};
};

OA_ASSERT_OFFSET(SquadPace, level, 0x8);

/// Seat object a squad table points at. The draw word gates a costly build.
struct SquadInner {
    uint8_t carried[0xe8];
    uint16_t draw_word{};
    uint8_t carried_after_word[0x22];
    SquadPace* pace{};
};

OA_ASSERT_OFFSET(SquadInner, draw_word, 0xe8);
OA_ASSERT_OFFSET(SquadInner, pace, 0x10c);

/// State kept beside one squad.
struct SquadState {
    uint8_t carried_head[0x0c];
    /// Slot of the squad counted together with this one.
    int32_t paired_index{};
    int32_t threshold{};
    uint8_t carried_after_threshold[0x4];
    int32_t quota{};
    /// Pool slot of the unit last saved, or zero when none is saved.
    uint32_t saved_slot{};
    /// Cleared when an empty builder slot is taken.
    int32_t cleared{};
    uint8_t carried_tail[0x94];
    /// Units on the squad. A null begin is an empty list. The end is exclusive.
    KingdomsUnit** units_begin{};
    KingdomsUnit** units_end{};
};

OA_ASSERT_OFFSET(SquadState, paired_index, 0x0c);
OA_ASSERT_OFFSET(SquadState, threshold, 0x10);
OA_ASSERT_OFFSET(SquadState, quota, 0x18);
OA_ASSERT_OFFSET(SquadState, saved_slot, 0x1c);
OA_ASSERT_OFFSET(SquadState, cleared, 0x20);
OA_ASSERT_OFFSET(SquadState, units_begin, 0xb8);
OA_ASSERT_OFFSET(SquadState, units_end, 0xc0);

struct BuildSquadTable;

/// One squad the build orders walk. The operation table is not called.
struct BuildSquad {
    void* operations{};
    BuildSquadTable* parent{};
    SquadState* state{};
    uint32_t carried{};
    /// Key passed to the piece and position lookups.
    void* query{};
};

OA_ASSERT_OFFSET(BuildSquad, parent, 0x8);
OA_ASSERT_OFFSET(BuildSquad, state, 0x10);
OA_ASSERT_OFFSET(BuildSquad, query, 0x1c);

/// Squad pointers for one seat. Slot 0 is the first entry. The ready tick is
/// compared with the simulation tick.
struct BuildSquadTable {
    SquadInner* inner{};
    uint8_t seat_byte{};
    uint8_t after_seat[0x8];
    uint32_t ready_tick{};
    BuildSquad* squads[0x50]{};
};

OA_ASSERT_OFFSET(BuildSquadTable, seat_byte, 0x8);
OA_ASSERT_OFFSET(BuildSquadTable, ready_tick, 0x11);
OA_ASSERT_OFFSET(BuildSquadTable, squads, 0x15);

#pragma pack(pop)

/// Calls these routines make into other units. An unset call ends the program
/// and names the call. It does not skip.
///
/// Results that the callers test in the low byte are `uint8_t`. Results they
/// test in the whole register are `int32_t`. The random draw is not a call
/// here: the caller owns that state.
struct BuildSiteHooks {
    void* context{};

    /// Squad position. The low byte is the result. On success the three words
    /// are written. X is the first, Z is the third.
    uint8_t (*squad_position)(void* context, const BuildSquad& squad, SitePoint& point){};

    /// Position used when the squad position call returns zero. The result
    /// register is ignored. The query is the squad's query key.
    void (*query_position)(void* context, const void* query, SitePoint& point){};

    /// Definition of a live unit.
    const KingdomsUnitDef* (*unit_definition)(void* context, const KingdomsUnit& unit){};

    /// Definition at a pool index. The index is the low 16 bits of a piece lookup.
    const KingdomsUnitDef* (*definition_at)(
        void* context, const KingdomsGame& game, uint16_t index
    ){};

    /// Definition array a piece index selects. The issue path walks it.
    const KingdomsUnitDef* (*definition_table)(void* context, const KingdomsGame& game){};

    /// Weapon in a live slot, or null when the slot is empty. Slot 0 is the
    /// first weapon and slot 2 is the third.
    const KingdomsWeapon* (*slot_weapon)(void* context, const KingdomsUnit& unit, int32_t slot){};

    /// First order node, or null when the unit has none.
    BuildOrderNode* (*order_node)(void* context, const KingdomsUnit& unit){};

    /// Object at motion plus four. Null means that word was zero, and the cell
    /// is then accepted without a probe. The motion reference itself is required.
    void* (*motion_probe)(void* context, const KingdomsUnit& unit){};

    /// Whole-register measure whose square root becomes a search radius.
    /// `which` is 1.
    int32_t (*site_measure)(void* context, const BuildSquad& squad, int32_t which){};

    /// Whole-register count. Callers compare it with zero and with values above zero.
    /// `which` is 4.
    int32_t (*order_count)(void* context, const BuildSquad& squad, int32_t which){};

    /// Whole-register progress, compared with the squad threshold. `which` is 2.
    int32_t (*build_progress)(void* context, const BuildSquad& squad, int32_t which){};

    /// Order kind. The object is the node's command byte. The byte at offset
    /// 0x10 is the kind. A kind of 1 or 2 stops the issue.
    const BuildOrderKind* (*order_kind)(void* context, const BuildOrderNode& node){};

    /// Order id written for a name. The low byte is the id.
    uint8_t (*order_id)(void* context, const char* name){};

    /// Piece index. The low 16 bits are the definition index. A zero low half
    /// means there is no piece. `flag` is 0 or 1. The whole register is kept
    /// for the class query.
    uint32_t (*piece_index)(
        void* context, const void* query, const KingdomsUnit& unit, int32_t flag
    ){};

    /// Whole-register class of a piece. Compared with 4, and also folded to 0 or 1.
    int32_t (*piece_class)(void* context, const void* query, uint32_t piece){};

    /// Places a footprint. The low byte is the result. On success X and Z of
    /// `out_point` are written. Y is left as the caller passed it.
    uint8_t (*place_footprint)(
        void* context,
        const void* query,
        const SitePoint& position,
        int32_t radius,
        const KingdomsUnitDef& definition,
        SitePoint& out_point
    ){};

    /// Yard probe. The low byte is the result. Nonzero accepts the cell.
    /// Called only when the motion probe is non-null. The six integers are the
    /// unit cell, a pair of ones, the adjusted cell, the adjusted footprint,
    /// one, and zero.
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
    /// only when phase marks are enabled. The result is ignored.
    void (*phase_mark)(void* context, KingdomsPhaseTimer& timer, int32_t mark){};

    /// Clears a script. The code is zero. The result is ignored.
    void (*clear_order)(void* context, KingdomsUnit& unit, int32_t code){};

    /// Float left by the third weapon's cost query. `weapon` is that weapon.
    /// The unit is the stack argument.
    float (*shot_cost)(void* context, const KingdomsWeapon& weapon, const KingdomsUnit& unit){};

    /// Whole-register reach of the first weapon against another unit. A value
    /// above zero keeps the unit. The weapon is the object.
    int32_t (*weapon_reach)(
        void* context, const KingdomsWeapon& weapon, const KingdomsUnit& other
    ){};

    /// Low byte of the first weapon's behavior query. No further argument.
    uint8_t (*weapon_behavior)(void* context, const KingdomsWeapon& weapon){};

    /// Records an empty builder slot. The inner object, the slot, and zero.
    /// The result is ignored.
    void (*note_empty_slot)(void* context, const SquadInner* inner, int32_t slot, int32_t zero){};

    /// Units near a point. `seat` is the table's seat byte. `zero` is zero.
    /// `marker` is the top byte of the unit address. Writes at most `capacity`
    /// pointers and sets `count`. The result is ignored.
    void (*gather_units)(
        void* context,
        uint8_t seat,
        const SitePoint& point,
        int32_t radius,
        int32_t zero,
        KingdomsUnit** storage,
        int32_t capacity,
        int32_t& count,
        uint8_t marker
    ){};

    /// Called on the gather record before an early return from a seek. The
    /// result is ignored.
    void (*release_nearby)(void* context, KingdomsUnit** units, int32_t count, uint8_t marker){};

    /// Whole-register footprint test. Nonzero means the cell is legal.
    /// `slot_word` keeps the high half of the footprint height shifted up 19
    /// bits and the unit's pool slot in the low half. `one` is 1 and `zero` is 0.
    int32_t (*footprint_ok)(
        void* context,
        const KingdomsUnitDef& definition,
        uint32_t slot_word,
        uint32_t cell_word,
        int32_t one,
        int32_t zero
    ){};

    /// Starts a script. Returns a pointer whose first byte must be nonzero for
    /// the order to be queued. `kind` is 2, 9, or 0xe.
    uint8_t* (*begin_script)(
        void* context,
        uint8_t* slot,
        int32_t kind,
        KingdomsUnit* unit,
        int32_t fourth,
        const SitePoint* point,
        int32_t sixth
    ){};

    /// Queues a script. The first word's low byte is the script id. The result
    /// is ignored. A zero low byte makes the queue return without writing.
    void (*queue_script)(
        void* context,
        uint32_t script_word,
        int32_t second,
        KingdomsUnit* unit,
        int32_t fourth,
        const SitePoint* point,
        int32_t sixth,
        int32_t seventh,
        int32_t eighth,
        int32_t ninth,
        int32_t tenth,
        int32_t eleventh
    ){};

    /// Issues a build by the definition's unit name. The third argument is 1.
    /// The result is ignored. The build-by-name routine binds this.
    void (*issue_by_name)(void* context, const char* name, KingdomsUnit& unit, int32_t one){};
};

/// True when a squad unit is busy building a piece whose yard cell is solid.
///
/// Walks the squad's unit list from begin to end. A unit counts when its order
/// node is set, the node's low flag byte has bit 0x8 set, and the piece
/// definition has the yard-solid capability. The result is the low byte.
///
/// @param squad squad whose units are walked
/// @param definitions definition array indexed by the node's piece index
/// @param hooks order-node call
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
void remember_build_unit(BuildSquad& squad, const KingdomsUnit* unit) noexcept;

/// Unit remembered on the squad, when it is still an alive unit in the pool.
///
/// A saved slot of zero returns null. The address is the pool base plus the
/// slot times the unit size. An address below the base, above the inclusive
/// end, or a unit whose alive bit is clear, returns null.
///
/// @param squad squad that keeps the slot
/// @param pool first unit of the pool
/// @param pool_end last address that is still inside the pool
/// @return the unit, or null
[[nodiscard]] KingdomsUnit*
saved_build_unit(const BuildSquad& squad, KingdomsUnit* pool, KingdomsUnit* pool_end) noexcept;

/// Units on this squad plus units on the squad its paired index names.
///
/// A null list begin contributes zero. The paired squad is the pointer at
/// that slot. Its list is counted the same way.
///
/// @param squad squad being counted
/// @return the sum of the two counts
[[nodiscard]] int32_t paired_squad_count(const BuildSquad& squad) noexcept;

/// First empty builder-band slot, or zero when every slot is in use.
///
/// Slots run from 0x15 through 0x31, stepping by two. An empty list stores
/// zero at the squad's cleared field and notes the slot. The noted object is
/// the table's inner pointer, and the third argument is zero.
///
/// @param table squad table
/// @param hooks empty-slot call
/// @return the slot, or zero
[[nodiscard]] int32_t open_builder_slot(BuildSquadTable& table, const BuildSiteHooks& hooks);

/// First empty high-band slot, or zero when every slot is in use.
///
/// Slots run from 0x33 through 0x4f, stepping by two. Nothing is written.
///
/// @param table squad table
/// @return the slot, or zero
[[nodiscard]] int32_t find_empty_high_squad_slot(const BuildSquadTable& table) noexcept;

/// Builder-band slot closest to a point, or zero when none reports a position.
///
/// Empty lists are skipped. The distance keeps the high half of each squared
/// axis and adds those halves. The first squad that reports a position wins,
/// and a later squad replaces it only when its sum is strictly smaller.
///
/// @param table squad table
/// @param point point being measured. Y is not read
/// @param hooks position call
/// @return the slot, or zero
[[nodiscard]] int32_t nearest_builder_squad(
    const BuildSquadTable& table, const SitePoint& point, const BuildSiteHooks& hooks
);

/// Closest builder-band slot whose paired count is below its quota.
///
/// The distance rule is the same as `nearest_builder_squad`. A squad at or
/// above its quota is skipped before its position is read.
///
/// @param table squad table
/// @param point point being measured. Y is not read
/// @param hooks position call
/// @return the slot, or zero
[[nodiscard]] int32_t nearest_builder_squad_under_quota(
    const BuildSquadTable& table, const SitePoint& point, const BuildSiteHooks& hooks
);

/// Issues a building for one unit, then seeks a site.
///
/// @param squad squad giving the order
/// @param unit unit that will build
/// @param commit low byte selects the commit path. The whole word is passed on
///        to the seek
/// @param game match, for the tick and the phase timer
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
/// @param random_state generator the caller owns
/// @param hooks calls this routine makes
void issue_scattered_build(
    BuildSquad& squad, KingdomsUnit& unit, uint32_t& random_state, const BuildSiteHooks& hooks
);

/// Seeks a place to build, and queues the order when two sites are accepted.
///
/// @param squad squad giving the order
/// @param unit unit that will build
/// @param commit low byte, together with the armed flag, selects the early draw
///        and the radius mode. The upper bits are kept on a queued script word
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
/// The pace is the float on the seat. A pace below seven tenths of one third
/// returns. An order already named for the upper-case build order returns.
/// A missing piece returns. A pace below seven tenths and a cost above 500
/// draws once, and a nonzero draw takes a second draw that can return. The
/// issue passes the definition's unit name, the unit, and 1.
///
/// @param squad squad giving the order
/// @param unit unit that would build
/// @param game match, passed to the definition lookup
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
