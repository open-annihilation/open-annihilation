// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The build effect a build preview (ui.build-preview) draws its building
// with at a tick of its pulse, which the match renderer
// (runtime_match_render.cpp) sets for each frame.
#pragma once

#include "oa/app/view_rules.hpp"
#include "oa/core/unit_def.h"
#include "oa/data/mod_profile.hpp"
#include "oa/present/model/model_draw.hpp"
#include "oa/present/scene/model_values.hpp"
#include "oa/sim/model_runtime/instance.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>

namespace oa::app {

/// The build effect the building being placed is drawn with at a tick of
/// its pulse (ui.build-preview, view_rules::build_preview_look): its
/// outline, its fill or nothing, and its scanline. The scanline climbs the
/// heights the look lights, counted from the lowest point of its visible
/// pieces; with sweep: facing it sweeps along the ground toward the facing,
/// over the ground the look lights counted from the building's back, as a
/// strip (BuildEffectScan) that is empty between sweeps.
///
/// @param model the building, its pieces placed for the frame
/// @param rules the profile's build preview: its fill and its sweep
/// @param facing the facing the building is built in, which the sweep
///     runs toward
/// @param pulse_tick ticks since its pulse started
/// @return the bands its image is drawn with
[[nodiscard]] inline present::model::BuildEffectBands build_preview_bands(
    const present::model::ModelRef& model,
    const oa::data::mod_profile::UiBuildPreview& rules,
    view_rules::BuildFacing facing,
    uint32_t pulse_tick
) {
    namespace draw = present::model;
    constexpr uint16_t visible = static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::visible);
    constexpr int32_t whole_shift = 16;
    const bool sweeps = rules.sweep == oa::data::mod_profile::UiBuildPreviewSweep::facing;
    const auto [axis_x, axis_z] = view_rules::build_preview_scan_axis(facing);
    // Where the scanline starts and ends: the lowest and the highest points
    // of the visible pieces as it climbs, their back and their front along
    // the ground as it sweeps. A model's z runs north, the map's south.
    std::optional<std::pair<float, float>> extents;
    for (const auto& piece : model.instance->pieces()) {
        if ((piece.flags & visible) == 0)
            continue;
        for (const auto& vertex : piece.transformed_vertices) {
            const float at =
                sweeps ? axis_x * static_cast<float>(vertex.x >> whole_shift) +
                             axis_z * static_cast<float>(-int64_t{vertex.z} >> whole_shift)
                       : static_cast<float>(vertex.y >> whole_shift);
            if (!extents)
                extents = std::pair{at, at};
            extents->first = std::min(extents->first, at);
            extents->second = std::max(extents->second, at);
        }
    }
    const auto [lowest, highest] = extents.value_or(std::pair{0.0F, 0.0F});
    const auto look = view_rules::build_preview_look(
        pulse_tick, rules.fill, static_cast<int32_t>(std::ceil(highest - lowest))
    );
    draw::BuildEffectBands bands;
    const int32_t body = look.fill ? int32_t{*look.fill} : draw::remap_clear;
    bands.below = body;
    bands.band = body;
    bands.above = body;
    bands.outline = look.outline;
    if (sweeps) {
        bands.scan = draw::BuildEffectScan{
            axis_x, axis_z, lowest, lowest, view_rules::build_preview_scan_colour
        };
        if (look.scanning) {
            bands.scan->low = lowest + static_cast<float>(look.scan_low);
            bands.scan->high = lowest + static_cast<float>(look.scan_high + 1);
        }
        return bands;
    }
    if (look.scanning) {
        // Depths are heights over the model's base, as its image's depth
        // plane holds them.
        const bool digger =
            model.def != nullptr && (model.def->flags & OA_UNIT_DEF_FLAG_DIGGER) != 0;
        const int32_t base = oa::present::scene::model_depth_base +
                             (digger ? oa::present::scene::digger_depth_bias : 0) +
                             static_cast<int32_t>(lowest);
        const auto depth = [&](int32_t up) {
            constexpr int32_t deepest = 0xff;
            return static_cast<uint8_t>(std::clamp(base + up, 0, deepest));
        };
        bands.band_low = depth(look.scan_low);
        bands.band_end = depth(look.scan_high + 1);
        bands.band = view_rules::build_preview_scan_colour;
    }
    return bands;
}

} // namespace oa::app
