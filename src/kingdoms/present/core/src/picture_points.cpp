// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Indexed drawing and polygon hit testing.

#include "oa/kingdoms/present/core.hpp"
#include "oa/present/drawing/fnt.hpp"
#include "oa/present/drawing/indexed.hpp"
#include "oa/present/drawing/rings.hpp"
#include "oa/present/drawing/point.hpp"
#include "oa/kingdoms/present/palette.hpp"

namespace oa::kingdoms::present::core {

namespace drawing = oa::present::drawing;

void render_draw_point(
    const PictureAccess& access, PictureSurface& surface, int32_t x, int32_t y, uint32_t colour
) noexcept {
    oa::present::drawing::draw_surface_point(
        surface, x, y, static_cast<uint8_t>(colour), [&](const PictureSurface& target) {
            if (!access.resolve)
                not_implemented("picture pixels");
            auto* pixels = access.resolve(access.context, target.pixels);
            if (!pixels)
                not_implemented("picture plane");
            return pixels;
        }
    );
}

int32_t
render_point_in_polygon(const PicturePoint* points, int32_t count, int32_t x, int32_t y) noexcept {
    constexpr int32_t minimum_vertices = 3;
    if (count < minimum_vertices) {
        return 0;
    }
    int32_t i = 0;
    do {
        const PicturePoint start = points[i];
        ++i;
        const PicturePoint end = points[i % count];
        const auto x0 = static_cast<uint32_t>(start.x);
        const auto y0 = static_cast<uint32_t>(start.y);
        const uint32_t left = (static_cast<uint32_t>(end.y) - y0) * (static_cast<uint32_t>(x) - x0);
        const uint32_t right =
            (static_cast<uint32_t>(y) - y0) * (static_cast<uint32_t>(end.x) - x0);
        if (static_cast<int32_t>(left) <= static_cast<int32_t>(right)) {
            return 0;
        }
    } while (i < count);
    return 1;
}

} // namespace oa::kingdoms::present::core
