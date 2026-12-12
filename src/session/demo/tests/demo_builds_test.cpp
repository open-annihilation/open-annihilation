// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Builds read from a small recording: the line a start and a finish give,
// a unit table that is not the recording's, and a stream cut off mid-record.

#include "oa/formats/tad.hpp"
#include "oa/netgame/records.hpp"
#include "oa/session/demo.hpp"
#include "oa/session/demo/builds.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iterator>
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
    std::size_t first_packet{};
    std::size_t second_packet{};
};

Made recording(std::string name = "alpha", Bytes leading = {}) {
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
    demo_file.players = {{0, static_cast<uint8_t>(tad::RecordedSide::arm), 1, std::move(name)}};
    demo_file.statuses = {{1, status}};
    demo_file.unit_checks = checks;
    if (!leading.empty())
        demo_file.packets.push_back({0, 100, 0, 1, std::move(leading)});
    demo_file.packets.push_back({0, 100, 0, 1, payload});
    demo_file.packets.push_back({0, 50, 0, 1, marker});
    const tad::WriteResult written = tad::write(demo_file);
    OA_CHECK(written.ok());
    const auto parsed = tad::parse(written.bytes);
    OA_CHECK(parsed.ok() && parsed.demo->packets.size() == demo_file.packets.size());
    Made made;
    if (parsed.ok() && parsed.demo->packets.size() >= 2) {
        made.first_packet = parsed.demo->packets.front().offset;
        made.second_packet = parsed.demo->packets[1].offset;
    }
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
    const std::string json = demo::demo_builds_text(report, true);
    const std::string json_cut =
        "{\"kind\":\"truncated\",\"offset\":" + std::to_string(made.second_packet) + "}";
    OA_CHECK(json.find(json_cut) != std::string::npos);
    OA_CHECK(json.find("truncated at offset") == std::string::npos);
    OA_CHECK(json.find("{\"kind\":\"header\"") == 0);
    OA_CHECK(json.find("{\"kind\":\"build\"") != std::string::npos);
}

// The offset is the packet reader's own cut, the chunk whose length is missing. A length that is
// present and below 2 is a bad chunk, so the same file refuses and keeps no builds.
void short_chunk_is_refused() {
    Made made = recording();
    OA_CHECK(made.second_packet + 1 < made.bytes.size());
    made.bytes[made.second_packet] = 1;
    made.bytes[made.second_packet + 1] = 0;
    const auto table = table_of(0x1000U, "MEX");
    const demo::BuildReport report = demo::demo_list_builds(made.bytes, table);
    if (report.truncated ||
        report.refusal.find("packet: chunk length below 2") == std::string::npos)
        show("short", report, {});
    OA_CHECK(!report.truncated);
    OA_CHECK(report.builds.empty());
    OA_CHECK(report.refusal.find("packet: chunk length below 2") != std::string::npos);
}

// A sender tick of 0x7fffffff is due far past the ticks already reached. The read refuses at once
// and names that tick, rather than walking towards it.
void sender_tick_past_the_clock_is_refused() {
    Bytes leading{tad::payload_marker};
    leading.push_back(static_cast<uint8_t>(tad::RecordType::tick_base));
    put32(leading, 0x7fffffffU);
    leading.push_back(static_cast<uint8_t>(tad::RecordType::empty_tick));
    const Made made = recording("alpha", std::move(leading));
    const auto table = table_of(0x1000U, "MEX");
    const demo::BuildReport report = demo::demo_list_builds(made.bytes, table);
    const std::string due = "is due at tick 2147483647";
    const std::string where = "frame at offset " + std::to_string(made.first_packet);
    // The first tick the walk reaches, plus one hour. Refusing here means the walk did not start.
    const std::string allowed = "past tick 108001 which the recording's ticks allow";
    if (report.refusal.find(where) == std::string::npos ||
        report.refusal.find(due) == std::string::npos ||
        report.refusal.find(allowed) == std::string::npos)
        show("clock", report, {});
    OA_CHECK(report.builds.empty());
    OA_CHECK(!report.truncated);
    OA_CHECK(report.refusal.find(where) != std::string::npos);
    OA_CHECK(report.refusal.find(due) != std::string::npos);
    OA_CHECK(report.refusal.find(allowed) != std::string::npos);
}

// Packet delays of 1 ms while sender ticks run into the thousands. Each build is its own
// packet, as a recording keeps every record but a unit state, and follows the empty tick that
// names its sender tick. The wall clock is a few milliseconds; every build is still read.
void fast_recording_reads_every_build() {
    auto empty_at = [](uint32_t tick) {
        Bytes payload{tad::payload_marker};
        payload.push_back(static_cast<uint8_t>(tad::RecordType::tick_base));
        put32(payload, tick);
        payload.push_back(static_cast<uint8_t>(tad::RecordType::empty_tick));
        return payload;
    };
    auto built_at = [](uint16_t unit) {
        oa::netgame::UnitCreatedRecord created{};
        created.unit_def_index = 1;
        created.unit_index = unit;
        created.position[0] = static_cast<int32_t>(unit) << 16;
        created.position[2] = 4 << 16;
        const Bytes created_bytes = encoded_record(created);
        const Bytes link_bytes = encoded_record(oa::netgame::BuilderLinkRecord{unit, unit});
        Bytes payload{tad::payload_marker};
        payload.insert(payload.end(), created_bytes.begin(), created_bytes.end());
        payload.insert(payload.end(), link_bytes.begin(), link_bytes.end());
        return payload;
    };

    Bytes checks;
    checks.push_back(tad::unit_check_type);
    checks.push_back(0x02);
    put32(checks, 0);
    put32(checks, 0x1000U);
    put32(checks, 0);
    const Bytes status{tad::payload_marker};
    tad::Demo demo_file;
    demo_file.version = tad::supported_version;
    demo_file.max_units = 10;
    demo_file.map_name = "Ridge";
    demo_file.players = {{0, static_cast<uint8_t>(tad::RecordedSide::arm), 1, "alpha"}};
    demo_file.statuses = {{1, status}};
    demo_file.unit_checks = checks;
    constexpr uint32_t ticks[] = {1000u, 2500u, 4000u};
    // The packet spans view these vectors, so they have to outlive the write.
    std::array<Bytes, 6> held{};
    for (std::size_t index = 0; index < std::size(ticks); ++index) {
        held[index * 2] = empty_at(ticks[index]);
        held[index * 2 + 1] = built_at(static_cast<uint16_t>(index + 1));
        demo_file.packets.push_back({0, 1, 0, 1, held[index * 2]});
        demo_file.packets.push_back({0, 1, 0, 1, held[index * 2 + 1]});
    }
    const tad::WriteResult written = tad::write(demo_file);
    OA_CHECK(written.ok());
    const auto table = table_of(0x1000U, "MEX");
    const demo::BuildReport report = demo::demo_list_builds(written.bytes, table);
    const std::string text = demo::demo_builds_text(report, false);
    if (!report.refusal.empty() || report.builds.size() != 3)
        show("fast", report, text);
    OA_CHECK(report.refusal.empty());
    OA_CHECK(!report.truncated);
    OA_CHECK(report.length_ms == 6);
    OA_CHECK(report.builds.size() == 3);
    if (report.builds.size() == 3) {
        for (std::size_t index = 0; index < std::size(ticks); ++index) {
            const demo::BuildLine& line = report.builds[index];
            OA_CHECK(line.unit == static_cast<uint16_t>(index + 1));
            OA_CHECK(line.start_tick == ticks[index]);
            OA_CHECK(line.finish_tick == ticks[index] + 1u);
            const std::string expected = "start " + std::to_string(ticks[index]) + " finish " +
                                         std::to_string(ticks[index] + 1u) + " player 0 unit " +
                                         std::to_string(index + 1) + " builder " +
                                         std::to_string(index + 1) + " type MEX x " +
                                         std::to_string(index + 1) + " z 4\n";
            OA_CHECK(text.find(expected) != std::string::npos);
        }
    }
}

// Playback admits route batches only when the recording holds one. This reader does not apply
// them, so the file is refused in the tool's own words.
void route_batches_are_refused() {
    Bytes leading{tad::payload_marker, 0xe5};
    put16(leading, 16);
    put32(leading, 1);
    put32(leading, 0);
    put32(leading, 0);
    leading.push_back(0);
    const Made made = recording("alpha", std::move(leading));
    const auto table = table_of(0x1000U, "MEX");
    const demo::BuildReport report = demo::demo_list_builds(made.bytes, table);
    if (report.refusal != "route batches are not read as builds")
        show("routes", report, {});
    OA_CHECK(report.refusal == "route batches are not read as builds");
    OA_CHECK(report.refusal.find("demo playback:") != 0);
    OA_CHECK(report.builds.empty());
    OA_CHECK(!report.truncated);
}

void loading_record_before_create() {
    Bytes leading{tad::payload_marker};
    leading.push_back(static_cast<uint8_t>(oa::netgame::RecordType::game_start));
    leading.push_back(static_cast<uint8_t>(oa::netgame::RecordType::probe));
    const Made made = recording("alpha", std::move(leading));
    const auto table = table_of(0x1000U, "MEX");
    const demo::BuildReport report = demo::demo_list_builds(made.bytes, table);
    const std::string text = demo::demo_builds_text(report, false);
    constexpr std::string_view line =
        "start 2 finish 3 player 0 unit 1 builder 1 type MEX x 3 z 4\n";
    if (text.find(line) == std::string::npos || report.builds.size() != 1)
        show("loading", report, text);
    OA_CHECK(report.refusal.empty());
    OA_CHECK(report.builds.size() == 1);
    if (report.builds.size() == 1) {
        OA_CHECK(report.builds[0].start_tick == 2);
        OA_CHECK(report.builds[0].finish_tick == 3U);
    }
    OA_CHECK(text.find(line) != std::string::npos);
}

void not_a_recording() {
    const auto table = table_of(0x1000U, "MEX");
    const demo::BuildReport empty = demo::demo_list_builds(std::span<const uint8_t>{}, table);
    OA_CHECK(empty.refusal == "not a TA recording");
    OA_CHECK(!empty.truncated);
    OA_CHECK(empty.builds.empty());
    const Bytes random(5000, static_cast<uint8_t>(0x11));
    const demo::BuildReport noise = demo::demo_list_builds(random, table);
    OA_CHECK(noise.refusal == "not a TA recording");
    OA_CHECK(!noise.truncated);

    Made made = recording();
    OA_CHECK(made.first_packet > 16);
    made.bytes.resize(made.first_packet / 2);
    const demo::BuildReport head = demo::demo_list_builds(made.bytes, table);
    if (head.refusal.find("the recording's header is cut off at offset ") != 0)
        show("head", head, {});
    OA_CHECK(head.refusal.find("the recording's header is cut off at offset ") == 0);
    OA_CHECK(!head.truncated);
    OA_CHECK(head.builds.empty());

    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "oa-d06-replay-builds";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directory(dir);
    const demo::BuildReport missing = demo::demo_list_builds(dir / "missing.tad", table);
    OA_CHECK(missing.refusal.find("cannot open ") == 0);
    OA_CHECK(missing.refusal.find("missing.tad") != std::string::npos);
    OA_CHECK(!missing.truncated);
    const demo::BuildReport folder = demo::demo_list_builds(dir, table);
    OA_CHECK(folder.refusal.find("not a TA recording: ") == 0);
    OA_CHECK(!folder.truncated);
    std::filesystem::remove_all(dir);
}

void windows_1252_name() {
    const Made made = recording(std::string("caf\xE9"));
    const auto table = table_of(0x1000U, "MEX");
    const demo::BuildReport report = demo::demo_list_builds(made.bytes, table);
    const std::string text = demo::demo_builds_text(report, false);
    const std::string json = demo::demo_builds_text(report, true);
    const std::string cafe = "caf\xC3\xA9";
    if (text.find(cafe) == std::string::npos || json.find(cafe) == std::string::npos)
        show("name", report, text + json);
    OA_CHECK(report.refusal.empty());
    OA_CHECK(report.players.size() == 1);
    if (report.players.size() == 1)
        OA_CHECK(report.players[0].name == cafe);
    OA_CHECK(text.find("player 0 arm 0 " + cafe + "\n") != std::string::npos);
    OA_CHECK(json.find("\"name\":\"" + cafe + "\"") != std::string::npos);
    OA_CHECK(json.find('\xE9') == std::string::npos);
}

void same_unit_table_verdict() {
    const Made made = recording();
    std::string error;
    demo::DemoPlayback playback;
    const bool loaded = demo::demo_load(&playback, made.bytes, &error);
    if (!loaded)
        std::fprintf(stderr, "demo_load: %s\n", error.c_str());
    OA_CHECK(loaded);
    const auto table = table_of(0x1U, "MEX");
    const std::vector<uint32_t> keys{table[1].fbi_hash};
    std::vector<std::size_t> extra;
    const demo::UnitTableCheck check = demo::demo_check_unit_table(playback, keys, &extra);
    std::vector<std::string> names;
    for (const std::size_t index : extra) {
        const demo::BuildUnitType& type = table[index + 1];
        names.push_back(type.name.empty() ? std::to_string(index + 1) : type.name);
    }
    const demo::UnitTableText sentence = demo::demo_unit_table_text(check, names);
    const demo::BuildReport report = demo::demo_list_builds(made.bytes, table);
    if (report.refusal != sentence.refusal || report.table_mismatch == check.identical)
        std::fprintf(
            stderr, "list: %s\ncheck: %s\n", report.refusal.c_str(), sentence.refusal.c_str()
        );
    OA_CHECK(report.table_mismatch == !check.identical);
    OA_CHECK(report.refusal == sentence.refusal);
    OA_CHECK(sentence.refusal.find("(MEX)") != std::string::npos);
}

} // namespace

int main() {
    builds_of_one_unit();
    refused_unit_table();
    feature_removed_on_finish();
    cut_mid_record();
    short_chunk_is_refused();
    sender_tick_past_the_clock_is_refused();
    fast_recording_reads_every_build();
    route_batches_are_refused();
    loading_record_before_create();
    not_a_recording();
    windows_1252_name();
    same_unit_table_verdict();
    if (oa::test::failed_checks() == 0)
        std::printf("demo-builds: ok\n");
    return oa::test::check_exit_status();
}
