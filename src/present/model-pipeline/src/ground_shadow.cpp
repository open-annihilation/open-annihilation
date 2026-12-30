// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/model_pipeline/ground_shadow.hpp"

#include "oa/base/game_math/wrap.hpp"
#include "oa/base/layout/types.h"
#include "oa/present/drawing/rle.hpp"
#include "oa/present/scene/model_values.hpp"

#include <cstddef>
#include <span>

namespace oa::present::model_pipeline {
using oa::base::game_math::signed_high_word;
using oa::base::game_math::wrap_sub;

bool ground_shadow(
    const scene::MeshDraw& mesh, int32_t camera_x, int32_t camera_z, GroundShadow& shadow
) {
    shadow.left = shadow.top = shadow.width = shadow.height = 0;
    shadow.coverage.clear();
    const bool leaning = mesh.shadow.shape == scene::ShadowShape::leaning;
    if (mesh.shadow.shape == scene::ShadowShape::none ||
        (leaning ? mesh.shadow.picture.rows.empty() : mesh.image.indices == nullptr))
        return false;
    const int32_t width = leaning ? mesh.shadow.picture.width : mesh.image.width;
    const int32_t height = leaning ? mesh.shadow.picture.height : mesh.image.height;
    if (width <= 0 || height <= 0)
        return false;
    const std::size_t count = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    shadow.coverage.assign(count, 0);
    if (!leaning) {
        // The silhouette is every pixel of the image that is not its key.
        const uint8_t* pixels = mesh.image.indices;
        const uint8_t* depth = mesh.image.depth;
        const int32_t clear = mesh.shadow.clear_up_to;
        for (std::size_t i = 0; i < count; ++i)
            shadow.coverage[i] =
                pixels[i] != mesh.image.key &&
                (clear < 0 || depth == nullptr || depth[i] > static_cast<uint8_t>(clear));
    } else {
        // A row-RLE stream draws every pixel its literals and runs write,
        // whatever their colour: decoded over two different fills, a pixel
        // either changed is one it writes.
        const std::span<const uint8_t> stream = mesh.shadow.picture.rows;
        const Rect32 rectangle{0, 0, width - 1, height - 1};
        thread_local std::vector<uint8_t> low;
        thread_local std::vector<uint8_t> high;
        low.assign(count, 0x00);
        high.assign(count, 0xff);
        if (!drawing::decode_rle_rows(low.data(), width, rectangle, stream, rectangle) ||
            !drawing::decode_rle_rows(high.data(), width, rectangle, stream, rectangle))
            return false;
        for (std::size_t i = 0; i < count; ++i)
            shadow.coverage[i] = low[i] != 0x00 || high[i] != 0xff;
    }
    shadow.left = signed_high_word(wrap_sub(mesh.position.x, camera_x)) + scene::shadow_offset_x -
                  (leaning ? mesh.shadow.picture.origin_x : mesh.image.origin_x);
    shadow.top = signed_high_word(wrap_sub(mesh.position.z, camera_z)) - (mesh.shadow.ground >> 1) -
                 (leaning ? mesh.shadow.picture.origin_y : mesh.image.origin_y);
    shadow.width = width;
    shadow.height = height;
    return true;
}

} // namespace oa::present::model_pipeline
