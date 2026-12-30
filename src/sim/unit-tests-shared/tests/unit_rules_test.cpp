// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/unit_tests_shared.hpp"
#include "oa/sim/unit_tests_shared/script.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <string_view>
#include <string>
#include <utility>

namespace {
using namespace oa::sim::unit_tests_shared;

struct Actor {
    int32_t score{};
    uint8_t seat{};
    uint32_t flags{};
};

struct Row {
    uint32_t group{};
    const char* type{};
    uint16_t rank{};
    const char* label{};
};

struct Roster {
    Actor* units[4]{};
    int32_t count{};
    Row schema[4]{};
};

/// Exercises the search with a gap and two names for one unit.
void lookup() {
    Actor a, b, c, other;
    Roster roster{
        {&a, nullptr, &b, &c},
        4,
        {{7, "shop", 1, nullptr},
         {8, "cart", 2, "lead"},
         {9, "cart", 3, "LEAD"},
         {10, "sled", 4, "cart"}}
    };
    const auto find = [&](const char* name, const Actor* after = nullptr) {
        return find_script_unit(roster, name, after, [](const Row& row) {
            return std::pair{row.label, row.type};
        });
    };
    OA_CHECK(find("SHOP") == &a);
    OA_CHECK(find("lead") == &b);
    OA_CHECK(find("cart", &a) == &b);
    OA_CHECK(find("cart", &b) == &c);
    OA_CHECK(find("cart", &c) == nullptr);
    OA_CHECK(find("cart", &other) == nullptr);
    OA_CHECK(find("shop", &a) == nullptr);
    roster.count = 0;
    OA_CHECK(find("shop") == nullptr);
}

/// A second number grammar in which a tally mark counts as one.
struct Tally {
    static const char* integer(const char* at, int32_t& value) {
        const char* p = at;
        while (*p == '|')
            ++p;
        if (p != at)
            value = static_cast<int32_t>(p - at);
        return p;
    }
};

/// Exercises a different command alphabet, number reader and selection bit.
void lines() {
    Actor unit{0, 7, 33};
    int selections = 0;
    int commands = 0;
    const auto run = [&](const char* text, LongCommand rule = LongCommand::truncate) {
        run_unit_script<Tally>(
            unit,
            text,
            32,
            rule,
            [&](Actor& actor, char letter, auto fields) {
                ++commands;
                OA_CHECK(&actor == &unit);
                if (letter == '!')
                    return ScriptEffect::explicit_selection;
                int32_t score = 0;
                if (letter != '+' || fields.integer(score).read != 1)
                    return ScriptEffect::none;
                actor.score += score;
                return ScriptEffect::ordered;
            },
            [&](Actor& actor) {
                OA_CHECK(actor.flags == 1);
                ++selections;
            }
        );
    };
    run("  , , \t+12,?");
    OA_CHECK(unit.flags == 33 && unit.score == 0 && commands == 2 && selections == 0);
    run("\r\n+ ||,\t+|,?");
    OA_CHECK(unit.flags == 1 && unit.score == 3 && commands == 5 && selections == 1);
    unit.flags = 33;
    run("+|,!,+||");
    OA_CHECK(unit.flags == 1 && unit.score == 6 && commands == 8 && selections == 1);
    unit.flags = 33;
    run(("+" + std::string(300, '|') + ",+|").c_str());
    OA_CHECK(unit.score == 261 && commands == 10 && selections == 2);

    // The skip rule still dispatches a full 255-byte command and the next
    // command after an oversized one.
    const std::string full = "+" + std::string(254, '|');
    run(("  " + full + "," + full + "|,+|").c_str(), LongCommand::skip);
    OA_CHECK(unit.score == 516 && commands == 12 && selections == 3);

    // The destination needs a terminator even when a standalone field
    // fills the whole buffer. The reader still advances past the full name.
    const std::string label(256, 'a');
    char name[256]{};
    ArgumentReader<Tally> fields{label.c_str()};
    OA_CHECK(fields.name(name).read == 1 && *fields.at == '\0');
    OA_CHECK(std::string_view(name, 255) == label.substr(0, 255));
    OA_CHECK(name[255] == '\0');
}

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/sim/unit-tests-shared/tests/cases/unit_rules_test.txt"};

enum ScanDecimalBuffer : int8_t { scan_decimal_text, scan_decimal_format, scan_decimal_values };

struct ScanDecimalCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref pattern{};
    oa::test::Ref x{};
    oa::test::Ref first{};
    oa::test::Ref z{};
    oa::test::Ref last{};
    int32_t result{};
    /// Index into scan_decimal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& scan_decimal_cases = reference_file.cases<ScanDecimalCase, 36>("scan_decimal");
inline const auto& scan_decimal_changes = reference_file.changes<424>("scan_decimal");


enum ScanIntegerBuffer : int8_t { scan_integer_text, scan_integer_format, scan_integer_values };

struct ScanIntegerCase {
    const char* name{};
    oa::test::Ref input{};
    oa::test::Ref pattern{};
    oa::test::Ref x{};
    oa::test::Ref first{};
    oa::test::Ref z{};
    oa::test::Ref last{};
    int32_t result{};
    /// Index into scan_integer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& scan_integer_cases = reference_file.cases<ScanIntegerCase, 8>("scan_integer");
inline const auto& scan_integer_changes = reference_file.changes<72>("scan_integer");

// clang-format on

/// Each scan writes two pairs of words, a value and the number of characters
/// consumed through that value. A failed conversion leaves both words alone.
template <class Value, class Cases, class Changes, class Read, class Scan>
void check_fields(const Cases& cases, const Changes& changes, Read read, Scan scan) {
    constexpr uint32_t untouched = 0xa5a5a5a5u;
    for (const auto& test : cases) {
        std::array<uint32_t, 4> expected{untouched, untouched, untouched, untouched};
        for (uint32_t i = 0; i < test.change_count; ++i) {
            const auto& change = changes[test.first_change + i];
            const auto shift = 8 * (change.offset % 4);
            auto& word = expected[change.offset / 4];
            word = (word & ~(255u << shift)) | (static_cast<uint32_t>(change.value) << shift);
        }
        const char* text = std::string_view{test.name} == "empty" ? "" : test.name;
        ArgumentReader<DecimalNumbers> fields{text};
        std::string_view remaining{text};
        bool scanning = true;
        for (int32_t i = 0; i < 2; ++i) {
            Value value = std::bit_cast<Value>(untouched);
            Value bounded = value;
            read(fields, value);
            scanning = scanning && scan(remaining, bounded);
            OA_CHECK(fields.read == std::clamp(test.result, 0, i + 1));
            const auto index = static_cast<size_t>(i) * 2;
            OA_CHECK(std::bit_cast<uint32_t>(value) == expected[index]);
            OA_CHECK(scanning == (test.result > i));
            OA_CHECK(std::bit_cast<uint32_t>(bounded) == expected[index]);
            if (test.result > i) {
                OA_CHECK(static_cast<uint32_t>(fields.at - text) == expected[index + 1]);
                OA_CHECK(static_cast<uint32_t>(remaining.data() - text) == expected[index + 1]);
            }
        }
    }
}

/// Checks decimal and integer fields and the permitted letters in names.
void numbers() {
    check_fields<float>(
        scan_decimal_cases,
        scan_decimal_changes,
        [](auto& fields, float& value) { fields.number(value); },
        scan_decimal
    );
    check_fields<int32_t>(
        scan_integer_cases,
        scan_integer_changes,
        [](auto& fields, int32_t& value) { fields.integer(value); },
        scan_integer
    );
    using Reader = ArgumentReader<DecimalNumbers>;
    char name[256] = "first";
    Reader names{"\vAz09._azAZ   z_3"};
    OA_CHECK(names.name(name).read == 1 && std::string(name) == "Az09._azAZ");
    OA_CHECK(names.name(name, false).read == 2 && std::string(name) == "z");
    OA_CHECK(names.name(name, false).read == 2 && std::string(name) == "z");
}

struct Repair {
    int32_t target_height{3};
    int32_t target_max_health{8};
    int32_t sea_level{7};
    int32_t target_health{-1};
    int32_t source_waterline{2};
    int32_t target_y{2};
};

struct Cargo {
    uint32_t target_y_offset{1};
    uint32_t target_y{196608};
    int32_t sea_level{3};
    int32_t target_waterline{-1};
    uint16_t loaded_count{2};
    uint16_t source_capacity{3};
    int32_t target_footprint{4};
    int32_t source_size{4};
    float target_progress{};
    bool target_present{true};
};

/// Checks inclusive repair reach and strict pickup clearance on different records.
void eligibility() {
    Repair e;
    RepairRules repair{true, false, false, true};
    OA_CHECK(can_repair_target(e, repair));
    e.target_y = 1;
    OA_CHECK(!can_repair_target(e, repair));
    repair.aircraft = true;
    e.target_y = 3;
    OA_CHECK(!can_repair_target(e, repair));
    repair.amphibious = true;
    OA_CHECK(can_repair_target(e, repair));
    repair.amphibious = false;
    e.target_y = 4;
    OA_CHECK(can_repair_target(e, repair));
    e.target_health = 8;
    OA_CHECK(!can_repair_target(e, repair));
    e.target_health = 9;
    OA_CHECK(can_repair_target(e, repair));
    repair.can_repair = false;
    OA_CHECK(!can_repair_target(e, repair));
    repair.can_repair = true;
    repair.target_allowed = false;
    OA_CHECK(!can_repair_target(e, repair));

    Actor source{0, 3, 0}, target{0, 3, 0};
    Cargo cargo;
    LoadRules load{true, false, true};
    const auto fits = [&] {
        load.target_allowed = source.seat == target.seat;
        return can_load_target(cargo, load);
    };
    OA_CHECK(fits());
    target.seat = 4;
    OA_CHECK(!fits());
    target.seat = 3;
    load.can_load = false;
    OA_CHECK(!fits());
    load.can_load = true;
    cargo.loaded_count = 3;
    OA_CHECK(!fits());
    cargo.loaded_count = 2;
    cargo.target_present = false;
    OA_CHECK(!fits());
    cargo.target_present = true;
    cargo.target_footprint = 5;
    OA_CHECK(!fits());
    cargo.target_footprint = 4;
    cargo.target_waterline = 0;
    OA_CHECK(!fits());
    load.aircraft = true;
    OA_CHECK(fits());
    cargo.target_y_offset = 0;
    OA_CHECK(!fits());
    cargo.target_y_offset = 1;
    cargo.target_progress = 0.25f;
    OA_CHECK(!fits());
    cargo.target_progress = 0.0f;
    cargo.target_y = 0x7fffffffu;
    OA_CHECK(!fits());
}
} // namespace

int main() {
    lookup();
    lines();
    numbers();
    eligibility();
    return oa::test::check_exit_status();
}
