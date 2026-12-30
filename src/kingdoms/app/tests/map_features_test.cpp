// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "map_features.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace tnt = oa::formats::tnt;
namespace defs = data::defs_features;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/app/tests/cases/map_features_test.txt"};

enum MapFeaturesBuffer : int8_t { map_features_game, map_features_mission, map_features_terrain, map_features_names, map_features_animations, map_features_unit };

struct MapFeaturesCase {
    oa::test::Ref map{};
    oa::test::Ref game_scenario{};
    uint32_t game_heads[3]{};
    uint32_t game_types{};
    uint32_t game_links[6]{};
    uint8_t mission_kingdom[8]{};
    int32_t terrain_count{};
    oa::test::Ref terrain_names{};
    uint32_t names_index0{};
    uint8_t names_name0[8]{};
    uint32_t names_index1{};
    uint8_t names_name1[8]{};
    uint32_t names_index2{};
    uint8_t names_name2[8]{};
    uint32_t names_index3{};
    uint8_t names_name3[8]{};
    oa::test::Ref world{};
    /// Index into map_features_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into map_features_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MapFeaturesCalled : uint8_t { map_features_calls_reserve, map_features_calls_palette, map_features_calls_shade, map_features_calls_blue, map_features_calls_alpha, map_features_calls_load };
using MapFeaturesCall = oa::test::Call<MapFeaturesCalled, 2>;

inline const auto& map_features_cases = reference_file.cases<MapFeaturesCase, 2>("map_features");
inline const auto& map_features_changes = reference_file.changes<17386>("map_features");
inline const auto& map_features_calls = reference_file.calls<MapFeaturesCalled, 2, 16>("map_features");

enum FeatureModesBuffer : int8_t { feature_modes_label, feature_modes_game, feature_modes_definition, feature_modes_section, feature_modes_picture, feature_modes_header, feature_modes_animation, feature_modes_flame };

struct FeatureModesCase {
    const char* name{};
    oa::test::Ref key{};
    uint16_t animation_flags{};
    uint16_t flame_flags{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into feature_modes_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into feature_modes_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FeatureModesCalled : uint8_t { feature_modes_calls_find_block, feature_modes_calls_grow, feature_modes_calls_read_text, feature_modes_calls_read_number, feature_modes_calls_find_number, feature_modes_calls_build_path, feature_modes_calls_copy_path, feature_modes_calls_open_image, feature_modes_calls_initialize, feature_modes_calls_allocate, feature_modes_calls_open_sequence, feature_modes_calls_flame_file, feature_modes_calls_flame_sequence, feature_modes_calls_read_weapon };

inline const auto& feature_modes_cases = reference_file.cases<FeatureModesCase, 2>("feature_modes");
inline const auto& feature_modes_changes = reference_file.changes<50>("feature_modes");
inline const auto& feature_modes_calls = reference_file.calls<FeatureModesCalled, 5, 98>("feature_modes");

// clang-format on

template <typename T>
auto bytes(T& field) {
    return std::as_writable_bytes(std::span{&field, 1});
}

void apply(const MapFeaturesCase& c, MapFeaturesBuffer which, std::span<std::byte> target) {
    for (const auto& item :
         std::span{map_features_changes}.subspan(c.first_change, c.change_count)) {
        if (item.buffer != which)
            continue;
        OA_CHECK(item.offset < target.size());
        if (item.offset < target.size())
            target[item.offset] = static_cast<std::byte>(item.value);
    }
}

struct Replay {
    const MapFeaturesCase& c;
    KingdomsGame game{};
    sim::scenario::mission_state::Mission mission{};
    sim::features::FeatureTable table{game};
    sim::features::FeatureObjects objects{game};
    defs::FeatureFiles files{};
    defs::FeatureTable scenery{};
    app::MapFeatures match{files, scenery, {}, table, objects};
    std::span<const MapFeaturesCall> calls{
        std::span{map_features_calls}.subspan(c.first_call, c.call_count)
    };
    std::size_t next{};
    std::string stem{};

    void prepare() {
        game.mission = 1;
        game.feature_index = static_cast<int32_t>(c.game_heads[0]);
        game.feature_slot = static_cast<int32_t>(c.game_heads[1]);
        game.feature_extra = c.game_heads[2];
        game.feature_def_count = static_cast<int32_t>(c.game_types);
        game.feature_defs = c.game_links[0];
        game.feature_palette = c.game_links[1];
        std::memcpy(
            game.block_after_feature_palette,
            &c.game_links[2],
            sizeof game.block_after_feature_palette
        );
        game.feature_shade = c.game_links[3];
        game.feature_blue = c.game_links[4];
        game.feature_alpha = c.game_links[5];
        std::memcpy(mission.kingdom, c.mission_kingdom, sizeof c.mission_kingdom);
        stem = std::string{mission.kingdom} + "_features";

        constexpr char text[] = "[Oak]{object=Tree;}\n[Stone]{object=Rock;}\n[Ash]{object=Ash;}\n";
        auto& document = files.documents.emplace_back();
        OA_CHECK(
            oa::formats::tdf::parse_text(document.get(), text, sizeof text - 1, false, nullptr)
        );

        scenery.features.resize(1);
        scenery.text.resize(1);
        match.animations.resize(OA_KINGDOMS_FEATURE_ANIM_COUNT);
        for (auto& animation : match.animations)
            animation.damage = UINT16_MAX;
        auto unit = bytes(match.feature_unit);
        std::fill(unit.begin(), unit.end(), std::byte{0xa5});
    }

    void reserve(MapFeaturesBuffer buffer, std::size_t size) {
        const auto& call = calls[next++];
        OA_CHECK(call.called == map_features_calls_reserve);
        OA_CHECK(call.result.buffer == buffer);
        OA_CHECK(static_cast<std::size_t>(call.arguments[1].offset) == size);
    }

    template <MapFeaturesCalled Kind>
    static oa_ref32 colour(void* context, const char* stem_name) {
        auto& replay = *static_cast<Replay*>(context);
        if constexpr (Kind == map_features_calls_palette) {
            replay.reserve(map_features_animations, replay.objects.animations.size_bytes());
            replay.reserve(map_features_unit, sizeof replay.match.feature_unit);
            OA_CHECK(replay.scenery.features.empty() && replay.scenery.text.empty());
            OA_CHECK(!replay.game.feature_defs && !replay.game.feature_def_count);
        }
        OA_CHECK(replay.stem == stem_name);
        const auto& call = replay.calls[replay.next++];
        OA_CHECK(call.called == Kind);
        return static_cast<oa_ref32>(call.result.offset);
    }

    void check_records(KingdomsGame& expected) {
        app::FeatureUnit unit{};
        auto initialized = bytes(unit);
        std::fill(initialized.begin(), initialized.end(), std::byte{0xa5});
        apply(c, map_features_unit, initialized);
        apply(c, map_features_game, bytes(expected));
        unit.unit.def -= expected.feature_unit;
        expected.feature_anim = expected.feature_anim ? 1u : 0u;
        expected.feature_unit = expected.feature_unit ? 1u : 0u;
        OA_CHECK(std::memcmp(&match.feature_unit, &unit, sizeof unit) == 0);
        OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
        OA_CHECK(objects.animations.data() == match.animations.data());
        std::vector<std::byte> animations(objects.animations.size_bytes());
        apply(c, map_features_animations, animations);
        OA_CHECK(std::memcmp(match.animations.data(), animations.data(), animations.size()) == 0);
    }

    void check_names(std::span<const tnt::FeatureRecord> names) {
        OA_CHECK(calls.size() - next == names.size());
        OA_CHECK(table.definitions.size() == scenery.features.size());
        OA_CHECK(table.definitions.data() == scenery.features.data());
        OA_CHECK(objects.definitions.data() == table.definitions.data());
        OA_CHECK(table.definitions.size() == static_cast<std::size_t>(game.feature_def_count));
        for (const auto& call : calls.subspan(next)) {
            OA_CHECK(call.called == map_features_calls_load);
            OA_CHECK(call.arguments[0].buffer == map_features_names);
            const auto offset = static_cast<std::size_t>(call.arguments[0].offset);
            OA_CHECK(
                offset % tnt::layout::feature_record_bytes == tnt::layout::feature_name_offset
            );
            const auto name = offset / tnt::layout::feature_record_bytes;
            const auto index = static_cast<std::size_t>(call.result.offset);
            if (index == OA_KINGDOMS_NO_FEATURE) {
                OA_CHECK(
                    sim::features::sim_find_feature_def(table, names[name].name.c_str()) == index
                );
                continue;
            }
            OA_CHECK(index < table.definitions.size());
            if (index < table.definitions.size()) {
                const auto& definition = table.definitions[index];
                OA_CHECK(names[name].name == definition.name);
                OA_CHECK(definition.palette == offsetof(KingdomsGame, feature_palette));
            }
        }
        OA_CHECK(table.load && table.context == &match);
    }

    void run() {
        prepare();
        KingdomsGame expected = game;
        const std::array names{
            tnt::FeatureRecord{c.names_index0, reinterpret_cast<const char*>(c.names_name0)},
            tnt::FeatureRecord{c.names_index1, reinterpret_cast<const char*>(c.names_name1)},
            tnt::FeatureRecord{c.names_index2, reinterpret_cast<const char*>(c.names_name2)},
            tnt::FeatureRecord{c.names_index3, reinterpret_cast<const char*>(c.names_name3)}
        };
        const auto selected = std::span{names}.first(static_cast<std::size_t>(c.terrain_count));
        const app::FeatureColours colours{
            this,
            colour<map_features_calls_palette>,
            colour<map_features_calls_shade>,
            colour<map_features_calls_blue>,
            colour<map_features_calls_alpha>
        };
        app::open_map_features(mission, selected, match, colours);
        check_records(expected);
        check_names(selected);
    }
};

/// Only the repeat words belong to the feature animation binding. The definition
/// reader sets the burn mode again when the feature also has a front flame.
void check_feature_modes(const FeatureModesCase& row) {
    struct Pictures {
        uint16_t burn{};
        uint16_t flame{};
    } pictures{row.animation_flags, row.flame_flags};

    auto expected = pictures;
    for (const auto& change :
         std::span{feature_modes_changes}.subspan(row.first_change, row.change_count)) {
        if (change.buffer != feature_modes_animation && change.buffer != feature_modes_flame)
            continue;
        OA_CHECK(change.offset == 2);
        auto& word = change.buffer == feature_modes_animation ? expected.burn : expected.flame;
        word = static_cast<uint16_t>(((word >> 8) << 8) | change.value);
    }
    const auto calls = std::span{feature_modes_calls}.subspan(row.first_call, row.call_count);
    const bool flame = std::any_of(calls.begin(), calls.end(), [](const auto& call) {
        return call.called == feature_modes_calls_flame_sequence;
    });
    defs::FeatureHost host{};
    host.user = &pictures;
    host.open_picture = [](void*, const char*) -> uint32_t { return 1; };
    host.open_sequence = [](void*, uint32_t, const char*) -> uint32_t { return 1; };
    host.open_flame = [](void*, const char*) -> uint32_t { return 2; };
    host.mark_sequence = [](void* context, uint32_t link, uint8_t mode) {
        auto& store = *static_cast<Pictures*>(context);
        OA_CHECK(link == 1 || link == 2);
        app::set_feature_mode(link == 1 ? store.burn : store.flame, mode);
    };
    defs::FeatureSources sources{};
    sources.host = &host;
    defs::FeatureTable table{};
    std::string text = "[Lit]{filename=Tree;seqnameburn=burn;";
    if (flame)
        text += "seqnamefrontflame=front;";
    text += "}";
    OA_CHECK(
        defs::load_text(text.data(), static_cast<uint32_t>(text.size()), &table, &sources, nullptr)
    );
    OA_CHECK(table.features.size() == 1);
    OA_CHECK(pictures.burn == expected.burn);
    OA_CHECK(pictures.flame == expected.flame);
}

} // namespace

int main() {
    for (const auto& row : feature_modes_cases)
        check_feature_modes(row);
    for (const auto& c : map_features_cases)
        Replay{c}.run();
    return oa::test::check_exit_status();
}
