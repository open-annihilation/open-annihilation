// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit values a script reads and writes.
#pragma once

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script::values {

/// Highest selector a Kingdoms unit script reads.
inline constexpr int32_t last_unit_value = 46;

/// Reads one signed translation from the machine's pieces.
/// @param table pieces of the running script
/// @param piece zero-based piece number
/// @param axis X, Y or Z
/// @return the signed local offset
[[nodiscard]] int32_t
cob_read_static_var(const calls::PieceTable& table, uint32_t piece, uint32_t axis) noexcept;

/// Moves a piece if the component changed. This clears the piece marker,
/// requests a refresh and invalidates the machine's transforms for a cached piece.
/// @param[in,out] machine owner of the pieces
/// @param[in,out] pieces machine's writable piece array
/// @param piece zero-based piece number
/// @param axis X, Y or Z
/// @param value signed local offset
void cob_write_static_var(
    calls::PieceMachine& machine,
    std::span<calls::ScriptPiece> pieces,
    uint32_t piece,
    uint32_t axis,
    int32_t value
) noexcept;

/// Reads one piece rotation.
/// @param table pieces of the running script
/// @param piece zero-based piece number
/// @param axis pitch, heading or bank
/// @return the unsigned rotation word in a script register
[[nodiscard]] int32_t
cob_read_script_short(const calls::PieceTable& table, uint32_t piece, uint32_t axis) noexcept;

/// Resolved match records and services for the running script.
/// The unit table ends at the inclusive last slot. Definitions are zero-based.
/// The motion and piece links belong to the calling unit. The unit's machine
/// reference is one plus its index in machines.
struct ValueWorld {
    map::MapWorld grid{};
    size_t plot_count{};
    map::FootprintHooks footprint{};
    movement::UnitLinks links{};
    orders::IssueOrderHooks orders{};
    calls::PieceTable table{};
    std::span<calls::PieceMachine> machines{};

    void* health_context{};
    /// Returns the unit's whole veteran level. A missing service ends the query.
    int32_t (*veteran_level)(void* context, const KingdomsUnit&){};
    /// Piece reads use the calling machine, piece number and axis.
    decltype(&cob_read_static_var) position{cob_read_static_var};
    decltype(&cob_read_script_short) angle{cob_read_script_short};
    decltype(&calls::piece_world_position) piece_world{calls::piece_world_position};
    /// Motion reads use the named motion as receiver and return signed percentages.
    decltype(&movement::sim_speed_percent) speed{movement::sim_speed_percent};
    decltype(&movement::sim_signed_speed_percent) signed_speed{movement::sim_signed_speed_percent};
    decltype(&movement::sim_turn_rate_percent) turn{movement::sim_turn_rate_percent};
    /// The map tests the raw yard value and stamps only on success.
    decltype(&map::map_footprint_clear_of_units) clear{map::map_footprint_clear_of_units};
    decltype(&map::map_stamp_footprint) stamp{map::map_stamp_footprint};
    decltype(&map::map_ground_height) ground{map::map_ground_height};
    /// The low word of the heading is a full turn in 65536 units.
    decltype(&oa::base::game_math::direction) direction{oa::base::game_math::direction};
    /// Activation and armour use masks 1 and 2 and a truth value.
    decltype(&orders::net_send_unit_activity) activity{orders::net_send_unit_activity};
    /// Live object for a model with its own storage. Otherwise use the machine array.
    calls::PieceMachine* object{};
};

/// Sets the low yard bit after a successful clearance check. Stamps the
/// footprint before notifying movement of the affected window.
/// @param world match grid and footprint services
/// @param[in,out] unit owner of the yard
/// @param value the whole request, whose low bit becomes the yard state
void sim_set_yard_bit(const ValueWorld& world, KingdomsUnit& unit, int32_t value);

/// Reads a unit value through the shared script dispatch.
/// @param world resolved match and script services
/// @param unit owner of the running script
/// @param selector script value number
/// @param first target, piece number, packed coordinates or X
/// @param second Z for a two-component calculation
/// @return the script word, zero for an unknown selector
[[nodiscard]] int32_t cob_query_unit_value(
    const ValueWorld& world, KingdomsUnit& unit, int32_t selector, int32_t first, int32_t second
);

/// Writes a unit value and marks the script changed even for an unknown selector.
/// @param world resolved match and script services
/// @param[in,out] unit owner of the running script
/// @param selector script value number
/// @param value value or weapon slot
void cob_set_unit_value(
    const ValueWorld& world, KingdomsUnit& unit, int32_t selector, int32_t value
);

/// Releases occupied slots in ascending order and gives up the pool's cache.
/// @param[in,out] store bounded flying-piece store
/// @param hooks emitter and surface services
/// @param release releases one occupied slot in the store
/// @quirk The final release reads the same storage word after it has been cleared.
template <class Store>
void cob_flush_script_slots(
    Store& store,
    const calls::FlyingHooks& hooks,
    decltype(calls::release_flying_slot)& release = calls::release_flying_slot
) noexcept {
    auto& pool = store.pool;
    auto slots = calls::live_slots(pool);
    oa::sim::debris_pool::release_all(
        slots.data(),
        calls::flying_capacity,
        &calls::FlyingSlot::live,
        [&](calls::FlyingSlot& slot) {
            release(store, static_cast<int32_t>(&slot - slots.data()), hooks);
        }
    );
    if (pool.storage != 0) {
        store.release_storage(pool.storage);
        pool.storage = 0;
    }
    store.release_storage(pool.storage);
}

/// Lists the value operations without a body.
/// @return an empty list
[[nodiscard]] constexpr std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::script::values
