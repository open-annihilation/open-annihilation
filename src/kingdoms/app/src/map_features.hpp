// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/data/defs_features.hpp"
#include "oa/kingdoms/sim/features/placement.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"

#include <span>
#include <vector>

namespace oa::kingdoms::app {

#pragma pack(push, 1)

/// A map feature's unit carries its definition immediately after the unit.
/// Its definition reference counts bytes from the start of this pair.
struct FeatureUnit {
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(FeatureUnit, 0x3dc);
OA_ASSERT_OFFSET(FeatureUnit, unit, 0);
OA_ASSERT_OFFSET(FeatureUnit, definition, 0x138);

/// The owner keeps this storage at a stable address while loading the map,
/// mission features and replacement chains. Each append refreshes both
/// definition views, including when the definition vector moves.
struct MapFeatures {
    const data::defs_features::FeatureFiles& files;
    data::defs_features::FeatureTable& scenery;
    data::defs_features::FeatureSources sources;
    sim::features::FeatureTable& table;
    sim::features::FeatureObjects& objects;
    std::vector<sim::features::FeatureAnimation> animations{};
    FeatureUnit feature_unit{};
};

/// The picture owner retains the colours and tables until the match closes.
/// All four lookups take the same file stem. A missing file gives a null slot.
struct FeatureColours {
    void* context{};
    oa_ref32 (*palette)(void*, const char*){};
    oa_ref32 (*shade)(void*, const char*){};
    oa_ref32 (*blue)(void*, const char*){};
    oa_ref32 (*alpha)(void*, const char*){};
};

/// Sets a feature animation's repeat mode, preserving the upper byte.
/// @param[in,out] flags the sequence's repeat word
/// @param mode repeat byte selected by the feature definition
void set_feature_mode(uint16_t& flags, uint8_t mode) noexcept;

/// Opens the feature pool, reads its colours and loads the map's named definitions.
/// @param mission supplies the kingdom name
/// @param names feature names in map order
/// @param[in,out] match storage and host services for this match
/// @param colours picture and table lookups
/// @quirk Repeated names grow the table again. A miss does not stop the walk.
void open_map_features(
    const sim::scenario::mission_state::Mission& mission,
    std::span<const formats::tnt::FeatureRecord> names,
    MapFeatures& match,
    const FeatureColours& colours
);

} // namespace oa::kingdoms::app
