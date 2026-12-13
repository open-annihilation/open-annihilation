// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A zero-count stub, one placed unit, a name-record table, negative counts,
// and the refusals.

#include "oa/formats/crt.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace {

using oa::formats::crt::ErrorCode;
namespace layout = oa::formats::crt::layout;

void put32(std::vector<uint8_t>& bytes, std::size_t at, uint32_t value) {
    bytes[at] = static_cast<uint8_t>(value);
    bytes[at + 1] = static_cast<uint8_t>(value >> 8U);
    bytes[at + 2] = static_cast<uint8_t>(value >> 16U);
    bytes[at + 3] = static_cast<uint8_t>(value >> 24U);
}

void append32(std::vector<uint8_t>& bytes, uint32_t value) {
    const auto at = bytes.size();
    bytes.resize(at + 4);
    put32(bytes, at, value);
}

std::vector<uint8_t> signature() {
    std::vector<uint8_t> bytes;
    append32(bytes, layout::signature);
    return bytes;
}

void test_stub() {
    auto bytes = signature();
    append32(bytes, 0);
    append32(bytes, 0);
    append32(bytes, 9);
    for (int player = 0; player < 9; ++player)
        append32(bytes, 0);
    append32(bytes, 0);
    OA_CHECK(bytes.size() == 56);
    const auto result = oa::formats::crt::parse(bytes);
    OA_CHECK(result.ok());
    if (!result.ok())
        return;
    OA_CHECK(result.scenario->leading_count == 0);
    OA_CHECK(result.scenario->units.empty());
    OA_CHECK(result.scenario->players.size() == 9);
    OA_CHECK(result.scenario->triggers.empty());
}

void test_one_unit() {
    auto bytes = signature();
    append32(bytes, 0);
    append32(bytes, 1);
    const auto unit_at = bytes.size();
    bytes.resize(unit_at + layout::unit_record_bytes);
    const char type[] = "FOOT";
    for (std::size_t index = 0; type[index] != 0; ++index)
        bytes[unit_at + index] = static_cast<uint8_t>(type[index]);
    put32(bytes, unit_at + layout::unit_cell_x, 0x00020003U);
    put32(bytes, unit_at + layout::unit_cell_z, 0x00040005U);
    const auto result = oa::formats::crt::parse(bytes);
    OA_CHECK(result.ok());
    if (!result.ok())
        return;
    OA_CHECK(result.scenario->units.size() == 1);
    OA_CHECK(result.scenario->players.empty());
    const auto& unit = result.scenario->units[0];
    OA_CHECK(unit.type_name == "FOOT");
    OA_CHECK(unit.instance_name.empty());
    OA_CHECK(unit.cell_x == 3);
    OA_CHECK(unit.cell_z == 5);
    OA_CHECK(unit.fields[0] == 0x00020003U);
    OA_CHECK(unit.fields[2] == 0x00040005U);
}

void test_name_records() {
    auto bytes = signature();
    append32(bytes, 1);
    const auto name_at = bytes.size();
    bytes.resize(name_at + layout::name_record_bytes);
    const char name[] = "VERBALL";
    for (std::size_t index = 0; name[index] != 0; ++index)
        bytes[name_at + index] = static_cast<uint8_t>(name[index]);
    put32(bytes, name_at + layout::name_text_bytes, 100);
    put32(bytes, name_at + layout::name_text_bytes + 4, 0);
    put32(bytes, name_at + layout::name_text_bytes + 8, 0);
    put32(bytes, name_at + layout::name_text_bytes + 12, 0);
    append32(bytes, 1);
    const auto unit_at = bytes.size();
    bytes.resize(unit_at + layout::unit_record_bytes);
    const char type[] = "FOOT";
    for (std::size_t index = 0; type[index] != 0; ++index)
        bytes[unit_at + index] = static_cast<uint8_t>(type[index]);
    put32(bytes, unit_at + layout::unit_cell_x, 0x00020003U);
    put32(bytes, unit_at + layout::unit_cell_z, 0x00040005U);
    append32(bytes, 0x00ffffffU);
    const auto result = oa::formats::crt::parse(bytes);
    OA_CHECK(result.ok());
    if (!result.ok())
        return;
    OA_CHECK(result.scenario->leading_count == 1);
    OA_CHECK(result.scenario->names.size() == 1);
    const auto& record = result.scenario->names[0];
    OA_CHECK(record.name == "VERBALL");
    OA_CHECK(record.words[0] == 100);
    OA_CHECK(record.words[1] == 0);
    OA_CHECK(record.words[2] == 0);
    OA_CHECK(record.words[3] == 0);
    OA_CHECK(result.scenario->units.size() == 1);
    OA_CHECK(result.scenario->units[0].type_name == "FOOT");
    OA_CHECK(result.scenario->units[0].cell_x == 3);
    OA_CHECK(result.scenario->units[0].cell_z == 5);
    OA_CHECK(result.scenario->players.empty());
    OA_CHECK(result.scenario->triggers.empty());
}

void test_negative_counts() {
    auto names = signature();
    append32(names, 0xffffffffU);
    append32(names, 0);
    const auto skipped_names = oa::formats::crt::parse(names);
    OA_CHECK(skipped_names.ok());
    if (skipped_names.ok()) {
        OA_CHECK(skipped_names.scenario->leading_count == 0xffffffffU);
        OA_CHECK(skipped_names.scenario->names.empty());
        OA_CHECK(skipped_names.scenario->units.empty());
    }

    auto units = signature();
    append32(units, 0);
    append32(units, 0xffffffffU);
    units.push_back(1);
    const auto skipped_units = oa::formats::crt::parse(units);
    OA_CHECK(skipped_units.ok());
    if (skipped_units.ok()) {
        OA_CHECK(skipped_units.scenario->names.empty());
        OA_CHECK(skipped_units.scenario->units.empty());
        OA_CHECK(skipped_units.scenario->players.empty());
    }
}

void test_unreadable_tail() {
    auto bytes = signature();
    append32(bytes, 0);
    append32(bytes, 0);
    append32(bytes, 0x00ffffffU);
    const auto result = oa::formats::crt::parse(bytes);
    OA_CHECK(result.ok());
    if (!result.ok())
        return;
    OA_CHECK(result.scenario->units.empty());
    OA_CHECK(result.scenario->players.empty());
}

void test_refusals() {
    const auto wrong = oa::formats::crt::parse(std::vector<uint8_t>{1, 2, 3, 4});
    OA_CHECK(!wrong.ok() && wrong.error && wrong.error->code == ErrorCode::bad_signature);

    auto huge = signature();
    append32(huge, 0);
    append32(huge, 0x00ffffffU);
    const auto units = oa::formats::crt::parse(huge);
    OA_CHECK(!units.ok() && units.error && units.error->code == ErrorCode::count_limit);

    auto short_unit = signature();
    append32(short_unit, 0);
    append32(short_unit, 1);
    const auto missing = oa::formats::crt::parse(short_unit);
    OA_CHECK(!missing.ok() && missing.error && missing.error->code == ErrorCode::truncated);

    auto names = signature();
    append32(names, 3);
    const auto short_names = oa::formats::crt::parse(names);
    OA_CHECK(
        !short_names.ok() && short_names.error && short_names.error->code == ErrorCode::truncated
    );
}

} // namespace

int main() {
    test_stub();
    test_one_unit();
    test_name_records();
    test_negative_counts();
    test_unreadable_tail();
    test_refusals();
    return oa::test::check_exit_status();
}
