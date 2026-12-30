// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The sea occupy update on two record shapes. Neither shape is a unit record
// of either game: the fields sit at different offsets, and the records have
// different sizes. Expected codes are written as numbers.
#include "oa/sim/occupy.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>

namespace {

namespace occupy = oa::sim::occupy;

// Packed. The layer flags are the first word.
struct NarrowUnit {
    uint32_t layer_flags{};
    int32_t height{};
    int32_t code{};

    [[nodiscard]] uint32_t flags() const { return layer_flags; }

    [[nodiscard]] int32_t altitude() const { return height; }

    [[nodiscard]] int32_t occupy_code() const { return code; }

    void store_occupy_code(int32_t next) { code = next; }
};

// The same words after a lead-in, in another order, with gaps. Longer than
// the packed record, and no field shares the packed record's offset.
struct WideUnit {
    uint8_t lead[11]{};
    int32_t code{};
    uint8_t gap_after_code[3]{};
    uint32_t layer_flags{};
    uint8_t gap_after_flags[5]{};
    int32_t height{};
    uint8_t tail[4]{};

    [[nodiscard]] uint32_t flags() const { return layer_flags; }

    [[nodiscard]] int32_t altitude() const { return height; }

    [[nodiscard]] int32_t occupy_code() const { return code; }

    void store_occupy_code(int32_t next) { code = next; }
};

struct NarrowDefinition {
    uint8_t line{};
    int32_t model{};

    [[nodiscard]] uint8_t water_line() const { return line; }

    [[nodiscard]] int32_t model_height() const { return model; }
};

struct WideDefinition {
    uint8_t lead[5]{};
    int32_t model{};
    uint8_t gap[3]{};
    uint8_t line{};
    uint8_t tail[6]{};

    [[nodiscard]] uint8_t water_line() const { return line; }

    [[nodiscard]] int32_t model_height() const { return model; }
};

struct NarrowMap {
    uint8_t level{};

    [[nodiscard]] uint8_t sea_level() const { return level; }
};

struct WideMap {
    uint8_t lead[9]{};
    uint8_t level{};
    uint8_t tail[4]{};

    [[nodiscard]] uint8_t sea_level() const { return level; }
};

static_assert(sizeof(NarrowUnit) != sizeof(WideUnit));
static_assert(sizeof(WideUnit) > sizeof(NarrowUnit));
static_assert(offsetof(NarrowUnit, layer_flags) != offsetof(WideUnit, layer_flags));
static_assert(offsetof(NarrowUnit, height) != offsetof(WideUnit, height));
static_assert(offsetof(NarrowUnit, code) != offsetof(WideUnit, code));
static_assert(offsetof(WideUnit, layer_flags) != 0);
static_assert(offsetof(WideUnit, height) != 4);

static_assert(sizeof(NarrowDefinition) != sizeof(WideDefinition));
static_assert(offsetof(NarrowDefinition, line) != offsetof(WideDefinition, line));
static_assert(offsetof(NarrowDefinition, model) != offsetof(WideDefinition, model));
static_assert(offsetof(WideDefinition, line) != 0);

static_assert(sizeof(NarrowMap) != sizeof(WideMap));
static_assert(offsetof(NarrowMap, level) != offsetof(WideMap, level));
static_assert(offsetof(WideMap, level) != 0);

/// One situation, and the code each band order must leave.
struct Case {
    uint32_t flags{};
    int16_t height{};
    uint8_t water_line{};
    int16_t model_top{};
    int32_t stored{};
    bool waterline_first{};
    bool air_uses_bands{};
    int32_t air_code{};
    int32_t expect{};
    bool tells_script{};
};

template <class Unit>
struct Heard {
    Unit* unit{};
    int calls{};
    int32_t code{};
    int32_t stored_when_called{};
};

template <class Unit>
void hear(void* context, int32_t code) {
    auto* heard = static_cast<Heard<Unit>*>(context);
    ++heard->calls;
    heard->code = code;
    heard->stored_when_called = heard->unit->occupy_code();
}

template <class Unit, class Definition, class Map>
void run_cases() {
    // Sea level 20. Heights and model tops are whole world units, stored 16.16.
    const Case cases[] = {
        // Deeper than five, waterline not at the sea, model top still above it.
        {1, 10, 0, 20, 7, false, true, 0, 7, false},
        // The same unit with the waterline tested first becomes the waterline.
        {1, 10, 0, 20, 7, true, true, 0, 2, true},
        // Model top below the sea, over a waterline that also matches.
        {1, 10, 10, 0, 7, false, true, 0, 3, true},
        // At sea level the waterline replaces the surface.
        {1, 20, 0, 0, 3, false, true, 0, 2, true},
        // Less than five down, waterline not at the sea, model top not under it.
        {1, 16, 1, 4, 2, false, true, 0, 1, true},
        // Waterline first, then the surface replaces it.
        {1, 17, 3, 4, 7, true, true, 0, 1, true},
        // Above the sea.
        {1, 21, 0, 4, 1, false, true, 0, 4, true},
        // Already above: the script is not told again.
        {1, 21, 0, 4, 4, false, true, 0, 4, false},
        // Other flag bits do not change the layer: low bits 1 are the ground.
        {5, 21, 0, 4, 1, false, true, 0, 4, true},
        // Not ground and not air.
        {0, 21, 0, 4, 4, false, true, 0, 0, true},
        {3, 10, 0, 0, 4, false, true, 0, 0, true},
        // An air unit on the bands is submerged, the same as the ground.
        {2, 10, 0, 0, 7, false, true, 0, 3, true},
        // An air unit given its own code does not take a band. 5 and 9 are the
        // caller's, so neither code is the only one the update can store.
        {2, 21, 0, 4, 1, false, false, 5, 5, true},
        {2, 10, 0, 0, 1, false, false, 9, 9, true},
        // The caller's air code, already stored, does not call the script.
        {2, 21, 0, 4, 5, false, false, 5, 5, false},
        // A waterline byte of 255 stays 255. It is not a waterline at sea level.
        {1, 20, 255, 0, 7, false, true, 0, 1, true},
    };

    for (const Case& item : cases) {
        Unit unit{};
        Definition definition{};
        Map map{};
        unit.layer_flags = item.flags;
        unit.height = static_cast<int32_t>(static_cast<uint32_t>(item.height) << 16);
        unit.code = item.stored;
        definition.line = item.water_line;
        definition.model = static_cast<int32_t>(static_cast<uint32_t>(item.model_top) << 16);
        map.level = 20;

        Heard<Unit> heard{};
        heard.unit = &unit;
        occupy::ScriptCall script{};
        script.context = &heard;
        script.changed = &hear<Unit>;
        occupy::OccupyPolicy policy{};
        policy.waterline_first = item.waterline_first;
        policy.air_uses_bands = item.air_uses_bands;
        policy.air_code = item.air_code;

        occupy::update_sea_occupy(unit, definition, map, policy, script);
        OA_CHECK(unit.code == item.expect);
        OA_CHECK(heard.calls == (item.tells_script ? 1 : 0));
        if (item.tells_script) {
            OA_CHECK(heard.code == item.expect);
            OA_CHECK(heard.stored_when_called == item.stored);
        }
        const int calls = heard.calls;
        occupy::update_sea_occupy(unit, definition, map, policy, script);
        OA_CHECK(unit.code == item.expect);
        OA_CHECK(heard.calls == calls);
    }

    // A missing script call still stores the new code.
    Unit bare{};
    Definition definition{};
    Map map{};
    bare.layer_flags = 1;
    bare.height = static_cast<int32_t>(21) << 16;
    bare.code = 1;
    map.level = 20;
    occupy::OccupyPolicy bands{};
    bands.air_uses_bands = true;
    occupy::update_sea_occupy(bare, definition, map, bands, occupy::ScriptCall{});
    OA_CHECK(bare.code == 4);
}

void both_shapes_agree() {
    run_cases<NarrowUnit, NarrowDefinition, NarrowMap>();
    run_cases<WideUnit, WideDefinition, WideMap>();
}

} // namespace

int main() {
    both_shapes_agree();
    return oa::test::check_exit_status();
}
