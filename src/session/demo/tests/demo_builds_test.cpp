// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Builds read from a small recording: the line a start and a finish give,
// a unit table that is not the recording's, and a stream cut off mid-record.

#include "oa/formats/tad.hpp"
#include "oa/netgame/records.hpp"
#include "oa/session/demo.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace tad = oa::formats::tad;
namespace demo = oa::session::demo;
using Bytes = std::vector<uint8_t>;

void put16(Bytes& out, uint16_t value) {
    out.push_back(static_cast<uint8_t>(value));
    out.push_back(static_cast<uint8_t>(value >> 8U));
}

void put32(Bytes& out, uint32_t value) {
    put16(out, static_cast<uint16_t>(value));
    put16(out, static_cast<uint16_t>(value >> 16U));
}

template <typename Record>
Bytes encoded_record(const Record& record) {
    uint8_t bytes[64]{};
    std::size_t written = 0;
    const auto error = oa::netgame::encode_record(record, bytes, sizeof bytes, &written);
    OA_CHECK(error == oa::netgame::WireError::ok);
    return Bytes(bytes, bytes + written);
}

struct Made {
    Bytes bytes{};
    std::size_t second_packet{};
};

Made recording() {
    Bytes checks;
    checks.push_back(tad::unit_check_type);
    checks.push_back(0x02);
    put32(checks, 0);
    put32(checks, 0x1000U);
    put32(checks, 0);

    oa::netgame::UnitCreatedRecord created{};
    created.unit_def_index = 1;
    created.unit_index = 1;
    created.position[0] = 3 << 16;
    created.position[2] = 4 << 16;
    const Bytes created_bytes = encoded_record(created);
    const Bytes link_bytes = encoded_record(oa::netgame::BuilderLinkRecord{1, 1});
    Bytes payload{tad::payload_marker};
    payload.insert(payload.end(), created_bytes.begin(), created_bytes.end());
    payload.insert(payload.end(), link_bytes.begin(), link_bytes.end());
    const Bytes marker{tad::payload_marker};
    const Bytes status{tad::payload_marker};

    tad::Demo demo_file;
    demo_file.version = tad::supported_version;
    demo_file.max_units = 10;
    demo_file.map_name = "Ridge";
    demo_file.players = {{0, static_cast<uint8_t>(tad::RecordedSide::arm), 1, "alpha"}};
    demo_file.statuses = {{1, status}};
    demo_file.unit_checks = checks;
    demo_file.packets = {
        {0, 100, 0, 1, payload},
        {0, 50, 0, 1, marker},
    };
    const tad::WriteResult written = tad::write(demo_file);
    OA_CHECK(written.ok());
    const auto parsed = tad::parse(written.bytes);
    OA_CHECK(parsed.ok() && parsed.demo->packets.size() == 2);
    Made made;
    if (parsed.ok() && parsed.demo->packets.size() == 2)
        made.second_packet = parsed.demo->packets[1].offset;
    made.bytes = written.bytes;
    return made;
}

std::vector<demo::BuildUnitType> table_of(uint32_t hash, std::string name) {
    demo::BuildUnitType empty{};
    demo::BuildUnitType mex{};
    mex.fbi_hash = hash;
    mex.name = std::move(name);
    return {empty, mex};
}

void show(std::string_view label, const demo::BuildReport& report, std::string_view text) {
    std::fprintf(
        stderr,
        "%s refusal: %s\n%s",
        std::string(label).c_str(),
        report.refusal.c_str(),
        std::string(text).c_str()
    );
}

void builds_of_one_unit() {
    const Made made = recording();
    const auto table = table_of(0x1000U, "MEX");
    const demo::BuildReport report = demo::demo_list_builds(made.bytes, table);
    const std::string text = demo::demo_builds_text(report, false);
    constexpr std::string_view line =
        "start 1 finish 2 player 0 unit 1 builder 1 type MEX x 3 z 4\n";
    if (text.find(line) == std::string::npos || report.builds.size() != 1)
        show("builds", report, text);
    OA_CHECK(report.refusal.empty());
    OA_CHECK(!report.truncated);
    OA_CHECK(report.map == "Ridge");
    OA_CHECK(report.length_ms == 150);
    OA_CHECK(report.builds.size() == 1);
    OA_CHECK(text.find("map Ridge\n") != std::string::npos);
    OA_CHECK(text.find("player 0 arm 0 alpha\n") != std::string::npos);
    OA_CHECK(text.find(line) != std::string::npos);
}

void refused_unit_table() {
    const Made made = recording();
    const auto table = table_of(0x1U, "MEX");
    const demo::BuildReport report = demo::demo_list_builds(made.bytes, table);
    const std::string text = demo::demo_builds_text(report, false);
    if (!report.table_mismatch || !report.builds.empty())
        show("refused", report, text);
    OA_CHECK(report.table_mismatch);
    OA_CHECK(report.builds.empty());
    OA_CHECK(text.empty());
    OA_CHECK(
        report.refusal.find(
            "demo playback needs the recording's unit definitions: demo unit table: "
            "1 recorded, 0 matched, 1 missing, 1 extra here (MEX)"
        ) != std::string::npos
    );
}

void feature_removed_on_finish() {
    const Made made = recording();
    auto table = table_of(0x1000U, "MEX");
    table[1].feature = true;
    const demo::BuildReport report = demo::demo_list_builds(made.bytes, table);
    const std::string text = demo::demo_builds_text(report, false);
    constexpr std::string_view line =
        "start 1 finish - player 0 unit 1 builder 1 type MEX x 3 z 4\n";
    if (text.find(line) == std::string::npos || report.builds.size() != 1)
        show("feature", report, text);
    OA_CHECK(report.refusal.empty());
    OA_CHECK(report.builds.size() == 1);
    if (report.builds.size() == 1) {
        OA_CHECK(!report.builds[0].finish_tick.has_value());
        OA_CHECK(report.builds[0].builder == 1);
    }
    OA_CHECK(text.find(line) != std::string::npos);
}

void cut_mid_record() {
    Made made = recording();
    OA_CHECK(made.second_packet > 2 && made.second_packet < made.bytes.size());
    made.bytes.resize(made.second_packet + 2);
    const auto table = table_of(0x1000U, "MEX");
    const demo::BuildReport report = demo::demo_list_builds(made.bytes, table);
    const std::string text = demo::demo_builds_text(report, false);
    const std::string cut = "truncated at offset " + std::to_string(made.second_packet) + "\n";
    if (!report.truncated || text.find(cut) == std::string::npos)
        show("cut", report, text);
    OA_CHECK(report.refusal.empty());
    OA_CHECK(report.truncated);
    OA_CHECK(report.truncated_at == made.second_packet);
    OA_CHECK(report.builds.size() == 1);
    if (report.builds.size() == 1) {
        OA_CHECK(report.builds[0].start_tick == 1);
        OA_CHECK(report.builds[0].finish_tick == 2U);
    }
    OA_CHECK(text.find(cut) != std::string::npos);
    OA_CHECK(text.find("start 1 finish 2") != std::string::npos);
}

} // namespace

int main() {
    builds_of_one_unit();
    refused_unit_table();
    feature_removed_on_finish();
    cut_mid_record();
    if (oa::test::failed_checks() == 0)
        std::printf("demo-builds: ok\n");
    return oa::test::check_exit_status();
}
