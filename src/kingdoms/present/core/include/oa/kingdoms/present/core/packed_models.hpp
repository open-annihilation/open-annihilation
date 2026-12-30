// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Surface fills, loaded model pieces and their bounds.
#pragma once

#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/present/core/picture_files.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/sprites.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::present::core {

#pragma pack(push, 1)

/// A loaded model position in signed 16.16 coordinates.
struct ModelPoint {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// A face of a loaded model piece, with one index per corner.
struct PackedFace {
    int32_t colour{};
    uint32_t corners{};
    oa_ref32 corner_data{}; ///< optional word per corner
    oa_ref32 indices{};
    oa_ref32 texture{};
    uint32_t after_texture{};
    uint32_t before_coloured{};
    int32_t coloured{};
};

/// A loaded piece. Its references name data in memory, including linked pieces.
struct PackedNode {
    int32_t signature{};
    int32_t vertex_count{};
    int32_t face_count{};
    int32_t selection_face{};
    ModelPoint offset{};
    oa_ref32 name{};
    oa_ref32 secondary_name{};
    oa_ref32 vertices{};
    oa_ref32 faces{};
    oa_ref32 sibling{};
    oa_ref32 child{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(ModelPoint, 12);
OA_ASSERT_OFFSET(ModelPoint, x, 0);
OA_ASSERT_OFFSET(ModelPoint, y, 4);
OA_ASSERT_OFFSET(ModelPoint, z, 8);
OA_ASSERT_SIZE(PackedFace, 0x20);
OA_ASSERT_OFFSET(PackedFace, colour, 0);
OA_ASSERT_OFFSET(PackedFace, corners, 4);
OA_ASSERT_OFFSET(PackedFace, corner_data, 8);
OA_ASSERT_OFFSET(PackedFace, indices, 0xc);
OA_ASSERT_OFFSET(PackedFace, texture, 0x10);
OA_ASSERT_OFFSET(PackedFace, after_texture, 0x14);
OA_ASSERT_OFFSET(PackedFace, before_coloured, 0x18);
OA_ASSERT_OFFSET(PackedFace, coloured, 0x1c);
OA_ASSERT_SIZE(PackedNode, 0x34);
OA_ASSERT_OFFSET(PackedNode, signature, 0);
OA_ASSERT_OFFSET(PackedNode, vertex_count, 4);
OA_ASSERT_OFFSET(PackedNode, face_count, 8);
OA_ASSERT_OFFSET(PackedNode, selection_face, 0xc);
OA_ASSERT_OFFSET(PackedNode, offset, 0x10);
OA_ASSERT_OFFSET(PackedNode, name, 0x1c);
OA_ASSERT_OFFSET(PackedNode, secondary_name, 0x20);
OA_ASSERT_OFFSET(PackedNode, vertices, 0x24);
OA_ASSERT_OFFSET(PackedNode, faces, 0x28);
OA_ASSERT_OFFSET(PackedNode, sibling, 0x2c);
OA_ASSERT_OFFSET(PackedNode, child, 0x30);

/// Fills every byte of a memory surface, including the padding of each row.
///
/// @param access resolves the pixels
/// @param[in,out] surface surface to fill
/// @param colour palette index in the low byte
/// @return one for a memory surface, zero otherwise
[[nodiscard]] int32_t
render_fill_surface(const PictureAccess& access, PictureSurface& surface, uint32_t colour) noexcept;

/// Draws a surface at its hotspot, clipped to the destination extent.
///
/// @param access resolves both pixel planes
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param x hotspot column
/// @param y hotspot row
/// @quirk Overlapping pixels move four at a time when the first output address and
///     clipped width are multiples of four, even with an unaligned source.
void render_blit_origin_shifted_rect(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    int32_t x,
    int32_t y
) noexcept;

/// Copies a loaded piece tree, placing siblings before children and rebinding its references.
///
/// @param[out] destination separate, word-aligned storage of at least render_packed_node_size bytes
/// @param base reference of the first destination byte, with consecutive byte references
/// @param node root of a valid loaded tree
/// @param access resolves the source references
/// @return the reference of the next free byte
/// @throws std::length_error if the destination runs out of space
[[nodiscard]] oa_ref32 render_relocate_packed_node(
    std::span<uint8_t> destination,
    oa_ref32 base,
    const PackedNode& node,
    const PictureAccess& access
);

/// Measures a loaded piece tree including padding between its arrays and strings.
///
/// @param node root of a valid loaded tree
/// @param access resolves the source references
/// @return the byte count rounded up to a multiple of four, with 32-bit wrap
[[nodiscard]] uint32_t render_packed_node_size(const PackedNode& node, const PictureAccess& access);

/// Fits a box to the origin and the loaded model.
///
/// @param node first piece to measure
/// @param[out] minimum lower corner in 16.16 coordinates
/// @param[out] maximum upper corner in 16.16 coordinates
/// @param recurse nonzero to include children and siblings
/// @param access resolves the vertex and piece references
void render_node_bounds(
    const PackedNode& node,
    ModelPoint& minimum,
    ModelPoint& maximum,
    int32_t recurse,
    const PictureAccess& access
);

/// Expands a box to include pieces with at least three vertices.
///
/// @param node piece to visit
/// @param point parent position in 16.16 coordinates
/// @param[in,out] minimum lower corner in 16.16 coordinates
/// @param[in,out] maximum upper corner in 16.16 coordinates
/// @param recurse nonzero to include children and siblings
/// @param access resolves the vertex and piece references
void render_accumulate_bounds(
    const PackedNode& node,
    ModelPoint point,
    ModelPoint& minimum,
    ModelPoint& maximum,
    int32_t recurse,
    const PictureAccess& access
);

} // namespace oa::kingdoms::present::core
