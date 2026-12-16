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
    /// Optional submission of a standing body with its terrain elevation.
    void (*standing)(void*, const formats::gaf::Frame*, int32_t, int32_t, int32_t){};
    void (*draw)(void*, const formats::gaf::Frame*, int32_t, int32_t, uint8_t, int32_t, uint32_t){};
    /// Draws a live feature's attached emitter after its picture layers.
    void (*effect)(void*, oa_ref32){};
};

/// Projects a feature using its four terrain corners and draws its pictures in depth order.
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
