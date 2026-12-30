// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit lists for local and saved players and the resulting commander type numbers.
#include "oa/kingdoms/data/defs_units/mission_units.hpp"
#include "oa/kingdoms/data/defs_units/unit_filter.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace oa::kingdoms;
namespace units = oa::kingdoms::data::defs_units;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/data/defs/units/tests/cases/unit_filter_test.txt"
};

enum UnitFilterBuffer : int8_t {
    unit_filter_dest,
    unit_filter_stems,
    unit_filter_words,
    unit_filter_out,
    unit_filter_game,
    unit_filter_people,
    unit_filter_settings,
    unit_filter_app
};

struct UnitFilterCase {
    oa::test::Ref result_list{};
    oa::test::Ref dest_start{};
    oa::test::Ref dest_end{};
    oa::test::Ref dest_limit{};
    uint32_t game_occupied0{};
    uint8_t game_status0{};
    uint8_t game_index0{};
    uint32_t game_occupied1{};
    uint8_t game_status1{};
    uint8_t game_index1{};
    uint32_t game_occupied2{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint32_t game_occupied3{};
    uint8_t game_status3{};
    uint8_t game_index3{};
    uint32_t game_occupied8{};
    uint8_t game_status8{};
    uint8_t game_index8{};
    uint32_t game_occupied9{};
    uint8_t game_status9{};
    uint8_t game_index9{};
    uint32_t game_occupied10{};
    uint8_t game_status10{};
    uint8_t game_index10{};
    uint32_t game_prefix0{};
    uint32_t game_prefix1{};
    uint32_t game_prefix2{};
    uint32_t game_prefix3{};
    uint32_t game_prefix4{};
    uint32_t game_mission{};
    uint32_t game_save{};
    uint8_t people_side0{};
    uint8_t people_side1{};
    uint8_t people_side2{};
    uint8_t people_side3{};
    uint8_t people_side8{};
    uint8_t people_side9{};
    uint8_t people_side10{};
    uint8_t settings_disable{};
    oa::test::Ref world{};
    oa::test::Ref application{};
    uint8_t want{};
    uint8_t ready{};
    uint8_t enabled{};
    uint8_t balance{};
    oa::test::Ref standard_start{};
    oa::test::Ref standard_end{};
    oa::test::Ref crusades_start{};
    oa::test::Ref crusades_end{};
    bool want_written{};
    uint8_t want_after{};
    bool ready_written{};
    uint8_t ready_after{};
    bool enabled_written{};
    uint8_t enabled_after{};
    bool balance_written{};
    uint8_t balance_after{};
    /// Index into unit_filter_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into unit_filter_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnitFilterCalled : uint8_t {
    unit_filter_calls_wait,
    unit_filter_calls_mission,
    unit_filter_calls_saved,
    unit_filter_calls_append
};

using UnitFilterCall = oa::test::Call<UnitFilterCalled, 2>;

inline const auto& unit_filter_cases = reference_file.cases<UnitFilterCase, 18>("unit_filter");
inline const auto& unit_filter_changes = reference_file.changes<17>("unit_filter");
inline const auto& unit_filter_calls =
    reference_file.calls<UnitFilterCalled, 2, 116>("unit_filter");

struct Match {
    units::UnitNameFilter filter{};
    std::array<KingdomsPlayerInfo, 11> people{};
    std::span<const UnitFilterCall> calls{};

    UnitFilterCall next(UnitFilterCalled expected) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto row = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(row.called == expected);
        return row;
    }
};

const KingdomsPlayerInfo* player_info(void* context, oa_ref32 ref) {
    auto& people = static_cast<Match*>(context)->people;
    OA_CHECK(ref >= 1 && ref <= people.size());
    return ref == 0 || ref > people.size() ? nullptr : &people[ref - 1];
}

void wait(void* context, uint32_t milliseconds) {
    auto& state = *static_cast<Match*>(context);
    const auto row = state.next(unit_filter_calls_wait);
    OA_CHECK(row.argument_count == 1 && row.arguments[0].offset == milliseconds);
    OA_CHECK(state.filter.requested == 1);
    state.filter.ready = 1;
}

int32_t mission_kind(void* context, oa_ref32 ref) {
    auto& state = *static_cast<Match*>(context);
    const auto row = state.next(unit_filter_calls_mission);
    OA_CHECK(row.argument_count == 1 && row.arguments[0].offset == ref);
    return static_cast<int32_t>(row.result.offset);
}

void saved_prefixes(void* context, oa_ref32 ref, std::span<char, 41> prefixes) {
    auto& state = *static_cast<Match*>(context);
    const auto row = state.next(unit_filter_calls_saved);
    OA_CHECK(row.argument_count == 2 && row.arguments[0].offset == ref);
    OA_CHECK(row.arguments[1].buffer == -2 && prefixes.front() == '\0');
    std::memcpy(prefixes.data(), "Tar Zho ", 9);
}

void replay(const UnitFilterCase& c) {
    KingdomsGame game{};
    KingdomsMatchSettings settings{};
    settings.disable_map_script = c.settings_disable;
    Match state;
    state.calls = std::span(unit_filter_calls).subspan(c.first_call, c.call_count);
    auto& filter = state.filter;
    filter.settings = &settings;
    filter.requested = c.want;
    filter.ready = c.ready;
    filter.filter_by_side = c.enabled;
    filter.crusades_balance = c.balance;
    filter.hooks = {&state, wait, mission_kind, player_info, saved_prefixes};
    game.mission = c.game_mission;
    game.mission_script = c.game_save;
    const uint32_t prefixes[] = {
        c.game_prefix0, c.game_prefix1, c.game_prefix2, c.game_prefix3, c.game_prefix4
    };
    for (size_t i = 0; i < 5; ++i) {
        for (size_t j = 0; j < 4; ++j)
            game.sides[i].nameprefix[j] = static_cast<char>((prefixes[i] >> (8 * j)) & 255u);
    }
    const auto seat =
        [&](uint32_t i, uint32_t occupied, uint8_t status, uint8_t index, uint8_t side) {
            game.players[i].occupied = occupied;
            game.players[i].status = status;
            game.players[i].index = index;
            game.players[i].player_info = i + 1;
            state.people[i].side = side;
        };
    seat(0, c.game_occupied0, c.game_status0, c.game_index0, c.people_side0);
    seat(1, c.game_occupied1, c.game_status1, c.game_index1, c.people_side1);
    seat(2, c.game_occupied2, c.game_status2, c.game_index2, c.people_side2);
    seat(3, c.game_occupied3, c.game_status3, c.game_index3, c.people_side3);
    seat(8, c.game_occupied8, c.game_status8, c.game_index8, c.people_side8);
    seat(9, c.game_occupied9, c.game_status9, c.game_index9, c.people_side9);
    seat(10, c.game_occupied10, c.game_status10, c.game_index10, c.people_side10);

    const std::array<std::string, 12> stems{
        "AraKing",
        "tarNECRO",
        "verliege",
        "MoNgHoUl",
        "monboar",
        "archer",
        "ar",
        "rA ",
        "a T",
        "zHoBeast",
        "creKing",
        "araking2"
    };
    const auto files = [&](oa::test::Ref start, oa::test::Ref end) {
        OA_CHECK(start.buffer == unit_filter_stems && end.buffer == unit_filter_stems);
        return std::span(stems).subspan(
            static_cast<size_t>(start.offset / 12),
            static_cast<size_t>((end.offset - start.offset) / 12)
        );
    };
    std::array<std::string_view, 12> names{};
    units::UnitNames out{
        std::span(names).first(static_cast<size_t>(c.dest_limit.offset / 4)),
        static_cast<size_t>(c.dest_end.offset / 4)
    };
    units::net_filter_unit_names(
        game,
        filter,
        files(c.standard_start, c.standard_end),
        files(c.crusades_start, c.crusades_end),
        out
    );
    OA_CHECK(filter.requested == (c.want_written ? c.want_after : c.want));
    OA_CHECK(filter.ready == (c.ready_written ? c.ready_after : c.ready));
    OA_CHECK(filter.filter_by_side == c.enabled && !c.enabled_written);
    OA_CHECK(filter.crusades_balance == c.balance && !c.balance_written);
    uint32_t end = static_cast<uint32_t>(c.dest_end.offset);
    for (const auto& change :
         std::span(unit_filter_changes).subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == unit_filter_dest && change.offset == 8);
        end = change.value;
    }
    OA_CHECK(out.count * 4 == end);
    for (size_t i = 0; i < out.count; ++i) {
        const auto row = state.next(unit_filter_calls_append);
        OA_CHECK(row.argument_count == 2 && row.arguments[0].buffer == unit_filter_out);
        OA_CHECK(row.arguments[0].offset == static_cast<int64_t>(i * 4));
        OA_CHECK(row.arguments[1].buffer == unit_filter_stems);
        OA_CHECK(names[i] == stems[static_cast<size_t>(row.arguments[1].offset / 12)]);
    }
    OA_CHECK(state.calls.empty());
    for (size_t i = out.count; i < names.size(); ++i)
        OA_CHECK(names[i].empty());
}

// Invalid references and a full list must stop before a read or write outside the store.
void rejected_inputs() {
    KingdomsGame game{};
    game.players[0].occupied = 1;
    game.players[0].status = 2;
    game.players[0].player_info = 1;
    Match state{};
    auto& filter = state.filter;
    filter.hooks.context = &state;
    filter.hooks.mission_kind = [](void*, oa_ref32) { return 2; };
    filter.hooks.info_for = player_info;
    const std::array<std::string, 1> stems{"monghoul"};
    std::array<std::string_view, 1> names{};
    units::UnitNames out{names};
    const auto must_stop = [&] {
        oa::test::expect_abort([&] { units::net_filter_unit_names(game, filter, stems, {}, out); });
    };
    state.people[0].side = 16;
    must_stop();
    state.people[0].side = 0;
    out.count = 1;
    must_stop();
    out.count = 0;
    game.mission_script = 1;
    must_stop();
}

// Two standard files arrive in reverse order. Switching sets must replace
// both the loaded names and the active packed definitions.
void mounted_catalogue() {
    oa::AssetStore store(std::filesystem::path("no-installed-units"));
    oa::MutatorLayerSpec layer{};
    layer.label = "local unit sets";
    const auto add = [&](const char* path, const char* name) {
        constexpr char kCopyright[] = "Copyright 1999 "
                                      "\x48\x75\x6d\x6f\x6e\x67\x6f\x75\x73\x20\x45\x6e\x74\x65\x72"
                                      "\x74\x61\x69\x6e\x6d\x65\x6e\x74"
                                      ". All rights reserved.";
        const std::string text = std::string("[UNITINFO]\n{\nCopyright=") + kCopyright +
                                 ";\nUnitName=" + name + ";\n}\n";
        oa::MutatorLayerEntry entry{};
        entry.path = path;
        entry.owner = "unit set";
        entry.kind = oa::MutatorSourceKind::contents;
        entry.contents = std::make_shared<const std::vector<uint8_t>>(text.begin(), text.end());
        layer.entries.push_back(std::move(entry));
    };
    add("units/TarNecro.fbi", "TARNECRO");
    add("units/AraKing.fbi", "ARAKING");
    add("unitscb/VerLiege.fbi", "VERLIEGE");
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));

    KingdomsGame game{};
    units::UnitTable table{};
    std::array<KingdomsUnitDef, 4> definitions{};
    units::MissionUnits match{};
    match.files = &store;
    match.loaded = &table;
    match.definitions = definitions;
    match.filter.filter_by_side = 0;
    units::defs_reload_unit_fbi(game, match);
    OA_CHECK(game.unit_def_count == 3);
    OA_CHECK(std::strcmp(definitions[1].unitname, "ARAKING") == 0);
    OA_CHECK(std::strcmp(definitions[2].unitname, "TARNECRO") == 0);
    // A network match loads the files that every player has. One that this machine lacks is
    // not looked for.
    const std::vector<std::string> shared{"tarnecro", "zonhunt"};
    match.filter.shared = &shared;
    game.reload_unit_defs = 1;
    units::defs_reload_unit_fbi(game, match);
    OA_CHECK(game.unit_def_count == 2);
    OA_CHECK(std::strcmp(definitions[1].unitname, "TARNECRO") == 0);
    match.filter.shared = nullptr;
    match.filter.crusades_balance = 1;
    units::defs_reload_unit_fbi(game, match);
    OA_CHECK(game.unit_def_count == 2);
    OA_CHECK(std::strcmp(definitions[1].unitname, "VERLIEGE") == 0);
}

void installed() {
    const auto folder = oa::test::require_kingdoms_game_directory("the skirmish unit list");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    KingdomsGame game{};
    Match state{};
    game.side_count = 2;
    std::memcpy(game.sides[0].nameprefix, "ARA", 4);
    std::memcpy(game.sides[1].nameprefix, "TAR", 4);
    for (uint8_t i = 0; i < 2; ++i) {
        game.players[i].occupied = 1;
        game.players[i].index = i;
        game.players[i].status = static_cast<uint8_t>(i + 1);
        game.players[i].player_info = i + 1u;
        state.people[i].side = i;
    }
    auto& filter = state.filter;
    filter.hooks.context = &state;
    filter.hooks.mission_kind = [](void*, oa_ref32) { return 2; };
    filter.hooks.info_for = player_info;
    units::UnitTable table;
    std::vector<KingdomsUnitDef> definitions(512);
    units::MissionUnits match{};
    match.loaded = &table;
    match.files = &store;
    match.filter = filter;
    match.definitions = definitions;
    for (uint8_t choice : std::array<uint8_t, 2>{0, 1}) {
        match.filter.crusades_balance = choice;
        std::fill(definitions.begin(), definitions.end(), KingdomsUnitDef{});
        for (auto& def : definitions)
            def.id = 555;
        units::defs_reload_unit_fbi(game, match);
        OA_CHECK(static_cast<size_t>(game.unit_def_count) == table.units.size());
        for (size_t i = 0; i < table.units.size(); ++i)
            OA_CHECK(
                std::memcmp(&definitions[i], &table.units[i].def, sizeof(KingdomsUnitDef)) == 0
            );
        OA_CHECK(definitions.at(table.units.size()).id == 555);
        const auto* aramon = units::find_by_unitname(&table, "ARAKING");
        const auto* taros = units::find_by_unitname(&table, "TARNECRO");
        OA_CHECK(aramon != nullptr && taros != nullptr);
        if (aramon && taros) {
            std::printf(
                "balance %u, %zu slots, ARAKING %u, TARNECRO %u\n",
                unsigned(choice),
                table.units.size(),
                unsigned(aramon->def.id),
                unsigned(taros->def.id)
            );
            if (choice == 0) {
                OA_CHECK(aramon->def.id == 14);
                OA_CHECK(taros->def.id == 59);
                OA_CHECK(std::strcmp(definitions[14].unitname, "ARAKING") == 0);
                OA_CHECK(std::strcmp(definitions[59].unitname, "TARNECRO") == 0);
            }
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--data") == 0)
        installed();
    else {
        mounted_catalogue();
        const units::UnitNameFilter defaults{};
        OA_CHECK(defaults.ready == 1 && defaults.filter_by_side == 1);
        for (const auto& c : unit_filter_cases)
            replay(c);
        rejected_inputs();
    }
    return oa::test::check_exit_status();
}
