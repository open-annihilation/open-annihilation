// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/range_rings.hpp"

#include <cstring>

namespace oa::ui::range_rings {
namespace {

struct Pass {
    const uint8_t* unit{};
    uint32_t unit_size{};
    const uint8_t* definition{};
    uint32_t definition_size{};
    uint32_t weapon_size{};
    const Layout* layout{};
    ResolveWeapon resolve{};
    void* resolve_user{};
    Center center{};
    uint32_t tick{};
    bool dashed_weapons{};
    const uint8_t* palette{};
    uint32_t palette_count{};
    EmitCircle emit{};
    void* emit_user{};
};

struct WeaponBytes {
    const uint8_t* data{};
    uint32_t size{};
};

uint32_t width_bytes(Width width) {
    switch (width) {
    case Width::byte:
        return 1;
    case Width::signed_16:
    case Width::unsigned_16:
        return 2;
    case Width::signed_32:
    case Width::unsigned_32:
        return 4;
    }
    return 0;
}

uint32_t read_field(const uint8_t* base, uint32_t size, Field field) {
    const uint32_t width = width_bytes(field.width);
    if (base == nullptr || width == 0)
        return 0;
    if (static_cast<uint64_t>(field.offset) + width > size)
        return 0;
    uint32_t bits = 0;
    std::memcpy(&bits, base + field.offset, width);
    return bits;
}

uint32_t radius_of(uint32_t bits, Width width) {
    switch (width) {
    case Width::byte:
        return bits & 0xffu;
    case Width::signed_16:
        return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(bits & 0xffffu)));
    case Width::unsigned_16:
        return bits & 0xffffu;
    case Width::signed_32:
    case Width::unsigned_32:
        return bits;
    }
    return 0;
}

uint32_t palette_at(const uint8_t* palette, uint32_t count, uint32_t slot) {
    if (palette == nullptr || slot >= count)
        return 0;
    return palette[slot];
}

void emit_circle(
    const Pass& pass,
    uint32_t radius,
    uint32_t color,
    bool direct,
    const char* label,
    int32_t place,
    bool dashed
) {
    Circle circle;
    circle.x = pass.center.x;
    circle.y = pass.center.y;
    circle.z = pass.center.z;
    circle.radius = radius;
    circle.color = color;
    circle.direct = direct;
    circle.label = label;
    circle.label_place = place;
    circle.dashed = dashed;
    pass.emit(pass.emit_user, circle);
}

const uint8_t* slot_at(const Pass& pass, uint32_t index) {
    const Layout& layout = *pass.layout;
    if (pass.unit == nullptr || index >= layout.slot_count)
        return nullptr;
    const uint64_t start = static_cast<uint64_t>(layout.slot_origin) +
                           static_cast<uint64_t>(index) * layout.slot_stride;
    const uint32_t flags_end = static_cast<uint32_t>(layout.slot_flags) + 1u;
    const uint32_t reference_bytes =
        layout.native_pointer ? static_cast<uint32_t>(sizeof(void*)) : 4u;
    const uint32_t reference_end = static_cast<uint32_t>(layout.slot_reference) + reference_bytes;
    const uint32_t span = flags_end > reference_end ? flags_end : reference_end;
    if (start + span > pass.unit_size)
        return nullptr;
    return pass.unit + static_cast<size_t>(start);
}

bool slot_enabled(const Pass& pass, uint32_t index) {
    const uint8_t* slot = slot_at(pass, index);
    if (slot == nullptr)
        return false;
    uint8_t flags = 0;
    std::memcpy(&flags, slot + pass.layout->slot_flags, 1);
    return (flags & static_cast<uint8_t>(pass.layout->enabled_mask)) != 0;
}

WeaponBytes weapon_at(const Pass& pass, uint32_t index) {
    const uint8_t* slot = slot_at(pass, index);
    if (slot == nullptr)
        return {};
    const Layout& layout = *pass.layout;
    if (layout.native_pointer) {
        const void* pointer = nullptr;
        std::memcpy(&pointer, slot + layout.slot_reference, sizeof(pointer));
        if (pointer == nullptr)
            return {};
        return {static_cast<const uint8_t*>(pointer), pass.weapon_size};
    }
    uint32_t reference = 0;
    std::memcpy(&reference, slot + layout.slot_reference, sizeof(reference));
    if (reference == 0 || pass.resolve == nullptr)
        return {};
    uint32_t size = 0;
    const uint8_t* data = pass.resolve(pass.resolve_user, reference, &size);
    if (data == nullptr)
        return {};
    return {data, size};
}

WeaponBytes explosion_of(const Pass& pass) {
    const Layout& layout = *pass.layout;
    if (layout.explode_native) {
        if (pass.definition == nullptr)
            return {};
        if (static_cast<uint64_t>(layout.explode_as.offset) + sizeof(void*) > pass.definition_size)
            return {};
        const void* pointer = nullptr;
        std::memcpy(&pointer, pass.definition + layout.explode_as.offset, sizeof(pointer));
        if (pointer == nullptr)
            return {};
        return {static_cast<const uint8_t*>(pointer), pass.weapon_size};
    }
    const uint32_t reference = read_field(pass.definition, pass.definition_size, layout.explode_as);
    if (reference == 0 || pass.resolve == nullptr)
        return {};
    uint32_t size = 0;
    const uint8_t* data = pass.resolve(pass.resolve_user, reference, &size);
    if (data == nullptr)
        return {};
    return {data, size};
}

const char* weapon_label(uint32_t index) {
    switch (index) {
    case 0:
        return "weapon1 range";
    case 1:
        return "weapon2 range";
    case 2:
        return "weapon3 range";
    default:
        return nullptr;
    }
}

uint32_t pulsing(uint32_t tick, uint32_t half, uint32_t period, uint32_t minimum) {
    if (period == 0)
        return 0;
    uint32_t pulse = ((tick % period) * half * 2u) / period;
    if (pulse < minimum)
        pulse = minimum;
    if (half <= pulse)
        pulse = half;
    return pulse;
}

void draw_distance(const Pass& pass, Field field, const char* label, bool advance, int32_t& place) {
    const uint32_t bits = read_field(pass.definition, pass.definition_size, field);
    if (bits == 0)
        return;
    const uint32_t color = palette_at(pass.palette, pass.palette_count, pass.layout->palette_debug);
    emit_circle(pass, radius_of(bits, field.width), color, false, label, place, false);
    if (advance)
        ++place;
}

void draw_weapons(const Pass& pass) {
    const Layout& layout = *pass.layout;
    const bool even = (pass.tick & 1u) == 0;
    const uint32_t slot_index = even ? layout.palette_range : layout.palette_blink;
    const uint32_t color = palette_at(pass.palette, pass.palette_count, slot_index);
    for (uint32_t index = 0; index < layout.slot_count; ++index) {
        const uint32_t gate = layout.third_uses_first_enable && index == 2 ? 0u : index;
        if (!slot_enabled(pass, gate))
            continue;
        const WeaponBytes weapon = weapon_at(pass, index);
        if (weapon.data == nullptr)
            continue;
        const uint32_t bits = read_field(weapon.data, weapon.size, layout.weapon_range);
        if (bits == 0)
            continue;
        emit_circle(
            pass,
            radius_of(bits, layout.weapon_range.width),
            color,
            false,
            weapon_label(index),
            static_cast<int32_t>(index),
            pass.dashed_weapons
        );
    }
}

/// In-play cloak and the pulsing kamikaze blast, when the range display is off.
void draw_in_play(const Pass& pass) {
    const Layout& layout = *pass.layout;
    const uint32_t cloak = read_field(pass.unit, pass.unit_size, layout.state_flags);
    const uint32_t cloak_distance =
        read_field(pass.definition, pass.definition_size, layout.min_cloak);
    if (cloak_distance != 0 && (cloak & layout.cloaked_mask) != 0) {
        const uint32_t color = palette_at(pass.palette, pass.palette_count, layout.palette_cloak);
        emit_circle(
            pass, radius_of(cloak_distance, layout.min_cloak.width), color, false, nullptr, 0, false
        );
    }
    const uint32_t flags =
        read_field(pass.definition, pass.definition_size, layout.definition_flags);
    if ((flags & layout.kamikaze_mask) == 0)
        return;
    const WeaponBytes blast = explosion_of(pass);
    if (blast.data == nullptr)
        return;
    const uint32_t area = read_field(blast.data, blast.size, layout.weapon_area);
    const uint32_t half = radius_of(area, layout.weapon_area.width) >> 1;
    const uint32_t pulse = pulsing(pass.tick, half, layout.pulse_period, layout.pulse_minimum);
    const uint32_t color = palette_at(pass.palette, pass.palette_count, layout.palette_range);
    emit_circle(pass, pulse, color, false, nullptr, 0, false);
    const uint32_t movement = read_field(pass.unit, pass.unit_size, layout.movement);
    const Field reach_field = movement == 0 ? layout.sight : layout.kamikaze;
    const uint32_t reach = read_field(pass.definition, pass.definition_size, reach_field);
    emit_circle(pass, radius_of(reach, reach_field.width), color, false, nullptr, 0, false);
}

/// Labelled distances and weapon ranges of the range display.
void draw_display(const Pass& pass) {
    const Layout& layout = *pass.layout;
    int32_t place = 0;
    draw_distance(pass, layout.min_cloak, "mincloak", true, place);
    draw_distance(pass, layout.sight, "sight", true, place);
    draw_distance(pass, layout.radar, "radar", true, place);
    draw_distance(pass, layout.sonar, "sonar", true, place);
    draw_distance(pass, layout.radar_jam, "radarjam", true, place);
    draw_distance(pass, layout.sonar_jam, "sonarjam", true, place);
    draw_distance(pass, layout.build, "build distance", true, place);
    draw_distance(pass, layout.maneuver, "maneuver", true, place);
    // The kamikaze distance keeps this place. Weapon labels use the weapon index.
    draw_distance(pass, layout.kamikaze, "kamikazedistance", false, place);
    draw_weapons(pass);
}

void draw_own(const Pass& pass, bool show_ranges) {
    if (!show_ranges) {
        draw_in_play(pass);
        return;
    }
    draw_display(pass);
}

uint32_t ring_color(const Pass& pass, const Ring& ring, bool& direct) {
    const bool even = (pass.tick & 1u) == 0;
    switch (ring.color_kind) {
    case ColorKind::direct:
        direct = true;
        return ring.color;
    case ColorKind::direct_by_tick:
        direct = true;
        return even ? ring.color : ring.alternate;
    case ColorKind::palette:
        direct = false;
        return palette_at(pass.palette, pass.palette_count, ring.color);
    case ColorKind::palette_by_tick:
        direct = false;
        return palette_at(pass.palette, pass.palette_count, even ? ring.color : ring.alternate);
    }
    direct = false;
    return 0;
}

void draw_listed(const Pass& pass, const Ring* rings, uint32_t ring_count) {
    const Layout& layout = *pass.layout;
    int32_t place = 0;
    for (uint32_t index = 0; index < ring_count; ++index) {
        const Ring& ring = rings[index];
        uint32_t bits = 0;
        Width width = ring.distance.width;
        if (ring.from_weapon) {
            if (ring.weapon_slot >= layout.slot_count)
                continue;
            if (ring.require_enabled) {
                const uint32_t gate = ring.enable_slot >= 0
                                          ? static_cast<uint32_t>(ring.enable_slot)
                                          : ring.weapon_slot;
                if (!slot_enabled(pass, gate))
                    continue;
            }
            const WeaponBytes weapon = weapon_at(pass, ring.weapon_slot);
            if (weapon.data == nullptr)
                continue;
            bits = read_field(weapon.data, weapon.size, layout.weapon_range);
            width = layout.weapon_range.width;
        } else {
            bits = read_field(pass.definition, pass.definition_size, ring.distance);
        }
        if (bits == 0)
            continue;
        bool direct = false;
        const uint32_t color = ring_color(pass, ring, direct);
        const int32_t where = ring.label_index >= 0 ? ring.label_index : place;
        emit_circle(pass, radius_of(bits, width), color, direct, ring.label, where, ring.dashed);
        if (ring.counted)
            ++place;
    }
}

} // namespace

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
    bool show_ranges,
    bool dashed_weapons,
    const uint8_t* palette,
    uint32_t palette_count,
    EmitCircle emit,
    void* emit_user
) {
    if (unit == nullptr || definition == nullptr || emit == nullptr)
        return;
    const Pass pass{
        unit,
        unit_size,
        definition,
        definition_size,
        weapon_size,
        &layout,
        resolve,
        resolve_user,
        center,
        tick,
        dashed_weapons,
        palette,
        palette_count,
        emit,
        emit_user,
    };
    if (rings == nullptr || ring_count == 0)
        draw_own(pass, show_ranges);
    else
        draw_listed(pass, rings, ring_count);
}

} // namespace oa::ui::range_rings
