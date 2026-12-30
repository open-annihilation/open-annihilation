// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Range circles over two made-up record shapes. The shapes differ in size,
// weapon-slot stride and every field offset, and neither is included from
// another module's records.
#include "oa/ui/range_rings.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <source_location>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

namespace rr = oa::ui::range_rings;

void check(
    bool passed,
    const std::string& message,
    std::source_location location = std::source_location::current()
) {
    if (!passed)
        throw std::runtime_error(
            std::string{location.file_name()} + ":" + std::to_string(location.line()) + ": " +
            message
        );
}

struct Seen {
    uint32_t radius{};
    uint32_t color{};
    bool direct{};
    const char* label{};
    int32_t place{};
    bool dashed{};
};

struct Recorded {
    std::vector<rr::Circle> circles{};

    void operator()(const rr::Circle& circle) { circles.push_back(circle); }

    void clear() { circles.clear(); }
};

uint8_t palette[8]{};

void fill_palette() {
    for (uint8_t index = 0; index < 8; ++index)
        palette[index] = static_cast<uint8_t>(0x30 + index);
}

rr::Field at(size_t offset, rr::Width width) {
    return {static_cast<uint16_t>(offset), width};
}

std::string label_of(const char* label) {
    return label == nullptr ? std::string{"-"} : std::string{label};
}

std::string circle_text(const rr::Circle& circle) {
    return "r" + std::to_string(circle.radius) + " c" + std::to_string(circle.color) +
           (circle.direct ? " direct " : " slot ") + label_of(circle.label) + " @" +
           std::to_string(circle.label_place) + (circle.dashed ? " dashed" : " solid");
}

void expect(
    const std::vector<rr::Circle>& got, const std::vector<Seen>& expected, rr::Center center
) {
    check(got.size() == expected.size(), "circle count " + std::to_string(got.size()));
    const std::size_t count = got.size() < expected.size() ? got.size() : expected.size();
    for (std::size_t index = 0; index < count; ++index) {
        const rr::Circle& circle = got[index];
        const Seen& want = expected[index];
        const bool same = circle.x == center.x && circle.y == center.y && circle.z == center.z &&
                          circle.radius == want.radius && circle.color == want.color &&
                          circle.direct == want.direct && circle.label_place == want.place &&
                          circle.dashed == want.dashed &&
                          ((circle.label == nullptr && want.label == nullptr) ||
                           (circle.label != nullptr && want.label != nullptr &&
                            std::strcmp(circle.label, want.label) == 0));
        check(same, "circle " + std::to_string(index) + " " + circle_text(circle));
    }
}

rr::Layout common_layout() {
    rr::Layout layout;
    layout.slot_count = 3;
    layout.enabled_mask = 0x80;
    layout.kamikaze_mask = 0x40;
    layout.cloaked_mask = 0x01;
    layout.palette_range = 3;
    layout.palette_cloak = 7;
    layout.pulse_period = 10;
    layout.pulse_minimum = 3;
    return layout;
}

#pragma pack(push, 1)

struct NarrowWeapon {
    int32_t range{};
    uint16_t area{};
    uint8_t pad{};
};

struct NarrowSlot {
    uint32_t reference{};
    uint8_t flags{};
    uint8_t pad[3]{};
};

struct NarrowUnit {
    uint32_t movement{};
    uint8_t state{};
    uint8_t pad[3]{};
    NarrowSlot slots[3]{};
};

struct NarrowDef {
    int16_t sight{};
    int16_t radar{};
    int16_t sonar{};
    int16_t min_cloak{};
    int16_t radar_jam{};
    int16_t sonar_jam{};
    uint16_t build{};
    uint16_t maneuver{};
    uint16_t kamikaze{};
    uint32_t flags{};
    uint32_t explode{};
};

#pragma pack(pop)

struct WideWeapon {
    uint8_t before_range[6]{};
    int32_t range{};
    uint8_t before_area[3]{};
    uint16_t area{};
};

struct WideSlot {
    uint8_t flags{};
    uint8_t gap[7]{};
    const WideWeapon* weapon{};
};

struct WideUnit {
    uint8_t state{};
    uint8_t gap[7]{};
    uint32_t movement{};
    uint8_t before_slots[4]{};
    WideSlot slots[3]{};
};

struct WideDef {
    int16_t min_cloak{};
    uint8_t gap[7]{};
    int16_t sight{};
    int16_t radar{};
    int16_t sonar{};
    int16_t radar_jam{};
    int16_t sonar_jam{};
    uint16_t build{};
    uint16_t maneuver{};
    uint16_t kamikaze{};
    uint32_t flags{};
    int32_t armor{};
    const WideWeapon* explode{};
};

static_assert(sizeof(NarrowUnit) != sizeof(WideUnit));
static_assert(sizeof(NarrowSlot) != sizeof(WideSlot));
static_assert(offsetof(NarrowUnit, slots) != offsetof(WideUnit, slots));
static_assert(offsetof(NarrowSlot, reference) != offsetof(WideSlot, weapon));
static_assert(offsetof(NarrowSlot, flags) != offsetof(WideSlot, flags));
static_assert(offsetof(NarrowDef, sight) != offsetof(WideDef, sight));
static_assert(offsetof(NarrowDef, min_cloak) != offsetof(WideDef, min_cloak));
static_assert(offsetof(NarrowWeapon, range) != offsetof(WideWeapon, range));
static_assert(offsetof(NarrowWeapon, area) != offsetof(WideWeapon, area));

rr::Layout narrow_layout() {
    rr::Layout layout = common_layout();
    layout.slot_origin = static_cast<uint16_t>(offsetof(NarrowUnit, slots));
    layout.slot_stride = static_cast<uint16_t>(sizeof(NarrowSlot));
    layout.slot_reference = static_cast<uint16_t>(offsetof(NarrowSlot, reference));
    layout.slot_flags = static_cast<uint16_t>(offsetof(NarrowSlot, flags));
    layout.weapon_range = at(offsetof(NarrowWeapon, range), rr::Width::signed_32);
    layout.weapon_area = at(offsetof(NarrowWeapon, area), rr::Width::unsigned_16);
    layout.min_cloak = at(offsetof(NarrowDef, min_cloak), rr::Width::signed_16);
    layout.sight = at(offsetof(NarrowDef, sight), rr::Width::signed_16);
    layout.kamikaze = at(offsetof(NarrowDef, kamikaze), rr::Width::unsigned_16);
    layout.definition_flags = at(offsetof(NarrowDef, flags), rr::Width::unsigned_32);
    layout.explode_as = at(offsetof(NarrowDef, explode), rr::Width::unsigned_32);
    layout.state_flags = at(offsetof(NarrowUnit, state), rr::Width::byte);
    layout.movement = at(offsetof(NarrowUnit, movement), rr::Width::unsigned_32);
    return layout;
}

rr::Layout wide_layout() {
    rr::Layout layout = common_layout();
    layout.native_pointer = true;
    layout.explode_native = true;
    layout.slot_origin = static_cast<uint16_t>(offsetof(WideUnit, slots));
    layout.slot_stride = static_cast<uint16_t>(sizeof(WideSlot));
    layout.slot_reference = static_cast<uint16_t>(offsetof(WideSlot, weapon));
    layout.slot_flags = static_cast<uint16_t>(offsetof(WideSlot, flags));
    layout.weapon_range = at(offsetof(WideWeapon, range), rr::Width::signed_32);
    layout.weapon_area = at(offsetof(WideWeapon, area), rr::Width::unsigned_16);
    layout.min_cloak = at(offsetof(WideDef, min_cloak), rr::Width::signed_16);
    layout.sight = at(offsetof(WideDef, sight), rr::Width::signed_16);
    layout.kamikaze = at(offsetof(WideDef, kamikaze), rr::Width::unsigned_16);
    layout.definition_flags = at(offsetof(WideDef, flags), rr::Width::unsigned_32);
    layout.explode_as = at(offsetof(WideDef, explode), rr::Width::unsigned_32);
    layout.state_flags = at(offsetof(WideUnit, state), rr::Width::byte);
    layout.movement = at(offsetof(WideUnit, movement), rr::Width::unsigned_32);
    return layout;
}

constexpr rr::Center kNarrowCenter{11, 22, 33};
constexpr rr::Center kWideCenter{44, 55, 66};
constexpr uint32_t kDebug = 0x32;
constexpr uint32_t kRange = 0x33;
constexpr uint32_t kBlink = 0x35;
constexpr uint32_t kCloak = 0x37;

struct Shelf {
    const NarrowWeapon* by_reference[16]{};
};

const NarrowWeapon* resolve_narrow(Shelf& shelf, uint32_t reference) {
    if (reference >= 16)
        return nullptr;
    return shelf.by_reference[reference];
}

void play_narrow(
    const NarrowUnit& unit,
    const NarrowDef& def,
    const rr::Layout& layout,
    Shelf& shelf,
    Recorded& recorded,
    uint32_t tick
) {
    auto resolve = [&](uint32_t reference) { return resolve_narrow(shelf, reference); };
    rr::draw_in_play(
        &unit,
        &def,
        layout,
        resolve,
        kNarrowCenter,
        tick,
        palette,
        8,
        [&](const rr::Circle& circle) { recorded(circle); }
    );
}

void list_narrow(
    const NarrowUnit& unit,
    const NarrowDef& def,
    const rr::Layout& layout,
    Shelf& shelf,
    std::span<const rr::Ring> rings,
    Recorded& recorded,
    uint32_t tick
) {
    auto resolve = [&](uint32_t reference) { return resolve_narrow(shelf, reference); };
    rr::draw(
        &unit,
        &def,
        layout,
        rings,
        resolve,
        kNarrowCenter,
        tick,
        palette,
        8,
        [&](const rr::Circle& circle) { recorded(circle); }
    );
}

void check_narrow() {
    fill_palette();
    NarrowWeapon blast{};
    blast.area = 100;
    Shelf shelf{};
    shelf.by_reference[4] = &blast;

    NarrowUnit unit{};
    NarrowDef def{};
    rr::Layout layout = narrow_layout();
    Recorded recorded;

    play_narrow(unit, def, layout, shelf, recorded, 0);
    expect(recorded.circles, {}, kNarrowCenter);

    unit.state = 0x01;
    def.min_cloak = 12;
    recorded.clear();
    play_narrow(unit, def, layout, shelf, recorded, 0);
    expect(recorded.circles, {{12, kCloak, false, nullptr, 0, false}}, kNarrowCenter);

    unit.state = 0;
    def.flags = 0x40;
    def.explode = 4;
    def.sight = 100;
    def.kamikaze = 40;
    recorded.clear();
    play_narrow(unit, def, layout, shelf, recorded, 0);
    expect(
        recorded.circles,
        {{3, kRange, false, nullptr, 0, false}, {100, kRange, false, nullptr, 0, false}},
        kNarrowCenter
    );
    recorded.clear();
    play_narrow(unit, def, layout, shelf, recorded, 5);
    expect(
        recorded.circles,
        {{50, kRange, false, nullptr, 0, false}, {100, kRange, false, nullptr, 0, false}},
        kNarrowCenter
    );
    unit.movement = 9;
    recorded.clear();
    play_narrow(unit, def, layout, shelf, recorded, 5);
    expect(
        recorded.circles,
        {{50, kRange, false, nullptr, 0, false}, {40, kRange, false, nullptr, 0, false}},
        kNarrowCenter
    );
    blast.area = 4;
    recorded.clear();
    play_narrow(unit, def, layout, shelf, recorded, 0);
    expect(
        recorded.circles,
        {{2, kRange, false, nullptr, 0, false}, {40, kRange, false, nullptr, 0, false}},
        kNarrowCenter
    );
}

const WideWeapon* resolve_wide(uint32_t) {
    throw std::runtime_error("a native weapon pointer is not a reference");
}

void draw_wide(
    const WideUnit& unit,
    const WideDef& def,
    const rr::Layout& layout,
    std::span<const rr::Ring> rings,
    Recorded& recorded,
    uint32_t tick
) {
    rr::draw(
        &unit,
        &def,
        layout,
        rings,
        resolve_wide,
        kWideCenter,
        tick,
        palette,
        8,
        [&](const rr::Circle& circle) { recorded(circle); }
    );
}

void play_wide(
    const WideUnit& unit,
    const WideDef& def,
    const rr::Layout& layout,
    Recorded& recorded,
    uint32_t tick
) {
    rr::draw_in_play(
        &unit,
        &def,
        layout,
        resolve_wide,
        kWideCenter,
        tick,
        palette,
        8,
        [&](const rr::Circle& circle) { recorded(circle); }
    );
}

rr::Ring distance_ring(
    const char* label, rr::Field field, rr::ColorKind kind, uint32_t color, bool counted
) {
    rr::Ring ring;
    ring.label = label;
    ring.distance = field;
    ring.color_kind = kind;
    ring.color = color;
    ring.counted = counted;
    ring.label_index = -1;
    return ring;
}

void check_wide() {
    fill_palette();
    WideWeapon gun{};
    gun.range = 15;
    WideWeapon third{};
    third.range = 21;
    WideWeapon blast{};
    blast.area = 100;
    WideUnit unit{};
    WideDef def{};
    def.sight = 80;
    unit.slots[0].weapon = &gun;
    unit.slots[0].flags = 0x80;
    unit.slots[2].weapon = &third;
    rr::Layout layout = wide_layout();
    Recorded recorded;
    draw_wide(unit, def, layout, {}, recorded, 0);
    expect(recorded.circles, {}, kWideCenter);

    unit.state = 0x01;
    def.min_cloak = 12;
    def.flags = 0x40;
    def.explode = &blast;
    def.kamikaze = 9;
    recorded.clear();
    play_wide(unit, def, layout, recorded, 0);
    expect(
        recorded.circles,
        {
            {12, kCloak, false, nullptr, 0, false},
            {3, kRange, false, nullptr, 0, false},
            {80, kRange, false, nullptr, 0, false},
        },
        kWideCenter
    );

    WideWeapon live{};
    live.range = 55;
    WideWeapon held{};
    held.range = 80;
    unit = {};
    def = {};
    def.sight = 10;
    def.maneuver = 4;
    def.build = 6;
    def.armor = -2;
    unit.slots[0].weapon = &live;
    unit.slots[2].weapon = &held;
    const rr::Ring rings[] = {
        distance_ring("wild", at(40000, rr::Width::signed_32), rr::ColorKind::direct, 0x1, true),
        distance_ring(
            "eyes",
            at(offsetof(WideDef, sight), rr::Width::signed_16),
            rr::ColorKind::direct,
            0xaabbccdd,
            true
        ),
        distance_ring(
            "scan",
            at(offsetof(WideDef, radar), rr::Width::signed_16),
            rr::ColorKind::direct,
            0x01010101,
            true
        ),
        distance_ring(
            "leash",
            at(offsetof(WideDef, maneuver), rr::Width::unsigned_16),
            rr::ColorKind::palette,
            2,
            false
        ),
        distance_ring(
            "yard",
            at(offsetof(WideDef, build), rr::Width::unsigned_16),
            rr::ColorKind::direct,
            0x33333333,
            true
        ),
        distance_ring(
            "plate",
            at(offsetof(WideDef, armor), rr::Width::signed_32),
            rr::ColorKind::direct,
            0x44444444,
            true
        ),
        [] {
            rr::Ring ring;
            ring.label = "slot-zero";
            ring.from_weapon = true;
            ring.weapon_slot = 0;
            ring.require_enabled = false;
            ring.color_kind = rr::ColorKind::direct_by_tick;
            ring.color = 0x11223344;
            ring.alternate = 0x55667788;
            ring.counted = false;
            ring.label_index = 0;
            return ring;
        }(),
        [] {
            rr::Ring ring;
            ring.label = "slot-one";
            ring.from_weapon = true;
            ring.weapon_slot = 1;
            ring.require_enabled = false;
            ring.counted = false;
            ring.label_index = 1;
            return ring;
        }(),
        [] {
            rr::Ring ring;
            ring.label = "slot-two";
            ring.from_weapon = true;
            ring.weapon_slot = 2;
            ring.require_enabled = true;
            ring.color_kind = rr::ColorKind::direct;
            ring.color = 0x99;
            ring.counted = false;
            ring.label_index = 2;
            return ring;
        }(),
    };
    const std::vector<Seen> listed = {
        {10, 0xaabbccdd, true, "eyes", 0, false},
        {4, kDebug, false, "leash", 1, false},
        {6, 0x33333333, true, "yard", 1, false},
        {0xfffffffe, 0x44444444, true, "plate", 2, false},
        {55, 0x11223344, true, "slot-zero", 0, false},
    };
    recorded.clear();
    draw_wide(unit, def, layout, rings, recorded, 4);
    expect(recorded.circles, listed, kWideCenter);
    recorded.clear();
    draw_wide(unit, def, layout, rings, recorded, 5);
    std::vector<Seen> odd = listed;
    odd.back().color = 0x55667788;
    expect(recorded.circles, odd, kWideCenter);

    unit.slots[2].flags = 0x80;
    recorded.clear();
    draw_wide(unit, def, layout, rings, recorded, 4);
    std::vector<Seen> with_third = listed;
    with_third.push_back({80, 0x99, true, "slot-two", 2, false});
    expect(recorded.circles, with_third, kWideCenter);
}

void check_listed() {
    fill_palette();
    NarrowWeapon gun{};
    gun.range = 300;
    NarrowWeapon third{};
    third.range = 40;
    Shelf shelf{};
    shelf.by_reference[7] = &gun;
    shelf.by_reference[9] = &third;
    NarrowUnit unit{};
    NarrowDef def{};
    unit.state = 0x01;
    def.min_cloak = 12;
    def.sight = 100;
    def.radar = 20;
    unit.slots[0].reference = 7;
    unit.slots[0].flags = 0x80;
    unit.slots[2].reference = 9;
    unit.slots[2].flags = 0x80;
    const rr::Layout layout = narrow_layout();
    Recorded recorded;
    // Cloak, distances and live weapons are set. An empty list still draws nothing.
    list_narrow(unit, def, layout, shelf, {}, recorded, 0);
    expect(recorded.circles, {}, kNarrowCenter);

    rr::Ring solid = distance_ring(
        "near",
        at(offsetof(NarrowDef, sight), rr::Width::signed_16),
        rr::ColorKind::palette,
        2,
        true
    );
    rr::Ring broken = distance_ring(
        "far",
        at(offsetof(NarrowDef, radar), rr::Width::signed_16),
        rr::ColorKind::direct,
        0x11,
        true
    );
    broken.dashed = true;
    const rr::Ring dashed_rings[] = {solid, broken};
    recorded.clear();
    list_narrow(unit, def, layout, shelf, dashed_rings, recorded, 0);
    expect(
        recorded.circles,
        {{100, kDebug, false, "near", 0, false}, {20, 0x11, true, "far", 1, true}},
        kNarrowCenter
    );

    unit = {};
    def = {};
    unit.slots[2].reference = 9;
    rr::Ring gated{};
    gated.label = "gated";
    gated.from_weapon = true;
    gated.weapon_slot = 2;
    gated.require_enabled = true;
    gated.enable_slot = 0;
    gated.color_kind = rr::ColorKind::direct;
    gated.color = 0x42;
    gated.counted = false;
    gated.label_index = 2;
    gated.dashed = true;
    const rr::Ring gate_rings[] = {gated};
    recorded.clear();
    list_narrow(unit, def, layout, shelf, gate_rings, recorded, 0);
    expect(recorded.circles, {}, kNarrowCenter);
    unit.slots[0].flags = 0x80;
    recorded.clear();
    list_narrow(unit, def, layout, shelf, gate_rings, recorded, 2);
    expect(recorded.circles, {{40, 0x42, true, "gated", 2, true}}, kNarrowCenter);

    def.sight = 8;
    rr::Ring blink = distance_ring(
        "blink",
        at(offsetof(NarrowDef, sight), rr::Width::signed_16),
        rr::ColorKind::palette_by_tick,
        2,
        true
    );
    blink.alternate = 5;
    const rr::Ring blink_rings[] = {blink};
    recorded.clear();
    list_narrow(unit, def, layout, shelf, blink_rings, recorded, 4);
    expect(recorded.circles, {{8, kDebug, false, "blink", 0, false}}, kNarrowCenter);
    recorded.clear();
    list_narrow(unit, def, layout, shelf, blink_rings, recorded, 5);
    expect(recorded.circles, {{8, kBlink, false, "blink", 0, false}}, kNarrowCenter);

    def.sight = -2;
    const rr::Ring negative[] = {
        distance_ring(
            "signed",
            at(offsetof(NarrowDef, sight), rr::Width::signed_16),
            rr::ColorKind::direct,
            0x7,
            true
        ),
    };
    recorded.clear();
    list_narrow(unit, def, layout, shelf, negative, recorded, 0);
    expect(recorded.circles, {{0xfffffffeu, 0x7, true, "signed", 0, false}}, kNarrowCenter);
}

} // namespace

int main() {
    try {
        check_narrow();
        check_wide();
        check_listed();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
