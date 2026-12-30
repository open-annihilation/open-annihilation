// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature names, placement calls, replacement chains, shore groups and reclaim orders.
#include "oa/kingdoms/sim/features/placement.hpp"

#include "oa/kingdoms/sim/features.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

namespace {
inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/features/tests/cases/placement_test.txt"
};

namespace placement_test {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::features;

enum FindFeatureBuffer : int8_t { find_feature_game, find_feature_defs, find_feature_queries };

struct FindFeatureCase {
    const char* name{};
    oa::test::Ref query{};
    int32_t game_count{};
    oa::test::Ref game_defs{};
    uint8_t defs_first[5]{};
    uint8_t defs_second[5]{};
    uint8_t defs_third[5]{};
    uint8_t queries_text[5]{};
    oa::test::Ref match_ref{};
    uint16_t result{};
};

inline const auto& find_feature_cases = reference_file.cases<FindFeatureCase, 14>("find_feature");

enum EnsureFeatureBuffer : int8_t {
    ensure_feature_game,
    ensure_feature_defs,
    ensure_feature_queries
};

struct EnsureFeatureCase {
    const char* name{};
    oa::test::Ref query{};
    int32_t game_count{};
    oa::test::Ref game_defs{};
    uint8_t defs_first[5]{};
    uint8_t defs_second[5]{};
    uint8_t defs_third[5]{};
    uint8_t queries_text[5]{};
    oa::test::Ref match_ref{};
    uint16_t result{};
    /// Index into ensure_feature_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EnsureFeatureCalled : uint8_t { ensure_feature_calls_load };

using EnsureFeatureCall = oa::test::Call<EnsureFeatureCalled, 1>;

inline const auto& ensure_feature_cases =
    reference_file.cases<EnsureFeatureCase, 3>("ensure_feature");
inline const auto& ensure_feature_calls =
    reference_file.calls<EnsureFeatureCalled, 1, 2>("ensure_feature");

enum CommandFeatureBuffer : int8_t {
    command_feature_game,
    command_feature_plots,
    command_feature_defs,
    command_feature_commands,
    command_feature_token
};

struct CommandFeatureCase {
    const char* name{};
    oa::test::Ref command{};
    int32_t game_count{};
    oa::test::Ref game_defs{};
    int32_t game_width{};
    int32_t game_depth{};
    oa::test::Ref game_plots{};
    int16_t game_x{};
    int16_t game_z{};
    uint8_t defs_first[5]{};
    uint8_t defs_second[5]{};
    uint8_t token_text[5]{};
    oa::test::Ref match_ref{};
    /// Index into command_feature_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CommandFeatureCalled : uint8_t { command_feature_calls_token, command_feature_calls_place };

using CommandFeatureCall = oa::test::Call<CommandFeatureCalled, 5>;

inline const auto& command_feature_cases =
    reference_file.cases<CommandFeatureCase, 4>("command_feature");
inline const auto& command_feature_calls =
    reference_file.calls<CommandFeatureCalled, 5, 6>("command_feature");

enum MissionFeaturesBuffer : int8_t {
    mission_features_game,
    mission_features_plots,
    mission_features_mission,
    mission_features_rows,
    mission_features_defs,
    mission_features_anims,
    mission_features_model,
    mission_features_bounds
};

struct MissionFeaturesCase {
    const char* name{};
    int32_t game_count{};
    oa::test::Ref game_defs{};
    int32_t game_width{};
    int32_t game_depth{};
    oa::test::Ref game_plots{};
    uint8_t game_progress{};
    oa::test::Ref game_mission{};
    oa::test::Ref game_anims{};
    int32_t game_active_head{};
    int32_t game_settled_head{};
    uint16_t plots_anchor0{};
    uint16_t plots_anchor1{};
    uint16_t plots_anchor2{};
    uint16_t plots_anchor3{};
    uint16_t plots_anchor4{};
    uint16_t plots_anchor5{};
    uint16_t plots_anchor6{};
    uint16_t plots_anchor7{};
    uint16_t plots_anchor8{};
    uint16_t plots_anchor9{};
    uint16_t plots_anchor10{};
    uint16_t plots_anchor11{};
    uint16_t plots_anchor12{};
    uint16_t plots_anchor13{};
    uint16_t plots_anchor14{};
    uint16_t plots_anchor15{};
    uint16_t plots_anchor16{};
    uint16_t plots_anchor17{};
    uint16_t plots_anchor18{};
    uint16_t plots_anchor19{};
    uint16_t plots_anchor20{};
    uint16_t plots_anchor21{};
    uint16_t plots_anchor22{};
    uint16_t plots_anchor23{};
    uint16_t plots_anchor24{};
    uint16_t plots_anchor25{};
    uint16_t plots_anchor26{};
    uint16_t plots_anchor27{};
    uint16_t plots_anchor28{};
    uint16_t plots_anchor29{};
    uint16_t plots_anchor30{};
    uint16_t plots_anchor31{};
    uint16_t plots_anchor32{};
    uint16_t plots_anchor33{};
    uint16_t plots_anchor34{};
    uint16_t plots_anchor35{};
    uint16_t plots_anchor36{};
    uint16_t plots_anchor37{};
    uint16_t plots_anchor38{};
    uint16_t plots_anchor39{};
    uint16_t plots_anchor40{};
    uint16_t plots_anchor41{};
    uint16_t plots_anchor42{};
    uint16_t plots_anchor43{};
    uint16_t plots_anchor44{};
    uint16_t plots_anchor45{};
    uint16_t plots_anchor46{};
    uint16_t plots_anchor47{};
    uint16_t plots_anchor48{};
    uint16_t plots_anchor49{};
    uint16_t plots_anchor50{};
    uint16_t plots_anchor51{};
    uint16_t plots_anchor52{};
    uint16_t plots_anchor53{};
    uint16_t plots_anchor54{};
    uint16_t plots_anchor55{};
    uint16_t plots_anchor56{};
    uint16_t plots_anchor57{};
    uint16_t plots_anchor58{};
    uint16_t plots_anchor59{};
    uint16_t plots_anchor60{};
    uint16_t plots_anchor61{};
    uint16_t plots_anchor62{};
    uint16_t plots_anchor63{};
    uint16_t plots_anchor64{};
    uint16_t plots_anchor65{};
    uint16_t plots_anchor66{};
    uint16_t plots_anchor67{};
    uint16_t plots_anchor68{};
    uint16_t plots_anchor69{};
    uint16_t plots_anchor70{};
    uint16_t plots_anchor71{};
    uint16_t plots_anchor72{};
    uint16_t plots_anchor73{};
    uint16_t plots_anchor74{};
    uint16_t plots_anchor75{};
    uint16_t plots_anchor76{};
    uint16_t plots_anchor77{};
    uint16_t plots_anchor78{};
    uint16_t plots_anchor79{};
    oa::test::Ref mission_rows{};
    int32_t mission_count{};
    uint8_t rows_name0[5]{};
    int32_t rows_x0{};
    int32_t rows_z0{};
    uint8_t rows_name1[5]{};
    int32_t rows_x1{};
    int32_t rows_z1{};
    uint8_t rows_name2[5]{};
    int32_t rows_x2{};
    int32_t rows_z2{};
    uint8_t rows_name3[5]{};
    int32_t rows_x3{};
    int32_t rows_z3{};
    uint8_t defs_first[5]{};
    uint8_t defs_second[5]{};
    int16_t defs_size_x{};
    int16_t defs_size_z{};
    uint32_t defs_flags{};
    int16_t defs_picture_x{};
    int16_t defs_picture_z{};
    uint32_t defs_picture{};
    uint32_t anims_links{};
    oa::test::Ref match_ref{};
    /// Index into mission_features_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mission_features_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MissionFeaturesCalled : uint8_t {
    mission_features_calls_load,
    mission_features_calls_stamp,
    mission_features_calls_release,
    mission_features_calls_create,
    mission_features_calls_reserve,
    mission_features_calls_bind
};

using MissionFeaturesCall = oa::test::Call<MissionFeaturesCalled, 5>;

inline const auto& mission_features_cases =
    reference_file.cases<MissionFeaturesCase, 11>("mission_features");
inline const auto& mission_features_changes = reference_file.changes<267>("mission_features");
inline const auto& mission_features_calls =
    reference_file.calls<MissionFeaturesCalled, 5, 20>("mission_features");

/// Supplies either a successful append or a failed search.
struct Load {
    const char* requested{};
    std::span<const EnsureFeatureCall> calls{};

    static uint16_t append(void* context, const char* name) {
        auto& self = *static_cast<Load*>(context);
        OA_CHECK(self.requested == name);
        OA_CHECK(!self.calls.empty());
        if (self.calls.empty())
            return 65535;
        const auto call = self.calls.front();
        self.calls = self.calls.subspan(1);
        OA_CHECK(call.called == ensure_feature_calls_load);
        OA_CHECK(call.argument_count == 1);
        OA_CHECK(call.arguments[0].buffer == ensure_feature_queries);
        OA_CHECK(call.arguments[0].offset == 0);
        return static_cast<uint16_t>(call.result.offset);
    }
};

/// Compares each placement and file request with the next recorded call.
template <class Call>
struct Placement {
    std::span<const Call> calls{};
    map::MapPlot plots[80]{};
    MissionFeature rows[4]{};
    core::commands::ConsoleCommand command{};
    char token[6]{};
    int8_t plot_buffer{};
    bool placed{};

    Call next() {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        auto call = calls.front();
        calls = calls.subspan(1);
        return call;
    }

    static const char* read_token(
        void* context,
        const core::commands::ConsoleCommand& command,
        int32_t index,
        const char* fallback
    ) {
        auto& self = *static_cast<Placement*>(context);
        const auto call = self.next();
        OA_CHECK(call.called == command_feature_calls_token);
        OA_CHECK(call.argument_count == 3);
        OA_CHECK(&command == &self.command);
        OA_CHECK(call.arguments[0].buffer == command_feature_commands);
        OA_CHECK(index == call.arguments[1].offset);
        OA_CHECK(call.arguments[2].buffer == -3 && *fallback == '\0');
        OA_CHECK(call.result.buffer == command_feature_token);
        return self.token;
    }

    static uint16_t load(void* context, const char* name) {
        auto& self = *static_cast<Placement*>(context);
        const auto call = self.next();
        OA_CHECK(call.called == mission_features_calls_load);
        OA_CHECK(call.argument_count == 1);
        OA_CHECK(call.arguments[0].buffer == mission_features_rows);
        const auto offset = static_cast<size_t>(call.arguments[0].offset);
        OA_CHECK(offset % 136 == 0 && offset / 136 < 4 && name == self.rows[offset / 136].name);
        return static_cast<uint16_t>(call.result.offset);
    }

    static void stamp(void* context, uint32_t cell, uint32_t footprint) {
        auto& self = *static_cast<Placement*>(context);
        self.placed = true;
        const auto call = self.next();
        if constexpr (std::is_same_v<Call, CommandFeatureCall>) {
            OA_CHECK(call.called == command_feature_calls_place);
            OA_CHECK(call.argument_count == 5);
            const auto offset = (cell >> 16) * 10 + (cell & 65535);
            OA_CHECK(call.arguments[0].buffer == self.plot_buffer);
            OA_CHECK(call.arguments[0].offset == offset * 14);
            OA_CHECK(self.plots[offset].feature == call.arguments[1].offset);
            OA_CHECK(call.arguments[2].offset == 0 && call.arguments[3].offset == 0);
            OA_CHECK(self.plots[offset].metal == call.arguments[4].offset);
        } else {
            OA_CHECK(call.called == mission_features_calls_stamp);
            OA_CHECK(call.argument_count == 2);
            OA_CHECK(cell == call.arguments[0].offset);
            OA_CHECK(footprint == call.arguments[1].offset);
        }
    }

    static oa_ref32 create(void* context, oa_ref32 model, oa_ref32 palette) {
        const auto call = static_cast<Placement*>(context)->next();
        OA_CHECK(call.called == mission_features_calls_create);
        OA_CHECK(call.arguments[0].offset == model && call.arguments[1].offset == palette);
        OA_CHECK(call.result.buffer == mission_features_model);
        return 1;
    }

    static void bind(void* context, oa_ref32 model, const FeatureBounds& bounds) {
        auto& self = *static_cast<Placement*>(context);
        const auto reserve = self.next();
        OA_CHECK(
            reserve.called == mission_features_calls_reserve && reserve.arguments[0].offset == 32
        );
        const auto call = self.next();
        OA_CHECK(model == 1 && call.called == mission_features_calls_bind);
        OA_CHECK(call.arguments[0].buffer == reserve.result.buffer);
        OA_CHECK(call.arguments[1].offset == bounds.unit && call.arguments[2].buffer == -2);
        OA_CHECK(
            call.arguments[3].offset == bounds.height && call.arguments[4].offset == bounds.range
        );
    }
};

/// Keeps the same initial table for both ways of obtaining a definition.
template <class Case>
void lookup(const Case& row) {
    KingdomsGame game{};
    game.feature_def_count = row.game_count;
    KingdomsFeature definitions[4]{};
    std::memcpy(definitions[0].name, row.defs_first, 5);
    std::memcpy(definitions[1].name, row.defs_second, 5);
    std::memcpy(definitions[2].name, row.defs_third, 5);
    char query[8]{};
    std::memcpy(query, row.queries_text, 5);
    FeatureTable table{game, definitions};
    if constexpr (std::is_same_v<Case, FindFeatureCase>) {
        OA_CHECK(sim_find_feature_def(table, query) == row.result);
    } else {
        Load load{query, std::span{ensure_feature_calls}.subspan(row.first_call, row.call_count)};
        table.context = &load;
        table.load = Load::append;
        OA_CHECK(sim_ensure_feature_def(table, query) == row.result);
        OA_CHECK(load.calls.empty());
    }
    OA_CHECK(game.feature_def_count == row.game_count);
}

void run() {
    for (const auto& row : find_feature_cases)
        lookup(row);
    for (const auto& row : ensure_feature_cases)
        lookup(row);
    for (const auto& row : command_feature_cases) {
        KingdomsGame game{};
        game.feature_def_count = row.game_count;
        game.map_tiles_x = row.game_width;
        game.map_tiles_y = row.game_depth;
        KingdomsFeature definitions[2]{};
        std::memcpy(definitions[0].name, row.defs_first, 5);
        std::memcpy(definitions[1].name, row.defs_second, 5);
        Placement<CommandFeatureCall> host{};
        host.calls = std::span{command_feature_calls}.subspan(row.first_call, row.call_count);
        host.plot_buffer = row.game_plots.buffer;
        std::memcpy(host.token, row.token_text, 5);
        definitions[1].flags = 1;
        definitions[1].footprint_x = definitions[1].footprint_z = 1;
        for (auto& plot : host.plots)
            plot.feature = 65535;
        auto previous = std::to_array(definitions);
        FeatureObjects objects{game, host.plots, previous};
        objects.hooks = {&host, host.stamp};
        const FeatureTable table{game, definitions};
        sim_command_place_feature(
            table, host.command, {row.game_x, row.game_z}, objects, {&host, host.read_token}
        );
        if (!host.calls.empty()) {
            const auto call = host.next();
            OA_CHECK(call.called == command_feature_calls_place);
            OA_CHECK(call.arguments[0].buffer == -1 && call.arguments[0].offset == 0);
            for (const auto& plot : host.plots)
                OA_CHECK(plot.feature == 65535);
        }
        OA_CHECK(host.calls.empty());
        if (host.placed)
            OA_CHECK(objects.definitions.data() == definitions);
    }
    for (const auto& row : mission_features_cases) {
        KingdomsGame game{};
        game.feature_def_count = row.game_count;
        game.map_tiles_x = row.game_width;
        game.map_tiles_y = row.game_depth;
        KingdomsFeature definitions[2]{};
        std::memcpy(definitions[0].name, row.defs_first, 5);
        std::memcpy(definitions[1].name, row.defs_second, 5);
        definitions[0].footprint_x = static_cast<uint16_t>(row.defs_size_x);
        definitions[0].footprint_z = static_cast<uint16_t>(row.defs_size_z);
        definitions[0].flags = row.defs_flags;
        definitions[1].footprint_x = static_cast<uint16_t>(row.defs_picture_x);
        definitions[1].footprint_z = static_cast<uint16_t>(row.defs_picture_z);
        definitions[1].flags = row.defs_picture;
        Placement<MissionFeaturesCall> host{};
        host.calls = std::span{mission_features_calls}.subspan(row.first_call, row.call_count);
        host.plot_buffer = row.game_plots.buffer;
        const auto add = [&](size_t index, const uint8_t* name, int32_t x, int32_t z) {
            std::memcpy(host.rows[index].name, name, 5);
            host.rows[index].x = x;
            host.rows[index].z = z;
        };
        add(0, row.rows_name0, row.rows_x0, row.rows_z0);
        add(1, row.rows_name1, row.rows_x1, row.rows_z1);
        add(2, row.rows_name2, row.rows_x2, row.rows_z2);
        add(3, row.rows_name3, row.rows_x3, row.rows_z3);
        FeatureTable table{game, definitions, &host, host.load};
        uint8_t progress = row.game_progress;
        game.feature_index = row.game_active_head;
        game.feature_slot = row.game_settled_head;
        std::array<FeatureAnimation, 3> anims{};
        anims[0].next = static_cast<int16_t>(row.anims_links);
        anims[0].prev = static_cast<int16_t>(row.anims_links >> 16);
        for (auto& plot : host.plots)
            plot.feature = 65535;
        auto previous = std::to_array(definitions);
        FeatureObjects objects{game, host.plots, previous, anims};
        objects.hooks = {&host, host.stamp, host.create, host.bind};
        auto expected = progress;
        auto terrain = std::to_array(host.plots);
        auto slots = anims;
        auto lists = game;
        for (const auto& change :
             std::span{mission_features_changes}.subspan(row.first_change, row.change_count)) {
            if (change.buffer == mission_features_game && change.offset == 95701)
                expected = change.value;
            else if (change.buffer == mission_features_game)
                reinterpret_cast<unsigned char*>(&lists)[change.offset] = change.value;
            else if (change.buffer == mission_features_plots)
                reinterpret_cast<unsigned char*>(&terrain)[change.offset] = change.value;
            else if (change.buffer == mission_features_anims)
                reinterpret_cast<unsigned char*>(&slots)[change.offset] = change.value;
            else
                OA_CHECK(change.buffer == mission_features_model);
        }
        sim_place_mission_features(table, host.rows, row.mission_count, objects, progress);
        OA_CHECK(host.calls.empty());
        if (host.placed)
            OA_CHECK(objects.definitions.data() == definitions);
        if (slots[0].model)
            slots[0].model = 1;
        OA_CHECK(std::memcmp(&lists, &game, sizeof(game)) == 0);
        OA_CHECK(std::memcmp(terrain.data(), host.plots, sizeof(terrain)) == 0);
        OA_CHECK(std::memcmp(slots.data(), anims.data(), sizeof(slots)) == 0);
        OA_CHECK(progress == expected);
    }
}
} // namespace placement_test

namespace wreck_test {
using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using namespace oa::kingdoms::sim::features;

enum WreckBuffer : int8_t {
    wreck_game,
    wreck_defs,
    wreck_reader,
    wreck_one,
    wreck_pair,
    wreck_four
};

struct WreckCase {
    const char* name{};
    int32_t game_count{};
    uint8_t game_progress{};
    oa::test::Ref game_definitions{};
    uint32_t defs_first{};
    uint32_t defs_second{};
    uint32_t defs_third{};
    uint32_t reader_section{};
    oa::test::Ref match{};
    /// Index into wreck_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wreck_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WreckCalled : uint8_t {
    wreck_calls_select,
    wreck_calls_value,
    wreck_calls_load,
    wreck_calls_reserve,
    wreck_calls_release
};

using WreckCall = oa::test::Call<WreckCalled, 2>;

inline const auto& wreck_cases = reference_file.cases<WreckCase, 11>("wreck");
inline const auto& wreck_changes = reference_file.changes<146>("wreck");
inline const auto& wreck_calls = reference_file.calls<WreckCalled, 2, 108>("wreck");

enum WreckReadBuffer : int8_t { wreck_read_game, wreck_read_defs, wreck_read_reader };

struct WreckReadCase {
    const char* name{};
    int32_t game_count{};
    uint8_t game_progress{};
    oa::test::Ref game_definitions{};
    uint32_t defs_first{};
    uint32_t defs_second{};
    uint32_t defs_third{};
    uint32_t reader_section{};
    oa::test::Ref match{};
    /// Index into wreck_read_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wreck_read_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WreckReadCalled : uint8_t { wreck_read_calls_select, wreck_read_calls_read };

using WreckReadCall = oa::test::Call<WreckReadCalled, 5>;

inline const auto& wreck_read_cases = reference_file.cases<WreckReadCase, 1>("wreck_read");
inline const auto& wreck_read_changes = reference_file.changes<5>("wreck_read");
inline const auto& wreck_read_calls = reference_file.calls<WreckReadCalled, 5, 3>("wreck_read");

void check_absent_keys() {
    for (const auto& row : wreck_read_cases) {
        struct Reader {
            uint32_t section{};
            std::span<const WreckReadCall> remaining{};
        } reader{
            row.reader_section, std::span{wreck_read_calls}.subspan(row.first_call, row.call_count)
        };

        KingdomsGame game{};
        game.feature_def_count = row.game_count;
        KingdomsFeature definition{};
        definition.flags = row.defs_first;
        definition.name[0] = 'A';
        auto expected = definition;
        uint8_t progress = row.game_progress;
        auto expected_progress = progress;
        FeatureTable table{game, {&definition, 1}};
        FeatureWreckHooks hooks{};
        hooks.context = &reader;
        hooks.select = [](void* context, const KingdomsFeature& feature) -> uint32_t {
            auto& source = *static_cast<Reader*>(context);
            const auto& call = source.remaining.front();
            source.remaining = source.remaining.subspan(1);
            OA_CHECK(call.called == wreck_read_calls_select);
            OA_CHECK(call.arguments[0].buffer == wreck_read_defs);
            OA_CHECK(feature.name[0] == 'A');
            OA_CHECK(call.result.buffer == wreck_read_reader);
            return source.section;
        };
        hooks.read = [](void* context,
                        uint32_t section,
                        std::span<char> text,
                        const char* key,
                        const char* fallback) -> int32_t {
            auto& source = *static_cast<Reader*>(context);
            const auto& call = source.remaining.front();
            source.remaining = source.remaining.subspan(1);
            OA_CHECK(call.called == wreck_read_calls_read);
            OA_CHECK(call.argument_count == 5);
            OA_CHECK(call.arguments[0].offset == section);
            OA_CHECK(call.arguments[1].buffer == -2);
            OA_CHECK(call.arguments[2].buffer == -3);
            OA_CHECK(
                std::strcmp(key, source.remaining.empty() ? "featureburnt" : "featuredead") == 0
            );
            OA_CHECK(static_cast<size_t>(call.arguments[3].offset) == text.size());
            OA_CHECK(call.arguments[4].buffer == -3);
            OA_CHECK(*fallback == '\0');
            text[0] = *fallback;
            return static_cast<int32_t>(call.result.offset);
        };
        sim_link_feature_wrecks(table, progress, {}, hooks);
        OA_CHECK(reader.remaining.empty());
        for (const auto& change :
             std::span{wreck_read_changes}.subspan(row.first_change, row.change_count)) {
            if (change.buffer == wreck_read_game)
                expected_progress = change.value;
            else
                std::as_writable_bytes(std::span{&expected, 1})[change.offset] =
                    std::byte{change.value};
        }
        OA_CHECK(progress == expected_progress);
        OA_CHECK(std::memcmp(&definition, &expected, sizeof definition) == 0);
    }
}

struct Graph {
    KingdomsGame game{};
    std::array<KingdomsFeature, 3> definitions{};
    std::span<const WreckCall> calls{};
    uint32_t section{};
    bool burnt{};
    std::string loaded_name{};

    WreckCall next(WreckCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    static uint32_t select_block(void* context, const KingdomsFeature& feature) {
        auto& graph = *static_cast<Graph*>(context);
        const auto call = graph.next(wreck_calls_select);
        OA_CHECK(call.argument_count == 1);
        OA_CHECK(call.arguments[0].buffer == wreck_defs);
        OA_CHECK(call.arguments[0].offset == (&feature - graph.definitions.data()) * 320);
        OA_CHECK(call.result.buffer == wreck_reader);
        OA_CHECK(!graph.burnt);
        return graph.section;
    }

    static int32_t read_key(
        void* context, uint32_t section, std::span<char> text, const char* key, const char* fallback
    ) {
        auto& graph = *static_cast<Graph*>(context);
        const auto call = graph.next(wreck_calls_value);
        OA_CHECK(call.argument_count == 2);
        OA_CHECK(call.arguments[0].offset == section);
        OA_CHECK(call.arguments[1].buffer == -3);
        OA_CHECK(std::strcmp(key, graph.burnt ? "featureburnt" : "featuredead") == 0);
        OA_CHECK(*fallback == '\0');
        graph.burnt = !graph.burnt;
        const bool present = call.result.buffer == wreck_defs;
        const auto index = static_cast<size_t>(call.result.offset / 320);
        const char* value = present ? graph.definitions.at(index).name : fallback;
        graph.loaded_name = value;
        OA_CHECK(text.size() == static_cast<size_t>(wreck_read_calls[1].arguments[3].offset));
        std::memcpy(text.data(), value, std::strlen(value) + 1);
        return present ? 1 : 0;
    }

    static uint16_t load(void* context, const char* name) {
        auto& graph = *static_cast<Graph*>(context);
        const auto call = graph.next(wreck_calls_load);
        OA_CHECK(call.argument_count == 1);
        OA_CHECK(call.arguments[0].buffer == -2);
        OA_CHECK(graph.loaded_name == name);
        ++graph.game.feature_def_count;
        return static_cast<uint16_t>(call.result.offset);
    }
};

void check_graphs(bool reuse) {
    // An owner can reuse the same storage for many searches. A stale index
    // just beyond the tail must never suppress a newly discovered link.
    std::array<uint16_t, 4> queue{65535, 65535, 65535, 65535};
    for (const auto& row : wreck_cases) {
        if (!reuse)
            queue.fill(65535);
        Graph graph{};
        graph.game.feature_def_count = row.game_count;
        graph.section = row.reader_section;
        graph.calls = std::span{wreck_calls}.subspan(row.first_call, row.call_count);
        graph.definitions[0].flags = row.defs_first;
        graph.definitions[1].flags = row.defs_second;
        graph.definitions[2].flags = row.defs_third;
        for (size_t i = 0; i < graph.definitions.size(); ++i)
            graph.definitions[i].name[0] = static_cast<char>('A' + i);
        auto expected_game = graph.game;
        auto expected = graph.definitions;
        uint8_t progress = row.game_progress;
        uint8_t expected_progress = progress;
        auto expected_queue = queue;
        FeatureTable table{graph.game, graph.definitions, &graph, Graph::load};
        if (!reuse && std::string_view(row.name) == "no replacements") {
            // Even a lone decaying root needs space for its own index.
            oa::test::expect_abort([&] {
                sim_link_feature_wrecks(
                    table,
                    progress,
                    std::span{queue}.first(0),
                    {&graph, Graph::select_block, Graph::read_key}
                );
            });
        }
        sim_link_feature_wrecks(
            table, progress, queue, {&graph, Graph::select_block, Graph::read_key}
        );
        OA_CHECK(!graph.burnt);
        // The bounded list retains every prefix. Compare each prefix with
        // the contents at that stage of growth, including repeated links.
        for (const auto& change :
             std::span{wreck_changes}.subspan(row.first_change, row.change_count)) {
            if (change.buffer == wreck_game) {
                if (change.offset == offsetof(KingdomsGame, feature_def_count))
                    expected_game.feature_def_count = change.value;
                else
                    expected_progress = change.value;
            } else if (change.buffer == wreck_defs) {
                std::as_writable_bytes(std::span{expected})[change.offset] =
                    std::byte{change.value};
            } else {
                OA_CHECK(
                    change.buffer == wreck_one || change.buffer == wreck_pair ||
                    change.buffer == wreck_four
                );
                OA_CHECK(std::as_bytes(std::span{queue})[change.offset] == std::byte{change.value});
                std::as_writable_bytes(std::span{expected_queue})[change.offset] =
                    std::byte{change.value};
            }
        }
        OA_CHECK(std::memcmp(&expected_game, &graph.game, sizeof expected_game) == 0);
        OA_CHECK(progress == expected_progress);
        OA_CHECK(std::memcmp(expected.data(), graph.definitions.data(), sizeof expected) == 0);
        OA_CHECK(queue == expected_queue);

        // The search uses caller storage, so only the list's lifetime and
        // its sizes are visible in the remaining calls.
        int8_t active = -1;
        size_t capacity = 0;
        while (!graph.calls.empty()) {
            const auto call = graph.calls.front();
            graph.calls = graph.calls.subspan(1);
            OA_CHECK(call.argument_count == 1);
            if (call.called == wreck_calls_reserve) {
                const auto bytes = static_cast<size_t>(call.arguments[0].offset);
                if (capacity != 0)
                    OA_CHECK(queue.at(capacity) != 65535);
                capacity = bytes / 2;
                OA_CHECK(capacity <= queue.size());
                const auto release = graph.next(wreck_calls_release);
                OA_CHECK(release.arguments[0].buffer == active);
                active = call.result.buffer;
            } else {
                OA_CHECK(call.called == wreck_calls_release);
                OA_CHECK(call.arguments[0].buffer == active);
                active = -1;
            }
        }
        OA_CHECK(active == -1);
    }
}

void run() {
    check_absent_keys();
    check_graphs(false);
    check_graphs(true);
}
} // namespace wreck_test

namespace shore_test {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::features;
namespace map = oa::kingdoms::sim::map;
namespace movement = oa::kingdoms::sim::movement;

enum OpenSiteBuffer : int8_t {
    open_site_match,
    open_site_unit,
    open_site_definitions,
    open_site_plots,
    open_site_sites,
    open_site_origin,
    open_site_out,
    open_site_units
};

struct OpenSiteCase {
    const char* name{};
    oa::test::Ref kind{};
    oa::test::Ref start{};
    int32_t radius{};
    oa::test::Ref dest{};
    int32_t match_width{};
    int32_t match_height{};
    int32_t match_count{};
    int16_t unit_width{};
    int16_t unit_depth{};
    uint8_t unit_bmcode{};
    uint32_t definitions_size{};
    /// Bit pattern.
    uint32_t definitions_strength{};
    uint32_t definitions_obstacles{};
    /// Bit pattern.
    uint32_t definitions_other{};
    uint32_t plots_a{};
    uint32_t plots_b{};
    uint32_t plots_c{};
    uint32_t plots_d{};
    uint16_t plots_occupant{};
    uint8_t sites_live_a{};
    uint32_t sites_a{};
    uint8_t sites_live_b{};
    uint32_t sites_b{};
    uint8_t sites_live_c{};
    uint32_t sites_c{};
    uint8_t sites_live_d{};
    uint32_t sites_d{};
    int32_t origin_x{};
    int32_t origin_z{};
    uint32_t out_cell{};
    uint16_t units_slot{};
    uint32_t units_motion{};
    uint32_t units_flags{};
    oa::test::Ref current{};
    oa::test::Ref first{};
    oa::test::Ref last{};
    uint8_t result{};
    /// Index into open_site_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& open_site_cases = reference_file.cases<OpenSiteCase, 22>("open_site");
inline const auto& open_site_changes = reference_file.changes<40>("open_site");

enum ShoreGroupBuffer : int8_t {
    shore_group_match,
    shore_group_grid,
    shore_group_definitions,
    shore_group_plots,
    shore_group_starts,
    shore_group_sites,
    shore_group_indices,
    shore_group_yard,
    shore_group_border
};

struct ShoreGroupCase {
    const char* name{};
    oa::test::Ref owner{};
    int32_t match_width{};
    int32_t match_height{};
    int32_t match_count{};
    uint32_t grid_centres{};
    uint32_t grid_shores{};
    int32_t grid_width{};
    int32_t grid_height{};
    oa::test::Ref grid_words{};
    uint32_t definitions_size{};
    /// Bit pattern.
    uint32_t definitions_strength{};
    uint32_t definitions_obstacles{};
    /// Bit pattern.
    uint32_t definitions_other{};
    uint32_t plots_a{};
    uint32_t plots_b{};
    uint32_t plots_c{};
    uint32_t plots_d{};
    uint8_t starts_live{};
    uint32_t starts_tile{};
    uint32_t starts_first{};
    uint32_t starts_second{};
    uint8_t starts_tail{};
    uint32_t starts_final{};
    uint32_t starts_shore{};
    uint8_t sites_live_a{};
    uint32_t sites_a{};
    uint8_t sites_live_b{};
    uint32_t sites_b{};
    uint8_t sites_live_c{};
    uint32_t sites_c{};
    uint8_t sites_live_d{};
    uint32_t sites_d{};
    uint32_t sites_a_shore{};
    uint32_t sites_a_next{};
    uint32_t sites_c_shore{};
    uint32_t sites_d_shore{};
    uint32_t yard_lanes[16]{};
    oa::test::Ref current{};
    oa::test::Ref first{};
    oa::test::Ref last{};
    oa::test::Ref source{};
    oa::test::Ref end{};
    /// Index into shore_group_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into shore_group_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShoreGroupCalled : uint8_t { shore_group_calls_reserve, shore_group_calls_release };

inline const auto& shore_group_cases = reference_file.cases<ShoreGroupCase, 29>("shore_group");
inline const auto& shore_group_changes = reference_file.changes<622>("shore_group");
inline const auto& shore_group_calls = reference_file.calls<ShoreGroupCalled, 1, 76>("shore_group");

/// Rebuilds the sample's two independent coordinate words.
movement::PathTile tile(uint32_t packed) {
    return {static_cast<uint16_t>(packed), static_cast<uint16_t>(packed >> 16)};
}

/// Fills the map, sacred sites and feature definitions shared by both searches.
struct SiteMap {
    KingdomsGame game{};
    KingdomsFeature features[2]{};
    map::MapPlot plots[64]{};
    movement::PathShoreSample sites[4]{};
    map::MapWorld world{};

    template <typename Case>
    explicit SiteMap(const Case& c) {
        world.game = &game;
        world.features = features;
        world.plots = plots;
        game.map_tiles_x = c.match_width;
        game.map_tiles_y = c.match_height;
        game.feature_def_count = c.match_count;
        features[0].footprint_x = static_cast<uint16_t>(c.definitions_size);
        features[0].footprint_z = static_cast<uint16_t>(c.definitions_size >> 16);
        features[0].sacred_site = std::bit_cast<float>(c.definitions_strength);
        features[0].flags = c.definitions_obstacles;
        features[1].sacred_site = std::bit_cast<float>(c.definitions_other);
        const auto set_plot = [&](int i, uint32_t value) {
            plots[i].feature = static_cast<uint16_t>(value);
            plots[i].back_z = static_cast<uint8_t>(value >> 16);
            plots[i].back_x = static_cast<uint8_t>(value >> 24);
        };
        set_plot(9, c.plots_a);
        set_plot(11, c.plots_b);
        set_plot(25, c.plots_c);
        set_plot(26, c.plots_d);
        sites[0] = {c.sites_live_a, tile(c.sites_a), {}};
        sites[1] = {c.sites_live_b, tile(c.sites_b), {}};
        sites[2] = {c.sites_live_c, tile(c.sites_c), {}};
        sites[3] = {c.sites_live_d, tile(c.sites_d), {}};
    }
};

/// Applies a recorded change to one little-endian word.
uint32_t changed_byte(uint32_t value, uint32_t offset, uint8_t byte) {
    const uint32_t shift = (offset % 4u) * 8u;
    return (value & ~(255u << shift)) | (static_cast<uint32_t>(byte) << shift);
}

void nearest(const OpenSiteCase& c) {
    SiteMap state(c);
    KingdomsUnit units[2]{};
    state.world.units = units;
    state.world.units_end = units + 1;
    units[1].slot_index = c.units_slot;
    units[1].motion = c.units_motion;
    units[1].flags = c.units_flags;
    state.plots[9].ground_unit = c.plots_occupant;
    KingdomsUnitDef def{};
    def.footprint_x = c.unit_width;
    def.footprint_z = c.unit_depth;
    def.bmcode = c.unit_bmcode;
    const map::CellPoint start{c.origin_x, 0, c.origin_z};
    const auto size = static_cast<std::size_t>(c.last.offset - c.first.offset) / 101;
    uint32_t actual = c.out_cell;
    const auto found = sim_nearest_open_feature(
        def, nullptr, start, c.radius, actual, {state.sites, size}, state.world, {}
    );
    OA_CHECK(found == c.result);
    uint32_t expected = c.out_cell;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = open_site_changes[c.first_change + i];
        OA_CHECK(change.buffer == open_site_out && change.offset < 4);
        expected = changed_byte(expected, change.offset, change.value);
    }
    OA_CHECK(actual == expected);
}

void cluster(const ShoreGroupCase& c) {
    SiteMap state(c);
    movement::PathShoreSample starts[10]{};
    for (auto& start : starts) {
        start.tile = tile(UINT32_MAX);
        for (auto& shore : start.shores)
            shore = tile(UINT32_MAX);
    }
    for (auto& site : state.sites) {
        for (auto& shore : site.shores)
            shore = tile(UINT32_MAX);
    }
    starts[0].live = c.starts_live;
    starts[0].tile = tile(c.starts_tile);
    starts[0].shores[0] = tile(c.starts_first);
    starts[0].shores[1] = tile(c.starts_second);
    starts[9].live = c.starts_tail;
    starts[9].tile = tile(c.starts_final);
    starts[9].shores[23] = tile(c.starts_shore);
    state.sites[0].shores[0] = tile(c.sites_a_shore);
    state.sites[0].shores[1] = tile(c.sites_a_next);
    state.sites[2].shores[0] = tile(c.sites_c_shore);
    state.sites[3].shores[23] = tile(c.sites_d_shore);
    std::array<uint32_t, 16> words{};
    std::memcpy(words.data(), c.yard_lanes, sizeof c.yard_lanes);
    const oa::kingdoms::sim::orders::YardGrid yard{c.grid_width, c.grid_height, words.data()};
    std::array<uint32_t, 128> border{};
    border.fill(0xa5a5a5a5u);
    auto expected_border = border;
    ShoreGroups site_groups[4]{};
    ShoreClusters groups{};
    groups.centre_count = c.grid_centres;
    groups.shore_count = c.grid_shores;
    groups.sites = site_groups;
    sim_cluster_shore_records(yard, starts, state.sites, state.world, groups, border);

    // The walk borrows a fixed store. Its recorded counterpart grows one
    // word at a time at first, then doubles. Each growth releases the previous
    // allocation after reserving the next. All generations share a test buffer.
    int64_t active_bytes = 0;
    int64_t reserved_bytes = 0;
    int64_t largest = 0;
    for (const auto& call : std::span{shore_group_calls}.subspan(c.first_call, c.call_count)) {
        OA_CHECK(call.argument_count == 1);
        const auto argument = call.arguments[0];
        if (call.called == shore_group_calls_reserve) {
            OA_CHECK(reserved_bytes == 0);
            OA_CHECK(argument.buffer == -1);
            OA_CHECK(argument.offset == (active_bytes == 0 ? 4 : active_bytes * 2));
            OA_CHECK(call.result.buffer == shore_group_border && call.result.offset == 0);
            reserved_bytes = argument.offset;
            if (reserved_bytes > largest)
                largest = reserved_bytes;
        } else {
            OA_CHECK(call.called == shore_group_calls_release);
            OA_CHECK(argument.buffer == (active_bytes == 0 ? -1 : shore_group_border));
            OA_CHECK(argument.offset == 0);
            active_bytes = reserved_bytes;
            reserved_bytes = 0;
        }
    }
    OA_CHECK(active_bytes == 0 && reserved_bytes == 0);
    if (largest != 0) {
        OA_CHECK(largest <= static_cast<int64_t>(sizeof border));
        // A new generation is needed only once its predecessor is full.
        const auto first_new_word = static_cast<size_t>(largest / 8);
        if (first_new_word < border.size())
            OA_CHECK(border[first_new_word] != 0xa5a5a5a5u);
    }

    // The recorded lists hold centres first, then all starts by direction,
    // then all sites by direction. Each unused entry is all ones.
    std::array<uint32_t, 350> expected{};
    expected.fill(UINT32_MAX);
    uint32_t centres = c.grid_centres;
    uint32_t shores = c.grid_shores;
    constexpr uint32_t centre_count_position = 20;
    constexpr uint32_t shore_count_position = 56;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = shore_group_changes[c.first_change + i];
        if (change.buffer == shore_group_grid) {
            const uint32_t word = change.offset & ~3u;
            OA_CHECK(word == centre_count_position || word == shore_count_position);
            auto& value = word == centre_count_position ? centres : shores;
            value = changed_byte(value, change.offset, change.value);
        } else if (change.buffer == shore_group_border) {
            auto& value = expected_border.at(change.offset / 4);
            value = changed_byte(value, change.offset, change.value);
        } else {
            OA_CHECK(change.buffer == shore_group_indices);
            auto& value = expected.at(change.offset / 4);
            value = changed_byte(value, change.offset, change.value);
        }
    }
    OA_CHECK(border == expected_border);
    OA_CHECK(groups.centre_count == centres);
    OA_CHECK(groups.shore_count == shores);
    OA_CHECK(groups.site_count == 4);
    std::size_t at = 0;
    for (const auto& row : groups.starts)
        OA_CHECK(static_cast<uint32_t>(row.centre) == expected[at++]);
    for (const auto& row : site_groups)
        OA_CHECK(static_cast<uint32_t>(row.centre) == expected[at++]);
    for (int slot = 0; slot < 24; ++slot)
        for (const auto& row : groups.starts)
            OA_CHECK(static_cast<uint32_t>(row.directions[slot]) == expected[at++]);
    for (int slot = 0; slot < 24; ++slot)
        for (const auto& row : site_groups)
            OA_CHECK(static_cast<uint32_t>(row.directions[slot]) == expected[at++]);
}

void run() {
    for (const auto& c : open_site_cases)
        nearest(c);
    for (const auto& c : shore_group_cases)
        cluster(c);
}

} // namespace shore_test

namespace reclaim_test {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::features;

enum ReclaimBuffer : int8_t {
    reclaim_unit,
    reclaim_order,
    reclaim_game,
    reclaim_kind,
    reclaim_defs,
    reclaim_plots,
    reclaim_anims,
    reclaim_goal,
    reclaim_seat,
    reclaim_motion
};

struct ReclaimCase {
    const char* name{};
    oa::test::Ref actor{};
    oa::test::Ref job{};
    uint32_t command{};
    oa::test::Ref unit_motion{};
    int32_t unit_x{};
    int32_t unit_z{};
    oa::test::Ref unit_definition{};
    oa::test::Ref unit_seat{};
    uint32_t unit_script{};
    uint32_t unit_machine{};
    uint32_t unit_quiet{};
    uint8_t unit_active{};
    uint32_t unit_flags{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    uint32_t order_bound{};
    uint32_t order_target{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int32_t order_count{};
    oa::test::Ref game_anims{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_count{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    uint32_t game_tick{};
    int32_t game_active_head{};
    int32_t game_settled_head{};
    uint16_t kind_reach{};
    uint32_t kind_traits{};
    uint32_t kind_caps{};
    /// Bit pattern.
    uint32_t defs_energy{};
    uint32_t defs_lifetime{};
    uint32_t defs_flags{};
    uint16_t plots_anchor{};
    uint16_t plots_slot{};
    uint16_t plots_marks{};
    uint16_t plots_index{};
    uint16_t plots_back{};
    uint8_t anims_allow{};
    uint8_t anims_first_allow{};
    uint8_t anims_far_allow{};
    uint32_t anims_links{};
    oa::test::Ref match{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into reclaim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into reclaim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReclaimCalled : uint8_t {
    reclaim_calls_say,
    reclaim_calls_script,
    reclaim_calls_post,
    reclaim_calls_clear,
    reclaim_calls_burst,
    reclaim_calls_session,
    reclaim_calls_allocate,
    reclaim_calls_replace
};

inline const auto& reclaim_cases = reference_file.cases<ReclaimCase, 48>("reclaim");
inline const auto& reclaim_changes = reference_file.changes<175>("reclaim");
inline const auto& reclaim_calls = reference_file.calls<ReclaimCalled, 4, 46>("reclaim");

/// Goal fields at the instant replacement receives the goal. The two references
/// in the prefix are represented separately by the goal kind and order token.
struct GoalSample {
    std::string_view name{};
    uint16_t flags{};
    int16_t radius{};
    int16_t height{};
    uint16_t heading{};
    int16_t piece{};
    uint32_t unit{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

constexpr GoalSample samples[] = {
    {"height alone", 48, 14464, 0, 0, -1, 3, 0, 8, 0},
    {"approach", 48, 24, 0, 0, -1, 3, 12345, -17, 71923},
    {"scatter", 96, 0, 0, 20586, -1, 3, 554433, -17, -160493},
    {"scatter wrap", 96, 0, 0, 30781, -1, 3, -418855415, -17, 2106206123},
    {"scatter zero", 96, 0, 0, 682, -1, 3, 297, -17, -124325},
    {"scatter north", 96, 0, 0, 30272, -1, 3, 219305, -17, -754461},
    {"scatter crossover", 96, 0, 0, 16378, -1, 3, -2146435071, -17, 1048577},
};

/// Compares the records in full, including all fields the order leaves untouched.
template <class T>
void check_record(const ReclaimCase& c, ReclaimBuffer buffer, T before, const T& after) {
    auto* bytes = reinterpret_cast<unsigned char*>(&before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = reclaim_changes[c.first_change + i];
        OA_CHECK(
            change.buffer == reclaim_unit || change.buffer == reclaim_order ||
            change.buffer == reclaim_anims || change.buffer == reclaim_plots ||
            change.buffer == reclaim_game
        );
        if (change.buffer != buffer)
            continue;
        OA_CHECK(change.offset < sizeof(T));
        if (change.offset < sizeof(T))
            bytes[change.offset] = change.value;
    }
    OA_CHECK(std::memcmp(&before, &after, sizeof(T)) == 0);
}

struct Fixture {
    const ReclaimCase& c;
    KingdomsGame game{};
    KingdomsUnit unit{};
    KingdomsPlayer seat{};
    KingdomsUnitDef type{};
    orders::KingdomsOrder order{};
    std::array<KingdomsFeature, 2> defs{};
    std::array<FeatureAnimation, 258> anims{};
    std::array<map::MapPlot, 4> plots{};
    movement::Motion motion{};
    std::array<uint8_t, 168> storage{};
    std::array<uint8_t, 3> used{};
    orders::GoalStore goals{};
    uint32_t seed{};
    FeatureObjects objects{game, plots, defs};
    FeatureEvents events{objects, seed, 0, this, session};
    FeatureReclaimEnv env{events};
    uint32_t calls{};
    uint32_t scripts{};
    uint32_t expected_slot{};

    explicit Fixture(const ReclaimCase& row) : c(row) {
        unit.motion = c.unit_motion.buffer == reclaim_motion ? 1u : 0u;
        unit.seat = 1;
        unit.def = 1;
        unit.pos_x = c.unit_x;
        unit.pos_z = c.unit_z;
        unit.script = c.unit_script;
        unit.script_machine = c.unit_machine;
        unit.callback_cleared = c.unit_quiet;
        unit.activity = c.unit_active;
        unit.flags = c.unit_flags;
        order.self = 12;
        order.state = c.order_state;
        order.pieces = c.order_pieces;
        order.bound = c.order_bound;
        order.target = c.order_target;
        order.pos_x = c.order_x;
        order.pos_y = c.order_y;
        order.pos_z = c.order_z;
        order.count = c.order_count;
        game.map_tiles_x = c.game_width;
        game.map_tiles_y = c.game_height;
        game.feature_def_count = c.game_count;
        game.sim_tick = c.game_tick;
        type.build_distance = c.kind_reach;
        type.trait_flags = c.kind_traits;
        type.capability_flags = c.kind_caps;
        defs[1].energy = std::bit_cast<float>(c.defs_energy);
        defs[1].decompose_time = c.defs_lifetime;
        defs[1].flags = c.defs_flags;
        plots[0].feature = c.plots_anchor;
        plots[0].back_z = static_cast<uint8_t>(c.plots_slot);
        plots[0].back_x = static_cast<uint8_t>(c.plots_slot >> 8);
        plots[0].marks = c.plots_marks;
        plots[3].feature = c.plots_index;
        plots[3].back_z = static_cast<uint8_t>(c.plots_back);
        plots[3].back_x = static_cast<uint8_t>(c.plots_back >> 8);
        anims[0].allow = c.anims_first_allow;
        anims[1].allow = c.anims_allow;
        anims[257].allow = c.anims_far_allow;
        goals = {storage.data(), used.data(), 3, 0};
        used[1] = 1;
        expected_slot = 2;
        if (c.order_state == 3) {
            used[2] = 1;
            expected_slot = 0;
        }
        env.goals = &goals;
        game.feature_index = c.game_active_head;
        game.feature_slot = c.game_settled_head;
        anims[0].next = static_cast<int16_t>(c.anims_links);
        anims[0].prev = static_cast<int16_t>(c.anims_links >> 16);
        if (c.game_anims.buffer == reclaim_anims)
            objects.animations = anims;
        env.motion = &motion;
        env.links = {&type, &seat, nullptr, &motion, nullptr};
        env.hooks = {this, say, burst};
        env.flight.context = this;
        env.flight.clear_weapon_busy = clear;
        env.flight.toggle_activity = toggle;
        env.flight.play_and_post = script;
        env.flight.post_script_event = post;
        env.activity.context = this;
        env.activity.start_script = script;
        env.activity.player_from_ref = player;
        env.goal.context = this;
        env.goal.link_make = link;
        env.queue.context = this;
        env.queue.replace_goal = replace;
    }

    static Fixture& self(void* p) { return *static_cast<Fixture*>(p); }

    void expect(ReclaimCalled which, std::initializer_list<oa::test::Ref> args) {
        OA_CHECK(calls < c.call_count);
        if (calls >= c.call_count)
            return;
        const auto& event = reclaim_calls[c.first_call + calls++];
        OA_CHECK(event.called == which);
        OA_CHECK(event.argument_count == args.size());
        size_t i{};
        for (const auto arg : args) {
            OA_CHECK(event.arguments[i].buffer == arg.buffer);
            OA_CHECK(event.arguments[i].offset == arg.offset);
            ++i;
        }
    }

    static void say(void* p, KingdomsUnit& actor, const char* key) {
        auto& f = self(p);
        OA_CHECK(&actor == &f.unit && std::string_view(key) == "UNITCHATTER_RECLAIMFAILED");
        f.expect(reclaim_calls_say, {f.c.actor, {-3, 0}});
    }

    static void burst(void* p, oa_ref32 machine, int32_t size, int32_t effect) {
        self(p).expect(reclaim_calls_burst, {{-1, machine}, {-1, size}, {-1, effect}});
    }

    static uint32_t session(void* p, oa_ref32 mission) {
        self(p).expect(reclaim_calls_session, {{-1, mission}});
        return 0;
    }

    static void clear(void* p, KingdomsUnit* actor, int32_t slots) {
        auto& f = self(p);
        OA_CHECK(actor == &f.unit);
        f.expect(reclaim_calls_clear, {f.c.actor, {-1, slots}});
    }

    static void toggle(void* p, KingdomsUnit* actor, int32_t kind, int32_t value) {
        auto& f = self(p);
        OA_CHECK(actor == &f.unit);
        orders::net_send_unit_activity(
            *actor, static_cast<uint32_t>(kind), static_cast<uint32_t>(value), f.env.activity
        );
    }

    static KingdomsPlayer* player(void* p, oa_ref32 seat_ref) {
        OA_CHECK(seat_ref == 1);
        return &self(p).seat;
    }

    static void script(void* p, uint32_t slot, const char* name, int32_t first, int32_t second) {
        auto& f = self(p);
        const std::string_view names[]{"MaybeBuilding", "Activate", "BeginFlight"};
        if (std::string_view(f.c.name) == "activity already set") {
            OA_CHECK(std::string_view(name) == (f.scripts == 0 ? "MaybeBuilding" : "BeginFlight"));
            ++f.scripts;
        } else if (std::string_view(f.c.name) == "flight") {
            OA_CHECK(f.scripts < 3);
            if (f.scripts < 3)
                OA_CHECK(name == names[f.scripts]);
            ++f.scripts;
        } else {
            OA_CHECK(std::string_view(name) == "StopBuilding");
        }
        f.expect(reclaim_calls_script, {{-1, slot}, {-3, 0}, {-1, first}, {-1, second}});
    }

    static void post(void* p, KingdomsUnit* actor, const char* name) {
        auto& f = self(p);
        OA_CHECK(actor == &f.unit && std::string_view(name) == "BeginFlight");
        f.expect(reclaim_calls_post, {f.c.actor, {-3, 0}});
    }

    static void link(void* p, movement::AirborneLink* item, KingdomsUnit* bound, uint32_t extra) {
        auto& f = self(p);
        OA_CHECK(!bound && extra == 0);
        *item = {};
        OA_CHECK(f.goals.cursor == f.expected_slot && f.used[f.expected_slot] == 1);
        f.expect(reclaim_calls_allocate, {{-1, sizeof(movement::VtolGoal)}});
    }

    static void replace(void* p, orders::KingdomsOrder& job, uint32_t token) {
        auto& f = self(p);
        OA_CHECK(&job == &f.order && token == f.expected_slot + 1);
        f.expect(reclaim_calls_replace, {f.c.job, {reclaim_goal, 0}});
        movement::VtolGoal goal{};
        std::memcpy(&goal, f.storage.data() + f.expected_slot * 56, sizeof(goal));
        OA_CHECK(goal.owner.kind == 2 && goal.owner.order == 12);
        for (const auto& sample : samples) {
            if (sample.name != f.c.name)
                continue;
            OA_CHECK(goal.flags == sample.flags && goal.arrival_radius == sample.radius);
            OA_CHECK(goal.altitude == sample.height && goal.bearing == sample.heading);
            OA_CHECK(goal.query_point == sample.piece && goal.unit == sample.unit);
            OA_CHECK(
                goal.position_x == sample.x && goal.position_y == sample.y &&
                goal.position_z == sample.z
            );
            return;
        }
        OA_CHECK(false);
    }

    void check() {
        const auto before_unit = unit;
        const auto before_order = order;
        const auto before_anims = anims;
        const auto before_game = game;
        const auto before_plots = plots;
        seed = c.seed;
        const auto result = sim_order_reclaim_feature(unit, type, order, c.command, env);
        OA_CHECK(result == c.result);
        OA_CHECK(seed == (c.seed_written ? c.seed_after : c.seed));
        OA_CHECK(calls == c.call_count);
        check_record(c, reclaim_game, before_game, game);
        check_record(c, reclaim_plots, before_plots, plots);
        check_record(c, reclaim_unit, before_unit, unit);
        check_record(c, reclaim_order, before_order, order);
        check_record(c, reclaim_anims, before_anims, anims);
    }
};

/// A match must stop if its owner gives it too little storage. Keep the
/// backing arrays intact so each check exercises the supplied limit.
template <class Limit>
void check_limit(std::string_view name, Limit limit) {
    for (const auto& c : reclaim_cases) {
        if (name != c.name)
            continue;
        oa::test::expect_abort([&] {
            auto fixture = std::make_unique<Fixture>(c);
            limit(*fixture);
            fixture->check();
        });
        return;
    }
    OA_CHECK(false);
}

void run() {
    check_limit("smoke", [](Fixture& f) { f.objects.animations = f.objects.animations.first(1); });
    check_limit("working", [](Fixture& f) {
        f.objects.definitions = f.objects.definitions.first(1);
    });
    check_limit("approach", [](Fixture& f) { f.used.fill(1); });
    for (const auto& c : reclaim_cases)
        std::make_unique<Fixture>(c)->check();
}
} // namespace reclaim_test

} // namespace

int main() {
    placement_test::run();
    wreck_test::run();
    shore_test::run();
    reclaim_test::run();
    return oa::test::check_exit_status();
}
