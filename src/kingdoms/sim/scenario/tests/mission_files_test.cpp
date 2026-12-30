// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Map identity and schema placement.
#include "oa/kingdoms/sim/scenario.hpp"
#include "oa/formats/tdf.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstddef>
#include <cstring>
#include <string>
#include <string_view>

namespace {

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/scenario/tests/cases/mission_files_test.txt"
};

enum MissionNameBuffer : int8_t { mission_name_mission };

struct MissionNameCase {
    oa::test::Ref mission_ref{};
    int32_t mission_size{};
    int32_t mission_index{};
    uint8_t mission_title{};
    uint8_t mission_kingdom{};
    oa::test::Ref result{};
};

inline const auto& mission_name_cases = reference_file.cases<MissionNameCase, 2>("mission_name");

enum FileSizeBuffer : int8_t { file_size_mission };

struct FileSizeCase {
    oa::test::Ref mission_ref{};
    int32_t mission_size{};
    int32_t mission_index{};
    uint8_t mission_title{};
    uint8_t mission_kingdom{};
    int32_t result{};
};

inline const auto& file_size_cases = reference_file.cases<FileSizeCase, 2>("file_size");

enum PlacementsBuffer : int8_t {
    placements_mission,
    placements_schema,
    placements_doc,
    placements_node,
    placements_text,
    placements_units,
    placements_rules,
    placements_features,
    placements_large
};

struct PlacementsCase {
    const char* name{};
    oa::test::Ref mission_ref{};
    oa::test::Ref schema_ref{};
    oa::test::Ref doc_ref{};
    int32_t mission_scale{};
    uint8_t mission_seat{};
    uint32_t prefix_length{};
    uint32_t prefix_ready{};
    bool prefix_length_written{};
    uint32_t prefix_length_after{};
    bool prefix_ready_written{};
    uint32_t prefix_ready_after{};
    /// Index into placements_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into placements_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlacementsCalled : uint8_t {
    placements_calls_find,
    placements_calls_count,
    placements_calls_child,
    placements_calls_key,
    placements_calls_reserve
};

inline const auto& placements_cases = reference_file.cases<PlacementsCase, 6>("placements");
inline const auto& placements_changes = reference_file.changes<148>("placements");
inline const auto& placements_calls = reference_file.calls<PlacementsCalled, 2, 271>("placements");

using oa::kingdoms::sim::scenario::mission_state::Mission;
using oa::kingdoms::sim::scenario::mission_state::MissionTree;
using oa::kingdoms::sim::orders::MissionPlacement;
using oa::kingdoms::sim::scenario::ScenarioMarker;
using namespace oa::kingdoms::sim::scenario::mission_files;
namespace tdf = oa::formats::tdf;

template <typename Case>
Mission map_fields(const Case& test) {
    Mission mission{};
    mission.mission_file_size = test.mission_size;
    mission.mission_index = test.mission_index;
    mission.mission_name[0] = static_cast<char>(test.mission_title);
    mission.kingdom[0] = static_cast<char>(test.mission_kingdom);
    return mission;
}

void check_fields() {
    for (const auto& test : mission_name_cases) {
        const Mission mission = map_fields(test);
        OA_CHECK(test.result.buffer == test.mission_ref.buffer);
        const auto bytes = std::as_bytes(std::span(&mission, 1));
        OA_CHECK(
            static_cast<const void*>(map_get_mission_name(mission)) ==
            bytes.data() + test.result.offset
        );
    }
    for (const auto& test : file_size_cases)
        OA_CHECK(map_get_mission_file_size(map_fields(test)) == test.result);
}

template <typename Case, typename Change, typename Row, size_t N>
void apply_changes(const Case& test, const Change (&changes)[N], int buffer, Row& expected) {
    auto bytes = std::as_writable_bytes(std::span(&expected, 1));
    for (const auto& change : std::span(changes).subspan(test.first_change, test.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < bytes.size());
            if (change.offset < bytes.size())
                bytes[change.offset] = static_cast<std::byte>(change.value);
        }
    }
}

constexpr const char* scaled = R"([globalheader]{[map]{
    [units]{[hero]{Unitname=Hero;Ident=East;InitialMission=Hold;
        XPos=-3;YPos=4;ZPos=4097;Angle=-45;Player=2;HealthPercentage=78;
        ManaPercentage=35;BuildPriority=-7;CreationCountdown=70000;
        MissionCriticalUnit=1;AiIgnore=0;AiPriorityTarget=1;InitialGroup=29;Immunity=3;Kills=721;}}
    [specials]{[a]{specialwhat=StartPos4;XPos=3;ZPos=-5;}}
    [features]{[oak]{Featurename=Tree;XPos=9;ZPos=7;}}
}})";
constexpr const char* limits = R"([globalheader]{[map]{
    [units]{[a]{}[b]{Player=10;MissionCriticalUnit=0;AiIgnore=1;AiPriorityTarget=0;
       InitialGroup=2;Immunity=2;}[c]{Player=11;}[d]{Player=2;}[e]{Player=1;}}
    [specials]{[a]{specialwhat=StartPos;XPos=4;ZPos=5;}[b]{specialwhat=StartPos;XPos=6;ZPos=7;}
        [c]{specialwhat=End;}}
    [features]{[a]{Featurename=Oak;ZPos=10;}[b]{Featurename=Fir;XPos=2;ZPos=-3;}}
}})";

void check_placements() {
    for (const auto& test : placements_cases) {
        tdf::OwnedDocument doc;
        const std::string_view name = test.name;
        if (name == "scaled")
            OA_CHECK(doc.parse(scaled));
        else if (name == "limits")
            OA_CHECK(doc.parse(limits));
        else if (name == "flags")
            OA_CHECK(doc.parse(
                "[globalheader]{[map]{[units]{[a]{MissionCriticalUnit=1;"
                "AiPriorityTarget=1;Immunity=1;}}[specials]{[a]{specialwhat=StartPos0;XPos=2;ZPos="
                "3;}}[features]{}}}"
            ));
        else if (name == "long name")
            OA_CHECK(doc.parse(
                "[globalheader]{[map]{[units]{[a]{Unitname=" + std::string(8192, 'a') +
                ";}}[specials]{}[features]{}}}"
            ));
        else if (name == "empty")
            OA_CHECK(doc.parse("[globalheader]{[map]{[units]{}[specials]{}[features]{}}}"));
        else
            OA_CHECK(doc.parse("[globalheader]{}"));

        Mission mission{};
        mission.cell_scale = test.mission_scale;
        mission.seats[1].present = test.mission_seat;
        Mission expected = mission;
        MissionTree cursor{};
        std::array<uint8_t, 32768> block{};
        std::array<ScenarioMarker, 10> markers{};
        std::array<MissionFeature, 7> features{};
        if (name == "limits") {
            markers[2].kind = 1;
            markers[3].kind = 7;
        }
        if (name == "long name")
            std::memset(block.data() + sizeof(MissionPlacement), 'a', 8192);
        auto wanted_markers = markers;
        auto wanted_features = features;
        apply_changes(test, placements_changes, placements_doc, cursor);
        apply_changes(test, placements_changes, placements_mission, expected);
        apply_changes(test, placements_changes, placements_units, block);
        apply_changes(test, placements_changes, placements_rules, wanted_markers);
        apply_changes(test, placements_changes, placements_features, wanted_features);
        std::array<MissionPlacement, 6> rows{};
        std::array<char, 24576> strings{};
        if (name == "long name")
            std::memset(strings.data(), 'a', 8192);
        PlacementStore store{
            rows, strings, markers, features, 0x38003300u, 0x3800b400u, 0x3800b500u
        };
        if (name == "empty")
            store.units = {};
        if (name == "scaled") {
            store.units = store.units.first(1);
            store.strings = store.strings.first(16384);
            store.rules = store.rules.first(1);
            store.features = store.features.first(1);
        }
        sim_load_mission_units(mission, "map", *doc.get(), store);
        OA_CHECK(std::memcmp(&expected, &mission, sizeof mission) == 0);
        OA_CHECK(std::memcmp(&markers, &wanted_markers, sizeof markers) == 0);
        OA_CHECK(std::memcmp(&features, &wanted_features, sizeof features) == 0);
        OA_CHECK(cursor.section == (doc.get()->cursor ? 0x38002100u : 0u));
        if (doc.get()->cursor)
            OA_CHECK(std::string_view(doc.get()->cursor->name) == "map");
        std::array<uint8_t, 32768> written{};
        std::memcpy(written.data(), rows.data(), store.units.size_bytes());
        std::memcpy(written.data() + store.units.size_bytes(), strings.data(), strings.size());
        OA_CHECK(written == block);
        for (const auto& call :
             std::span(placements_calls).subspan(test.first_call, test.call_count)) {
            if (call.called != placements_calls_reserve)
                continue;
            const auto bytes = static_cast<size_t>(call.arguments[1].offset);
            if (call.result.buffer == placements_units) {
                OA_CHECK(store.units.size() == expected.unit_count);
                OA_CHECK(store.units.size_bytes() + store.strings.size() == bytes);
            } else if (call.result.buffer == placements_rules)
                OA_CHECK(store.rules.size_bytes() == bytes);
            else
                OA_CHECK(store.features.size_bytes() == bytes);
        }
    }
}

void check_mission_files() {
    check_fields();
    check_placements();
}

void check_short_storage() {
    Mission mission{};
    tdf::OwnedDocument map;
    OA_CHECK(map.parse(scaled));
    PlacementStore store{};
    oa::test::expect_abort("mission units full\n", [&] {
        sim_load_mission_units(mission, "map", *map.get(), store);
    });
}

} // namespace

void check_map_script();
void check_victory();

int main() {
    check_mission_files();
    check_map_script();
    check_victory();
    check_short_storage();
    return oa::test::check_exit_status();
}
