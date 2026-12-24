// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A picture of palette indices stretched over a gadget's rectangle.
#include "oa/ui/frontend_renderer/indexed_picture.hpp"

#include "oa/present/model/mesh_raster.hpp"
#include "oa/present/raster.hpp"
#include "oa/present/surface.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <limits>
#include <tuple>
#include <vector>

namespace oa::ui::frontend_renderer {

namespace {

// Bytes from a texture's first pixel that the quad sampler may read.
constexpr std::size_t kPictureTextureWindowBytes = 0x10000;

} // namespace

void draw_picture(
    Surface& surface,
    const PaletteBytes& palette,
    const IndexedPicture& picture,
    const SourceRect& rect,
    const SourceRect& clip,
    std::optional<uint8_t> cross
) {
    const int32_t width = rect.width;
    const int32_t height = rect.height;
    if (width < 2 || height < 2 || picture.width < 2 || picture.height < 2 ||
        picture.width > std::numeric_limits<uint16_t>::max() ||
        picture.height > std::numeric_limits<uint16_t>::max() ||
        picture.pixels.size() / static_cast<std::size_t>(picture.width) <
            static_cast<std::size_t>(picture.height))
        return;
    std::vector<uint8_t> texels(std::max(picture.pixels.size(), kPictureTextureWindowBytes), 0);
    std::copy(picture.pixels.begin(), picture.pixels.end(), texels.begin());
    oa::Sprite texture{};
    texture.width = static_cast<uint16_t>(picture.width);
    texture.height = static_cast<uint16_t>(picture.height);
    texture.encoding = OA_SPRITE_RAW;
    texture.data = texels.data();
    auto face = present::create_surface(width, height);
    const present::PolygonVertex quad[4] = {
        {0, 0}, {width - 1, 0}, {width - 1, height - 1}, {0, height - 1}
    };
    const present::model::TexturePoint uv[4] = {
        {1, 1},
        {picture.width - 1, 1},
        {picture.width - 1, picture.height - 1},
        {1, picture.height - 1}
    };
    present::model::texture_quad(&face.surface, &texture, quad, uv);
    if (cross) {
        // Two lines a diagonal, inside the picture's edge.
        const auto line = [&](int32_t x1, int32_t y1, int32_t x2, int32_t y2) {
            std::ignore = present::draw_clipped_line(&face.surface, x1, y1, x2, y2, *cross);
        };
        line(1, height - 2, width - 3, 1);
        line(2, height - 2, width - 2, 1);
        line(1, 2, width - 2, height - 3);
        line(2, 2, width - 3, height - 3);
    }
    const int32_t right = std::min(clip.x + clip.width, static_cast<int32_t>(surface.width));
    const int32_t bottom = std::min(clip.y + clip.height, static_cast<int32_t>(surface.height));
    for (int32_t row = 0; row < height - 1; ++row)
        for (int32_t column = 0; column < width - 1; ++column) {
            const int32_t px = rect.x + column;
            const int32_t py = rect.y + row;
            if (px < std::max(clip.x, 0) || py < std::max(clip.y, 0) || px >= right || py >= bottom)
                continue;
            const auto index =
                face.pixels
                    [static_cast<std::size_t>(row) * static_cast<std::size_t>(width) +
                     static_cast<std::size_t>(column)];
            std::memcpy(
                &surface.rgb
                     [(static_cast<std::size_t>(py) * surface.width +
                       static_cast<std::size_t>(px)) *
                      3U],
                &palette[static_cast<std::size_t>(index) * 4U],
                3
            );
        }
}

} // namespace oa::ui::frontend_renderer
