// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Squad slot tallies a move order reads and updates.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Slots in one seat's squad table. An index below 1, or at or above this
/// count, is rejected. Index 0 is stored and unused.
inline constexpr int32_t seat_squad_slots = 100;

/// One point of a squad average. Each word is 16.16, and the high half is the
/// whole world units.
using SquadPoint = oa::kingdoms::sim::map::CellPoint;

OA_ASSERT_SIZE(SquadPoint, 12);
OA_ASSERT_OFFSET(SquadPoint, x, 0);
OA_ASSERT_OFFSET(SquadPoint, y, 4);
OA_ASSERT_OFFSET(SquadPoint, z, 8);

/// Tallies kept for one squad slot.
///
/// Each movement kind has two tallies. The roster counts every unit of that
/// kind. The listed tally counts the units an order removes from the slot,
/// which are the units whose node list names a marked record. ? Withdrawal
/// updates the listed tally only.
///
/// Ground and floater each keep a minimum top speed. Storing a different
/// speed marks the slot dirty. The dirty word is stored on its own as well.
/// The placement routines write the occupied word and the ground listed
/// tally. Withdrawal reads those through calls, except the ground listed
/// average, which it reads here.
#pragma pack(push, 1)

struct SquadSlot {
    /// Bytes kept so the watched word stays where the slot stores it.
    uint8_t carried_before_watched[8]{};
    /// Word a placement store compares. A different value sets `dirty`, then this word.
    int32_t watched{};
    /// Bytes kept so the occupied word stays where the slot stores it.
    /// Withdrawal does not read them.
    uint8_t carried_before_occupied[32]{};
    /// Nonzero while the slot is in use. Zero stops a withdrawal. A negative
    /// value still counts as in use.
    int32_t occupied{};
    /// Every ground unit in the slot.
    int32_t ground_roster{};
    /// Ground units an order removes from the slot.
    int32_t ground_listed{};
    /// Sum of the ground roster's footprints, width times height.
    int32_t ground_roster_footprint{};
    /// Sum of the ground listed footprints, width times height.
    int32_t ground_listed_footprint{};
    /// Average position of the ground roster, 16.16.
    SquadPoint ground_roster_average{};
    /// Average position of the ground listed units, 16.16.
    SquadPoint ground_listed_average{};
    /// Slowest ground top speed in the slot.
    int32_t ground_top_speed{};
    /// Every floater in the slot.
    int32_t floater_roster{};
    /// Floaters an order removes from the slot.
    int32_t floater_listed{};
    /// Sum of the floater roster's footprints, width times height.
    int32_t floater_roster_footprint{};
    /// Sum of the floater listed footprints, width times height.
    int32_t floater_listed_footprint{};
    /// Average position of the floater roster, 16.16.
    SquadPoint floater_roster_average{};
    /// Average position of the floater listed units, 16.16.
    SquadPoint floater_listed_average{};
    /// Slowest floater top speed in the slot.
    int32_t floater_top_speed{};
    /// Every flying unit in the slot.
    int32_t air_roster{};
    /// Flying units an order removes from the slot.
    int32_t air_listed{};
    /// Sum of the flying roster's footprints, width times height.
    int32_t air_roster_footprint{};
    /// Sum of the flying listed footprints, width times height.
    int32_t air_listed_footprint{};
    /// Average position of the flying roster, 16.16.
    SquadPoint air_roster_average{};
    /// Average position of the flying listed units, 16.16.
    SquadPoint air_listed_average{};
    /// Set to 1 when a top speed changes. The speed writers do not clear it.
    int32_t dirty{};
    /// Bytes kept after the dirty word so the slot stays the table stride.
    uint8_t carried_after_dirty[16]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(SquadSlot, 0xc4);
OA_ASSERT_OFFSET(SquadSlot, watched, 0x8);
OA_ASSERT_OFFSET(SquadSlot, occupied, 0x2c);
OA_ASSERT_OFFSET(SquadSlot, ground_roster, 0x30);
OA_ASSERT_OFFSET(SquadSlot, ground_listed, 0x34);
OA_ASSERT_OFFSET(SquadSlot, ground_roster_footprint, 0x38);
OA_ASSERT_OFFSET(SquadSlot, ground_listed_footprint, 0x3c);
OA_ASSERT_OFFSET(SquadSlot, ground_roster_average, 0x40);
OA_ASSERT_OFFSET(SquadSlot, ground_listed_average, 0x4c);
OA_ASSERT_OFFSET(SquadSlot, ground_top_speed, 0x58);
OA_ASSERT_OFFSET(SquadSlot, floater_roster, 0x5c);
OA_ASSERT_OFFSET(SquadSlot, floater_listed, 0x60);
OA_ASSERT_OFFSET(SquadSlot, floater_roster_footprint, 0x64);
OA_ASSERT_OFFSET(SquadSlot, floater_listed_footprint, 0x68);
OA_ASSERT_OFFSET(SquadSlot, floater_roster_average, 0x6c);
OA_ASSERT_OFFSET(SquadSlot, floater_listed_average, 0x78);
OA_ASSERT_OFFSET(SquadSlot, floater_top_speed, 0x84);
OA_ASSERT_OFFSET(SquadSlot, air_roster, 0x88);
OA_ASSERT_OFFSET(SquadSlot, air_listed, 0x8c);
OA_ASSERT_OFFSET(SquadSlot, air_roster_footprint, 0x90);
OA_ASSERT_OFFSET(SquadSlot, air_listed_footprint, 0x94);
OA_ASSERT_OFFSET(SquadSlot, air_roster_average, 0x98);
OA_ASSERT_OFFSET(SquadSlot, air_listed_average, 0xa4);
OA_ASSERT_OFFSET(SquadSlot, dirty, 0xb0);

/// Calls a withdrawal makes into placement.
///
/// An unset call ends the program and names the call. It never skips.
/// Placement binds the six ground calls when those routines land.
///
/// `slot_occupied` returns the occupied word, the whole register. Zero stops
/// the withdrawal. Any other value, including a negative one, continues. A
/// null seat, a slot outside the accepted range, or a seat with no squad
/// table returns 0.
///
/// The ground readers return the listed count and the listed footprint
/// product, each the whole register, or 0 on those same failed checks. The
/// ground writers store the new count, the new product, and the three average
/// words, in that order. They store nothing on a failed check, and they do
/// not mark the slot dirty.
struct SquadWithdrawHooks {
    void* context{};
    /// Occupied word. The whole register is the result. Zero stops withdrawal.
    int32_t (*slot_occupied)(
        void* context, const KingdomsPlayer& seat, int32_t slot, const SquadSlot* slots
    ){};
    /// Ground listed count. The whole register is the result.
    int32_t (*ground_listed_count)(
        void* context, const KingdomsPlayer& seat, int32_t slot, const SquadSlot* slots
    ){};
    /// Ground listed footprint product. The whole register is the result.
    int32_t (*ground_listed_footprint)(
        void* context, const KingdomsPlayer& seat, int32_t slot, const SquadSlot* slots
    ){};
    /// Stores the ground listed count. Does not mark the slot dirty.
    void (*set_ground_listed_count)(
        void* context, const KingdomsPlayer& seat, int32_t slot, SquadSlot* slots, int32_t value
    ){};
    /// Stores the ground listed footprint product. Does not mark the slot dirty.
    void (*set_ground_listed_footprint)(
        void* context, const KingdomsPlayer& seat, int32_t slot, SquadSlot* slots, int32_t value
    ){};
    /// Stores the ground listed average, x then y then z. Does not mark dirty.
    void (*set_ground_listed_average)(
        void* context,
        const KingdomsPlayer& seat,
        int32_t slot,
        SquadSlot* slots,
        int32_t x,
        int32_t y,
        int32_t z
    ){};
};

/// Copies the ground listed average into `out`.
///
/// A rejected seat or slot stores three zero words. Either result returns
/// `out`. A null `out`, or a seat that names a table which was not passed,
/// ends the program.
///
/// @param[out] out three 16.16 words
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return `out`
[[nodiscard]] SquadPoint* sim_copy_ground_listed_average(
    SquadPoint* out, const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots
);

/// Stores the ground top speed, and marks the slot dirty when it changes.
///
/// An equal speed leaves the speed and the dirty word untouched. A different
/// speed stores 1 in the dirty word, then stores the speed. A rejected seat
/// or slot stores nothing. A seat that names a table which was not passed
/// ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param value speed to store
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @quirk An equal speed does not mark the slot dirty.
void sim_set_ground_top_speed(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
);

/// Returns the ground top speed.
///
/// A null seat, a slot below 1, a slot at or above seat_squad_slots, or a
/// seat with no squad table returns 0. A seat that names a table which was
/// not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return the stored speed, or 0 when the slot is not read
[[nodiscard]] int32_t
sim_ground_top_speed(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the floater roster count.
///
/// A rejected seat or slot stores nothing. The count is stored even when it
/// already holds `value`. A seat that names a table which was not passed
/// ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param value count to store
/// @param slots seat_squad_slots entries, present when the seat names a table
void sim_set_floater_roster(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
);

/// Returns the floater roster count.
///
/// A null seat, a slot below 1, a slot at or above seat_squad_slots, or a
/// seat with no squad table returns 0. A seat that names a table which was
/// not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return the stored count, or 0 when the slot is not read
[[nodiscard]] int32_t
sim_floater_roster(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the floater listed count.
///
/// A rejected seat or slot stores nothing. The count is stored even when it
/// already holds `value`. A seat that names a table which was not passed
/// ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param value count to store
/// @param slots seat_squad_slots entries, present when the seat names a table
void sim_set_floater_listed(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
);

/// Returns the floater listed count.
///
/// A null seat, a slot below 1, a slot at or above seat_squad_slots, or a
/// seat with no squad table returns 0. A seat that names a table which was
/// not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return the stored count, or 0 when the slot is not read
[[nodiscard]] int32_t
sim_floater_listed(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the floater roster footprint product.
///
/// A rejected seat or slot stores nothing. The product is stored even when it
/// already holds `value`. A seat that names a table which was not passed
/// ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param value footprint product to store
/// @param slots seat_squad_slots entries, present when the seat names a table
void sim_set_floater_roster_footprint(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
);

/// Returns the floater roster footprint product.
///
/// A null seat, a slot below 1, a slot at or above seat_squad_slots, or a
/// seat with no squad table returns 0. A seat that names a table which was
/// not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return the stored product, or 0 when the slot is not read
[[nodiscard]] int32_t
sim_floater_roster_footprint(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the floater listed footprint product.
///
/// A rejected seat or slot stores nothing. The product is stored even when it
/// already holds `value`. A seat that names a table which was not passed
/// ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param value footprint product to store
/// @param slots seat_squad_slots entries, present when the seat names a table
void sim_set_floater_listed_footprint(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
);

/// Returns the floater listed footprint product.
///
/// A null seat, a slot below 1, a slot at or above seat_squad_slots, or a
/// seat with no squad table returns 0. A seat that names a table which was
/// not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return the stored product, or 0 when the slot is not read
[[nodiscard]] int32_t
sim_floater_listed_footprint(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the floater roster average.
///
/// The three words are written in order, x then y then z. The dirty word is
/// left unchanged. A rejected seat or slot stores nothing. A seat that names
/// a table which was not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param x average x, 16.16
/// @param y average y, 16.16
/// @param z average z, 16.16
/// @param slots seat_squad_slots entries, present when the seat names a table
void sim_set_floater_roster_average(
    const KingdomsPlayer* seat, int32_t slot, int32_t x, int32_t y, int32_t z, SquadSlot* slots
);

/// Copies the floater roster average into `out`.
///
/// A rejected seat or slot stores three zero words. Either result returns
/// `out`. A null `out`, or a seat that names a table which was not passed,
/// ends the program.
///
/// @param[out] out three 16.16 words
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return `out`
[[nodiscard]] SquadPoint* sim_copy_floater_roster_average(
    SquadPoint* out, const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots
);

/// Stores the floater listed average.
///
/// The three words are written in order, x then y then z. The dirty word is
/// left unchanged. A rejected seat or slot stores nothing. A seat that names
/// a table which was not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param x average x, 16.16
/// @param y average y, 16.16
/// @param z average z, 16.16
/// @param slots seat_squad_slots entries, present when the seat names a table
void sim_set_floater_listed_average(
    const KingdomsPlayer* seat, int32_t slot, int32_t x, int32_t y, int32_t z, SquadSlot* slots
);

/// Copies the floater listed average into `out`.
///
/// A rejected seat or slot stores three zero words. Either result returns
/// `out`. A null `out`, or a seat that names a table which was not passed,
/// ends the program.
///
/// @param[out] out three 16.16 words
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return `out`
[[nodiscard]] SquadPoint* sim_copy_floater_listed_average(
    SquadPoint* out, const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots
);

/// Stores the floater top speed, and marks the slot dirty when it changes.
///
/// An equal speed leaves the speed and the dirty word untouched. A different
/// speed stores 1 in the dirty word, then stores the speed. A rejected seat
/// or slot stores nothing. A seat that names a table which was not passed
/// ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param value speed to store
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @quirk An equal speed does not mark the slot dirty.
void sim_set_floater_top_speed(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
);

/// Returns the floater top speed.
///
/// A null seat, a slot below 1, a slot at or above seat_squad_slots, or a
/// seat with no squad table returns 0. A seat that names a table which was
/// not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return the stored speed, or 0 when the slot is not read
[[nodiscard]] int32_t
sim_floater_top_speed(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the flying roster count.
///
/// A rejected seat or slot stores nothing. The count is stored even when it
/// already holds `value`. A seat that names a table which was not passed
/// ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param value count to store
/// @param slots seat_squad_slots entries, present when the seat names a table
void sim_set_air_roster(const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots);

/// Returns the flying roster count.
///
/// A null seat, a slot below 1, a slot at or above seat_squad_slots, or a
/// seat with no squad table returns 0. A seat that names a table which was
/// not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return the stored count, or 0 when the slot is not read
[[nodiscard]] int32_t
sim_air_roster(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the flying listed count.
///
/// A rejected seat or slot stores nothing. The count is stored even when it
/// already holds `value`. A seat that names a table which was not passed
/// ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param value count to store
/// @param slots seat_squad_slots entries, present when the seat names a table
void sim_set_air_listed(const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots);

/// Returns the flying listed count.
///
/// A null seat, a slot below 1, a slot at or above seat_squad_slots, or a
/// seat with no squad table returns 0. A seat that names a table which was
/// not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return the stored count, or 0 when the slot is not read
[[nodiscard]] int32_t
sim_air_listed(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the flying roster footprint product.
///
/// A rejected seat or slot stores nothing. The product is stored even when it
/// already holds `value`. A seat that names a table which was not passed
/// ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param value footprint product to store
/// @param slots seat_squad_slots entries, present when the seat names a table
void sim_set_air_roster_footprint(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
);

/// Returns the flying roster footprint product.
///
/// A null seat, a slot below 1, a slot at or above seat_squad_slots, or a
/// seat with no squad table returns 0. A seat that names a table which was
/// not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return the stored product, or 0 when the slot is not read
[[nodiscard]] int32_t
sim_air_roster_footprint(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the flying listed footprint product.
///
/// A rejected seat or slot stores nothing. The product is stored even when it
/// already holds `value`. A seat that names a table which was not passed
/// ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param value footprint product to store
/// @param slots seat_squad_slots entries, present when the seat names a table
void sim_set_air_listed_footprint(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
);

/// Returns the flying listed footprint product.
///
/// A null seat, a slot below 1, a slot at or above seat_squad_slots, or a
/// seat with no squad table returns 0. A seat that names a table which was
/// not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return the stored product, or 0 when the slot is not read
[[nodiscard]] int32_t
sim_air_listed_footprint(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the flying roster average.
///
/// The three words are written in order, x then y then z. The dirty word is
/// left unchanged. A rejected seat or slot stores nothing. A seat that names
/// a table which was not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param x average x, 16.16
/// @param y average y, 16.16
/// @param z average z, 16.16
/// @param slots seat_squad_slots entries, present when the seat names a table
void sim_set_air_roster_average(
    const KingdomsPlayer* seat, int32_t slot, int32_t x, int32_t y, int32_t z, SquadSlot* slots
);

/// Copies the flying roster average into `out`.
///
/// A rejected seat or slot stores three zero words. Either result returns
/// `out`. A null `out`, or a seat that names a table which was not passed,
/// ends the program.
///
/// @param[out] out three 16.16 words
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return `out`
[[nodiscard]] SquadPoint* sim_copy_air_roster_average(
    SquadPoint* out, const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots
);

/// Stores the flying listed average.
///
/// The three words are written in order, x then y then z. The dirty word is
/// left unchanged. A rejected seat or slot stores nothing. A seat that names
/// a table which was not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param x average x, 16.16
/// @param y average y, 16.16
/// @param z average z, 16.16
/// @param slots seat_squad_slots entries, present when the seat names a table
void sim_set_air_listed_average(
    const KingdomsPlayer* seat, int32_t slot, int32_t x, int32_t y, int32_t z, SquadSlot* slots
);

/// Copies the flying listed average into `out`.
///
/// A rejected seat or slot stores three zero words. Either result returns
/// `out`. A null `out`, or a seat that names a table which was not passed,
/// ends the program.
///
/// @param[out] out three 16.16 words
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return `out`
[[nodiscard]] SquadPoint* sim_copy_air_listed_average(
    SquadPoint* out, const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots
);

/// Stores the slot's dirty word.
///
/// The word is stored even when it already holds `value`. A rejected seat or
/// slot stores nothing. A seat that names a table which was not passed ends
/// the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param value dirty word to store
/// @param slots seat_squad_slots entries, present when the seat names a table
void sim_set_slot_dirty(const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots);

/// Returns the slot's dirty word.
///
/// A null seat, a slot below 1, a slot at or above seat_squad_slots, or a
/// seat with no squad table returns 0. A seat that names a table which was
/// not passed ends the program.
///
/// @param seat seat that holds the table
/// @param slot signed slot index
/// @param slots seat_squad_slots entries, present when the seat names a table
/// @return the stored word, or 0 when the slot is not read
[[nodiscard]] int32_t
sim_slot_dirty(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Removes one live unit from the listed tally of its squad slot.
///
/// A null unit, or a unit whose alive bit is clear, returns. The squad slot
/// index is read next, including when the unit names no seat. A slot outside
/// 1 to 99, a seat with no squad table, or an occupied word of zero returns
/// before a tally is read.
///
/// Flying is chosen ahead of a floater. A floater needs a motion record, the
/// floater trait, and a minimum water depth above zero. Every other unit is
/// ground. The kind is read again when the tally is written.
///
/// When the listed count is at least 2 and the footprint product minus this
/// unit's footprint stays above zero, the count drops by one, the product
/// loses width times height, and each average word is rebuilt.
///
/// @param unit unit leaving the tally; null returns
/// @param definition definition whose traits and water depth are read
/// @param seat the unit's seat, when the unit names one
/// @param slots the seat's squad table, when the seat names one
/// @param hooks placement calls
/// @quirk A listed count below 2 clears the flying listed tally and leaves
/// the ground and floater tallies unchanged.
/// @quirk A footprint product that would become zero or negative writes
/// nothing, even when the count is at least 2.
/// @quirk Each new average uses only the high half of the stored average and
/// of the unit position. That half, times the old count, keeps the low 32
/// bits, subtracts the position's high half, divides by the new count toward
/// zero, and shifts back by 16, again keeping the low 32 bits.
void sim_withdraw_listed_unit(
    const KingdomsUnit* unit,
    const KingdomsUnitDef* definition,
    const KingdomsPlayer* seat,
    SquadSlot* slots,
    const SquadWithdrawHooks& hooks
);

/// Squad slot routines. Every routine in this unit has a body.
inline constexpr std::array<std::string_view, 0> squad_slots_not_implemented = {};

} // namespace oa::kingdoms::sim::orders
