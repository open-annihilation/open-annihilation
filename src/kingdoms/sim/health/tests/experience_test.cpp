// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Stored experience for a veteran level. Each expected count is a literal.
// Calling the helper ends the program and names what it was given.

#include "oa/kingdoms/sim/health.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <limits>

namespace {

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::health::set_veteran_level;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/health/tests/cases/experience_test.txt"
};

enum VeteranBuffer : int8_t { veteran_unit, veteran_definition };

struct VeteranCase {
    const char* name{};
    oa::test::Ref owner{};
    oa::test::Ref unit_type{};
    int32_t unit_experience{};
    uint32_t unit_override_bits{};
    uint32_t definition_step{};
    uint32_t definition_flags{};
    int32_t limit{};
    int32_t result{};
    bool limit_written{};
    int32_t limit_after{};
};

inline const auto& veteran_cases = reference_file.cases<VeteranCase, 20>("veteran");

/// Checks level reads without changing the unit's stored experience.
void check_experience() {
    using oa::kingdoms::sim::health::veteran_level;
    for (const auto& row : veteran_cases) {
        KingdomsUnit unit{};
        unit.experience = row.unit_experience;
        unit.level_override = std::bit_cast<float>(row.unit_override_bits);
        KingdomsUnitDef definition{};
        definition.experience = row.definition_step;
        definition.special_flags = row.definition_flags;
        OA_CHECK(veteran_level(unit, definition, row.limit) == row.result);
        if (row.limit == 10)
            OA_CHECK(veteran_level(unit, definition) == row.result);
    }
}

struct LevelCase {
    const char* name = nullptr;
    int32_t level = 0;
    uint32_t step = 0;
    uint32_t flags = 0;
    uint32_t override_bits = 0;
    int32_t prior = 0;
    int32_t want = 0;
};

void apply(const LevelCase& item) {
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    unit.experience = item.prior;
    unit.level_override = std::bit_cast<float>(item.override_bits);
    unit.kill_count = 9;
    definition.experience = item.step;
    definition.special_flags = item.flags;
    set_veteran_level(unit, definition, item.level);
    if (unit.experience != item.want)
        std::printf("%s stored %d\n", item.name, static_cast<int>(unit.experience));
    OA_CHECK(unit.experience == item.want);
    OA_CHECK(std::bit_cast<uint32_t>(unit.level_override) == item.override_bits);
    OA_CHECK(unit.kill_count == 9);
}

void check_levels() {
    constexpr int32_t kept = 7;
    const LevelCase cases[] = {
        {"half of 100", 0, 100, 0, 0, kept, 50},
        {"one and a half times 100", 1, 100, 0, 0, kept, 150},
        {"two and a half times 10", 2, 10, 0, 0, kept, 25},
        {"four and a half times 10", 4, 10, 0, 0, kept, 45},
        {"one and a half", 1, 1, 0, 0, kept, 1},
        {"half of one", 0, 1, 0, 0, kept, 0},
        {"half of three", 0, 3, 0, 0, kept, 1},
        {"zero step", 5, 0, 0, 0, kept, 0},
        {"minus a half times 100", -1, 100, 0, 0, kept, -50},
        {"minus one and a half times 100", -2, 100, 0, 0, kept, -150},
        {"minus two and a half times 100", -3, 100, 0, 0, kept, -250},
        {"minus a half times three", -1, 3, 0, 0, kept, -1},
        {"negative step", 1, 0xffffffffu, 0, 0, kept, -1},
        {"step at the signed boundary", 1, 0x80000000u, 0, 0, kept, 1073741824},
        {"step just below the signed boundary", 9, 0x80000001u, 0, 0, kept, 1073741834},
        {"largest level times two", 2147483647, 2, 0, 0, kept, -1},
        {"largest level times three", 2147483647, 3, 0, 0, kept, 2147483646},
        {"smallest level", -2147483648, 1, 0, 0, kept, -2147483647},
        {"wide product", 8388608, 2147483647u, 0, 0, kept, 1065353216},
        {"no veteran", 3, 100, 0x10u, 0, kept, kept},
        {"every flag but no veteran", 3, 100, 0xffffffefu, 0, kept, 350},
        {"no veteran with high flags", 3, 100, 0xffffff10u, 0, kept, kept},
        {"no veteran and a ghost",
         3,
         100,
         OA_KINGDOMS_SPECIAL_NO_VETERAN | OA_KINGDOMS_SPECIAL_GHOST,
         0,
         kept,
         kept},
        {"ghost only", 3, 100, OA_KINGDOMS_SPECIAL_GHOST, 0, kept, 350},
        {"optimize only", 3, 100, OA_KINGDOMS_SPECIAL_OPTIMIZE, 0, kept, 350},
        {"override one", 3, 100, 0, 0x3f800000u, kept, kept},
        {"override tiny", 3, 100, 0, 0x00000001u, kept, kept},
        {"override negative zero", 3, 100, 0, 0x80000000u, kept, 350},
        {"override positive infinity", 3, 100, 0, 0x7f800000u, kept, kept},
        {"override negative infinity", 3, 100, 0, 0xff800000u, kept, kept},
        {"override not a number", 3, 100, 0, 0x7fc00000u, kept, 350},
        {"override signaling not a number", 3, 100, 0, 0x7f800001u, kept, 350},
        {"no veteran and an override",
         5,
         40,
         OA_KINGDOMS_SPECIAL_NO_VETERAN,
         0x3f800000u,
         kept,
         kept},
    };
    std::printf("levels %zu\n", sizeof cases / sizeof cases[0]);
    for (const LevelCase& item : cases)
        apply(item);
}

/// The hack's levels go past the match's limit, and an override keeps to it.
void check_model() {
    using oa::kingdoms::sim::health::veteran_level;
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    unit.experience = 1200;
    definition.experience = 100;
    oa::data::match_rules::VeterancyModel model{};
    OA_CHECK(veteran_level(unit, definition, 10, model) == 10);
    model.enabled = true;
    model.damage_taken_cap = 5;
    model.damage_dealt_cap = std::nullopt;
    OA_CHECK(veteran_level(unit, definition, 10, model) == 12);
    unit.experience = 9900;
    OA_CHECK(
        veteran_level(unit, definition, 10, model) ==
        oa::kingdoms::sim::health::highest_veteran_level
    );
    model.damage_dealt_cap = 7;
    OA_CHECK(veteran_level(unit, definition, 10, model) == 7);
    unit.level_override = 2.0f;
    OA_CHECK(veteran_level(unit, definition, 10, model) == 10);
}

} // namespace

int main() {
    check_experience();
    check_levels();
    check_model();
    oa::test::expect_not_implemented("pending", [] {
        oa::kingdoms::sim::health::not_implemented("pending");
    });
    for (const uint32_t step : {0u, 0xffffffffu}) {
        oa::test::expect_abort("invalid veteran experience step\n", [step] {
            KingdomsUnit unit{};
            unit.experience = std::numeric_limits<int32_t>::min();
            KingdomsUnitDef definition{};
            definition.experience = step;
            (void)oa::kingdoms::sim::health::veteran_level(unit, definition);
        });
    }
    return oa::test::check_exit_status();
}
