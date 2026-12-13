// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The pool of whole pieces an explode throws. One hundred slots, and the
// same flag bits, in both games. The piece record supplies the stride and
// the position of every field the step reads. The caller supplies gravity,
// whether a landing bounces, and what a landing or a splash plays: the unit,
// the model and the effect records stay with the caller, inside the piece
// it fills or in the functions it passes.
#pragma once

#include <cstdint>
#include <type_traits>

namespace oa::sim::debris_pool {

/// Slots in the pool.
inline constexpr int32_t slot_count = 100;

/// The piece burns as it flies.
inline constexpr uint32_t fire = 0x01U;
/// The piece smokes as it flies.
inline constexpr uint32_t smoke = 0x02U;
/// The piece breaks into fragments instead of flying whole.
inline constexpr uint32_t shatter = 0x04U;
/// Gravity slows the piece while it flies.
inline constexpr uint32_t fall = 0x08U;
/// The piece plays a landing effect when it comes down, or a splash in water.
inline constexpr uint32_t explode_on_landing = 0x10U;
/// A shattered piece's fragments play an effect when they land.
inline constexpr uint32_t shatter_explodes = 0x20U;

/// A bounce that leaves the piece rising by no more than this, in 16.16,
/// ends the flight. Only a caller that bounces compares against it.
inline constexpr int32_t rest_speed = 0x1ffff;

/// Where a piece record keeps the fields a flying piece steps.
///
/// Each member may sit at any offset. `Vec` is the position and velocity
/// type: three `int32_t` members `x`, `y` and `z`, in 16.16, at whatever
/// offsets that type gives them. The stride from one piece to the next is
/// the piece type's size.
template <class Piece, class Vec>
struct PieceFields {
    /// Set while the slot holds a piece.
    bool Piece::* live{};
    /// Ticks left. The step that finds zero frees the slot.
    int32_t Piece::* lifetime{};
    /// fire, smoke, shatter, fall, explode_on_landing.
    uint32_t Piece::* flags{};
    /// Motion this tick, 16.16.
    Vec Piece::* velocity{};
    /// World position, 16.16.
    Vec Piece::* position{};
    /// Added to the spin words each tick, one rate per axis.
    int32_t (Piece::*spin_rate)[3]{};
    /// Rotation words, one per axis.
    int16_t (Piece::*spin)[3]{};
};

namespace detail {

/// Adds two 32-bit words, wrapping in two's complement.
inline int32_t wrap_add(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

/// Subtracts two 32-bit words, wrapping in two's complement.
inline int32_t wrap_sub(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

/// Adds a rate to a rotation word, keeping the low 16 bits.
inline int16_t add_angle(int16_t angle, int32_t rate) noexcept {
    return static_cast<int16_t>(static_cast<uint16_t>(angle) + static_cast<uint16_t>(rate));
}

/// A step hook that does nothing.
struct NoStep {
    /// Ignores the piece that just moved.
    template <class Piece>
    void operator()(const Piece&) const noexcept {}
};

/// Moves one piece by its velocity, turns it, and applies gravity when it falls.
template <class Piece, class Vec>
void move_piece(Piece& piece, const PieceFields<Piece, Vec>& fields, int32_t gravity) noexcept {
    static_assert(std::is_same_v<decltype(Vec::x), int32_t>);
    static_assert(std::is_same_v<decltype(Vec::y), int32_t>);
    static_assert(std::is_same_v<decltype(Vec::z), int32_t>);
    Vec& velocity = piece.*fields.velocity;
    Vec& position = piece.*fields.position;
    position.x = wrap_add(position.x, velocity.x);
    position.y = wrap_add(position.y, velocity.y);
    position.z = wrap_add(position.z, velocity.z);
    int16_t (&spin)[3] = piece.*fields.spin;
    int32_t (&rate)[3] = piece.*fields.spin_rate;
    spin[0] = add_angle(spin[0], rate[1]);
    spin[1] = add_angle(spin[1], rate[2]);
    spin[2] = add_angle(spin[2], rate[0]);
    if ((piece.*fields.flags & fall) != 0)
        velocity.y = wrap_sub(velocity.y, gravity);
}

} // namespace detail

/// Returns the first slot whose live flag is clear.
///
/// @param slots piece table, one record per slot
/// @param count slots in the table
/// @param live the piece's live flag
/// @return the slot index, or -1 when every slot is taken
template <class Piece>
[[nodiscard]] int32_t
find_free_slot(const Piece* slots, int32_t count, bool Piece::* live) noexcept {
    for (int32_t index = 0; index < count; ++index)
        if (!(slots[index].*live))
            return index;
    return -1;
}

/// Copies a piece into the first free slot.
///
/// A piece whose flags include `reject_mask` is refused, and so is a piece
/// when every slot is taken. The copy is the whole record, so whatever the
/// caller stored, a unit, a model or an emitter, is kept as it was filled in.
/// The slot's live flag is then set.
///
/// @param[in,out] slots piece table
/// @param count slots in the table
/// @param piece record to copy
/// @param fields where the record keeps the fields the pool reads
/// @param reject_mask flag bits that refuse the piece; zero refuses nothing
/// @return true when a slot took the piece
template <class Piece, class Vec>
bool claim_slot(
    Piece* slots,
    int32_t count,
    const Piece& piece,
    const PieceFields<Piece, Vec>& fields,
    uint32_t reject_mask
) noexcept {
    if ((piece.*fields.flags & reject_mask) != 0)
        return false;
    const int32_t index = find_free_slot(slots, count, fields.live);
    if (index < 0)
        return false;
    slots[index] = piece;
    slots[index].*fields.live = true;
    return true;
}

/// Flies one piece for a tick.
///
/// The lifetime counts down first, and a piece whose lifetime was already
/// zero is spent. Above the caller's sea line, a piece that the caller's
/// ground test still clears moves by its velocity, takes its spin, and loses
/// gravity from the vertical velocity when the fall bit is set. `on_moved`
/// then runs, so a caller can step an emitter it stored on the piece.
///
/// A piece that meets the ground bounces when `bounce` is set: the horizontal
/// velocity is halved, half the downward velocity is reflected upward, and
/// while that reflected velocity is above `rest_speed` the piece moves as
/// above, without `on_moved`. Otherwise, and when `bounce` is clear, the
/// piece is spent, and `on_land` runs when the explode-on-landing bit is set.
///
/// At or under the sea line the piece is spent. `on_water` runs when the
/// explode-on-landing bit is set; the caller decides whether that plays a
/// splash.
///
/// @param[in,out] piece the flying piece
/// @param fields where the record keeps the fields this step reads
/// @param gravity subtracted from the vertical velocity, 16.16, when the fall bit is set
/// @param bounce true to halve and reflect a landing; false to end the flight on contact
/// @param rest_speed a bounce rising no faster than this, 16.16, ends the flight
/// @param above_sea true when the piece is still above the sea line
/// @param clears_ground true when the ground is still below where the piece is heading
/// @param on_land plays the landing effect; receives the piece as the contact left it
/// @param on_water plays the splash; receives the piece
/// @param on_moved runs after a piece that was clear of the ground has moved
/// @return false once the piece is spent
template <
    class Piece,
    class Vec,
    class AboveSea,
    class ClearsGround,
    class OnLand,
    class OnWater,
    class OnMoved = detail::NoStep>
bool settle_piece(
    Piece& piece,
    const PieceFields<Piece, Vec>& fields,
    int32_t gravity,
    bool bounce,
    int32_t rest_speed,
    AboveSea above_sea,
    ClearsGround clears_ground,
    OnLand on_land,
    OnWater on_water,
    OnMoved on_moved = {}
) {
    int32_t& lifetime = piece.*fields.lifetime;
    if (lifetime-- == 0)
        return false;
    if (!above_sea(piece)) {
        if ((piece.*fields.flags & explode_on_landing) != 0)
            on_water(piece);
        return false;
    }
    if (clears_ground(piece)) {
        detail::move_piece(piece, fields, gravity);
        on_moved(piece);
        return true;
    }
    if (bounce) {
        Vec& velocity = piece.*fields.velocity;
        const int32_t vertical = velocity.y;
        velocity.x >>= 1;
        velocity.z >>= 1;
        velocity.y = -(vertical >> 1);
        if (velocity.y > rest_speed) {
            detail::move_piece(piece, fields, gravity);
            return true;
        }
    }
    if ((piece.*fields.flags & explode_on_landing) != 0)
        on_land(piece);
    return false;
}

/// Settles every live piece in slot order, and clears the live flag of each spent one.
///
/// @param[in,out] slots piece table
/// @param count slots in the table
/// @param fields where each record keeps its live flag; `settle` receives the piece
/// @param settle one piece for a tick; false means the piece is spent
template <class Piece, class Vec, class Settle>
void settle_slots(
    Piece* slots, int32_t count, const PieceFields<Piece, Vec>& fields, Settle settle
) {
    for (int32_t index = 0; index < count; ++index) {
        Piece& piece = slots[index];
        if (piece.*fields.live && !settle(piece))
            piece.*fields.live = false;
    }
}

/// Clears one live slot after the caller has dropped what the piece owned.
///
/// A slot that is already clear is left as it is, and `on_release` is not called.
///
/// @param[in,out] piece the slot
/// @param live the piece's live flag
/// @param on_release drops an emitter or any other owned part; runs while the slot is still live
template <class Piece, class OnRelease>
void release_slot(Piece& piece, bool Piece::* live, OnRelease on_release) {
    if (!(piece.*live))
        return;
    on_release(piece);
    piece.*live = false;
}

/// Releases every live slot, in order.
///
/// @param[in,out] slots piece table
/// @param count slots in the table
/// @param live the piece's live flag
/// @param on_release passed to release_slot for each live piece
template <class Piece, class OnRelease>
void release_all(Piece* slots, int32_t count, bool Piece::* live, OnRelease on_release) {
    for (int32_t index = 0; index < count; ++index)
        if (slots[index].*live)
            release_slot(slots[index], live, on_release);
}

} // namespace oa::sim::debris_pool
