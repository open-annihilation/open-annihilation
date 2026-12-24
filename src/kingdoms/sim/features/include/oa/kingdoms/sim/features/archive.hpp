// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Features stored with a battle.
#pragma once
#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/sim/features/placement.hpp"

namespace oa::kingdoms::sim::features {
#pragma pack(push, 1)

/// Name in the saved definition order, zero padded unless full.
struct SavedFeatureName {
    char text[128]{};
};

/// Static picture. All three feature lists begin each entry this way.
struct SavedFeature {
    uint16_t x{};
    uint16_t z{};
    uint16_t definition{};
    uint16_t damage{};
};

/// A burning, dying or reclaimed picture.
struct SavedPicture {
    SavedFeature feature{};
    uint8_t frame{};
    uint8_t action{};
};

/// A model retains its full position and orientation.
struct SavedModel {
    SavedFeature feature{};
    map::CellPoint position{};
    core::battle::AxisAngles angles{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(SavedFeatureName, 128);
OA_ASSERT_OFFSET(SavedFeatureName, text, 0);
OA_ASSERT_SIZE(SavedFeature, 8);
OA_ASSERT_OFFSET(SavedFeature, x, 0);
OA_ASSERT_OFFSET(SavedFeature, z, 2);
OA_ASSERT_OFFSET(SavedFeature, definition, 4);
OA_ASSERT_OFFSET(SavedFeature, damage, 6);
OA_ASSERT_SIZE(SavedPicture, 10);
OA_ASSERT_OFFSET(SavedPicture, feature, 0);
OA_ASSERT_OFFSET(SavedPicture, frame, 8);
OA_ASSERT_OFFSET(SavedPicture, action, 9);
OA_ASSERT_SIZE(SavedModel, 26);
OA_ASSERT_OFFSET(SavedModel, feature, 0);
OA_ASSERT_OFFSET(SavedModel, position, 8);
OA_ASSERT_OFFSET(SavedModel, angles, 20);

/// The file owner supplies one name and index per saved definition and
/// one pending link per loaded definition. The missing word leaves 65535
/// usable indices. Opening makes the definition files available to the
/// table and wreck readers. Closing releases them after linking.
struct FeatureRestore {
    FeatureTable& table;
    uint8_t& progress;
    std::span<SavedFeatureName> names;
    std::span<uint16_t> indices;
    std::span<uint16_t> pending;
    FeatureWreckHooks wreck;
    void (*open)(void*){};
    void (*close)(void*){};
};

/// Writes the definition names and three lists of placed features in map order.
///
/// @param[in,out] bank open saved battle
/// @param objects match terrain, definitions and animation pool
/// @param[out] names one slot per live definition, at most 65535
void net_list_feature_types(
    oa::data::save_bank::Bank& bank,
    const FeatureObjects& objects,
    std::span<SavedFeatureName> names
);

/// Tells whether a match can hold the features of a saved battle.
///
/// @param[in,out] bank saved battle, whose blob positions are moved
/// @param columns cells across the battle's map; any saved cell fits the default
/// @param rows cells down the battle's map
/// @return false when it lists more names or moving features than a match
///     has, a feature past the names it lists, or one outside the map
[[nodiscard]] bool saved_features_fit(
    oa::data::save_bank::Bank& bank, uint32_t columns = 1u << 16, uint32_t rows = 1u << 16
);

/// Resolves the saved definition order and places pictures before models.
///
/// @param[in,out] bank saved battle with its blobs at the start
/// @param[in,out] events match receiving the features and animation changes
/// @param[in,out] restore definition files, scratch storage and loading progress
void net_describe_feature_counts(
    oa::data::save_bank::Bank& bank, FeatureEvents& events, FeatureRestore& restore
);
} // namespace oa::kingdoms::sim::features
