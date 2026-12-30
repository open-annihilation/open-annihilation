// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drawing and sampling indexed pictures.
#pragma once

#include "oa/kingdoms/present/core/picture_records.hpp"

namespace oa::kingdoms::present::core {

#pragma pack(push, 1)

/// A vertex in surface pixels.
struct PicturePoint {
    int32_t x{};
    int32_t y{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(PicturePoint, 8);
OA_ASSERT_OFFSET(PicturePoint, x, 0);
OA_ASSERT_OFFSET(PicturePoint, y, 4);

/// Marks one pixel within the inclusive surface clip.
/// @param access resolves the pixel plane
/// @param[in,out] surface destination picture
/// @param x column in pixels
/// @param y row in pixels
/// @param colour low byte is the palette index
void render_draw_point(
    const PictureAccess& access, PictureSurface& surface, int32_t x, int32_t y, uint32_t colour
) noexcept;

/// Tests whether a point lies strictly to the right of every directed
/// edge in Cartesian coordinates, including the closing edge.
///
/// @param points polygon vertices in pixels
/// @param count number of vertices
/// @param x column in pixels
/// @param y row in pixels
/// @return 1 if all edges pass and there are at least three vertices, 0 otherwise
/// @quirk Each product wraps to 32 bits before the signed comparison.
[[nodiscard]] int32_t
render_point_in_polygon(const PicturePoint* points, int32_t count, int32_t x, int32_t y) noexcept;

} // namespace oa::kingdoms::present::core
