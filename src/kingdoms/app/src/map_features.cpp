// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "map_features.hpp"

#include "oa/kingdoms/sim/features.hpp"
#include "oa/kingdoms/sim/scenario/mission_files.hpp"
#include "oa/sim/feature_lists.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace oa::kingdoms::app {
namespace {

/// Whole tables occupy the first slot of their respective stores.
constexpr oa_ref32 first_slot = 1;

/// Keeps the two views and the match's packed count together across growth.
void publish_definitions(MapFeatures& match) {
    auto& game = match.table.game;
    match.table.definitions = match.scenery.features;
    match.objects.definitions = match.table.definitions;
    game.feature_defs = match.table.definitions.empty() ? 0 : first_slot;
    game.feature_def_count = static_cast<int32_t>(match.table.definitions.size());
}

/// Mission features and wrecks search the same files as the map.
uint16_t append_feature(void* context, const char* name) {
    auto& match = *static_cast<MapFeatures*>(context);
    const auto index =
        data::defs_features::load_named_feature(match.files, name, match.scenery, &match.sources);
    publish_definitions(match);
    return index;
}

} // namespace

void set_feature_mode(uint16_t& flags, uint8_t mode) noexcept {
    constexpr uint16_t keep_high_flags = 0xff00;
    flags = static_cast<uint16_t>((flags & keep_high_flags) | mode);
}

void open_map_features(
    const sim::scenario::mission_state::Mission& mission,
    std::span<const formats::tnt::FeatureRecord> names,
    MapFeatures& match,
    const FeatureColours& colours
) {
    using sim::features::not_implemented;
    auto& game = match.table.game;
    match.animations.resize(OA_KINGDOMS_FEATURE_ANIM_COUNT);
    game.feature_anim = first_slot;
    oa::sim::feature_lists::initialize_free_list<OA_KINGDOMS_FEATURE_ANIM_COUNT>(
        match.animations.data()
    );
    match.objects.animations = match.animations;
    game.feature_index = sim::features::feature_link_none;
    game.feature_slot = sim::features::feature_link_none;
    game.feature_extra = 0;

    match.feature_unit = {};
    game.feature_unit = first_slot;
    match.feature_unit.unit.def = offsetof(FeatureUnit, definition);
    data::defs_features::reset(&match.scenery);
    publish_definitions(match);
    match.table.context = &match;
    match.table.load = append_feature;

    std::string stem{sim::scenario::mission_files::map_get_mission_name(mission)};
    stem += "_features";
    if (!colours.palette)
        not_implemented("open feature palette");
    game.feature_palette = colours.palette(colours.context, stem.c_str());
    if (!colours.shade)
        not_implemented("load feature shade table");
    game.feature_shade = colours.shade(colours.context, stem.c_str());
    if (!colours.blue)
        not_implemented("load feature underwater table");
    game.feature_blue = colours.blue(colours.context, stem.c_str());
    if (!colours.alpha)
        not_implemented("load feature blend table");
    game.feature_alpha = colours.alpha(colours.context, stem.c_str());
    // Models refer to the match's palette slot, even if the picture was missing.
    match.sources.feature_palette = offsetof(KingdomsGame, feature_palette);
    for (const auto& feature : names)
        append_feature(&match, feature.name.c_str());
}

} // namespace oa::kingdoms::app
