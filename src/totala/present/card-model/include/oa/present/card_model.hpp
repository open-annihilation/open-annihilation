// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/present/gpu_world/card_rotation.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/sim/model_runtime/instance.hpp"

#include <cstdint>
#include <vector>

namespace oa::present::gpu_world {

/// Writes an instance's pieces as the card's records, after `first` records
/// of other instances: card_piece_words words a piece, in piece order.
///
/// Word 0 is the parent's record (`first` plus its piece index), or
/// card_no_piece. Word 1 holds the piece's xy turn in bits 0 to 15 and its
/// yz turn in bits 16 to 31, and word 2 its xz turn in bits 0 to 15: the
/// piece's rotation, plus `root_rotation` for a piece with no parent. Word 2
/// also carries card_piece_unplaced for a piece not under the root. Words 3
/// to 5 are what the piece adds to a point in its parent's space, x, y and
/// z: its script translation less its offset from the parent on x and z, and
/// plus it on y, each kept to its low 32 bits. Words 6 and 7 are zero.
///
/// @param instance the instance, with any pose
/// @param root_rotation the root rotation rebuild_transforms would be given
/// @param first records already in the buffer before this instance's
/// @param[in,out] records the buffer, which grows by the instance's pieces
void card_piece_records(
    const sim::model_runtime::Instance& instance,
    sim::model_runtime::RotationWords root_rotation,
    uint32_t first,
    std::vector<uint32_t>& records
);

/// Writes an instance's pieces as card_piece_records does, from the pose its
/// transformed vertices were last worked out from: each piece's built
/// translation and rotation and the instance's built root rotation. Placed
/// through these records, every vertex lands on its
/// PieceState::transformed_vertices, whatever the pose has done since.
///
/// @param instance the instance
/// @param first records already in the buffer before this instance's
/// @param[in,out] records the buffer, which grows by the instance's pieces
/// @return false, adding nothing, while the instance has no transforms
[[nodiscard]] bool card_built_piece_records(
    const sim::model_runtime::Instance& instance, uint32_t first, std::vector<uint32_t>& records
);

/// Writes the vertices of a model's instance in the order the turned view
/// lists them, piece after piece in the instance's piece order and each
/// piece's vertices in their object's order: card_type_vertex_words words a
/// vertex, its piece's index within the instance and its x, y and z in its
/// loaded orientation (x and z negated, wrapped). Every instance of a model
/// with the same script lists the same vertices.
///
/// @param instance an instance of the model
/// @param[in,out] vertices the list, which grows by the instance's vertices
void card_type_vertices(
    const sim::model_runtime::Instance& instance, std::vector<uint32_t>& vertices
);

/// Longest edge of a frame draw_unit_frame will allocate, in pixels.
inline constexpr int32_t max_unit_frame_edge = 4096;

/// Most pixels one unit frame holds.
inline constexpr int64_t max_unit_frame_pixels = 4 * 1024 * 1024;

/// An RGBA frame of one posed unit.
struct UnitFrame {
    int32_t width{};
    int32_t height{};
    /// Added to screen x, as a model image's hotspot is.
    int32_t origin_x{};
    /// Added to screen y.
    int32_t origin_y{};
    /// Packed red, green, blue, alpha, row by row from the top. A pixel no
    /// face wrote is transparent black. The last row and the last column
    /// stay unfilled, as a model image leaves them.
    std::vector<uint8_t> pixels{};
};

/// Draws one posed unit from its mesh into an RGBA frame.
///
/// Each face is walked whole, as the classic model image walks a primitive,
/// and each corner is placed from the piece's transformed vertex. A textured
/// face samples face_picture: a replacement at its own size, or the palette
/// frame, a team face on the frame `team` names. A texel of alpha 0 is not
/// written. A colour face writes the corner colour. Pieces are drawn last
/// to first and a later face replaces an earlier pixel. Nothing is lit.
///
/// The classic model image does not call this and does not read `lookup`.
/// A frame whose edge exceeds max_unit_frame_edge, or whose pixel count
/// exceeds max_unit_frame_pixels, is returned empty.
///
/// @param mesh the unit's mesh
/// @param instance the posed unit, its transforms rebuilt
/// @param width frame width in pixels
/// @param height frame height in pixels
/// @param origin_x added to each corner's screen x
/// @param origin_y added to each corner's screen y
/// @param palette game palette
/// @param gamma display gamma; 1 leaves a palette entry unchanged
/// @param team the owner's team colour, 0 to 9
/// @param animated_frame the running frame of an animated texture
/// @param replacements the picture that is drawing claims programmable materials
/// @param lookup the installed pictures; null reads palette frames
/// @return the frame
[[nodiscard]] UnitFrame draw_unit_frame(
    const ModelMesh& mesh,
    const sim::model_runtime::Instance& instance,
    int32_t width,
    int32_t height,
    int32_t origin_x,
    int32_t origin_y,
    const Palette& palette,
    float gamma,
    uint8_t team,
    uint16_t animated_frame,
    bool replacements,
    const materials::Lookup* lookup
);

} // namespace oa::present::gpu_world
