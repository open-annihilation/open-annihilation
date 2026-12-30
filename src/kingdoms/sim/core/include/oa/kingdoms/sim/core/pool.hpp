// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The unit pool, and what a kill does to a
// live unit. The caller owns the pool storage and hands it over through the
// module's unit records (`units::UnitEnv`). A unit reference stored on a unit
// is 1 plus the slot index, and 0 is none, the rule `UnitEnv` states.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::core::pool {

/// Seats whose windows the pool fills. The spare slot is not one of them.
inline constexpr int seat_windows = 10;

/// Bytes of one hot-unit entry the pool asks the caller to hold.
inline constexpr std::size_t hot_unit_bytes = 0x14;

/// Bytes of one hot-radar entry the pool asks the caller to hold.
inline constexpr std::size_t hot_radar_bytes = 100;

/// Storage the caller gives the pool, with the 32-bit reference of each store.
///
/// The references are stored on the match as they are given: `units_ref` in
/// `unit_array_begin`, `hot_units_ref` in `hot_ids` and `hot_radar_ref` in
/// `plot_buffer`. A reference of 0 is a store that is not there.
struct PoolStorage {
    /// The units, spare slot included.
    std::span<KingdomsUnit> units{};

    /// Reference of the first unit.
    oa_ref32 units_ref{};

    /// The hot-unit store.
    std::span<std::byte> hot_units{};

    /// Reference of the hot-unit store.
    oa_ref32 hot_units_ref{};

    /// The hot-radar store.
    std::span<std::byte> hot_radar{};

    /// Reference of the hot-radar store.
    oa_ref32 hot_radar_ref{};
};

#pragma pack(push, 1)

/// One kill record. Eleven bytes, the size sent with a unit death.
///
/// `kind` is 9 when the record was built for a unit this one was carrying.
/// `severity` is the killed fraction, kept signed. `wreck` holds two nibbles:
/// the low nibble and the high nibble travel with the killed and dying calls.
struct KillRecord {
    uint8_t kind{};
    uint16_t slot{};
    uint32_t credit_word{};
    uint16_t killer_slot{};
    int8_t severity{};
    uint8_t wreck{};
};

OA_ASSERT_SIZE(KillRecord, 11);
OA_ASSERT_OFFSET(KillRecord, kind, 0);
OA_ASSERT_OFFSET(KillRecord, slot, 1);
OA_ASSERT_OFFSET(KillRecord, credit_word, 3);
OA_ASSERT_OFFSET(KillRecord, killer_slot, 7);
OA_ASSERT_OFFSET(KillRecord, severity, 9);
OA_ASSERT_OFFSET(KillRecord, wreck, 10);

/// Marks that a seat's god has already been placed, and the second it is due.
///
/// Ten marks, then the second as a 16-bit word. A seat byte of 10 reads and
/// marks the low byte of the second, and a seat byte of 11 its high byte. A
/// seat byte past that ends the program and names `god_marks`.
struct GodSchedule {
    uint8_t placed[seat_windows]{};
    uint16_t second{};
};

OA_ASSERT_SIZE(GodSchedule, 12);
OA_ASSERT_OFFSET(GodSchedule, placed, 0);
OA_ASSERT_OFFSET(GodSchedule, second, 10);

#pragma pack(pop)

/// Orders the ten seats before their windows are cut.
///
/// `order_mode` must be set. An unset hook ends the program and names
/// `order_mode`.
struct SeatOrderHooks {
    void* context{};

    /// Mode of the seat order. A return of 3 orders by `directplay_id`.
    ///
    /// Any other return orders the seats by which one sits earlier in the match.
    /// The mission module owns the mode. A null function pointer ends the
    /// program and names `order_mode`.
    int32_t (*order_mode)(void* context){};
};

/// Calls made while a unit dies or a seat's units are cleared.
///
/// Each function must be set when the path reaches it. An unset hook ends the
/// program. Removing a unit is not a hook: the routines call
/// `units::sim_remove_unit`.
///
/// What each one belongs to:
/// - `credit_seat`: the network's player table.
/// - `mark_death` and `stop_orders`: orders. The first drops the unit's order
///   pieces and the second retires the shots it owns.
/// - `clear_hold` and `hold`: the unit's model state.
/// - `detach_carried` and `reparent`: combat and movement. A carried unit is
///   removed by its own death, which unlinks it, so neither is reached.
/// - `assign_squad`: the computer player, a module this one does not link.
/// - `stop_motion`: the unit's navigator.
/// - `run_killed`, `find_dying`, `run_dying` and `clear_callbacks`: the unit's
///   script and its orders' callbacks.
/// - `announce_death`: combat.
struct DeathHooks {
    void* context{};

    /// Seat credited with the kill, or 10 when no seat has that network id.
    ///
    /// `credit_word` is the network id of the credited player. A null function
    /// pointer ends the program and names `credit_seat`.
    uint8_t (*credit_seat)(void* context, uint32_t credit_word){};

    /// Notes the death on the unit's orders. `which` is 1. A null function
    /// pointer ends the program and names `mark_death`.
    void (*mark_death)(void* context, KingdomsUnit& unit, int32_t which){};

    /// Writes 0 into the carried unit's hold. A null function pointer ends the
    /// program and names `clear_hold`.
    void (*clear_hold)(void* context, KingdomsUnit& carried){};

    /// Hold of the unit that is dying. Zero lets the death finish. A null
    /// function pointer ends the program and names `hold`.
    int8_t (*hold)(void* context, const KingdomsUnit& unit){};

    /// Detaches one carried unit. `limit` is 30000, `kind` is 8, `rest` is 0.
    ///
    /// `killer` is the unit the dying unit's `credit_unit` names when the call
    /// is made, or null when that field is 0. The call may change or clear the
    /// dying unit's carry link.
    void (*detach_carried)(
        void* context,
        KingdomsUnit* killer,
        KingdomsUnit& carried,
        int32_t limit,
        int32_t kind,
        int32_t rest
    ){};

    /// Reparents one carried unit. The four values are 0, -1, 1 and 0.
    ///
    /// `carried` is the unit the dying unit's carry link names after the
    /// detach, or null when the detach cleared the link.
    void (*reparent)(
        void* context,
        KingdomsUnit* carried,
        int32_t first,
        int32_t second,
        int32_t third,
        int32_t fourth
    ){};

    /// Puts the unit in squad `squad`. A kill passes -1.
    ///
    /// The computer player owns the squad. A null function pointer ends the
    /// program and names `assign_squad`.
    void (*assign_squad)(void* context, KingdomsUnit& unit, int32_t squad){};

    /// Stops the unit's orders. A kill record passes 0. A pool clear passes 1.
    ///
    /// Orders own the stop. A null function pointer ends the program and names
    /// `stop_orders`.
    void (*stop_orders)(void* context, KingdomsUnit& unit, int32_t which){};

    /// Clears the goal of the unit's navigator. `argument` is 0.
    ///
    /// Called only when the unit has a motion record whose navigator is not 0.
    /// `block` is that record. A null function pointer ends the program and
    /// names `stop_motion`.
    void (*stop_motion)(
        void* context, KingdomsUnit& unit, units::UnitMotion& block, int32_t argument
    ){};

    /// Starts Killed on the unit's script. `low` and `high` are the two nibbles
    /// of the wreck byte.
    ///
    /// `name` is Killed, `callback` is 0 and the script runs now. It takes
    /// three values: severity, low and high.
    void (*run_killed)(
        void* context,
        KingdomsUnit& unit,
        const char* name,
        int32_t callback,
        int32_t run_now,
        int32_t argc,
        int32_t severity,
        uint8_t low,
        uint8_t high,
        int32_t tail
    ){};

    /// Drains the unit's callback list.
    ///
    /// The script module owns the list. A null function pointer ends the
    /// program and names `clear_callbacks`.
    void (*clear_callbacks)(void* context, KingdomsUnit& unit){};

    /// Index of Dying in the unit's script, or a negative value when it has none.
    ///
    /// The script module owns the lookup. A null function pointer ends the
    /// program and names `find_dying`. Any negative return means the callback
    /// is absent.
    int32_t (*find_dying)(void* context, KingdomsUnit& unit, const char* name){};

    /// Starts Dying on the unit's script with the wreck byte's high nibble. A 0
    /// return removes the unit.
    ///
    /// `name` is Dying, `callback` is 0 and the script runs now. It takes one
    /// value, the high nibble.
    int32_t (*run_dying)(
        void* context,
        KingdomsUnit& unit,
        const char* name,
        int32_t callback,
        int32_t run_now,
        int32_t argc,
        uint8_t high,
        int32_t pad0,
        int32_t pad1,
        int32_t pad2
    ){};

    /// Announces the death. A pool clear passes kind 10.
    ///
    /// Combat owns the announcement. A null function pointer ends the program
    /// and names `announce_death`.
    void (*announce_death)(void* context, KingdomsUnit& unit, int32_t kind){};
};

/// Opens the unit pool and cuts one window for each of the ten seats.
///
/// `units_each` is the per-player count from the match settings. It is stored
/// in `units_per_player` as a signed 16-bit value, and the slot count is that
/// 16-bit value times 10 plus 1, stored in the two bytes after
/// `units_per_player`. That many slots are zeroed. Each slot's index is
/// stamped and its `def` is 0, definition 0. `unit_array_begin` takes
/// `units_ref` and `unit_array_end` the reference of the last slot,
/// `units_ref` plus the slot count less one times the unit's 312 bytes. The
/// ten seats are ordered, then seat k of that order receives `units_each`
/// slots starting at slot `units_each * k + 1`. Slot 0 is the spare: its seat
/// byte is 0xff and it has no seat. A window slot stores 1 plus the seat's
/// index in `seat`, the seat's index byte, and all-ones in `squad_index`.
/// `units_begin` and `units_end`, and the four bytes after them, hold the
/// window's first and last slot index.
///
/// The hot-unit store must hold `units_each` times `hot_unit_bytes`, and the
/// hot-radar store `units_each` times `hot_radar_bytes`. A span that is short
/// ends the program and names the list: `units`, `hot_units` or `hot_radar`.
/// A count below 1 ends the program and names `units`: with no slot in a
/// window, the first window would start past the pool. The refresh gate's low
/// bit is cleared. The two bytes after the plot count are cleared. `env.units`
/// and `env.unit_count` then name the pool.
///
/// @param env match that records the pool; receives the units and the count
/// @param units_each slots in one seat window
/// @param storage the caller's stores and their references
/// @param hooks seat order
void sim_allocate_unit_pool(
    units::UnitEnv& env, int32_t units_each, const PoolStorage& storage, const SeatOrderHooks& hooks
);

/// Whether `left` is ordered before `right`.
///
/// Both are rows of `game.players`; a seat outside that array ends the program
/// and names `seat`. When the order mode is 3, the smaller `directplay_id`
/// comes first, compared as an unsigned value. Otherwise the row that sits
/// earlier in the array comes first. Equal keys are not ordered, so the sort
/// keeps them in the order it found them.
///
/// @param game match whose seats are compared
/// @param left seat on the left of the comparison
/// @param right seat on the right of the comparison
/// @param hooks seat order
/// @return true when `left` comes first
bool sim_compare_seat_for_pool(
    const KingdomsGame& game,
    const KingdomsPlayer& left,
    const KingdomsPlayer& right,
    const SeatOrderHooks& hooks
);

/// Kills every live unit, then drops the pool references.
///
/// `plot_buffer` is dropped first, then `hot_ids`, then `hot_index`, then
/// `unit_array_begin`. `unit_array_end` stays as it was. The caller keeps the
/// storage. `env.units` and `env.unit_count` are cleared.
///
/// @param env match and pool that is closed
/// @param hooks how each live unit is killed
void sim_free_unit_pool(units::UnitEnv& env, const DeathHooks& hooks);

/// Applies one kill record to the live unit it names.
///
/// A slot of 0, a slot at or past `env.unit_count`, or a unit that is not alive
/// returns without a call. Otherwise `credit_unit` takes 1 plus the killer's
/// slot when that slot is itself a live unit, else 0, and the credited seat is
/// the low byte from `credit_word`. Each unit this one still carries is killed
/// with kind 9, severity 0 and wreck 0x80; when the carry link still names it
/// afterwards it is detached, and then the unit the link names after the
/// detach, if any, is reparented. The motion stop needs both a motion record
/// and its object. Killed runs only when `already_local` is 0 and the severity
/// is greater than 0. `activity_gate` then stores the severity and `step_code`
/// stores the whole wreck byte. The severity is read back from `activity_gate`.
/// The unit is removed at once when the severity is below 1 or Dying is
/// absent, and the piece hold is 0, or when the wreck byte's high nibble is
/// 0xA. Otherwise the dying and held bits are set, the drop bit is cleared,
/// and Dying runs; a 0 return from Dying removes the unit. Removal is
/// `units::sim_remove_unit`.
///
/// A carry link of 0 means the unit carries nothing; any other value is 1 plus
/// the carried unit's slot, and one past `env.unit_count` ends the program and
/// names `chain`. A detach that leaves the link in place repeats the loop.
///
/// @param env match, its units and the calls a removal makes
/// @param record kill record
/// @param already_local 0 when Killed has not been started yet
/// @param hooks calls the death makes
void net_handle_unit_death(
    units::UnitEnv& env, const KillRecord& record, int32_t already_local, const DeathHooks& hooks
);

/// Kills every live unit of one type.
///
/// A type of 0 kills nothing. The compared word is the unit's type index.
/// Each match stops its orders with 1, then announces the death when the unit
/// is not already dying and removes it when it is.
///
/// @param env units to walk
/// @param type_index type to kill; 0 kills nothing
/// @param hooks how each match is killed
void sim_kill_live_units_of_type(units::UnitEnv& env, int16_t type_index, const DeathHooks& hooks);

/// Kills every live unit.
///
/// Each live unit stops its orders with 1, then announces the death when it
/// is not already dying and is removed when it is. A closed pool kills nothing.
///
/// @param env units to walk
/// @param hooks how each live unit is killed
void sim_kill_every_live_unit(units::UnitEnv& env, const DeathHooks& hooks);

/// Kills every live unit of a seat whose status is 1 or 2.
///
/// The seat must be occupied. A live unit with no seat, or a seat past the
/// match's seat records, ends the program and names `seat`, because the walk
/// reads the seat. Any other status is left alone.
///
/// @param env match and units to walk
/// @param hooks how each match is killed
void sim_kill_units_on_playing_seats(units::UnitEnv& env, const DeathHooks& hooks);

/// Whether this seat's god is due on this tick, once.
///
/// Returns 1, and sets the seat's mark, when the scheduled 16-bit second is
/// nonzero, the mark is clear, and `sim_tick` equals that second times 30.
/// Every later call returns 0. A second of 0 returns 0 and sets nothing. A
/// seat byte of 10 or 11 uses a byte of the second as its mark. A seat byte of
/// 12 or more ends the program and names `god_marks`.
///
/// @param game match whose tick is compared
/// @param schedule ten marks and the second
/// @param seat seat byte, used as an index into the twelve bytes
/// @return 1 when the mark was set on this call, otherwise 0
uint8_t
sim_once_at_marked_tick(const KingdomsGame& game, GodSchedule& schedule, uint8_t seat) noexcept;

} // namespace oa::kingdoms::sim::core::pool
