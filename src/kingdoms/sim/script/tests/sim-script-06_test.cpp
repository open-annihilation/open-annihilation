// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The script-file group declares no routine. A Kingdoms file is version 6,
// and the shared reader does that only when asked. These bytes name two
// scripts, two pieces and two strings, and a later version is refused.

#include "oa/kingdoms/sim/script.hpp"

#include "oa/formats/cob.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

constexpr std::size_t image_bytes = 160;
constexpr uint32_t code_at = 52;
constexpr uint32_t entry_at = 64;
constexpr uint32_t script_names_at = 72;
constexpr uint32_t piece_names_at = 80;
constexpr uint32_t string_at = 88;
constexpr uint32_t pool = 96;

void put32(std::array<uint8_t, image_bytes>& bytes, std::size_t offset, uint32_t value) {
    bytes[offset] = static_cast<uint8_t>(value);
    bytes[offset + 1] = static_cast<uint8_t>(value >> 8);
    bytes[offset + 2] = static_cast<uint8_t>(value >> 16);
    bytes[offset + 3] = static_cast<uint8_t>(value >> 24);
}

void put_text(std::array<uint8_t, image_bytes>& bytes, std::size_t offset, const char* text) {
    const auto length = std::strlen(text);
    for (std::size_t i = 0; i < length; ++i)
        bytes[offset + i] = static_cast<uint8_t>(text[i]);
}

/// A script image whose tables sit where a version 6 file puts them.
/// `version` is the first word. `string_count` is the word after the string
/// table offset; a version below 5 does not read either word.
std::array<uint8_t, image_bytes> script_image(uint32_t version, uint32_t string_count) {
    std::array<uint8_t, image_bytes> bytes{};
    put32(bytes, 0, version);
    put32(bytes, 4, 2);
    put32(bytes, 8, 2);
    put32(bytes, 12, 3);
    put32(bytes, 16, 4);
    put32(bytes, 20, 0);
    put32(bytes, 24, entry_at);
    put32(bytes, 28, script_names_at);
    put32(bytes, 32, piece_names_at);
    put32(bytes, 36, code_at);
    put32(bytes, 40, pool);
    put32(bytes, 44, string_at);
    put32(bytes, 48, string_count);
    put32(bytes, code_at, 0x10001000U);
    put32(bytes, code_at + 4, 0x10002002U);
    put32(bytes, code_at + 8, 0x10003000U);
    put32(bytes, entry_at, 0);
    put32(bytes, entry_at + 4, 2);
    put32(bytes, script_names_at, 96);
    put32(bytes, script_names_at + 4, 99);
    put32(bytes, piece_names_at, 104);
    put32(bytes, piece_names_at + 4, 109);
    put32(bytes, string_at, 116);
    put32(bytes, string_at + 4, 121);
    put_text(bytes, 96, "Go");
    put_text(bytes, 99, "Stop");
    put_text(bytes, 104, "base");
    put_text(bytes, 109, "turret");
    put_text(bytes, 116, "boom");
    put_text(bytes, 121, "hit");
    return bytes;
}

oa::formats::cob::ParseLimits kingdoms_rules() {
    auto limits = oa::formats::cob::ParseLimits{};
    limits.rules = oa::formats::cob::Rules::kingdoms;
    return limits;
}

void expect_body(const oa::formats::cob::CobProgram& program, bool with_strings) {
    OA_CHECK(program.header.script_count == 2);
    OA_CHECK(program.header.piece_count == 2);
    OA_CHECK(program.header.static_variable_count == 4);
    OA_CHECK(program.header.sound_count == 0);
    OA_CHECK(program.code.size() == 3);
    OA_CHECK(program.code[0] == 0x10001000U);
    OA_CHECK(program.code[1] == 0x10002002U);
    OA_CHECK(program.code[2] == 0x10003000U);
    OA_CHECK(program.entry_points.size() == 2);
    OA_CHECK(program.entry_points[0] == 0);
    OA_CHECK(program.entry_points[1] == 2);
    OA_CHECK(program.scripts.size() == 2);
    OA_CHECK(program.scripts[0].name == "Go");
    OA_CHECK(program.scripts[0].entry_word == 0);
    OA_CHECK(program.scripts[1].name == "Stop");
    OA_CHECK(program.scripts[1].entry_word == 2);
    OA_CHECK(program.piece_names.size() == 2);
    OA_CHECK(program.piece_names[0] == "base");
    OA_CHECK(program.piece_names[1] == "turret");
    if (with_strings) {
        OA_CHECK(program.header.string_count == 2);
        OA_CHECK(program.header.string_table_offset == string_at);
        OA_CHECK(program.strings.size() == 2);
        OA_CHECK(program.strings[0] == "boom");
        OA_CHECK(program.strings[1] == "hit");
    } else {
        OA_CHECK(program.header.string_count == 0);
        OA_CHECK(program.header.string_table_offset == 0);
        OA_CHECK(program.strings.empty());
    }
}

} // namespace

void check_program() {
    using namespace oa::kingdoms::sim::script::program;
    using oa::formats::cob::ParseLimits;
    using oa::formats::cob::Rules;
    using oa::formats::cob::parse_cob;
    using oa::formats::cob::version_kingdoms;
    using oa::formats::cob::version_ta;
    std::printf("version_kingdoms=%u\n", version_kingdoms);
    OA_CHECK(not_implemented_routines().empty());
    OA_CHECK(version_kingdoms == 6);
    OA_CHECK(version_kingdoms != version_ta);
    OA_CHECK(ParseLimits{}.rules == Rules::total_annihilation);
    OA_CHECK(Rules::kingdoms != Rules::total_annihilation);

    const auto rules = kingdoms_rules();
    const auto version_six = script_image(6, 2);
    const auto kingdoms = parse_cob(version_six, rules);
    OA_CHECK(kingdoms.ok());
    OA_CHECK(kingdoms.value->header.version_signature == 6);
    expect_body(*kingdoms.value, true);
    std::printf(
        "identity=%u strings=%zu\n",
        kingdoms.value->file_hash,
        kingdoms.value->strings.size()
    );

    // The same bytes, asked as the other game, keep the code and the names
    // and do not read the two words after the header.
    const auto other = parse_cob(version_six);
    OA_CHECK(other.ok());
    OA_CHECK(other.value->header.version_signature == 6);
    expect_body(*other.value, false);

    const auto version_five = parse_cob(script_image(5, 2), rules);
    OA_CHECK(version_five.ok());
    OA_CHECK(version_five.value->header.version_signature == 5);
    expect_body(*version_five.value, true);

    const auto version_four = parse_cob(script_image(4, 2), rules);
    OA_CHECK(version_four.ok());
    OA_CHECK(version_four.value->header.version_signature == 4);
    expect_body(*version_four.value, false);

    // A version word with the high bit set is not above 6, so the file loads
    // and the two words after the header are not a string table.
    const auto high_bit = parse_cob(script_image(0xFFFFFFFFU, 2), rules);
    OA_CHECK(high_bit.ok());
    OA_CHECK(high_bit.value->header.version_signature == 0xFFFFFFFFU);
    expect_body(*high_bit.value, false);

    const auto version_seven = parse_cob(script_image(7, 2), rules);
    OA_CHECK(!version_seven.ok());
    OA_CHECK(version_seven.error.code == oa::base::bytes::DecodeCode::unsupported_version);
    OA_CHECK(version_seven.error.offset == 0);
    const auto seven_other = parse_cob(script_image(7, 2));
    OA_CHECK(seven_other.ok());
    OA_CHECK(seven_other.value->header.version_signature == 7);
    expect_body(*seven_other.value, false);
}
