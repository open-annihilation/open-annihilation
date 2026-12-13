// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Order text and the checks an order makes on a unit.
#pragma once

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> order_text_not_implemented = {};

/// Two names of one mission type.
///
/// A mission row is 40 bytes. Only these two names are read. The other bytes
/// of the row are not used. `alternate` is the name at byte 4 and is tried
/// first. `primary` is the name at byte 0.
struct MissionTypeName {
    const char* primary = nullptr;
    const char* alternate = nullptr;
};

/// A world point an order names, in scaled map units. Y is the height.
using OrderPoint = oa::kingdoms::sim::map::CellPoint;

/// One node of the list an activity change walks.
///
/// The list holds the next node and the target. The target's first word is
/// the call. A null target is skipped. The unit stores the list head as a
/// slot; the caller passes the node that slot names.
struct UnitCallbackNode {
    UnitCallbackNode* next = nullptr;
    void* target = nullptr;
};

/// Calls this unit does not own.
///
/// A null call ends the program and names the call. A zero result is a real
/// answer from the called routine and does not end the program.
struct OrderTextHooks {
    /// Script id for a move, attack, unload, guard, patrol, or reclaim.
    ///
    /// `command` is 2, 3, 5, 7, 9, or 12. `other` is a type id, or zero.
    /// `position` is three scaled coordinates, or null. `trailing` is the
    /// last word passed to the choice. The result is the script id in the
    /// low byte. Zero means that command is not issued. The order-choice
    /// unit binds this.
    uint8_t (*choose_order_script)(
        uint8_t command,
        KingdomsUnit& unit,
        int32_t other,
        const OrderPoint* position,
        int32_t trailing
    ) = nullptr;

    /// Issues one order.
    ///
    /// `script_id` zero does nothing in the called routine. The caller still treats
    /// the order as issued. `mode` is 1 here. `word0` through `word7` are
    /// the eight words after the unit. A word may be a count, a scaled
    /// value, or the address of an `OrderPoint` or of the unit. The
    /// order-queue unit binds this.
    void (*issue_order)(
        uint8_t script_id,
        int32_t mode,
        KingdomsUnit& unit,
        uintptr_t word0,
        uintptr_t word1,
        uintptr_t word2,
        uintptr_t word3,
        uintptr_t word4,
        uintptr_t word5,
        uintptr_t word6,
        uintptr_t word7
    ) = nullptr;

    /// Low byte of the script-table index for `name`, or zero when the name
    /// is absent. The orders unit that owns the named-script lookup binds
    /// this. That routine is not declared in this module yet.
    uint8_t (*find_named_script)(const char* name) = nullptr;

    /// Definition id of `name` in the low 16 bits, or zero when the name is
    /// absent. Callers keep only those 16 bits. The definition catalogue
    /// binds this.
    uint16_t (*find_unit_type_id)(const char* name) = nullptr;

    /// Sends a carry link.
    ///
    /// `type_id` is the mission type that was found. `kind` is -1 and the
    /// called routine reads its low byte. `extra` is 0 and that routine reads
    /// its low byte. `mark` is the full value 1. The other game's carry link walks
    /// that game's unit record. Nothing in this module binds it yet.
    void (*send_carry_link)(
        KingdomsUnit& unit, int32_t type_id, int32_t kind, int32_t extra, int32_t mark
    ) = nullptr;

    /// How many carried children name this unit as their carrier.
    ///
    /// The other game's `attached_child_count` walks that game's unit record
    /// and stops after 65,535 links. This game walks the carrier slot, the
    /// chain slot, and the chain-next slot, and it does not stop at 65,535.
    /// Nothing has made one routine serve both records yet.
    int32_t (*count_carried_children)(const KingdomsUnit& carrier) = nullptr;

    /// One activity callback. `target` is the object that is called and `code` is
    /// its only argument. This unit binds the call.
    void (*notify_unit_callback)(void* target, int32_t code) = nullptr;
};

/// The calls order text uses. A null pointer is an unset call.
extern OrderTextHooks order_text_hooks;

/// Finds `name` in the mission type table.
///
/// `count` is the signed number of rows. A count that is not positive
/// returns 0. A start id of 0 scans from the first row. Any other start id
/// is sought in `ids`, and the scan begins at the next row. A start id that
/// is not in the table returns 0. On each row the alternate name is tried
/// first, then the primary name. A match whose id is 0 is skipped. Letters
/// A through Z match without regard to case. The caller passes the rows and
/// the ids the mission table holds.
///
/// @param name type token to find
/// @param rows mission names, two per row
/// @param ids parallel id of each row
/// @param count signed row count
/// @param start_id id to start after, or 0 to scan from the first row
/// @return the matching id, or 0
[[nodiscard]] int32_t lookup_mission_type_id(
    const char* name,
    std::span<const MissionTypeName> rows,
    std::span<const int32_t> ids,
    int32_t count,
    int32_t start_id
) noexcept;

/// Reads one line of orders and applies it to `unit`.
///
/// The line is split on commas. A token of 256 characters or more is
/// skipped. A blank line changes nothing. A coordinate is multiplied by
/// 65536, truncated toward zero, then multiplied by `mission_scale`, and
/// the low 32 bits are kept. A finite value times 65536, and a finite value
/// times 30, is exact in double. A height or a wait time is multiplied by
/// 30 and truncated, and is not multiplied by `mission_scale`. A whole wait
/// count is multiplied by `mission_scale` and wraps at 32 bits. The caller
/// passes the definition `unit.def` names, the build-id list that definition
/// points at, and the mission names and ids.
///
/// @param unit unit the line orders
/// @param definition definition `unit.def` names
/// @param build_ids build ids `definition` points at
/// @param text the order line
/// @param names mission type names
/// @param name_ids parallel ids of `names`
/// @param mission_scale scale applied to coordinates and to a whole wait count
/// @quirk A value that is not a number does not turn the cloak on.
/// @quirk The mobile-build count must parse, and the order still carries 1.
/// @quirk A building build multiplies two stack numbers that this line never
///        writes. Those products are not part of the order.
/// @quirk A wait count other than one or two assignments is rejected. The
///        multiply of that count runs only for two assignments.
void sim_parse_order_text(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    std::span<const int16_t> build_ids,
    const char* text,
    std::span<const MissionTypeName> names,
    std::span<const int32_t> name_ids,
    int32_t mission_scale
) noexcept;

/// Whether `type_id` is one of the definition's build ids.
///
/// The count is the signed value of `build_list_a`. A count that is not
/// positive returns 0 and does not read `build_ids`. Only the low 16 bits of
/// `type_id` are compared. The caller passes the shorts `build_list_b` points
/// at. An index past that list ends the program and names the build list.
///
/// @param definition definition whose build count is read
/// @param build_ids build ids the definition points at
/// @param type_id type to find; only the low 16 bits are used
/// @return 1 when the type is present, otherwise 0
[[nodiscard]] int32_t build_list_has_type(
    const KingdomsUnitDef& definition, std::span<const int16_t> build_ids, int32_t type_id
) noexcept;

/// Stores the standing fire order `mode` on an alive unit.
///
/// A null unit, or a unit that is not alive, is left unchanged. Mode 2 keeps
/// the flag bits outside the standing-order field and sets move 1, fire 2,
/// and unit order 2. Mode 1 sets move 0, fire 2, and unit order 1. Any other
/// mode clears move, fire, and unit order.
///
/// @param unit unit whose flags are written, or null
/// @param mode standing fire mode
void set_standing_fire_order(KingdomsUnit* unit, int32_t mode) noexcept;

/// Calls each activity callback on the unit's list with `code`.
///
/// A null target is skipped. The call takes the target as its object and
/// `code` as its only argument. An unset call ends the program when a target
/// is present. The caller passes the node `unit.callback_list` names.
///
/// @param head first callback node, or null
/// @param code value passed to each target
void notify_unit_callbacks(UnitCallbackNode* head, int32_t code) noexcept;

/// Whether `carrier` may lift `target`.
///
/// The target must be a different alive unit, with the refused order bit
/// clear, build remaining comparing equal to zero, health different from
/// its full damage, the low two flag bits equal to 1, and an allied seat.
/// The carrier's definition must be a builder. A flying carrier that is not
/// amphibious requires the target's high extent plus the high half of its
/// height to be at least the sea level. A carrier that is not a flyer
/// requires that sum to be at least the sea level minus the carrier's
/// maximum water depth. A flyer that is also amphibious skips both depth
/// checks. A seat index outside the seat table is not allied. The bytes
/// after the alliance table belong to the seat record's owner.
///
/// @param carrier unit that would lift
/// @param carrier_def definition `carrier.def` names
/// @param carrier_seat seat `carrier.seat` names
/// @param target unit to lift, or null
/// @param target_def definition `target->def` names when `target` is set
/// @param target_seat seat `target->seat` names when `target` is set
/// @param sea_level sea level, the low byte of the map water level
/// @return 1 when the lift is allowed, otherwise 0
/// @quirk Build remaining that is not a number compares equal to zero, so
///        the lift is still allowed.
[[nodiscard]] int32_t carrier_may_lift(
    const KingdomsUnit& carrier,
    const KingdomsUnitDef& carrier_def,
    const KingdomsPlayer& carrier_seat,
    const KingdomsUnit* target,
    const KingdomsUnitDef* target_def,
    const KingdomsPlayer* target_seat,
    uint8_t sea_level
) noexcept;

/// Whether `unit` may keep building `target` on the same seat.
///
/// The target must be a different alive unit, with the refused order bit
/// clear, and its build remaining must not compare equal to zero. The seats
/// must be the same object. The builder's definition must be a builder and
/// its motion slot must be set. When the definition is a limited builder,
/// the target's type must be on the build list.
///
/// @param unit builder
/// @param definition definition `unit.def` names
/// @param seat seat `unit.seat` names
/// @param target unit being built, or null
/// @param target_seat seat `target->seat` names when `target` is set
/// @param build_ids build ids `definition` points at
/// @return 1 when the build may continue, otherwise 0
/// @quirk Build remaining that is not a number compares equal to zero, so
///        the build does not continue.
[[nodiscard]] int32_t unfinished_build_target(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const KingdomsPlayer& seat,
    const KingdomsUnit* target,
    const KingdomsPlayer* target_seat,
    std::span<const int16_t> build_ids
) noexcept;

/// Sum of the carried sizes of the units that name `carrier` as their carrier.
///
/// The walk starts at `carrier.chain` and follows `chain_next`. A zero slot
/// ends the walk. A child counts when its carrier slot equals
/// `carrier.slot_index`. The size is the definition's transported size.
/// The caller passes the unit list and the definitions those slots name.
/// A slot past either list ends the program and names the list.
///
/// @param carrier unit whose cargo is measured
/// @param units unit list indexed by chain slots
/// @param definitions definitions indexed by `unit.def`
/// @return the sum of the carried sizes
[[nodiscard]] int32_t carried_cargo_size(
    const KingdomsUnit& carrier,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsUnitDef> definitions
) noexcept;

/// Whether `transport` can load `cargo`.
///
/// Both units must be alive, finished, and free of the refused order bit and
/// the refused activity bit. They must be different units on one seat, and
/// each seat must be occupied with status 1 or 2. The cargo must not be a
/// flyer and must not refuse transport. The transport must be able to carry,
/// the cargo must have motion, and its low flag bits must not be 2. The
/// cargo's transported size must fit the transport's own size. A transport
/// that is not a flyer requires the cargo's minimum water depth to be
/// negative. The cargo's model extent plus its height must sit strictly
/// above the sea level shifted by 16 bits. The carried-child count must be
/// below the transport's capacity, and the carried sizes plus this cargo's
/// size must fit the transport's size capacity. The child count is the
/// carried-children call. The sizes are summed here.
///
/// @param transport unit that would load
/// @param transport_def definition `transport.def` names
/// @param transport_seat seat `transport.seat` names
/// @param cargo unit to load, or null
/// @param cargo_def definition `cargo->def` names when `cargo` is set
/// @param cargo_seat seat `cargo->seat` names when `cargo` is set
/// @param units unit list the cargo-size walk indexes
/// @param definitions definitions that walk indexes
/// @param sea_level sea level, the low byte of the map water level
/// @return 1 when the load is allowed, otherwise 0
/// @quirk Build remaining that is not a number compares equal to zero.
[[nodiscard]] int32_t transport_can_load(
    const KingdomsUnit& transport,
    const KingdomsUnitDef& transport_def,
    const KingdomsPlayer& transport_seat,
    const KingdomsUnit* cargo,
    const KingdomsUnitDef* cargo_def,
    const KingdomsPlayer* cargo_seat,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsUnitDef> definitions,
    uint8_t sea_level
) noexcept;

} // namespace oa::kingdoms::sim::orders
