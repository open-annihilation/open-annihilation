// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/present/drawing/polygon.hpp"
#include <array>

namespace oa::kingdoms::present::core {

using oa::present::drawing::DepthVertex;
using oa::present::drawing::PolygonSpanRow;

/// A face's texture coordinates, in texels on entry and 16.16 after the edge walk.
struct FaceUV {
    uint32_t u{}, v{};
};

/// Returns the four default 16.16 corners of a triangular or rectangular material.
[[nodiscard]] std::array<FaceUV, 4> face_corners(const Picture& texture);

/// Maps an indexed texel through one lighting row, or leaves an unlit texel unchanged.
[[nodiscard]] uint8_t face_shade(std::span<const uint8_t> table, uint8_t level, uint8_t colour);

/// Scanlines of a model face, starting at the clipped top.
struct FaceRows {
    std::span<PolygonSpanRow> rows{};
    int32_t top{}, bottom{};
};

/// Scans both sides of a face. Vertical clipping advances the texture but leaves
/// the depth at its starting value on the first visible line.
/// @param[out] face output rows and the vertical range, bottom exclusive
/// @param texture optional source for default corner coordinates
/// @param points projected vertices in outline order
/// @param[in,out] mapping optional per-vertex texture coordinates
/// @param clip clipping bounds, null for a face already inside the picture
/// @return whether a non-flat face reaches the clip
bool ui_hud_polygon_bounds(
    FaceRows& face,
    const Picture* texture,
    std::span<const DepthVertex> points,
    std::span<FaceUV> mapping,
    const PictureRect* clip
);

/// Destination and shared settings for solid and textured faces.
/// The picture owner keeps its data, depth and optional shade table alive for the draw.
struct FaceTarget {
    const Picture& picture;
    const PictureAccess& access;
    std::span<PolygonSpanRow> rows{};
    std::span<const uint8_t> shades{}; ///< empty for direct palette indices
    uint8_t level{};
    bool depth_test{};
    bool inside{}; ///< the entire face lies inside the picture, including its last row and column
};

/// Draws one solid polygon, replacing equal depths.
/// @param target picture planes and scanline workspace
/// @param points outline in picture coordinates
/// @param colour palette entry before optional shading
void ui_hud_project_overlay_span(
    const FaceTarget& target, std::span<const DepthVertex> points, uint8_t colour
);

/// One indexed texture and the draw's transparent index. The source plane
/// contains one byte per pixel with no row padding.
struct FaceTexture {
    std::span<const uint8_t> samples{};
    std::span<const uint8_t> shades{};
    uint8_t key{}, level{};
};

/// Destination and horizontal clip of a textured row.
struct FaceLine {
    uint8_t* pixels{};
    uint8_t* depth{};
    int32_t left{}, right{};
};

/// Samples a general-width row with signed integer increments and varying light.
/// @param[in,out] row interpolants and edge crossings, clipped in place
/// @param line output planes and horizontal limits
/// @param texture source pixels and shading
/// @param width source row length in pixels
void ui_hud_overlay_span_edge(
    PolygonSpanRow& row, FaceLine line, FaceTexture texture, int32_t width
);

/// Samples a power-of-two texture with one reciprocal for all increments.
/// @param[in,out] row interpolants and edge crossings, clipped in place
/// @param line output planes and horizontal limits
/// @param texture source pixels and shading
/// @param shift base-two logarithm of the source width
void ui_hud_overlay_span_case(
    PolygonSpanRow& row, FaceLine line, FaceTexture texture, uint8_t shift
);

/// Draws one indexed texture across the visible rows of a projected face.
/// @param target output picture planes and row workspace
/// @param image tightly packed source picture
/// @param points outline in picture coordinates
/// @param[in,out] mapping optional per-vertex texture coordinates
/// @param key transparent palette index
void ui_hud_build_overlay_span(
    const FaceTarget& target,
    const Picture& image,
    std::span<const DepthVertex> points,
    std::span<FaceUV> mapping,
    uint8_t key
);

} // namespace oa::kingdoms::present::core
