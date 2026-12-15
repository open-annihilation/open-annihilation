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
inline constexpr std::array<std::string_view, 4> order_text_not_implemented = {
    "find_placed_unit",
    "sim_parse_order_text",
    "can_repair_target",
    "transport_can_load",
};

using OrderPoint = oa::kingdoms::sim::map::CellPoint;
struct OrderChoiceHooks;
struct OrderChoiceView;

#pragma pack(push, 1)

/// One row in the mission's placement table. The identifier takes priority.
struct MissionPlacement {
    oa_ref32 unit_name{};
    oa_ref32 identifier{};
    oa_ref32 initial_mission{};
    map::CellPoint position{};
    int16_t angle{};
    int16_t health_percent{};
    int16_t mana_percent{};
    int16_t kills{};
    int32_t creation_countdown{};
    int16_t build_priority{};
    uint8_t player{};
    uint8_t flags{};
};

/// Activity callbacks form a linked list. A node can have no object.
struct UnitCallbackNode {
    uint8_t list_data[8]{};
    oa_ref32 next{};
    oa_ref32 object{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(MissionPlacement, 0x28);
OA_ASSERT_OFFSET(MissionPlacement, unit_name, 0);
OA_ASSERT_OFFSET(MissionPlacement, identifier, 4);
OA_ASSERT_OFFSET(MissionPlacement, initial_mission, 8);
OA_ASSERT_OFFSET(MissionPlacement, position, 12);
OA_ASSERT_OFFSET(MissionPlacement, angle, 24);
OA_ASSERT_OFFSET(MissionPlacement, health_percent, 26);
OA_ASSERT_OFFSET(MissionPlacement, mana_percent, 28);
OA_ASSERT_OFFSET(MissionPlacement, kills, 30);
OA_ASSERT_OFFSET(MissionPlacement, creation_countdown, 32);
OA_ASSERT_OFFSET(MissionPlacement, build_priority, 36);
OA_ASSERT_OFFSET(MissionPlacement, player, 38);
OA_ASSERT_OFFSET(MissionPlacement, flags, 39);
OA_ASSERT_SIZE(UnitCallbackNode, 0x10);
OA_ASSERT_OFFSET(UnitCallbackNode, next, 8);
OA_ASSERT_OFFSET(UnitCallbackNode, object, 0xc);

/// Mission rows, the units placed for them and the names their references denote.
struct PlacedUnits {
    std::span<const MissionPlacement> rows{};
    std::span<KingdomsUnit* const> units{};
    std::span<const char* const> names{};
    int32_t count{};
};

/// Finds a placed unit by identifier or unit name. Not implemented yet.
///
/// Starts after `after` when given, comparing the first unit before checking
/// the signed count. Ignores case in ASCII letters and skips empty placements.
///
/// @param name required name to find
/// @param placed the mission's rows and live units
/// @param after unit to start after, or null
/// @return the first matching unit, or null
[[nodiscard]] KingdomsUnit*
find_placed_unit(const char* name, const PlacedUnits& placed, const KingdomsUnit* after) noexcept;

/// Fields of one comma-delimited order. Each read skips leading white space.
/// A failed conversion leaves the destination unchanged.
struct OrderArguments {
    std::string_view remaining{};

    /// Reads a signed decimal integer modulo 2 to the power 32.
    ///
    /// @param[out] value whole count or mode
    /// @return true if at least one digit was read
    [[nodiscard]] bool integer(int32_t& value) noexcept;
    /// Reads a decimal number with an optional point and decimal exponent.
    ///
    /// @param[out] value level, coordinate or time
    /// @return true if a decimal value was read
    [[nodiscard]] bool number(float& value) noexcept;
    /// Reads x and z, truncating each to map units before applying the mission scale.
    ///
    /// @param[out] value position in map units
    /// @param mission_scale multiplier of the truncated coordinates
    /// @return true when both coordinates were read
    [[nodiscard]] bool point(OrderPoint& value, int32_t mission_scale) noexcept;
    /// Reads a wait duration or patrol dwell time, in ticks.
    ///
    /// @param[out] value duration in ticks
    /// @return true when the duration was present
    [[nodiscard]] bool ticks(int32_t& value) noexcept;
    /// Reads letters, digits and dots. Only wait-for-attack excludes underscores.
    ///
    /// @param allow_underscore false for wait-for-attack
    /// @return the matching prefix, empty when no name was present
    [[nodiscard]] std::string_view name(bool allow_underscore) noexcept;
};

/// Calls and match data used by a mission order. A missing call is fatal.
struct OrderTextHooks {
    const OrderChoiceHooks& choice;
    const KingdomsGame& game;
    const OrderChoiceView& view;
    uint8_t assist{};

    /// The queue receives the script byte, mode, unit and eight order words.
    /// The first word is the unit to guard, attack or watch, or null.
    void (*issue_order)(
        uint8_t script,
        int32_t mode,
        KingdomsUnit& unit,
        KingdomsUnit* target,
        const OrderPoint* point,
        int32_t value,
        int32_t count,
        int32_t extra,
        int32_t area,
        const OrderPoint* first,
        const OrderPoint* last
    ){};

    /// The definition catalogue answers with the low word, zero for no match.
    uint16_t (*find_unit_type_id)(const char* name){};
    /// The carry owner links the two units. Kind and extra use their low bytes.
    void (*send_carry_link)(
        KingdomsUnit& unit, KingdomsUnit& carrier, int32_t kind, int32_t extra, int32_t mark
    ){};

    /// Chooses a script byte. Only reclaim at one point skips the sight test.
    ///
    /// @param command command requested by the token
    /// @param unit unit receiving the order
    /// @param target placed unit to guard or attack, or null
    /// @param point location of the order, or null
    /// @return the script index, or zero to skip this order
    [[nodiscard]] uint8_t choose(
        uint32_t command, KingdomsUnit& unit, KingdomsUnit* target, const OrderPoint* point
    ) const noexcept;
};

/// Issues a weapon build for a complete bw token. The hold flag is unchanged.
///
/// @param hooks script table and queue
/// @param unit unit receiving the order
/// @param token one order without the following comma
void issue_weapon_order(
    const OrderTextHooks& hooks, KingdomsUnit& unit, std::string_view token
) noexcept;

/// Applies a comma-separated mission order line. Not implemented yet.
///
/// @param hooks match, choice and issue calls
/// @param unit unit receiving the orders
/// @param definition definition of the unit
/// @param build_ids types available to a limited builder
/// @param text required line of orders
/// @param placed mission placements used for named targets
/// @param mission_scale integer scale applied after coordinate truncation
void sim_parse_order_text(
    const OrderTextHooks& hooks,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    std::span<const int16_t> build_ids,
    const char* text,
    const PlacedUnits& placed,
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

/// Calls each activity callback with the object as receiver and code as its only argument.
///
/// A zero link ends the list. A zero object skips the call. An invalid link
/// or a missing call for a nonzero object ends the program.
///
/// @param unit owner of the list
/// @param nodes callback nodes indexed by reference
/// @param code value passed to each object
/// @param notify activity owner's call on the referenced object, with no result
void notify_unit_callbacks(
    const KingdomsUnit& unit,
    std::span<const UnitCallbackNode> nodes,
    int32_t code,
    void (*notify)(oa_ref32 object, int32_t code)
) noexcept;

/// Whether `builder` may repair `target`. Not implemented yet.
///
/// The target must be a different alive unit, with the refused order bit
/// clear, build remaining comparing equal to zero, health different from
/// its full damage, the low two flag bits equal to 1, and an allied seat.
/// The acting definition must have the builder capability. A flying builder that is not
/// amphibious requires the target's high extent plus the high half of its
/// height to be at least the sea level. A builder that is not a flyer
/// requires that sum to be at least the sea level minus the builder's
/// maximum water depth. A flyer that is also amphibious skips both depth
/// checks. An invalid target seat index ends the program.
///
/// @param builder unit that would repair
/// @param builder_def definition `builder.def` names
/// @param builder_seat seat `builder.seat` names
/// @param target unit to repair, or null
/// @param target_def definition `target->def` names when `target` is set
/// @param target_seat seat `target->seat` names when `target` is set
/// @param sea_level sea level, the low byte of the map water level
/// @return 1 when the repair is allowed, otherwise 0
/// @quirk Build remaining that is not a number compares equal to zero, so
///        the repair is still allowed.
[[nodiscard]] int32_t can_repair_target(
    const KingdomsUnit& builder,
    const KingdomsUnitDef& builder_def,
    const KingdomsPlayer& builder_seat,
    const KingdomsUnit* target,
    const KingdomsUnitDef* target_def,
    const KingdomsPlayer* target_seat,
    uint8_t sea_level
) noexcept;

/// Whether `carrier` may lift `target`.
///
/// The body stays until the shared unit-rule ticket replaces it: landed callers use it.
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

/// Counts the children of a carrier, skipping unrelated siblings.
///
/// A zero link ends the chain. With slot links the carrier is named by
/// `slot_index`. With match references the carrier must be a member of
/// `units` and its identity is the reference of that record in the array.
///
/// @param carrier unit whose children to count
/// @param units unit list holding the chain
/// @param first match reference for units[0], or zero for slot links
/// @return number of links that name this carrier
[[nodiscard]] int32_t util_count_children(
    const KingdomsUnit& carrier, std::span<const KingdomsUnit> units, oa_ref32 first = 0
) noexcept;

/// Totals the unsigned sizes of the children counted by util_count_children.
///
/// A unit or definition outside its list ends the program and names the list.
///
/// @param carrier unit whose cargo is measured
/// @param units unit list holding the chain
/// @param definitions definitions indexed by `unit.def`
/// @param first match reference for units[0], or zero for slot links
/// @return the low 32 bits of the sum, read as a signed word
[[nodiscard]] int32_t carried_cargo_size(
    const KingdomsUnit& carrier,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsUnitDef> definitions,
    oa_ref32 first = 0
) noexcept;

/// Whether `transport` can load `cargo`. Not implemented yet.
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
/// size must fit the transport's size capacity.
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
