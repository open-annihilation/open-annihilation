// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Raw indexed pictures, their depth masks and scaled composite draws.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/game_math.hpp"
#include "oa/present/drawing/planes.hpp"
#include "oa/present/drawing/rle.hpp"

namespace oa::kingdoms::present::core {
namespace {

namespace drawing = oa::present::drawing;
using oa::base::game_math::truncate_low32;

constexpr int fraction_bits = 16;

/// Applies an in-place operation to every opaque index, one picture width per row.
template <typename Put>
void edit_pixels(const drawing::Plane<uint8_t>& plane, uint8_t key, Put put) noexcept {
    const PictureRect area{0, 0, plane.width - 1, plane.height - 1};
    drawing::detail::walk_keyed_rect(plane, plane, area, area, key, put);
}

/// Tests whether an inclusive rectangle has any pixels left after clipping.
bool empty(const PictureRect& rect) noexcept {
    return rect.x2 < rect.x1 || rect.y2 < rect.y1;
}

/// Draws one raw leaf. The signed steps use the truncated destination size,
/// while the clipped source edges use the original scale factors.
void draw_scaled(
    PictureSurface* target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    double scale_x,
    double scale_y,
    const PictureAccess& access,
    const CursorDisplay* blend
) noexcept {
    const int32_t width = truncate_low32(picture.width * scale_x);
    const int32_t height = truncate_low32(picture.height * scale_y);
    if (width <= 0 || height <= 0)
        return;

    const uint32_t left = static_cast<uint32_t>(x) -
                          static_cast<uint32_t>(truncate_low32(picture.origin_x * scale_x));
    const uint32_t top = static_cast<uint32_t>(y) -
                         static_cast<uint32_t>(truncate_low32(picture.origin_y * scale_y));
    PictureRect source{0, 0, width - 1, height - 1};
    PictureRect destination{
        static_cast<int32_t>(left),
        static_cast<int32_t>(top),
        static_cast<int32_t>(left + static_cast<uint32_t>(source.x2)),
        static_cast<int32_t>(top + static_cast<uint32_t>(source.y2))
    };
    const int32_t step_x = static_cast<int32_t>(uint32_t{picture.width} << fraction_bits) / width;
    const int32_t step_y = static_cast<int32_t>(uint32_t{picture.height} << fraction_bits) / height;
    PictureRect clip{};
    surface_clip(*target, clip, access);
    trim_to_clip(source, destination, clip);
    if (empty(destination) || empty(source))
        return;

    source.x1 = truncate_low32(source.x1 / scale_x);
    source.y1 = truncate_low32(source.y1 / scale_y);
    source.x2 = truncate_low32(source.x2 / scale_x);
    source.y2 = truncate_low32(source.y2 / scale_y);

    if (!access.resolve)
        not_implemented("resolve scaled picture");
    const uint8_t* pixels = access.pixels(picture);
    uint8_t* out = access.pixels(*target);
    const uint8_t* alpha = blend ? access.resolve(access.context, blend->alpha) : nullptr;
    uint32_t v = static_cast<uint32_t>(source.y1) << fraction_bits;
    for (int32_t row = destination.y1; row <= destination.y2; ++row) {
        const int32_t source_row = (static_cast<int32_t>(v) >> fraction_bits) * picture.width;
        const uint32_t target_row =
            static_cast<uint32_t>(target->pitch) * static_cast<uint32_t>(row);
        uint32_t u = static_cast<uint32_t>(source.x1) << fraction_bits;
        for (int32_t col = destination.x1; col <= destination.x2; ++col) {
            const uint8_t index = pixels[source_row + (static_cast<int32_t>(u) >> fraction_bits)];
            if (index != picture.key) {
                auto& pixel = out[static_cast<int32_t>(target_row + static_cast<uint32_t>(col))];
                pixel = blend ? alpha[index * drawing::table_row_bytes + pixel] : index;
            }
            u += static_cast<uint32_t>(step_x);
        }
        v += static_cast<uint32_t>(step_y);
    }
}

} // namespace

void render_clear_nonkey_pixels(Picture& picture, const PictureAccess& access) noexcept {
    if (!picture.width || !picture.height)
        return;
    if (!access.resolve)
        not_implemented("resolve picture pixels");
    edit_pixels(drawing::sprite_plane(access, picture), picture.key, [](uint8_t* out, uint8_t) {
        *out = 0;
    });
}

void render_remap_picture(
    Picture* picture, uint8_t threshold, const PictureAccess& access, const CursorDisplay& display
) noexcept {
    if (!picture || !picture->width || !picture->height)
        return;
    if (!access.resolve)
        not_implemented("resolve picture depth and blue table");
    const auto plane = drawing::sprite_plane(access, *picture);
    const uint8_t* depth = access.resolve(access.context, picture->aux);
    const uint8_t* blue = access.resolve(access.context, display.blue);
    edit_pixels(plane, picture->key, [=](uint8_t* out, uint8_t index) {
        if (depth[out - plane.pixels] <= threshold)
            *out = blue[index];
    });
}

void render_blit_picture_blended(
    PictureSurface* target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    double scale_x,
    double scale_y,
    const PictureAccess& access,
    const CursorDisplay& display
) noexcept {
    if (!picture.child_count) {
        draw_scaled(target, picture, x, y, scale_x, scale_y, access, &display);
        return;
    }
    if (!access.resolve)
        not_implemented("resolve blended child");
    for (int32_t i = 0; i < picture.child_count; ++i)
        render_blit_picture_blended(
            target, *access.child(picture, i), x, y, scale_x, scale_y, access, display
        );
}

void render_stretch_keyed_sprite(
    PictureSurface* target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    double scale_x,
    double scale_y,
    const PictureAccess& access,
    const CursorDisplay& display
) noexcept {
    if (!picture.child_count) {
        draw_scaled(target, picture, x, y, scale_x, scale_y, access, nullptr);
        return;
    }
    if (!access.resolve)
        not_implemented("resolve scaled child");
    for (int32_t i = 0; i < picture.child_count; ++i) {
        const Picture& child = *access.child(picture, i);
        if (access.child_blended(child))
            render_blit_picture_blended(target, child, x, y, scale_x, scale_y, access, display);
        else
            render_stretch_keyed_sprite(target, child, x, y, scale_x, scale_y, access, display);
    }
}

void render_halve_picture(
    const Picture& source,
    const Picture& target,
    const PictureAccess& access,
    std::span<const uint8_t> alpha
) {
    if (!target.width || !target.height)
        return;
    if (!access.resolve || alpha.size() < 65536 || source.width < 2 * target.width ||
        source.height < 2 * target.height)
        not_implemented("model colour reduction");
    drawing::halve_plane(
        access.pixels(source),
        source.width,
        access.pixels(target),
        target.width,
        target.height,
        [&](uint8_t a, uint8_t b) {
            if (a == source.key)
                return b;
            if (b == source.key)
                return a;
            return alpha[uint32_t(a) * 256 + b];
        }
    );
}

std::span<const std::string_view> pending_render_core_20() noexcept {
    return {};
}

} // namespace oa::kingdoms::present::core
