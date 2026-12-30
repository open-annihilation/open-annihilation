// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/bytes.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <utility>

namespace oa::sim::unit_script {

/// Every unit-script function the engine calls by a fixed name.
enum class ScriptFunction : uint8_t {
    create,
    killed,
    activate,
    deactivate,
    start_building,
    stop_building,
    start_moving,
    stop_moving,
    move_rate1,
    move_rate2,
    move_rate3,
    set_speed,
    set_direction,
    set_sfx_occupy,
    query_build_info,
    query_nano_piece,
    query_primary,
    query_secondary,
    query_tertiary,
    aim_from_primary,
    aim_from_secondary,
    aim_from_tertiary,
    aim_primary,
    aim_secondary,
    aim_tertiary,
    fire_primary,
    fire_secondary,
    fire_tertiary,
    sweet_spot,
    hit_by_weapon,
    take_damage,
    target_cleared,
    rock_unit,
    set_max_reload_time,
    transport_pickup,
    transport_drop,
    begin_transport,
    end_transport,
    query_transport,
    query_landing_pad,
};

inline constexpr std::size_t script_function_count =
    static_cast<std::size_t>(ScriptFunction::query_landing_pad) + 1;
inline constexpr uint32_t weapon_slot_count = 3;
inline constexpr int32_t no_script_index = -1;
inline constexpr uint32_t max_arguments = 4;

/// How the engine hands a function to the interpreter.
enum class CallForm : uint8_t {
    bare,      ///< no stack arguments; locals keep whatever the context held
    arguments, ///< four locals written, stack pointer = argument count - 1
    query,     ///< synchronous; four values pushed and read back
};

/// Whether the engine steps every context (with elapsed 0) right after starting.
enum class ScriptRun : uint8_t {
    deferred = 0,
    immediate = 1,
};

/// The name and arguments one fixed engine function is started with.
struct EngineCall {
    ScriptFunction function{};
    const char* name{}; ///< exact, case-sensitive function name
    CallForm form{};
    uint8_t argument_count{};
    ScriptRun run{};
};

namespace detail {

/// A pointer to a member loses the packed record's alignment information.
template <class Record, class Value>
[[nodiscard]] Value read_field(const Record& record, Value Record::* member) noexcept {
    const auto* bytes = reinterpret_cast<const uint8_t*>(&(record.*member));
    static_assert(sizeof(Value) == 2 || sizeof(Value) == 4);
    if constexpr (sizeof(Value) == 2)
        return std::bit_cast<Value>(oa::base::bytes::load_le16(bytes));
    else
        return std::bit_cast<Value>(oa::base::bytes::load_le32(bytes));
}

using F = ScriptFunction;
using enum CallForm;

inline constexpr ScriptRun later = ScriptRun::deferred;
inline constexpr ScriptRun now = ScriptRun::immediate;

/// Ordered as ScriptFunction. Names are the fixed function names the engine calls.
inline constexpr EngineCall engine_calls[script_function_count] = {
    {F::create, "Create", bare, 0, now},
    {F::killed, "Killed", query, 2, later},
    {F::activate, "Activate", bare, 0, later},
    {F::deactivate, "Deactivate", bare, 0, later},
    {F::start_building, "StartBuilding", arguments, 1, later},
    {F::stop_building, "StopBuilding", arguments, 0, later},
    {F::start_moving, "StartMoving", bare, 0, now},
    {F::stop_moving, "StopMoving", bare, 0, now},
    {F::move_rate1, "MoveRate1", bare, 0, now},
    {F::move_rate2, "MoveRate2", bare, 0, now},
    {F::move_rate3, "MoveRate3", bare, 0, now},
    {F::set_speed, "SetSpeed", arguments, 1, later},
    {F::set_direction, "SetDirection", arguments, 1, later},
    {F::set_sfx_occupy, "setSFXoccupy", arguments, 1, now},
    {F::query_build_info, "QueryBuildInfo", query, 1, later},
    {F::query_nano_piece, "QueryNanoPiece", query, 1, later},
    {F::query_primary, "QueryPrimary", query, 1, later},
    {F::query_secondary, "QuerySecondary", query, 1, later},
    {F::query_tertiary, "QueryTertiary", query, 1, later},
    {F::aim_from_primary, "AimFromPrimary", query, 1, later},
    {F::aim_from_secondary, "AimFromSecondary", query, 1, later},
    {F::aim_from_tertiary, "AimFromTertiary", query, 1, later},
    {F::aim_primary, "AimPrimary", arguments, 2, later},
    {F::aim_secondary, "AimSecondary", arguments, 2, later},
    {F::aim_tertiary, "AimTertiary", arguments, 2, later},
    {F::fire_primary, "FirePrimary", bare, 0, later},
    {F::fire_secondary, "FireSecondary", bare, 0, later},
    {F::fire_tertiary, "FireTertiary", bare, 0, later},
    {F::sweet_spot, "SweetSpot", query, 1, later},
    {F::hit_by_weapon, "HitByWeapon", arguments, 2, later},
    {F::take_damage, "TakeDamage", arguments, 1, later},
    {F::target_cleared, "TargetCleared", arguments, 1, later},
    {F::rock_unit, "RockUnit", arguments, 2, later},
    {F::set_max_reload_time, "SetMaxReloadTime", arguments, 1, later},
    {F::transport_pickup, "TransportPickup", arguments, 1, now},
    {F::transport_drop, "TransportDrop", arguments, 1, now},
    {F::begin_transport, "BeginTransport", arguments, 1, now},
    {F::end_transport, "EndTransport", bare, 0, later},
    {F::query_transport, "QueryTransport", query, 1, later},
    {F::query_landing_pad, "QueryLandingPad", query, 4, later},
};

/// Returns whether each catalogue entry sits at its function's index.
constexpr bool table_is_ordered() {
    for (std::size_t i = 0; i < script_function_count; ++i)
        if (static_cast<std::size_t>(engine_calls[i].function) != i)
            return false;
    return true;
}

static_assert(table_is_ordered(), "engine call table must follow ScriptFunction order");

inline constexpr ScriptFunction query_by_slot[weapon_slot_count] = {
    F::query_primary, F::query_secondary, F::query_tertiary
};
inline constexpr ScriptFunction aim_from_by_slot[weapon_slot_count] = {
    F::aim_from_primary, F::aim_from_secondary, F::aim_from_tertiary
};
inline constexpr ScriptFunction aim_by_slot[weapon_slot_count] = {
    F::aim_primary, F::aim_secondary, F::aim_tertiary
};
inline constexpr ScriptFunction fire_by_slot[weapon_slot_count] = {
    F::fire_primary, F::fire_secondary, F::fire_tertiary
};
inline constexpr ScriptFunction move_rate_by_rate[4] = {
    F::stop_moving, F::move_rate1, F::move_rate2, F::move_rate3
};

/// Returns the function a weapon slot names, or the primary function for any other slot.
///
/// @param table three functions, primary then secondary then tertiary
/// @param slot weapon slot, 0..2
/// @return the function
constexpr ScriptFunction by_slot(const ScriptFunction (&table)[weapon_slot_count], uint32_t slot) {
    return table[slot < weapon_slot_count ? slot : 0];
}

} // namespace detail

/// Returns how the engine calls one fixed script function.
///
/// @param function engine function; an out-of-range value maps to Create
/// @return the function's name, call form, argument count and run mode
[[nodiscard]] inline const EngineCall& engine_call(ScriptFunction function) noexcept {
    const auto index = static_cast<std::size_t>(function);
    return detail::engine_calls[index < script_function_count ? index : 0];
}

/// Returns the exact, case-sensitive name of a fixed engine function.
///
/// @param function engine function
/// @return the name from engine_call
[[nodiscard]] inline const char* script_function_name(ScriptFunction function) noexcept {
    return engine_call(function).name;
}

/// Returns the Query function of a weapon slot.
///
/// @param slot weapon slot, 0..2 = primary..tertiary; others map to primary
/// @return QueryPrimary, QuerySecondary or QueryTertiary
[[nodiscard]] inline ScriptFunction weapon_query_function(uint32_t slot) noexcept {
    return detail::by_slot(detail::query_by_slot, slot);
}

/// Returns the AimFrom function of a weapon slot.
///
/// @param slot weapon slot, 0..2 = primary..tertiary; others map to primary
/// @return AimFromPrimary, AimFromSecondary or AimFromTertiary
[[nodiscard]] inline ScriptFunction weapon_aim_from_function(uint32_t slot) noexcept {
    return detail::by_slot(detail::aim_from_by_slot, slot);
}

/// Returns the Aim function of a weapon slot.
///
/// @param slot weapon slot, 0..2 = primary..tertiary; others map to primary
/// @return AimPrimary, AimSecondary or AimTertiary
[[nodiscard]] inline ScriptFunction weapon_aim_function(uint32_t slot) noexcept {
    return detail::by_slot(detail::aim_by_slot, slot);
}

/// Returns the Fire function of a weapon slot.
///
/// @param slot weapon slot, 0..2 = primary..tertiary; others map to primary
/// @return FirePrimary, FireSecondary or FireTertiary
[[nodiscard]] inline ScriptFunction weapon_fire_function(uint32_t slot) noexcept {
    return detail::by_slot(detail::fire_by_slot, slot);
}

/// Returns the function that signals a movement rate.
///
/// @param rate movement rate, 0..3; others map to 0
/// @return StopMoving for rate 0, MoveRate1..3 for 1..3
[[nodiscard]] inline ScriptFunction move_rate_function(uint32_t rate) noexcept {
    return detail::move_rate_by_rate[rate < 4 ? rate : 0];
}

/// Up to four 32-bit script arguments.
struct ScriptArgs {
    int32_t values[max_arguments]{};
    uint32_t count{};
};

/// Packs up to four values as script arguments.
///
/// @param values arguments, each converted to int32_t
/// @return the arguments and their count
template <class... T>
[[nodiscard]] constexpr ScriptArgs script_args(T... values) noexcept {
    static_assert(sizeof...(T) <= max_arguments, "engine script calls take at most four arguments");
    ScriptArgs args{{static_cast<int32_t>(values)...}, sizeof...(T)};
    return args;
}

enum class ScriptCallStatus : uint8_t {
    started,         ///< context claimed (and run, when immediate)
    no_script,       ///< unit has no attached script
    no_function,     ///< the script lacks this function
    no_free_context, ///< every context is busy
    fault,           ///< the interpreter stopped on an error
};

/// One unit's script: the interpreter and the fixed-function indices resolved
/// from the name table. vm is null for an unscripted slot.
template <class Machine>
struct UnitScript {
    Machine* vm{};
    int32_t function_index[script_function_count]{};
    int32_t last_fault{};
};

/// A get of a selector outside 1..20 that reads nothing.
struct NoGetExtra {
    /// Returns 0 for every selector.
    template <class World, class Unit>
    [[nodiscard]] int32_t
    operator()(World*, const Unit*, int32_t, int32_t, int32_t) const noexcept {
        return 0;
    }
};

/// A set of a selector outside 1..20 that changes nothing.
struct NoSetExtra {
    /// Ignores the selector. The set still marks the record.
    template <class World, class Unit>
    void operator()(World*, Unit*, int32_t, int32_t) const noexcept {}
};

/// Heading of a horizontal vector, as the script's atan calls it.
using ScriptDirection = uint16_t (*)(void* context, int32_t dx, int32_t dz);
/// Horizontal length of a vector, truncated to an integer.
using ScriptDistance = uint32_t (*)(void* context, int32_t dx, int32_t dz);

/// Engine services the GET/SET handlers reach outside the unit record.
///
/// PieceWorld, GroundHeight, SetStateFlag and SetYardOpen are the callables
/// the caller supplies. GetExtra reads a selector outside 1..20. SetExtra
/// writes one. With the empty extras, those selectors read 0 and write nothing.
template <
    class PieceWorld = std::nullptr_t,
    class GroundHeight = std::nullptr_t,
    class SetStateFlag = std::nullptr_t,
    class SetYardOpen = std::nullptr_t,
    class GetExtra = NoGetExtra,
    class SetExtra = NoSetExtra>
struct UnitValueServices {
    /// Builds services whose callbacks are empty.
    UnitValueServices() = default;

    /// Builds services from the callbacks a match installs.
    ///
    /// @param context_in value handed back to every callback
    /// @param piece_world_in world position of a script piece
    /// @param direction_in heading of (dx, dz)
    /// @param distance_in horizontal length of (dx, dz)
    /// @param ground_height_in terrain height at a map position
    /// @param set_state_flag_in sets or clears activation or armoured state
    /// @param set_yard_open_in opens or closes a factory yard
    /// @param get_extra_in reads a selector outside 1..20
    /// @param set_extra_in writes a selector outside 1..20
    UnitValueServices(
        void* context_in,
        PieceWorld piece_world_in,
        ScriptDirection direction_in,
        ScriptDistance distance_in,
        GroundHeight ground_height_in,
        SetStateFlag set_state_flag_in,
        SetYardOpen set_yard_open_in,
        GetExtra get_extra_in = {},
        SetExtra set_extra_in = {}
    )
        : context(context_in), piece_world(std::move(piece_world_in)), direction(direction_in),
          distance(distance_in), ground_height(std::move(ground_height_in)),
          set_state_flag(std::move(set_state_flag_in)), set_yard_open(std::move(set_yard_open_in)),
          get_extra(std::move(get_extra_in)), set_extra(std::move(set_extra_in)) {}

    void* context{};
    PieceWorld piece_world{};
    ScriptDirection direction{};
    ScriptDistance distance{};
    GroundHeight ground_height{};
    SetStateFlag set_state_flag{};
    SetYardOpen set_yard_open{};
    GetExtra get_extra{};
    SetExtra set_extra{};
};

/// Selects empty extras when a caller lists the seven callbacks and nothing more.
template <class PieceWorld, class GroundHeight, class SetStateFlag, class SetYardOpen>
UnitValueServices(
    void*, PieceWorld, ScriptDirection, ScriptDistance, GroundHeight, SetStateFlag, SetYardOpen
) -> UnitValueServices<PieceWorld, GroundHeight, SetStateFlag, SetYardOpen, NoGetExtra, NoSetExtra>;

/// Selects the extras a caller passes after the seven callbacks.
template <
    class PieceWorld,
    class GroundHeight,
    class SetStateFlag,
    class SetYardOpen,
    class GetExtra,
    class SetExtra>
UnitValueServices(
    void*,
    PieceWorld,
    ScriptDirection,
    ScriptDistance,
    GroundHeight,
    SetStateFlag,
    SetYardOpen,
    GetExtra,
    SetExtra
) -> UnitValueServices<PieceWorld, GroundHeight, SetStateFlag, SetYardOpen, GetExtra, SetExtra>;

/// Selects the empty services.
UnitValueServices() -> UnitValueServices<
    std::nullptr_t,
    std::nullptr_t,
    std::nullptr_t,
    std::nullptr_t,
    NoGetExtra,
    NoSetExtra>;

/// GET/SET unit value selectors (the numbering compiled into unit scripts).
enum class UnitValue : int32_t {
    activation = 1,
    standing_move_orders = 2,
    standing_fire_orders = 3,
    health = 4,
    in_build_stance = 5,
    busy = 6,
    piece_xz = 7,
    piece_y = 8,
    unit_xz = 9,
    unit_y = 10,
    unit_height = 11,
    xz_atan = 12,
    xz_hypot = 13,
    atan = 14,
    hypot = 15,
    ground_height = 16,
    build_percent_left = 17,
    yard_open = 18,
    bugger_off = 19,
    armored = 20,
};

/// Three coordinates used when a record has no single position member.
struct NoPosition {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// Where a unit record keeps the values selectors 1..20 read and write.
///
/// The caller names each field and the flag masks. `Mark` is the width of the
/// changed word. `Vec` is a position of three `int32_t` members `x`, `y` and
/// `z`, used when `position` is set. When `pos_x` is set, the three scalar
/// members are the position instead.
template <class Unit, class Mark, class Vec = NoPosition>
struct UnitValueFields {
    /// Word that holds the live bit and the standing orders.
    uint32_t Unit::* flags{};
    /// Bit of `flags` set while the unit is alive.
    uint32_t live_mask{};
    /// Bits of `flags` that hold the standing move order.
    uint32_t move_order_mask{};
    /// Shift that brings the standing move order down to bit 0.
    uint32_t move_order_shift{};
    /// Bits of `flags` that hold the standing fire order.
    uint32_t fire_order_mask{};
    /// Shift that brings the standing fire order down to bit 0.
    uint32_t fire_order_shift{};
    /// Byte whose bit 0 is activation and whose bit 1 is armour.
    uint8_t Unit::* activity{};
    /// Byte whose bits 0..3 are build stance, busy, yard open and bugger-off.
    uint8_t Unit::* script_bits{};
    /// Word set when a script writes any value.
    Mark Unit::* changed{};
    /// Bit of `changed` that a script write sets.
    Mark changed_bit{};
    /// Hit points.
    int16_t Unit::* health{};
    /// Fraction still to build, 1 unfinished through 0 finished.
    float Unit::* build_remaining{};
    /// Facing, in 65536ths of a turn.
    uint16_t Unit::* heading{};
    /// Position, when the record stores it as one three-word member.
    Vec Unit::* position{};
    /// Position x, when the record stores the axes as separate members.
    int32_t Unit::* pos_x{};
    /// Position y.
    int32_t Unit::* pos_y{};
    /// Position z.
    int32_t Unit::* pos_z{};
    // The records are packed, so the three position words are read as bytes:
    // a word may sit at an address its type does not align to.

    /// World x of a unit, 16.16.
    [[nodiscard]] int32_t x_of(const Unit& unit) const noexcept {
        if (pos_x != nullptr)
            return detail::read_field(unit, pos_x);
        return (unit.*position).x;
    }

    /// World y of a unit, 16.16.
    [[nodiscard]] int32_t y_of(const Unit& unit) const noexcept {
        if (pos_y != nullptr)
            return detail::read_field(unit, pos_y);
        return (unit.*position).y;
    }

    /// World z of a unit, 16.16.
    [[nodiscard]] int32_t z_of(const Unit& unit) const noexcept {
        if (pos_z != nullptr)
            return detail::read_field(unit, pos_z);
        return (unit.*position).z;
    }
};

/// Where a unit definition keeps the values a script reads off it.
template <class Def>
struct UnitDefFields {
    /// Hit points of an undamaged unit.
    uint32_t Def::* max_damage{};
    /// Model height, 16.16. Null when the definition has no such member.
    int32_t Def::* model_height{};
    /// Whether the health percent divides as signed numbers. When false the
    /// divide is unsigned, and health below zero reads as a large percent.
    bool health_divides_signed{};
};

namespace detail {

inline constexpr std::size_t binding_capacity = 16;

template <class World, class Unit, class Machine>
struct Binding {
    const World* world{};
    UnitScript<Machine>* scripts{};
    uint32_t slot_count{};
    uint32_t attached{};
};

/// The side table for one world, record and machine type.
///
/// @return the sixteen bindings, created on first use
template <class World, class Unit, class Machine>
Binding<World, Unit, Machine>* bindings() noexcept {
    static Binding<World, Unit, Machine> table[binding_capacity]{};
    return table;
}

/// Returns the binding of a world, or null when that world has none.
///
/// @param world world whose scripts are attached
/// @return the binding
template <class World, class Unit, class Machine>
Binding<World, Unit, Machine>* find_binding(const World* world) noexcept {
    for (std::size_t i = 0; i < binding_capacity; ++i) {
        auto& binding = bindings<World, Unit, Machine>()[i];
        if (binding.world == world && world != nullptr)
            return &binding;
    }
    return nullptr;
}

/// Returns the slot of a record in the world's unit table, or 0 when it is not one.
///
/// @param world world holding the table
/// @param unit record inside that table
/// @return the slot, or 0 for a null, a record before the table, or a slot past it
template <class World, class Unit>
uint32_t slot_of(const World* world, const Unit* unit) noexcept {
    if (world == nullptr || unit == nullptr || world->units == nullptr || unit < world->units)
        return 0;
    const auto slot = static_cast<uint32_t>(unit - world->units);
    return slot < world->unit_slot_count ? slot : 0;
}

/// Classifies an interpreter error.
///
/// @param error empty when the call ran, otherwise the machine's error
/// @param script script whose last fault is recorded
/// @return started, no_free_context, or fault
template <class Machine, class Error>
ScriptCallStatus status_of(const Error& error, UnitScript<Machine>& script) {
    if (!error)
        return ScriptCallStatus::started;
    if (error->code == decltype(error->code)::no_free_context)
        return ScriptCallStatus::no_free_context;
    script.last_fault = static_cast<int32_t>(error->code);
    return ScriptCallStatus::fault;
}

/// Steps every context once, with no elapsed time.
///
/// @param script attached script
/// @return how the step went
template <class Machine>
ScriptCallStatus run_now(UnitScript<Machine>& script) {
    return status_of(script.vm->tick(0).error, script);
}

/// Reports 0 through a callback that is set.
///
/// A callback with no emptiness test is always called. An empty one is not.
///
/// @param callback function the caller handed the start
template <class Callback>
void report_failure(Callback& callback) {
    if constexpr (requires(const Callback& probe) { static_cast<bool>(probe); }) {
        if (!static_cast<bool>(callback))
            return;
    }
    callback(0);
}

/// Starts a function that writes four locals.
///
/// @param script attached script, or null
/// @param index function index; negative means the script lacks it
/// @param args up to four arguments; a larger count is clamped to four
/// @param run whether to step every context right after starting
/// @return how the call went
template <class Machine>
ScriptCallStatus
start_with_arguments(UnitScript<Machine>* script, int32_t index, ScriptArgs args, ScriptRun run) {
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    if (index < 0)
        return ScriptCallStatus::no_function;
    if (args.count > max_arguments)
        args.count = max_arguments;
    const std::array<int32_t, 4> locals{
        args.values[0], args.values[1], args.values[2], args.values[3]
    };
    const auto started = script->vm->start_parameterized(
        static_cast<uint32_t>(index), locals, static_cast<std::size_t>(args.count)
    );
    if (!started.ok())
        return status_of(started.error, *script);
    return run == ScriptRun::immediate ? run_now(*script) : ScriptCallStatus::started;
}

/// Starts a function that writes four locals, and reports the documented failures.
///
/// @param script attached script, or null
/// @param index function index; negative means the script lacks it
/// @param args up to four arguments; a larger count is clamped to four
/// @param run whether to step every context right after starting
/// @param callback receives the return value, or 0 when the function is missing
///        or no context is free
/// @return how the call went
template <class Machine, class Callback>
ScriptCallStatus start_with_arguments(
    UnitScript<Machine>* script, int32_t index, ScriptArgs args, ScriptRun run, Callback callback
) {
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    if (index < 0) {
        report_failure(callback);
        return ScriptCallStatus::no_function;
    }
    if (args.count > max_arguments)
        args.count = max_arguments;
    const std::array<int32_t, 4> locals{
        args.values[0], args.values[1], args.values[2], args.values[3]
    };
    Callback on_failure = callback;
    const auto started = script->vm->start_parameterized(
        static_cast<uint32_t>(index),
        locals,
        static_cast<std::size_t>(args.count),
        std::move(callback)
    );
    if (!started.ok()) {
        const auto status = status_of(started.error, *script);
        if (status == ScriptCallStatus::no_free_context)
            report_failure(on_failure);
        return status;
    }
    return run == ScriptRun::immediate ? run_now(*script) : ScriptCallStatus::started;
}

/// Starts a function without touching its stack slots.
///
/// @param script attached script
/// @param index function index; negative means the script lacks it
/// @param run whether to step every context right after starting
/// @return how the call went; a failure does not invoke a callback
template <class Machine>
ScriptCallStatus start_bare(UnitScript<Machine>* script, int32_t index, ScriptRun run) {
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    if (index < 0)
        return ScriptCallStatus::no_function;
    const auto started = script->vm->start(static_cast<uint32_t>(index));
    if (!started.ok())
        return status_of(started.error, *script);
    return run == ScriptRun::immediate ? run_now(*script) : ScriptCallStatus::started;
}

/// Starts a function without touching its stack slots.
///
/// @param script attached script
/// @param index function index; negative means the script lacks it
/// @param run whether to step every context right after starting
/// @param callback receives the return value; a failure does not invoke it
/// @return how the call went
template <class Machine, class Callback>
ScriptCallStatus
start_bare(UnitScript<Machine>* script, int32_t index, ScriptRun run, Callback callback) {
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    if (index < 0)
        return ScriptCallStatus::no_function;
    const auto started = script->vm->start(static_cast<uint32_t>(index), {}, std::move(callback));
    if (!started.ok())
        return status_of(started.error, *script);
    return run == ScriptRun::immediate ? run_now(*script) : ScriptCallStatus::started;
}

/// Returns the resolved index of a fixed engine function.
///
/// @param script attached script
/// @param function engine function
/// @return the index, or a negative value when the script lacks it
template <class Machine>
int32_t index_of(const UnitScript<Machine>* script, ScriptFunction function) noexcept {
    return script->function_index[static_cast<std::size_t>(function)];
}

/// Resolves each listed engine function against the caller's name table.
///
/// @param script script whose indices are written; missing names become no_script_index
/// @param names function names, in the program's order
/// @param calls functions to resolve; an index past the fixed catalogue is ignored
/// @param find caller that returns a name's index, or a negative value
template <class Machine, class FindName>
void resolve_calls(
    UnitScript<Machine>& script,
    std::span<const char* const> names,
    std::span<const EngineCall> calls,
    FindName find
) {
    for (int32_t& index : script.function_index)
        index = no_script_index;
    for (const EngineCall& call : calls) {
        const auto index = static_cast<std::size_t>(call.function);
        if (index >= script_function_count)
            continue;
        script.function_index[index] = find(names, call.name);
    }
}

/// One bit of a flag byte.
///
/// @param flags flag byte
/// @param shift bit position
/// @return 0 or 1
inline uint32_t flag_bit(uint8_t flags, uint32_t shift) noexcept {
    return (static_cast<uint32_t>(flags) >> shift) & 1U;
}

struct PackedXz {
    int32_t x{};
    int32_t z{};
};

/// Unpacks a map position stored with x in the high word and z in the low word.
///
/// x is rounded up by one unit when the z half is negative.
///
/// @param packed packed position
/// @return the two 16.16 halves
inline PackedXz unpack_xz(uint32_t packed) noexcept {
    auto x = packed & 0xffff0000U;
    const auto z = packed << 16;
    if (std::bit_cast<int32_t>(z) < 0)
        x += 0x10000U;
    return {std::bit_cast<int32_t>(x), std::bit_cast<int32_t>(z)};
}

/// Packs a map position as x high word, z low word.
///
/// @param x 16.16 x
/// @param z 16.16 z
/// @return the packed word
inline uint32_t pack_xz(int32_t x, int32_t z) noexcept {
    return static_cast<uint32_t>(z >> 16) + (std::bit_cast<uint32_t>(x) & 0xffff0000U);
}

} // namespace detail

/// Attaches a unit's interpreter and resolves the caller's engine function names.
///
/// The side table is keyed by the world and the record's place in its unit
/// table. It does not own the machine. Attaching over an existing interpreter
/// replaces it. Slot 0 is refused. `find` is the caller's name lookup.
///
/// @param world world the unit belongs to
/// @param unit unit record inside world->units; slot 0 is refused
/// @param vm interpreter to attach; must outlive the attachment
/// @param names function names, in the program's order
/// @param calls functions to resolve into the fixed catalogue
/// @param find returns a name's index in `names`, or a negative value
/// @return false when the unit is outside the world, vm is null, or no table can be allocated
template <class World, class Unit, class Machine, class FindName>
bool unit_script_attach(
    World* world,
    const Unit* unit,
    Machine* vm,
    std::span<const char* const> names,
    std::span<const EngineCall> calls,
    FindName find
) {
    const auto slot = detail::slot_of(world, unit);
    if (slot == 0 || vm == nullptr)
        return false;
    auto* binding = detail::find_binding<World, Unit, Machine>(world);
    if (binding == nullptr) {
        auto* table = detail::bindings<World, Unit, Machine>();
        for (std::size_t i = 0; i != detail::binding_capacity; ++i) {
            if (table[i].world != nullptr)
                continue;
            auto* scripts = static_cast<UnitScript<Machine>*>(
                std::calloc(world->unit_slot_count, sizeof(UnitScript<Machine>))
            );
            if (scripts == nullptr)
                return false;
            table[i] = {world, scripts, world->unit_slot_count, 0};
            binding = &table[i];
            break;
        }
        if (binding == nullptr)
            return false;
    }
    if (slot >= binding->slot_count)
        return false;
    auto& script = binding->scripts[slot];
    if (script.vm == nullptr)
        ++binding->attached;
    script.vm = vm;
    script.last_fault = 0;
    detail::resolve_calls(script, names, calls, find);
    return true;
}

/// Attaches a unit's interpreter and resolves the fixed engine function names.
///
/// The program's own name table is searched with `find`. The fixed catalogue
/// is the one engine_call lists.
///
/// @param world world the unit belongs to
/// @param unit unit record inside world->units; slot 0 is refused
/// @param vm interpreter to attach; must outlive the attachment
/// @param program the unit's script program, whose name table is searched
/// @param find returns a name's index, or a negative value
/// @return false when the unit is outside the world, vm is null, no table can
///         be allocated, or the name list cannot be allocated
template <class World, class Unit, class Machine, class Program, class FindName>
bool unit_script_attach(
    World* world, const Unit* unit, Machine* vm, const Program& program, FindName find
) {
    const auto count = static_cast<std::size_t>(program.scripts.size());
    auto* names =
        static_cast<const char**>(std::calloc(count == 0 ? 1 : count, sizeof(const char*)));
    if (names == nullptr)
        return false;
    std::size_t filled = 0;
    for (const auto& entry : program.scripts)
        names[filled++] = entry.name.c_str();
    const bool attached = unit_script_attach(
        world,
        unit,
        vm,
        std::span<const char* const>(names, filled),
        std::span<const EngineCall>(detail::engine_calls, script_function_count),
        find
    );
    std::free(names);
    return attached;
}

/// Detaches a unit's interpreter when `vm` is null or is the one attached.
///
/// The world's table is freed with its last entry.
///
/// @param world world the unit belongs to
/// @param unit unit whose interpreter is detached
/// @param vm when not null, only this interpreter is detached
template <class World, class Unit, class Machine>
void unit_script_detach(World* world, const Unit* unit, const Machine* vm) {
    auto* binding = detail::find_binding<World, Unit, Machine>(world);
    const auto slot = detail::slot_of(world, unit);
    if (binding == nullptr || slot == 0 || slot >= binding->slot_count ||
        binding->scripts[slot].vm == nullptr || (vm != nullptr && binding->scripts[slot].vm != vm))
        return;
    binding->scripts[slot] = {};
    if (--binding->attached == 0) {
        std::free(binding->scripts);
        *binding = {};
    }
}

/// Detaches whichever interpreter is attached to a unit.
///
/// @param world world the unit belongs to
/// @param unit unit whose interpreter is detached
template <class Machine, class World, class Unit>
void unit_script_detach(World* world, const Unit* unit) {
    unit_script_detach(world, unit, static_cast<const Machine*>(nullptr));
}

/// Returns a unit's attached script.
///
/// @param world world the unit belongs to
/// @param unit unit record inside world->units
/// @return the script, or null when the unit has no attached interpreter
template <class Machine, class World, class Unit>
[[nodiscard]] UnitScript<Machine>* unit_script_of(World* world, const Unit* unit) {
    auto* binding = detail::find_binding<World, Unit, Machine>(world);
    const auto slot = detail::slot_of(world, unit);
    if (binding == nullptr || slot == 0 || slot >= binding->slot_count)
        return nullptr;
    auto* script = &binding->scripts[slot];
    return script->vm != nullptr ? script : nullptr;
}

/// Starts a fixed script function with arguments.
///
/// Writes four locals and sets the stack pointer to the argument count - 1,
/// then steps all contexts at once when run is immediate.
///
/// @param world world the unit belongs to
/// @param unit unit whose script runs
/// @param function engine function to start
/// @param args up to four arguments; a larger count is clamped to four
/// @param run whether to step every context right after starting
/// @return how the call went
template <class Machine, class World, class Unit>
ScriptCallStatus unit_script_call(
    World* world,
    Unit* unit,
    ScriptFunction function,
    ScriptArgs args,
    ScriptRun run = ScriptRun::deferred
) {
    auto* script = unit_script_of<Machine>(world, unit);
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    return detail::start_with_arguments(script, detail::index_of(script, function), args, run);
}

/// Starts a fixed script function with arguments.
///
/// The callback receives the return value, or 0 when the function is missing
/// or no context is free.
///
/// @param world world the unit belongs to
/// @param unit unit whose script runs
/// @param function engine function to start
/// @param args up to four arguments; a larger count is clamped to four
/// @param run whether to step every context right after starting
/// @param callback receives the return value, or 0 on those failures
/// @return how the call went
template <class Machine, class World, class Unit, class Callback>
ScriptCallStatus unit_script_call(
    World* world,
    Unit* unit,
    ScriptFunction function,
    ScriptArgs args,
    ScriptRun run,
    Callback callback
) {
    auto* script = unit_script_of<Machine>(world, unit);
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    return detail::start_with_arguments(
        script, detail::index_of(script, function), args, run, std::move(callback)
    );
}

/// Starts a script function by its index in the program's table.
///
/// @param world world the unit belongs to
/// @param unit unit whose script runs
/// @param script_index index in the function table; negative is no_function
/// @param args up to four arguments; a larger count is clamped to four
/// @param run whether to step every context right after starting
/// @return how the call went
template <class Machine, class World, class Unit>
ScriptCallStatus unit_script_call_index(
    World* world,
    Unit* unit,
    int32_t script_index,
    ScriptArgs args,
    ScriptRun run = ScriptRun::deferred
) {
    auto* script = unit_script_of<Machine>(world, unit);
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    return detail::start_with_arguments(script, script_index, args, run);
}

/// Starts a script function by its index in the program's table.
///
/// @param world world the unit belongs to
/// @param unit unit whose script runs
/// @param script_index index in the function table; negative is no_function
/// @param args up to four arguments; a larger count is clamped to four
/// @param run whether to step every context right after starting
/// @param callback receives the return value, or 0 on the failures unit_script_call reports
/// @return how the call went
template <class Machine, class World, class Unit, class Callback>
ScriptCallStatus unit_script_call_index(
    World* world,
    Unit* unit,
    int32_t script_index,
    ScriptArgs args,
    ScriptRun run,
    Callback callback
) {
    auto* script = unit_script_of<Machine>(world, unit);
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    return detail::start_with_arguments(script, script_index, args, run, std::move(callback));
}

/// Starts a fixed script function without touching its stack slots.
///
/// @param world world the unit belongs to
/// @param unit unit whose script runs
/// @param function engine function to start
/// @param run whether to step every context right after starting
/// @return how the call went; a failure does not invoke a callback
template <class Machine, class World, class Unit>
ScriptCallStatus unit_script_call_bare(
    World* world, Unit* unit, ScriptFunction function, ScriptRun run = ScriptRun::deferred
) {
    auto* script = unit_script_of<Machine>(world, unit);
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    return detail::start_bare(script, detail::index_of(script, function), run);
}

/// Starts a fixed script function without touching its stack slots.
///
/// @param world world the unit belongs to
/// @param unit unit whose script runs
/// @param function engine function to start
/// @param run whether to step every context right after starting
/// @param callback receives the return value; a failure does not invoke it
/// @return how the call went
template <class Machine, class World, class Unit, class Callback>
ScriptCallStatus unit_script_call_bare(
    World* world, Unit* unit, ScriptFunction function, ScriptRun run, Callback callback
) {
    auto* script = unit_script_of<Machine>(world, unit);
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    return detail::start_bare(script, detail::index_of(script, function), run, std::move(callback));
}

/// Runs a fixed script function synchronously and reads four stack slots back.
///
/// Each non-null value is pushed and then replaced by the matching stack slot.
/// A null entry pushes zero and is not written.
///
/// @param world world the unit belongs to
/// @param unit unit whose script runs
/// @param function engine function to run
/// @param first value for stack slot 0, or null
/// @param second value for stack slot 1, or null
/// @param third value for stack slot 2, or null
/// @param fourth value for stack slot 3, or null
/// @return how the call went
template <class Machine, class World, class Unit>
ScriptCallStatus unit_script_query(
    World* world,
    Unit* unit,
    ScriptFunction function,
    int32_t* first,
    int32_t* second = nullptr,
    int32_t* third = nullptr,
    int32_t* fourth = nullptr
) {
    auto* script = unit_script_of<Machine>(world, unit);
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    const auto index = detail::index_of(script, function);
    if (index < 0)
        return ScriptCallStatus::no_function;
    const auto result =
        script->vm->query(static_cast<uint32_t>(index), {first, second, third, fourth});
    return detail::status_of(result.error, *script);
}

/// Starts an indexed function on an already resolved machine.
/// @param[in,out] script unit interpreter and fault state
/// @param index function in program order, negative for a missing function
/// @param args arguments supplied by the caller
/// @param run whether to step all contexts immediately
/// @return how the call went
template <class Machine>
ScriptCallStatus
unit_script_call_index(UnitScript<Machine>& script, int32_t index, ScriptArgs args, ScriptRun run) {
    return detail::start_with_arguments(&script, index, args, run);
}

/// Starts a named function on an already resolved machine.
///
/// @param[in,out] script unit's interpreter and fault state
/// @param name function name
/// @param names function names in program order
/// @param find returns the index or a negative value on a miss
/// @param args stack arguments for a call with arguments
/// @param form bare or with arguments
/// @param run whether to step all contexts immediately
/// @return how the call went
template <class Machine, class FindName>
ScriptCallStatus unit_script_call_name(
    UnitScript<Machine>& script,
    const char* name,
    std::span<const char* const> names,
    FindName find,
    ScriptArgs args,
    CallForm form,
    ScriptRun run
) {
    const int32_t index = find(names, name);
    if (form == CallForm::bare)
        return detail::start_bare(&script, index, run);
    return unit_script_call_index(script, index, args, run);
}

/// Starts a function the caller names.
///
/// The name is not taken from the fixed catalogue: the caller passes the name,
/// the program's name table and the lookup. A bare call leaves the stack
/// alone. Any other form writes four locals.
///
/// @param world world the unit belongs to
/// @param unit unit whose script runs
/// @param name function name; the caller owns the text
/// @param names function names, in the program's order
/// @param find returns a name's index, or a negative value
/// @param args up to four arguments; ignored for a bare call
/// @param form bare, or arguments
/// @param run whether to step every context right after starting
/// @return how the call went
template <class Machine, class World, class Unit, class FindName>
ScriptCallStatus unit_script_call_name(
    World* world,
    Unit* unit,
    const char* name,
    std::span<const char* const> names,
    FindName find,
    ScriptArgs args,
    CallForm form,
    ScriptRun run = ScriptRun::deferred
) {
    auto* script = unit_script_of<Machine>(world, unit);
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    return unit_script_call_name(*script, name, names, find, args, form, run);
}

/// Starts a function the caller names, with a callback.
///
/// @param world world the unit belongs to
/// @param unit unit whose script runs
/// @param name function name; the caller owns the text
/// @param names function names, in the program's order
/// @param find returns a name's index, or a negative value
/// @param args up to four arguments; ignored for a bare call
/// @param form bare, or arguments
/// @param run whether to step every context right after starting
/// @param callback receives the return value; a bare failure does not invoke it
/// @return how the call went
template <class Machine, class World, class Unit, class FindName, class Callback>
ScriptCallStatus unit_script_call_name(
    World* world,
    Unit* unit,
    const char* name,
    std::span<const char* const> names,
    FindName find,
    ScriptArgs args,
    CallForm form,
    ScriptRun run,
    Callback callback
) {
    auto* script = unit_script_of<Machine>(world, unit);
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    const int32_t index = find(names, name);
    if (form == CallForm::bare)
        return detail::start_bare(script, index, run, std::move(callback));
    return detail::start_with_arguments(script, index, args, run, std::move(callback));
}

/// Runs a function the caller names and reads four stack slots back.
///
/// @param[in,out] script resolved machine and fault state
/// @param name function name; the caller owns the text
/// @param names function names, in the program's order
/// @param find returns a name's index, or a negative value
/// @param first value for stack slot 0, or null
/// @param second value for stack slot 1, or null
/// @param third value for stack slot 2, or null
/// @param fourth value for stack slot 3, or null
/// @return how the call went
template <class Machine, class FindName>
ScriptCallStatus unit_script_query_name(
    UnitScript<Machine>& script,
    const char* name,
    std::span<const char* const> names,
    FindName find,
    int32_t* first,
    int32_t* second = nullptr,
    int32_t* third = nullptr,
    int32_t* fourth = nullptr
) {
    if (!script.vm)
        return ScriptCallStatus::no_script;
    const int32_t index = find(names, name);
    if (index < 0)
        return ScriptCallStatus::no_function;
    const auto result =
        script.vm->query(static_cast<uint32_t>(index), {first, second, third, fourth});
    return detail::status_of(result.error, script);
}

/// Runs a function the caller names and reads four stack slots back.
///
/// @param world world the unit belongs to
/// @param unit unit whose script runs
/// @param name function name; the caller owns the text
/// @param names function names, in the program's order
/// @param find returns a name's index, or a negative value
/// @param first value for stack slot 0, or null
/// @param second value for stack slot 1, or null
/// @param third value for stack slot 2, or null
/// @param fourth value for stack slot 3, or null
/// @return how the call went
template <class Machine, class World, class Unit, class FindName>
ScriptCallStatus unit_script_query_name(
    World* world,
    Unit* unit,
    const char* name,
    std::span<const char* const> names,
    FindName find,
    int32_t* first,
    int32_t* second = nullptr,
    int32_t* third = nullptr,
    int32_t* fourth = nullptr
) {
    auto* script = unit_script_of<Machine>(world, unit);
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    return unit_script_query_name(*script, name, names, find, first, second, third, fourth);
}

/// Advances one unit's contexts and piece motion.
///
/// @param world world the unit belongs to
/// @param unit unit whose script runs
/// @param elapsed scheduler ticks since the previous step
/// @return started when the step ran cleanly, else no_script or fault
template <class Machine, class World, class Unit>
ScriptCallStatus unit_script_tick(World* world, Unit* unit, uint32_t elapsed) {
    auto* script = unit_script_of<Machine>(world, unit);
    if (script == nullptr)
        return ScriptCallStatus::no_script;
    return detail::status_of(script->vm->tick(elapsed).error, *script);
}

/// BUILD_PERCENT_LEFT of one fraction still to build: 0 when finished, else 1..100.
///
/// @param remaining 1 unfinished through 0 finished
/// @return the percent still to build
[[nodiscard]] inline uint32_t build_percent_of(float remaining) noexcept {
    if (remaining == 0.0F)
        return 0;
    const double scaled = static_cast<double>(remaining) * -99.0;
    if (std::isfinite(scaled) && scaled > -2147483648.0 && scaled < 2147483648.0)
        return 1U - static_cast<uint32_t>(static_cast<int32_t>(scaled));
    return 0;
}

/// A live unit in the low 16 bits of an id, or null.
///
/// @param world world holding the table
/// @param id unit id
/// @param flags the record's flag word
/// @param live_mask bit of that word set while the unit is alive
/// @return the record, or null
template <class World, class Unit>
[[nodiscard]] const Unit* unit_script_live_unit(
    const World* world, uint32_t id, uint32_t Unit::* flags, uint32_t live_mask
) noexcept {
    const auto slot = id & 0xffffU;
    if (slot == 0)
        return nullptr;
    const Unit* unit = world_unit_at(world, slot);
    return unit != nullptr && (detail::read_field(*unit, flags) & live_mask) != 0 ? unit : nullptr;
}

/// The unit an exact-fidelity build percent names by record size, or null.
///
/// Under exact fidelity the whole argument times the record size, wrapped to
/// 32 bits, must fall on a record before the table's last one. Under safe
/// fidelity the argument is the slot and a live unit must be there.
///
/// @param world world holding the table
/// @param argument the script's argument
/// @param safe true when a missing or dead unit reads 0
/// @param flags the record's flag word
/// @param live_mask bit of that word set while the unit is alive
/// @return the record, or null
template <class World, class Unit>
[[nodiscard]] const Unit* unit_script_at_record_size(
    const World* world, uint32_t argument, bool safe, uint32_t Unit::* flags, uint32_t live_mask
) noexcept {
    if (world == nullptr || world->unit_slot_count < 2)
        return nullptr;
    const uint32_t records = world->unit_slot_count - 1U;
    if (safe)
        return argument < records ? unit_script_live_unit(world, argument, flags, live_mask)
                                  : nullptr;
    const auto bytes = static_cast<uint32_t>(sizeof(Unit));
    const uint32_t offset = argument * bytes;
    if (bytes == 0 || offset / bytes >= records || offset % bytes != 0)
        return nullptr;
    return world_unit_at(world, offset / bytes);
}

/// Tests whether a unit with a given id rides on a unit.
///
/// `first` is the carrier's first carried unit and `next` the one after a
/// carried unit. Either may be a slot looked up in the world or a pointer the
/// record holds. `id_of` is that unit's id. The walk stops after
/// `unit_slot_count` steps, so a cycle ends it.
///
/// @param world world the units belong to
/// @param unit carrier whose carried units are searched
/// @param unit_id id looked for
/// @param first the carrier's first carried unit, or null
/// @param next the carried unit after one, or null
/// @param id_of the id of a carried unit
/// @return 1 when found, else 0
template <class World, class Unit, class First, class Next, class IdOf>
[[nodiscard]] uint32_t unit_script_is_carrying(
    const World* world, const Unit* unit, uint32_t unit_id, First first, Next next, IdOf id_of
) noexcept {
    if (world == nullptr || unit == nullptr)
        return 0;
    auto remaining = world->unit_slot_count;
    for (const Unit* child = first(world, unit); child != nullptr && remaining != 0;
         child = next(world, child), --remaining) {
        if (id_of(child) == unit_id)
            return 1;
    }
    return 0;
}

/// Returns the id of the unit carrying a unit.
///
/// @param world world the units belong to
/// @param unit unit whose carrier is read
/// @param parent the unit carrying this one, or null
/// @param id_of the id of that unit
/// @return the carrier's id, or 0 when nothing carries it
template <class World, class Unit, class Parent, class IdOf>
[[nodiscard]] uint32_t
unit_script_carrier_id(const World* world, const Unit* unit, Parent parent, IdOf id_of) noexcept {
    if (world == nullptr || unit == nullptr)
        return 0;
    const Unit* carrier = parent(world, unit);
    return carrier != nullptr ? id_of(carrier) : 0;
}

/// Reads a GET unit value.
///
/// Positions packed by a script hold x in the high word and z in the low word.
/// Selectors 1..20 read the fields the caller names. Any other selector is
/// read by `services.get_extra`, which returns 0 when the caller mounted nothing.
///
/// @param world world the unit belongs to
/// @param unit unit whose script asks
/// @param selector value selector, or an index the caller handles itself
/// @param first selector argument
/// @param second second argument; dz for atan and hypot, otherwise unused
/// @param services callbacks for pieces, trigonometry, terrain and extra selectors
/// @param fields where the record keeps each value, and the flag masks
/// @param defs where the definition keeps health and height
/// @return the value, or 0 for an unknown selector or a dead or missing unit
template <class World, class Unit, class Services, class Fields, class Defs>
[[nodiscard]] int32_t unit_script_get_value(
    World* world,
    Unit* unit,
    int32_t selector,
    int32_t first,
    int32_t second,
    const Services& services,
    const Fields& fields,
    const Defs& defs
) {
    const auto argument = std::bit_cast<uint32_t>(first);
    uint32_t value = 0;
    switch (static_cast<UnitValue>(selector)) {
    case UnitValue::activation:
        value = detail::flag_bit(unit->*fields.activity, 0);
        break;
    case UnitValue::standing_move_orders:
        value = (detail::read_field(*unit, fields.flags) & fields.move_order_mask) >>
                fields.move_order_shift;
        break;
    case UnitValue::standing_fire_orders:
        value = (detail::read_field(*unit, fields.flags) & fields.fire_order_mask) >>
                fields.fire_order_shift;
        break;
    case UnitValue::health: {
        const auto* def = world_unit_def_of(world, unit);
        // The definition record is packed: the field may sit at an address
        // its type does not align to, so its bytes are read.
        const uint32_t full = def != nullptr && defs.max_damage != nullptr
                                  ? oa::base::bytes::load_le32(
                                        reinterpret_cast<const uint8_t*>(&(def->*defs.max_damage))
                                    )
                                  : 0U;
        if (full != 0) {
            const int32_t scaled = detail::read_field(*unit, fields.health) * 100;
            value = defs.health_divides_signed
                        ? std::bit_cast<uint32_t>(scaled / std::bit_cast<int32_t>(full))
                        : static_cast<uint32_t>(scaled) / full;
        }
        break;
    }
    case UnitValue::in_build_stance:
        value = detail::flag_bit(unit->*fields.script_bits, 0);
        break;
    case UnitValue::busy:
        value = detail::flag_bit(unit->*fields.script_bits, 1);
        break;
    case UnitValue::piece_xz:
        if constexpr (requires { services.piece_world(services.context, world, unit, argument); }) {
            const auto at = services.piece_world(services.context, world, unit, argument);
            value = detail::pack_xz(at.x, at.z);
        }
        break;
    case UnitValue::piece_y:
        if constexpr (requires { services.piece_world(services.context, world, unit, argument); }) {
            const auto height = services.piece_world(services.context, world, unit, argument).y;
            value = std::bit_cast<uint32_t>(height);
        }
        break;
    case UnitValue::unit_xz:
        if (const Unit* target =
                unit_script_live_unit(world, argument, fields.flags, fields.live_mask))
            value = detail::pack_xz(fields.x_of(*target), fields.z_of(*target));
        break;
    case UnitValue::unit_y:
        if (const Unit* target =
                unit_script_live_unit(world, argument, fields.flags, fields.live_mask))
            value = std::bit_cast<uint32_t>(fields.y_of(*target));
        break;
    case UnitValue::unit_height:
        if (const Unit* target =
                unit_script_live_unit(world, argument, fields.flags, fields.live_mask))
            if (const auto* def = world_unit_def_of(world, target))
                if (defs.model_height != nullptr)
                    value = oa::base::bytes::load_le32(
                        reinterpret_cast<const uint8_t*>(&(def->*defs.model_height))
                    );
        break;
    case UnitValue::xz_atan:
        if constexpr (requires { services.direction(services.context, first, second); }) {
            const auto at = detail::unpack_xz(argument);
            const auto heading = services.direction(services.context, at.x, at.z);
            value = static_cast<uint16_t>(heading - detail::read_field(*unit, fields.heading));
        }
        break;
    case UnitValue::xz_hypot:
        if constexpr (requires { services.distance(services.context, first, second); }) {
            const auto at = detail::unpack_xz(argument);
            value = services.distance(services.context, at.x, at.z);
        }
        break;
    case UnitValue::atan:
        if constexpr (requires { services.direction(services.context, first, second); })
            value = services.direction(services.context, first, second);
        break;
    case UnitValue::hypot:
        if constexpr (requires { services.distance(services.context, first, second); })
            value = services.distance(services.context, first, second);
        break;
    case UnitValue::ground_height:
        if constexpr (requires {
                          services.ground_height(services.context, world, first, second);
                      }) {
            const auto at = detail::unpack_xz(argument);
            value =
                std::bit_cast<uint32_t>(services.ground_height(services.context, world, at.x, at.z))
                << 16;
        }
        break;
    case UnitValue::build_percent_left:
        value = build_percent_of(detail::read_field(*unit, fields.build_remaining));
        break;
    case UnitValue::yard_open:
        value = detail::flag_bit(unit->*fields.script_bits, 2);
        break;
    case UnitValue::bugger_off:
        value = detail::flag_bit(unit->*fields.script_bits, 3);
        break;
    case UnitValue::armored:
        value = detail::flag_bit(unit->*fields.activity, 1);
        break;
    default:
        return services.get_extra(world, unit, selector, first, second);
    }
    return std::bit_cast<int32_t>(value);
}

/// Writes a SET unit value.
///
/// Always raises the caller's changed bit, even for a selector that cannot be
/// set. in_build_stance stores the value's low bit. A selector outside 1..20
/// goes to `services.set_extra` and still marks the record.
///
/// @param world world the unit belongs to
/// @param unit unit whose script sets the value
/// @param selector value selector
/// @param value new value; flag selectors use its low bit or its truth
/// @param services callbacks for activation, armour, the yard and extra selectors
/// @param fields where the record keeps each value, and the changed bit
template <class World, class Unit, class Services, class Fields>
void unit_script_set_value(
    World* world,
    Unit* unit,
    int32_t selector,
    int32_t value,
    const Services& services,
    const Fields& fields
) {
    const auto low_bit = static_cast<uint8_t>(std::bit_cast<uint32_t>(value) & 1U);
    switch (static_cast<UnitValue>(selector)) {
    case UnitValue::activation:
        if constexpr (requires(uint8_t mask, bool enabled) {
                          services.set_state_flag(services.context, world, unit, mask, enabled);
                      })
            services.set_state_flag(
                services.context, world, unit, static_cast<uint8_t>(1U), value != 0
            );
        break;
    case UnitValue::in_build_stance: {
        const auto bits = static_cast<uint8_t>(unit->*fields.script_bits);
        unit->*fields.script_bits = static_cast<uint8_t>((bits & ~uint8_t{1U}) | low_bit);
        break;
    }
    case UnitValue::busy: {
        const auto bits = static_cast<uint8_t>(unit->*fields.script_bits);
        unit->*fields.script_bits =
            static_cast<uint8_t>((bits & ~uint8_t{1U << 1}) | static_cast<uint8_t>(low_bit << 1));
        break;
    }
    case UnitValue::yard_open:
        if constexpr (requires { services.set_yard_open(services.context, world, unit, value); })
            services.set_yard_open(services.context, world, unit, value);
        break;
    case UnitValue::bugger_off: {
        const auto bits = static_cast<uint8_t>(unit->*fields.script_bits);
        unit->*fields.script_bits =
            static_cast<uint8_t>((bits & ~uint8_t{1U << 3}) | static_cast<uint8_t>(low_bit << 3));
        break;
    }
    case UnitValue::armored:
        if constexpr (requires(uint8_t mask, bool enabled) {
                          services.set_state_flag(services.context, world, unit, mask, enabled);
                      })
            services.set_state_flag(
                services.context, world, unit, static_cast<uint8_t>(1U << 1), value != 0
            );
        break;
    default:
        services.set_extra(world, unit, selector, value);
        break;
    }
    // The change word may sit at an address its type does not align to in a
    // packed record, so its bytes are read and written.
    using Changed = decltype(fields.changed_bit);
    auto* changed = reinterpret_cast<uint8_t*>(&(unit->*fields.changed));
    static_assert(sizeof(unit->*fields.changed) == 2 || sizeof(unit->*fields.changed) == 4);
    if constexpr (sizeof(unit->*fields.changed) == 2) {
        const auto mark = static_cast<Changed>(oa::base::bytes::load_le16(changed));
        oa::base::bytes::store_le16(
            changed, static_cast<uint16_t>(static_cast<Changed>(mark | fields.changed_bit))
        );
    } else {
        const auto mark = static_cast<Changed>(oa::base::bytes::load_le32(changed));
        oa::base::bytes::store_le32(
            changed, static_cast<uint32_t>(static_cast<Changed>(mark | fields.changed_bit))
        );
    }
}

} // namespace oa::sim::unit_script
