// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Circles drawn around a unit to show its ranges. The records and the ring
// list are the caller's: a layout gives the weapon-slot stride and the fields
// the in-play circles read, and the caller resolves a weapon reference. An
// empty ring list draws nothing.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>
#include <utility>

namespace oa::ui::range_rings {

/// How a stored field is widened to a radius.
enum class Width : uint8_t {
    byte,
    signed_16,
    unsigned_16,
    signed_32,
    unsigned_32,
};

/// Where a distance or a flag sits in a record, and how wide it is.
struct Field {
    uint16_t offset{};
    Width width{Width::signed_16};
};

/// How a ring's colour is chosen.
enum class ColorKind : uint8_t {
    /// `color` is the 32-bit colour drawn.
    direct,
    /// Even tick draws `color`, odd tick draws `alternate`, both 32-bit colours.
    direct_by_tick,
    /// `color` is a palette slot; the drawn colour is that byte.
    palette,
    /// Even tick uses the `color` slot, odd tick the `alternate` slot.
    palette_by_tick,
};

/// One circle a caller asked to draw. The label pointer is the caller's, and
/// it is only used while `draw` is running.
struct Circle {
    int32_t x{};
    int32_t y{};
    int32_t z{};
    uint32_t radius{};
    uint32_t color{};
    bool direct{};
    const char* label{};
    int32_t label_place{};
    bool dashed{};
};

/// The circle's centre, 16.16 fixed-point per axis. The records are not read
/// for it: each game shows a unit in its own place.
struct Center {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// One ring a caller asked for. A distance of zero is not drawn and does not
/// take a counted label place.
struct Ring {
    const char* label{};
    /// Distance on the definition. Ignored when `from_weapon` is set.
    Field distance{};
    bool from_weapon{};
    uint8_t weapon_slot{};
    /// When set, the weapon's enable flag must be on. When clear, a weapon
    /// that is present and has a non-zero range is enough.
    bool require_enabled{};
    /// Slot whose enable flag is tested. Negative means `weapon_slot`.
    int8_t enable_slot{-1};
    ColorKind color_kind{ColorKind::direct};
    uint32_t color{};
    uint32_t alternate{};
    /// When set, a drawn ring advances the counted label place.
    bool counted{true};
    /// Label place to use. Negative means the counted place.
    int8_t label_index{-1};
    bool dashed{};
};

/// Weapon-slot stride, and the fields and palette slots `draw_in_play` reads.
/// A ring carries its own distance. A weapon ring reads `weapon_range`.
struct Layout {
    uint16_t slot_origin{};
    uint16_t slot_stride{};
    uint8_t slot_count{};
    /// Offset of the weapon reference within a slot. A native pointer is
    /// `sizeof(void*)` bytes; otherwise the reference is 4 bytes, and zero
    /// means there is no weapon.
    uint16_t slot_reference{};
    bool native_pointer{};
    /// Offset of the enable flag byte within a slot.
    uint16_t slot_flags{};
    uint32_t enabled_mask{};
    Field weapon_range{};
    Field weapon_area{};
    Field min_cloak{};
    Field sight{};
    Field kamikaze{};
    Field definition_flags{};
    uint32_t kamikaze_mask{};
    Field explode_as{};
    bool explode_native{};
    Field state_flags{};
    uint32_t cloaked_mask{};
    Field movement{};
    /// Palette slot of the pulsing blast and its reach circle.
    uint8_t palette_range{};
    /// Palette slot of the cloak circle.
    uint8_t palette_cloak{};
    /// When set, the in-play circles are drawn in the two 32-bit colours
    /// below instead of the palette slots above.
    bool direct_in_play{};
    /// 32-bit colour of the pulsing blast and its reach circle.
    uint32_t direct_range{};
    /// 32-bit colour of the cloak circle.
    uint32_t direct_cloak{};
    /// Blast circle pulse, in ticks, and the smallest radius it holds before
    /// the half-area cap. `draw_in_play` uses these; a ring list does not.
    uint32_t pulse_period{60};
    uint32_t pulse_minimum{8};
};

/// Resolves a 4-byte weapon reference to the weapon's bytes.
///
/// @param user the value passed to `draw_at`
/// @param reference the stored reference; zero is never passed
/// @param byte_count receives the weapon record's size, or zero when there
///        is no weapon
/// @return the weapon's bytes, or null when the reference names nothing
using ResolveWeapon = const uint8_t* (*)(void* user, uint32_t reference, uint32_t* byte_count);

/// Receives one circle.
///
/// @param user the value passed to `draw_at`
/// @param circle the circle to draw
using EmitCircle = void (*)(void* user, const Circle& circle);

/// Chooses the range circles for a ring list and reports each one.
///
/// The unit and the definition are raw records. Fields that do not fit in
/// the record that holds them read as zero, so no circle is drawn for them.
/// A weapon reference of zero, a null native pointer and a null resolved
/// weapon are all "no weapon". A radius keeps the widened bit pattern, so a
/// negative distance stays negative as an unsigned radius.
///
/// A null list or a count of zero draws nothing. Each ring carries its own
/// dash, colour and label place. A distance of zero is skipped and does not
/// take a counted label place. A weapon ring is drawn when that slot's weapon
/// is present and its range is non-zero. When `require_enabled` is set, the
/// enable flag of `enable_slot` must be on, or of `weapon_slot` when
/// `enable_slot` is negative.
///
/// @param unit the unit record; nothing is drawn when null
/// @param unit_size size of `unit` in bytes
/// @param definition the unit's definition; nothing is drawn when null
/// @param definition_size size of `definition` in bytes
/// @param weapon_size size of a weapon reached by a native pointer
/// @param layout weapon-slot stride and the fields a weapon ring reads
/// @param rings rings to draw; null draws nothing
/// @param ring_count number of rings; zero draws nothing
/// @param resolve turns a 4-byte weapon reference into weapon bytes
/// @param resolve_user passed to `resolve`
/// @param center circle centre, 16.16 fixed-point per axis
/// @param tick the match tick; its low bit picks a blinking colour
/// @param palette palette bytes a palette colour indexes
/// @param palette_count number of bytes in `palette`
/// @param emit called once per circle, before `draw_at` returns
/// @param emit_user passed to `emit`
void draw_at(
    const uint8_t* unit,
    uint32_t unit_size,
    const uint8_t* definition,
    uint32_t definition_size,
    uint32_t weapon_size,
    const Layout& layout,
    const Ring* rings,
    uint32_t ring_count,
    ResolveWeapon resolve,
    void* resolve_user,
    Center center,
    uint32_t tick,
    const uint8_t* palette,
    uint32_t palette_count,
    EmitCircle emit,
    void* emit_user
);

/// Draws the cloak circle and the pulsing blast.
///
/// The cloak circle is drawn when the cloak distance is non-zero and the
/// cloaked flag is on. When the definition's kamikaze flag is on and the
/// explosion weapon resolves, a blast circle pulses up to half that weapon's
/// area and a reach circle follows it: sight when the unit has no movement,
/// otherwise the kamikaze distance. Neither circle is labelled or dashed.
/// This is separate from `draw_at`: an empty ring list does not draw it.
///
/// @param unit the unit record; nothing is drawn when null
/// @param unit_size size of `unit` in bytes
/// @param definition the unit's definition; nothing is drawn when null
/// @param definition_size size of `definition` in bytes
/// @param weapon_size size of a weapon reached by a native pointer
/// @param layout fields and palette slots these circles read
/// @param resolve turns a 4-byte weapon reference into weapon bytes
/// @param resolve_user passed to `resolve`
/// @param center circle centre, 16.16 fixed-point per axis
/// @param tick the match tick; it advances the blast pulse
/// @param palette palette bytes a palette colour indexes
/// @param palette_count number of bytes in `palette`
/// @param emit called once per circle, before this returns
/// @param emit_user passed to `emit`
void draw_in_play_at(
    const uint8_t* unit,
    uint32_t unit_size,
    const uint8_t* definition,
    uint32_t definition_size,
    uint32_t weapon_size,
    const Layout& layout,
    ResolveWeapon resolve,
    void* resolve_user,
    Center center,
    uint32_t tick,
    const uint8_t* palette,
    uint32_t palette_count,
    EmitCircle emit,
    void* emit_user
);

/// Chooses the range circles for one unit and definition type.
///
/// The two records may be any size, and every field may sit at any offset:
/// `layout` carries the weapon-slot stride and the range a weapon ring reads.
/// `resolve` takes a 4-byte reference and returns a pointer to the weapon
/// record, or null. `emit` is called with each circle before this returns.
/// See `draw_at` for which circles are drawn. An empty `rings` draws nothing.
///
/// @param unit the unit; nothing is drawn when null
/// @param definition the unit's definition; nothing is drawn when null
/// @param layout weapon-slot stride and the fields a weapon ring reads
/// @param rings rings to draw; empty draws nothing
/// @param resolve turns a 4-byte weapon reference into a weapon, or null
/// @param center circle centre, 16.16 fixed-point per axis
/// @param tick the match tick; its low bit picks a blinking colour
/// @param palette palette bytes indexed by a palette colour
/// @param palette_count number of bytes in `palette`
/// @param emit called once per circle
template <class Unit, class Definition, class Resolve, class Emit>
void draw(
    const Unit* unit,
    const Definition* definition,
    const Layout& layout,
    std::span<const Ring> rings,
    Resolve&& resolve,
    Center center,
    uint32_t tick,
    const uint8_t* palette,
    uint32_t palette_count,
    Emit&& emit
) {
    using ResolveFn = std::remove_reference_t<Resolve>;
    using EmitFn = std::remove_reference_t<Emit>;
    using Weapon = std::remove_cv_t<
        std::remove_pointer_t<decltype(std::declval<ResolveFn&>()(std::declval<uint32_t>()))>>;

    struct ResolveBridge {
        ResolveFn* function{};

        /// Resolves one weapon reference through the caller's function.
        ///
        /// @param user the bridge
        /// @param reference the stored reference
        /// @param byte_count receives the weapon's size
        /// @return the weapon's bytes, or null
        static const uint8_t* call(void* user, uint32_t reference, uint32_t* byte_count) {
            auto* self = static_cast<ResolveBridge*>(user);
            const Weapon* weapon = (*self->function)(reference);
            if (weapon == nullptr) {
                if (byte_count != nullptr)
                    *byte_count = 0;
                return nullptr;
            }
            if (byte_count != nullptr)
                *byte_count = static_cast<uint32_t>(sizeof(Weapon));
            return reinterpret_cast<const uint8_t*>(weapon);
        }
    };

    struct EmitBridge {
        EmitFn* function{};

        /// Forwards one circle to the caller's function.
        ///
        /// @param user the bridge
        /// @param circle the circle to draw
        static void call(void* user, const Circle& circle) {
            (*static_cast<EmitBridge*>(user)->function)(circle);
        }
    };

    if (unit == nullptr || definition == nullptr)
        return;
    ResolveBridge resolved{&resolve};
    EmitBridge emitted{&emit};
    draw_at(
        reinterpret_cast<const uint8_t*>(unit),
        static_cast<uint32_t>(sizeof(Unit)),
        reinterpret_cast<const uint8_t*>(definition),
        static_cast<uint32_t>(sizeof(Definition)),
        static_cast<uint32_t>(sizeof(Weapon)),
        layout,
        rings.data(),
        static_cast<uint32_t>(rings.size()),
        &ResolveBridge::call,
        &resolved,
        center,
        tick,
        palette,
        palette_count,
        &EmitBridge::call,
        &emitted
    );
}

/// Draws the cloak circle and the pulsing blast for these record types.
///
/// See `draw_in_play_at`. An empty ring list passed to `draw` does not draw
/// these circles; the caller asks for them here.
///
/// @param unit the unit; nothing is drawn when null
/// @param definition the unit's definition; nothing is drawn when null
/// @param layout fields and palette slots these circles read
/// @param resolve turns a 4-byte weapon reference into a weapon, or null
/// @param center circle centre, 16.16 fixed-point per axis
/// @param tick the match tick; it advances the blast pulse
/// @param palette palette bytes indexed by a palette colour
/// @param palette_count number of bytes in `palette`
/// @param emit called once per circle
template <class Unit, class Definition, class Resolve, class Emit>
void draw_in_play(
    const Unit* unit,
    const Definition* definition,
    const Layout& layout,
    Resolve&& resolve,
    Center center,
    uint32_t tick,
    const uint8_t* palette,
    uint32_t palette_count,
    Emit&& emit
) {
    using ResolveFn = std::remove_reference_t<Resolve>;
    using EmitFn = std::remove_reference_t<Emit>;
    using Weapon = std::remove_cv_t<
        std::remove_pointer_t<decltype(std::declval<ResolveFn&>()(std::declval<uint32_t>()))>>;

    struct ResolveBridge {
        ResolveFn* function{};

        /// Resolves one weapon reference through the caller's function.
        ///
        /// @param user the bridge
        /// @param reference the stored reference
        /// @param byte_count receives the weapon's size
        /// @return the weapon's bytes, or null
        static const uint8_t* call(void* user, uint32_t reference, uint32_t* byte_count) {
            auto* self = static_cast<ResolveBridge*>(user);
            const Weapon* weapon = (*self->function)(reference);
            if (weapon == nullptr) {
                if (byte_count != nullptr)
                    *byte_count = 0;
                return nullptr;
            }
            if (byte_count != nullptr)
                *byte_count = static_cast<uint32_t>(sizeof(Weapon));
            return reinterpret_cast<const uint8_t*>(weapon);
        }
    };

    struct EmitBridge {
        EmitFn* function{};

        /// Forwards one circle to the caller's function.
        ///
        /// @param user the bridge
        /// @param circle the circle to draw
        static void call(void* user, const Circle& circle) {
            (*static_cast<EmitBridge*>(user)->function)(circle);
        }
    };

    if (unit == nullptr || definition == nullptr)
        return;
    ResolveBridge resolved{&resolve};
    EmitBridge emitted{&emit};
    draw_in_play_at(
        reinterpret_cast<const uint8_t*>(unit),
        static_cast<uint32_t>(sizeof(Unit)),
        reinterpret_cast<const uint8_t*>(definition),
        static_cast<uint32_t>(sizeof(Definition)),
        static_cast<uint32_t>(sizeof(Weapon)),
        layout,
        &ResolveBridge::call,
        &resolved,
        center,
        tick,
        palette,
        palette_count,
        &EmitBridge::call,
        &emitted
    );
}

} // namespace oa::ui::range_rings
