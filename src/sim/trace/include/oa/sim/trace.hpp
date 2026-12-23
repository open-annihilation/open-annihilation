// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Per-tick digests of the canonical simulation state, written as a trace
// stream so that two runs of the same match compare tick by tick.
//
// A tick is described twice. The tick record holds five words sampled at the
// head of each simulation tick, so two streams compare word for word. The
// section digests hash the fuller state in slot order, one 64-bit value per
// section and a total over them, to name the system two runs part over. Both
// go into one stream.
#pragma once

#include "oa/base/fnv1a.hpp"
#include "oa/core/world.h"
#include "oa/sim/trace/stream.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::sim::trace {

// Values of one unit slot kept outside the canonical records.
struct UnitSide {
    uint32_t movement_speed{}; // the movement object's speed, 16.16
    uint8_t has_movement{};    // Unit.movement holds a movement object (mobile units only)
    uint8_t has_order{};
    uint8_t order_kind{}; // head of the primary order queue
};

struct RandomState {
    uint32_t core{}; // the shared synced generator
    uint32_t lcg{};  // the linear congruential generator: x = x * 214013 + 2531011
};

// Total Annihilation samples the tick after Game.tick advances and before the unit
// sweep. Units with a movement object and the live flag are counted and
// folded in slot order, each as these words:
// type_index, health and build_remaining bits, state_flags, flags & 3, whether
// attach_parent is set, then the carrier's id and attach_piece or position
// x, y, z, heading, pitch, bank and the movement object's speed. Signed
// bytes and halves are sign-extended except pitch and bank, read unsigned.
struct TickDigest {
    uint32_t tick{};
    SectionDigest sections[section_count]{};
};

// Per-unit fields in the order they are folded and dumped. The weapon
// fields repeat per slot, w0 first.
enum class UnitField : uint8_t {
    type,
    owner,
    flags,
    state,
    health,
    build, // build_remaining float bits
    x,
    y,
    z,
    heading,
    pitch,
    bank,
    parent, // attach_parent as a unit slot, 0 none
    piece,
    movement,
    speed,
    order,
    order_kind,
    w0_target_a,
    w0_target_b,
    w0_reload,
    w0_flags,
    w0_stockpile,
    w1_target_a,
    w1_target_b,
    w1_reload,
    w1_flags,
    w1_stockpile,
    w2_target_a,
    w2_target_b,
    w2_reload,
    w2_flags,
    w2_stockpile,
    count
};
inline constexpr size_t unit_field_count = static_cast<size_t>(UnitField::count);

// Offset basis and prime of the 64-bit FNV-1a digests: the section digests
// fold each word's four little-endian bytes (digest_fold), the match-state
// digest each value's bytes as the host holds them.
inline constexpr uint64_t digest_basis = base::fnv1a::basis64;
inline constexpr uint64_t digest_prime = base::fnv1a::prime64;

/// Folds one word into a section digest: 64-bit FNV-1a over its four little-endian bytes.
///
/// @param state digest so far; digest_basis to start
/// @param value word to fold
/// @return the new digest
uint64_t digest_fold(uint64_t state, uint32_t value) noexcept;

/// Samples the tick record of the current tick.
///
/// @param world units, players and Game.tick
/// @param sides one entry per unit slot, or null when no slot has a movement object or
///        an order
/// @param core_random synced generator state
/// @return the five words of the tick record
TickRecord
sample_tick_record(const World& world, const UnitSide* sides, uint32_t core_random) noexcept;

/// Computes the section digests of the current tick.
///
/// Folds the occupied unit slots (type_index != 0) in slot order, the live projectile
/// records in pool order and all ten player slots, each section seeded with
/// digest_basis; the total folds the tick and every section's value and count, then,
/// when the match keeps rule state, its digest and table count the same way.
///
/// @param world units, projectiles, players and Game.tick
/// @param sides one entry per unit slot, or null
/// @param random generator states
/// @param rule_state the digest of the state a mod's rules keep outside the
///        canonical records and its number of tables; null when there is none
/// @return the digests
TickDigest tick_digest(
    const World& world,
    const UnitSide* sides,
    const RandomState& random,
    const SectionDigest* rule_state = nullptr
) noexcept;

/// Returns the name of a digest section.
///
/// @param section section
/// @return its lower-case name
const char* section_name(Section section) noexcept;
/// Returns the name of a folded unit field.
///
/// @param field field
/// @return its name as format_unit prints it
const char* unit_field_name(UnitField field) noexcept;
/// Returns the section a unit field is folded into.
///
/// @param field field
/// @return units, weapons or orders
Section unit_field_section(UnitField field) noexcept;
/// Returns a unit field as the word folded into its section.
///
/// @param world unit table, for the carrier slot
/// @param unit unit record
/// @param side the slot's values kept outside the canonical records
/// @param field field to read
/// @return the word; signed fields sign-extended
uint32_t unit_field_value(
    const World& world, const Unit& unit, const UnitSide& side, UnitField field
) noexcept;

/// Formats one text line of an occupied slot's fields.
///
/// The line is "tick=T slot=S name=value ..." with a newline.
///
/// @param world unit table
/// @param slot unit slot
/// @param sides one entry per unit slot, or null
/// @param tick tick printed
/// @param[out] out receives the line, truncated to `capacity`
/// @param capacity bytes of `out`
/// @return the full length, as snprintf returns it
size_t format_unit(
    const World& world,
    uint32_t slot,
    const UnitSide* sides,
    uint32_t tick,
    char* out,
    size_t capacity
) noexcept;

} // namespace oa::sim::trace
