// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/polygon.hpp"

#include "oa/present/drawing/span_sample.hpp"

#include <array>
#include <cmath>
#include <bit>
#include <stdexcept>

namespace oa::kingdoms::present::core {
namespace {

namespace drawing = oa::present::drawing;

/// Computes one reciprocal per edge. The half-unit bias is applied before rounding.
auto face_step(int32_t extent) {
    return [inverse = 1.0 / extent](int32_t delta) {
        return static_cast<int32_t>(static_cast<int64_t>(std::nearbyint(delta * inverse - 0.5)));
    };
}

} // namespace

std::array<FaceUV, 4> face_corners(const Picture& texture) {
    std::array<FaceUV, 4> corners{};
    corners[1].u = corners[2].u = drawing::polygon::fixed(texture.width) - 1;
    corners[2].v = corners[3].v = drawing::polygon::fixed(texture.height) - 1;
    return corners;
}

bool ui_hud_polygon_bounds(
    FaceRows& face,
    const Picture* texture,
    std::span<const DepthVertex> points,
    std::span<FaceUV> mapping,
    const PictureRect* clip
) {
    if (points.empty())
        return false;
    std::array<FaceUV, 4> corners{};
    if (!mapping.empty()) {
        if (mapping.size() < points.size())
            throw std::runtime_error("Missing model texture coordinates.");
        for (auto& p : mapping.first(points.size())) {
            p.u <<= 16;
            p.v <<= 16;
        }
    } else if (texture) {
        if (points.size() != 3 && points.size() != 4)
            throw std::runtime_error("A textured face needs corner coordinates.");
        corners = face_corners(*texture);
    }
    const auto count = static_cast<int32_t>(points.size());
    const auto first = points.front();
    const auto bounds =
        drawing::polygon_bounds(points.data(), count, {first.x, first.x, first.y, first.y});
    face.top = bounds.min_y;
    face.bottom = bounds.max_y;
    if (clip) {
        if (bounds.max_x < clip->x1 || bounds.min_x > clip->x2 || face.bottom < clip->y1 ||
            face.top > clip->y2)
            return false;
        if (face.top < clip->y1)
            face.top = clip->y1;
        if (face.bottom > clip->y2)
            face.bottom = clip->y2;
    }
    if (face.bottom == face.top)
        return false;
    if (uint32_t(face.bottom) - uint32_t(face.top) > face.rows.size())
        throw std::runtime_error("Model polygon exceeds scanline storage.");
    const auto uv = [&](int32_t index) {
        if (!mapping.empty())
            return mapping[index];
        return texture ? corners[index] : FaceUV{};
    };
    drawing::scan_polygon(
        face.rows, points.data(), count, bounds, face.top, face.bottom, face_step, uv, false
    );
    return true;
}

namespace {

/// Resolves the two picture planes only for faces which reach the clip.
struct FacePlanes {
    uint8_t* pixels{};
    uint8_t* depth{};
};

/// Walks the visible rows before choosing a sampler for each.
template <class Draw>
void raster_face(
    const FaceTarget& target,
    const Picture* texture,
    std::span<const DepthVertex> points,
    std::span<FaceUV> mapping,
    Draw draw
) {
    const auto& image = target.picture;
    const PictureRect bounds{0, 0, image.width - 1, image.height - 1};
    FaceRows face{target.rows};
    if (!ui_hud_polygon_bounds(face, texture, points, mapping, target.inside ? nullptr : &bounds))
        return;
    const auto& access = target.access;
    if (!access.resolve || !image.data || face.top < 0 || face.bottom > image.height)
        throw std::runtime_error("Invalid model picture plane.");
    FacePlanes planes{
        access.pixels(image),
        target.depth_test && image.aux ? access.resolve(access.context, image.aux) : nullptr
    };
    if (!planes.pixels)
        throw std::runtime_error("Missing model picture data.");
    const int32_t right = target.inside || bounds.x2 == 0 ? image.width : bounds.x2;
    for (auto y = face.top; y < face.bottom; ++y) {
        auto& row = face.rows[y - face.top];
        if (row.left >= row.right)
            continue;
        if (target.inside && (row.left < 0 || row.right > right))
            throw std::runtime_error("Model face outside its picture.");
        const auto offset = static_cast<size_t>(y) * image.width;
        draw(row, planes.pixels + offset, planes.depth ? planes.depth + offset : nullptr, right);
    }
}

} // namespace

uint8_t face_shade(std::span<const uint8_t> table, uint8_t level, uint8_t colour) {
    if (table.empty())
        return colour;
    const auto index = size_t(level) * 256 + colour;
    if (index >= table.size())
        throw std::runtime_error("Missing model shade row.");
    return table[index];
}

void ui_hud_project_overlay_span(
    const FaceTarget& target, std::span<const DepthVertex> points, uint8_t colour
) {
    raster_face(
        target,
        nullptr,
        points,
        {},
        [&](PolygonSpanRow& row, uint8_t* pixels, uint8_t* depth, int32_t right) {
            drawing::fill_depth_span(
                row, pixels, depth, right, face_shade(target.shades, target.level, colour)
            );
        }
    );
}

namespace {

/// Finds one texel of a face texture, refusing coordinates outside it.
auto face_address(FaceTexture texture, int32_t width) {
    return [texture, width](uint32_t u, uint32_t v) {
        const auto source = (v >> 16) * static_cast<uint32_t>(width) + (u >> 16);
        if (source >= texture.samples.size())
            throw std::runtime_error("Model texture coordinate out of bounds.");
        return texture.samples[source];
    };
}

/// Samples one face span through the shared span sampler, with this game's
/// texture bounds, transparent index and shade rule.
template <bool shifted>
void draw_face_span(PolygonSpanRow& row, FaceLine line, FaceTexture texture, int32_t width) {
    const auto address = face_address(texture, width);
    const auto shade = [texture](uint8_t sample, uint32_t shade_value) {
        const auto level = shifted ? texture.level : drawing::span_shade_level(shade_value);
        return face_shade(texture.shades, level, sample);
    };
    const drawing::TexturedSpanSource<uint8_t, decltype(address), decltype(shade)> source{
        address, shade, texture.key, true, !shifted, shifted && texture.shades.empty()
    };
    const auto sample = [&](auto step) {
        drawing::sample_textured_span(
            row,
            line.pixels,
            line.depth,
            line.left,
            line.right,
            line.left != line.right,
            source,
            step
        );
    };
    if constexpr (shifted)
        sample(face_step);
    else
        sample(drawing::divide_steps);
}

} // namespace

void ui_hud_overlay_span_edge(
    PolygonSpanRow& row, FaceLine line, FaceTexture texture, int32_t width
) {
    draw_face_span<false>(row, line, texture, width);
}

void ui_hud_overlay_span_case(
    PolygonSpanRow& row, FaceLine line, FaceTexture texture, uint8_t shift
) {
    draw_face_span<true>(row, line, texture, static_cast<int32_t>(1u << (shift & 31)));
}

void ui_hud_build_overlay_span(
    const FaceTarget& target,
    const Picture& image,
    std::span<const DepthVertex> points,
    std::span<FaceUV> mapping,
    uint8_t key
) {
    const uint32_t width = image.width;
    const auto shift = static_cast<uint8_t>(std::countr_zero(width));
    const bool shifted = std::has_single_bit(width);
    raster_face(
        target,
        &image,
        points,
        mapping,
        [&](PolygonSpanRow& row, uint8_t* pixels, uint8_t* depth, int32_t right) {
            if (!width || (shifted && shift > 8))
                return;
            const FaceTexture texture{
                {target.access.pixels(image), size_t(width) * image.height},
                target.shades,
                key,
                target.level
            };
            const FaceLine line{pixels, depth, 0, right};
            if (shifted)
                ui_hud_overlay_span_case(row, line, texture, shift);
            else
                ui_hud_overlay_span_edge(row, line, texture, static_cast<int32_t>(width));
        }
    );
}

} // namespace oa::kingdoms::present::core
