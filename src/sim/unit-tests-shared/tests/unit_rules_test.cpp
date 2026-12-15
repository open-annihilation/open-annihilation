// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/unit_tests_shared.hpp"
#include "oa/sim/unit_tests_shared/script.hpp"
#include "oa/test/check.hpp"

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
// Reference cases, generated: set rxvnqwzzgm, 36 cases. Do not edit by hand.
enum ScanDecimalBuffer : int8_t { scan_decimal_text, scan_decimal_format, scan_decimal_values };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScanDecimalRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ScanDecimalCase {
    const char* name{};
    ScanDecimalRef input{};
    ScanDecimalRef pattern{};
    ScanDecimalRef x{};
    ScanDecimalRef first{};
    ScanDecimalRef z{};
    ScanDecimalRef last{};
    int32_t result{};
    /// Index into scan_decimal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ScanDecimalCase scan_decimal_cases[] = {
    {"1208926071816208307453952 1208926071816208307453951", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 0, 16},
    {"\r1.25\t-9", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 16, 16},
    {"18446744073709551615e-1 18446744073709551616e+1", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 32, 16},
    {"+.125 -7.", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 48, 16},
    {"000.000 -0", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 64, 16},
    {"18.37E-2 9e+2", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 80, 16},
    {"16777217 3", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 96, 16},
    {"16777219 3", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 112, 16},
    {"1.000000059604644775390625", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 1, 128, 8},
    {"1.000000059604644775390626", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 1, 136, 8},
    {"3.4028234663852886e38 1.17549435e-38", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 144, 16},
    {"1e-45 2e-45", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 160, 16},
    {"700649232162408535461864791644958065640130970938257885878534141944895541342930300743319094181060791015626e-150", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 1, 176, 8},
    {"1e-999999 0e999999", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 184, 16},
    {"1e39 -1e999999", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 200, 16},
    {"250.75 0x10", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 216, 16},
    {"1e- 5", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 232, 16},
    {"1E+ 5", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 248, 16},
    {"1e 5", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 264, 16},
    {"1.e-", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 1, 280, 8},
    {"1e+z 5", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 1, 288, 8},
    {"  \t+1.23e+4 -0.000006789e5!", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 296, 16},
    {"1.2.3", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 312, 16},
    {"1+2", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 328, 16},
    {"2e-38 1e-38", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 344, 16},
    {"-1e-45 -1e-46", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 360, 16},
    {"1.1754942e-38 1.1754943e-38", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 376, 16},
    {"16777219.5 16777219.75", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 392, 16},
    {"1234567890123456789012345e-24 123456789012345678901234", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 2, 408, 16},
    {"nan", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 0, 424, 0},
    {"INF", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 0, 424, 0},
    {".", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, -1, 424, 0},
    {"+", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, -1, 424, 0},
    {"-.e1", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 0, 424, 0},
    {"abc", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, 0, 424, 0},
    {"empty", {scan_decimal_text, 0}, {scan_decimal_format, 0}, {scan_decimal_values, 0}, {scan_decimal_values, 4}, {scan_decimal_values, 8}, {scan_decimal_values, 12}, -1, 424, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScanDecimalChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ScanDecimalChange scan_decimal_changes[] = {
    {scan_decimal_values, 0, 0x02},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x80},
    {scan_decimal_values, 3, 0x67},
    {scan_decimal_values, 4, 0x19},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x02},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x80},
    {scan_decimal_values, 11, 0x67},
    {scan_decimal_values, 12, 0x33},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0xa0},
    {scan_decimal_values, 3, 0x3f},
    {scan_decimal_values, 4, 0x05},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x10},
    {scan_decimal_values, 11, 0xc1},
    {scan_decimal_values, 12, 0x08},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0xcd},
    {scan_decimal_values, 1, 0xcc},
    {scan_decimal_values, 2, 0xcc},
    {scan_decimal_values, 3, 0x5d},
    {scan_decimal_values, 4, 0x17},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x20},
    {scan_decimal_values, 11, 0x61},
    {scan_decimal_values, 12, 0x2f},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x00},
    {scan_decimal_values, 3, 0x3e},
    {scan_decimal_values, 4, 0x05},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0xe0},
    {scan_decimal_values, 11, 0xc0},
    {scan_decimal_values, 12, 0x09},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x00},
    {scan_decimal_values, 3, 0x00},
    {scan_decimal_values, 4, 0x07},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x00},
    {scan_decimal_values, 11, 0x80},
    {scan_decimal_values, 12, 0x0a},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0xda},
    {scan_decimal_values, 1, 0x1b},
    {scan_decimal_values, 2, 0x3c},
    {scan_decimal_values, 3, 0x3e},
    {scan_decimal_values, 4, 0x08},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x61},
    {scan_decimal_values, 11, 0x44},
    {scan_decimal_values, 12, 0x0d},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x80},
    {scan_decimal_values, 3, 0x4b},
    {scan_decimal_values, 4, 0x08},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x40},
    {scan_decimal_values, 11, 0x40},
    {scan_decimal_values, 12, 0x0a},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x01},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x80},
    {scan_decimal_values, 3, 0x4b},
    {scan_decimal_values, 4, 0x08},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x40},
    {scan_decimal_values, 11, 0x40},
    {scan_decimal_values, 12, 0x0a},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x80},
    {scan_decimal_values, 3, 0x3f},
    {scan_decimal_values, 4, 0x1a},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x80},
    {scan_decimal_values, 3, 0x3f},
    {scan_decimal_values, 4, 0x1a},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 0, 0xff},
    {scan_decimal_values, 1, 0xff},
    {scan_decimal_values, 2, 0x7f},
    {scan_decimal_values, 3, 0x7f},
    {scan_decimal_values, 4, 0x15},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x80},
    {scan_decimal_values, 11, 0x00},
    {scan_decimal_values, 12, 0x24},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x00},
    {scan_decimal_values, 3, 0x00},
    {scan_decimal_values, 4, 0x05},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x01},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x00},
    {scan_decimal_values, 11, 0x00},
    {scan_decimal_values, 12, 0x0b},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x01},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x00},
    {scan_decimal_values, 3, 0x00},
    {scan_decimal_values, 4, 0x6e},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x00},
    {scan_decimal_values, 3, 0x00},
    {scan_decimal_values, 4, 0x09},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x00},
    {scan_decimal_values, 11, 0x00},
    {scan_decimal_values, 12, 0x12},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x80},
    {scan_decimal_values, 3, 0x7f},
    {scan_decimal_values, 4, 0x04},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x80},
    {scan_decimal_values, 11, 0xff},
    {scan_decimal_values, 12, 0x0e},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0xc0},
    {scan_decimal_values, 2, 0x7a},
    {scan_decimal_values, 3, 0x43},
    {scan_decimal_values, 4, 0x06},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x00},
    {scan_decimal_values, 11, 0x00},
    {scan_decimal_values, 12, 0x08},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x80},
    {scan_decimal_values, 3, 0x3f},
    {scan_decimal_values, 4, 0x03},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0xa0},
    {scan_decimal_values, 11, 0x40},
    {scan_decimal_values, 12, 0x05},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x80},
    {scan_decimal_values, 3, 0x3f},
    {scan_decimal_values, 4, 0x03},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0xa0},
    {scan_decimal_values, 11, 0x40},
    {scan_decimal_values, 12, 0x05},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x80},
    {scan_decimal_values, 3, 0x3f},
    {scan_decimal_values, 4, 0x02},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0xa0},
    {scan_decimal_values, 11, 0x40},
    {scan_decimal_values, 12, 0x04},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x80},
    {scan_decimal_values, 3, 0x3f},
    {scan_decimal_values, 4, 0x04},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x80},
    {scan_decimal_values, 3, 0x3f},
    {scan_decimal_values, 4, 0x03},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x30},
    {scan_decimal_values, 2, 0x40},
    {scan_decimal_values, 3, 0x46},
    {scan_decimal_values, 4, 0x0b},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x64},
    {scan_decimal_values, 9, 0xcc},
    {scan_decimal_values, 10, 0x2d},
    {scan_decimal_values, 11, 0xbf},
    {scan_decimal_values, 12, 0x1a},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x9a},
    {scan_decimal_values, 1, 0x99},
    {scan_decimal_values, 2, 0x99},
    {scan_decimal_values, 3, 0x3f},
    {scan_decimal_values, 4, 0x03},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x9a},
    {scan_decimal_values, 9, 0x99},
    {scan_decimal_values, 10, 0x99},
    {scan_decimal_values, 11, 0x3e},
    {scan_decimal_values, 12, 0x05},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x80},
    {scan_decimal_values, 3, 0x3f},
    {scan_decimal_values, 4, 0x01},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x00},
    {scan_decimal_values, 11, 0x40},
    {scan_decimal_values, 12, 0x03},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0xdd},
    {scan_decimal_values, 1, 0xc7},
    {scan_decimal_values, 2, 0xd9},
    {scan_decimal_values, 3, 0x00},
    {scan_decimal_values, 4, 0x05},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0xee},
    {scan_decimal_values, 9, 0xe3},
    {scan_decimal_values, 10, 0x6c},
    {scan_decimal_values, 11, 0x00},
    {scan_decimal_values, 12, 0x0b},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x00},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x00},
    {scan_decimal_values, 3, 0x80},
    {scan_decimal_values, 4, 0x06},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x00},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x00},
    {scan_decimal_values, 11, 0x80},
    {scan_decimal_values, 12, 0x0d},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0xff},
    {scan_decimal_values, 1, 0xff},
    {scan_decimal_values, 2, 0x7f},
    {scan_decimal_values, 3, 0x00},
    {scan_decimal_values, 4, 0x0d},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0xff},
    {scan_decimal_values, 9, 0xff},
    {scan_decimal_values, 10, 0x7f},
    {scan_decimal_values, 11, 0x00},
    {scan_decimal_values, 12, 0x1b},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x01},
    {scan_decimal_values, 1, 0x00},
    {scan_decimal_values, 2, 0x80},
    {scan_decimal_values, 3, 0x4b},
    {scan_decimal_values, 4, 0x0a},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0x02},
    {scan_decimal_values, 9, 0x00},
    {scan_decimal_values, 10, 0x80},
    {scan_decimal_values, 11, 0x4b},
    {scan_decimal_values, 12, 0x16},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
    {scan_decimal_values, 0, 0x52},
    {scan_decimal_values, 1, 0x06},
    {scan_decimal_values, 2, 0x9e},
    {scan_decimal_values, 3, 0x3f},
    {scan_decimal_values, 4, 0x1d},
    {scan_decimal_values, 5, 0x00},
    {scan_decimal_values, 6, 0x00},
    {scan_decimal_values, 7, 0x00},
    {scan_decimal_values, 8, 0xd9},
    {scan_decimal_values, 9, 0x24},
    {scan_decimal_values, 10, 0xd1},
    {scan_decimal_values, 11, 0x65},
    {scan_decimal_values, 12, 0x36},
    {scan_decimal_values, 13, 0x00},
    {scan_decimal_values, 14, 0x00},
    {scan_decimal_values, 15, 0x00},
};
// End of reference cases rxvnqwzzgm.

// Reference cases, generated: set tjtjttrmxw, 8 cases. Do not edit by hand.
enum ScanIntegerBuffer : int8_t { scan_integer_text, scan_integer_format, scan_integer_values };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScanIntegerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ScanIntegerCase {
    const char* name{};
    ScanIntegerRef input{};
    ScanIntegerRef pattern{};
    ScanIntegerRef x{};
    ScanIntegerRef first{};
    ScanIntegerRef z{};
    ScanIntegerRef last{};
    int32_t result{};
    /// Index into scan_integer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ScanIntegerCase scan_integer_cases[] = {
    {" \t-4294967297 +4294967298 + 6", {scan_integer_text, 0}, {scan_integer_format, 0}, {scan_integer_values, 0}, {scan_integer_values, 4}, {scan_integer_values, 8}, {scan_integer_values, 12}, 2, 0, 16},
    {"+ 6", {scan_integer_text, 0}, {scan_integer_format, 0}, {scan_integer_values, 0}, {scan_integer_values, 4}, {scan_integer_values, 8}, {scan_integer_values, 12}, 0, 16, 0},
    {"  0 -0", {scan_integer_text, 0}, {scan_integer_format, 0}, {scan_integer_values, 0}, {scan_integer_values, 4}, {scan_integer_values, 8}, {scan_integer_values, 12}, 2, 16, 16},
    {"-2147483648 2147483647", {scan_integer_text, 0}, {scan_integer_format, 0}, {scan_integer_values, 0}, {scan_integer_values, 4}, {scan_integer_values, 8}, {scan_integer_values, 12}, 2, 32, 16},
    {"003.4", {scan_integer_text, 0}, {scan_integer_format, 0}, {scan_integer_values, 0}, {scan_integer_values, 4}, {scan_integer_values, 8}, {scan_integer_values, 12}, 1, 48, 8},
    {"0x10", {scan_integer_text, 0}, {scan_integer_format, 0}, {scan_integer_values, 0}, {scan_integer_values, 4}, {scan_integer_values, 8}, {scan_integer_values, 12}, 1, 56, 8},
    {"empty", {scan_integer_text, 0}, {scan_integer_format, 0}, {scan_integer_values, 0}, {scan_integer_values, 4}, {scan_integer_values, 8}, {scan_integer_values, 12}, -1, 64, 0},
    {"12 + 6", {scan_integer_text, 0}, {scan_integer_format, 0}, {scan_integer_values, 0}, {scan_integer_values, 4}, {scan_integer_values, 8}, {scan_integer_values, 12}, 1, 64, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScanIntegerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ScanIntegerChange scan_integer_changes[] = {
    {scan_integer_values, 0, 0xff},
    {scan_integer_values, 1, 0xff},
    {scan_integer_values, 2, 0xff},
    {scan_integer_values, 3, 0xff},
    {scan_integer_values, 4, 0x0d},
    {scan_integer_values, 5, 0x00},
    {scan_integer_values, 6, 0x00},
    {scan_integer_values, 7, 0x00},
    {scan_integer_values, 8, 0x02},
    {scan_integer_values, 9, 0x00},
    {scan_integer_values, 10, 0x00},
    {scan_integer_values, 11, 0x00},
    {scan_integer_values, 12, 0x19},
    {scan_integer_values, 13, 0x00},
    {scan_integer_values, 14, 0x00},
    {scan_integer_values, 15, 0x00},
    {scan_integer_values, 0, 0x00},
    {scan_integer_values, 1, 0x00},
    {scan_integer_values, 2, 0x00},
    {scan_integer_values, 3, 0x00},
    {scan_integer_values, 4, 0x03},
    {scan_integer_values, 5, 0x00},
    {scan_integer_values, 6, 0x00},
    {scan_integer_values, 7, 0x00},
    {scan_integer_values, 8, 0x00},
    {scan_integer_values, 9, 0x00},
    {scan_integer_values, 10, 0x00},
    {scan_integer_values, 11, 0x00},
    {scan_integer_values, 12, 0x06},
    {scan_integer_values, 13, 0x00},
    {scan_integer_values, 14, 0x00},
    {scan_integer_values, 15, 0x00},
    {scan_integer_values, 0, 0x00},
    {scan_integer_values, 1, 0x00},
    {scan_integer_values, 2, 0x00},
    {scan_integer_values, 3, 0x80},
    {scan_integer_values, 4, 0x0b},
    {scan_integer_values, 5, 0x00},
    {scan_integer_values, 6, 0x00},
    {scan_integer_values, 7, 0x00},
    {scan_integer_values, 8, 0xff},
    {scan_integer_values, 9, 0xff},
    {scan_integer_values, 10, 0xff},
    {scan_integer_values, 11, 0x7f},
    {scan_integer_values, 12, 0x16},
    {scan_integer_values, 13, 0x00},
    {scan_integer_values, 14, 0x00},
    {scan_integer_values, 15, 0x00},
    {scan_integer_values, 0, 0x03},
    {scan_integer_values, 1, 0x00},
    {scan_integer_values, 2, 0x00},
    {scan_integer_values, 3, 0x00},
    {scan_integer_values, 4, 0x03},
    {scan_integer_values, 5, 0x00},
    {scan_integer_values, 6, 0x00},
    {scan_integer_values, 7, 0x00},
    {scan_integer_values, 0, 0x00},
    {scan_integer_values, 1, 0x00},
    {scan_integer_values, 2, 0x00},
    {scan_integer_values, 3, 0x00},
    {scan_integer_values, 4, 0x01},
    {scan_integer_values, 5, 0x00},
    {scan_integer_values, 6, 0x00},
    {scan_integer_values, 7, 0x00},
    {scan_integer_values, 0, 0x0c},
    {scan_integer_values, 1, 0x00},
    {scan_integer_values, 2, 0x00},
    {scan_integer_values, 3, 0x00},
    {scan_integer_values, 4, 0x02},
    {scan_integer_values, 5, 0x00},
    {scan_integer_values, 6, 0x00},
    {scan_integer_values, 7, 0x00},
};
// End of reference cases tjtjttrmxw.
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
