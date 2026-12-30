// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/sim/features/pool.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <span>

namespace oa::kingdoms::present::model {

/// The map reuses a unit and its definition for each three-dimensional feature.
struct FeatureModel {
    KingdomsUnit& unit;
    KingdomsUnitDef& definition;
    KingdomsModelObject& object;
};

/// One picture of a feature that stands on the map: its body, a flame on it,
/// or its shadow on the ground.
struct StandingPicture {
    const formats::gaf::Frame* frame{};
    int32_t x{}; ///< where its hotspot lies, frame pixels
    int32_t y{};
    int32_t elevation{}; ///< how high the ground is at the feature, map pixels
    uint8_t blend{};     ///< nonzero to mix it half and half
    int32_t mode{};      ///< a low byte other than 0 mixes it by `alpha`
    uint32_t alpha{};
    bool shadow{}; ///< it lies on the ground
};

/// Scene and frame lookups for the map's depth-ordered picture layers.
struct FeatureDraw {
    void* context{};
    bool shadows{};
    FeatureModel (*model)(void*, oa_ref32){};
    void (*submit)(void*, const KingdomsUnit&){};
    oa_ref32 (*acquire)(void*){};
    void (*release)(void*){};
    void (*state)(void*, oa_ref32, int32_t){};
    const formats::gaf::Frame* (*first)(void*, oa_ref32){};
    const formats::gaf::Frame* (*current)(void*, const KingdomsFeatureCursor&){};
    /// Optional. Draws a picture of a feature with a height in place of `draw`,
    /// for a view from another side.
    void (*standing)(void*, const StandingPicture& picture){};
    void (*draw)(void*, const formats::gaf::Frame*, int32_t, int32_t, uint8_t, int32_t, uint32_t){};
    /// Optional. Hands over the 16.16 map place of the next `draw`'s picture, for a
    /// view from another side.
    void (*place)(void*, const sim::map::CellPoint& point){};
    /// Draws a live feature's attached emitter after its picture layers.
    void (*effect)(void*, oa_ref32){};
    /// The white picture of a frame (see `whitened_frame`), kept as long as the frame.
    const formats::gaf::Frame* (*whitened)(void*, const formats::gaf::Frame*){};
};

/// The white picture a cleared feature fades out as. Each texel the frame
/// draws, other than its transparency index, takes palette index 255. Every
/// other texel is the transparency index and is not drawn.
/// @param frame a paletted frame without layers
/// @return the copy, with the frame's size, origin and palette
[[nodiscard]] formats::gaf::Frame whitened_frame(const formats::gaf::Frame& frame);

/// Projects a feature using its four terrain corners and draws its pictures in depth order.
/// A cleared picture feature fades out as the white picture of its type's body,
/// at the opacity its shrinking scale gives.
/// @param game viewport and terrain stride
/// @param cells terrain starting at the feature anchor
/// @param type feature definition from the anchor
/// @param animations live animation slots
/// @param x anchor column
/// @param z anchor row
/// @param hooks scene operations and display options
void render_draw_map_feature(
    const KingdomsGame& game,
    std::span<const sim::map::MapPlot> cells,
    const KingdomsFeature& type,
    std::span<const sim::features::FeatureAnimation> animations,
    int32_t x,
    int32_t z,
    const FeatureDraw& hooks
);

} // namespace oa::kingdoms::present::model
