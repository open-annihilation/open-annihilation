// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The model runtime's piece transforms as the graphics card works them out:
// the tables the card keeps and the arithmetic it runs, in 32-bit integer
// operations only, so that the card places every vertex exactly where
// Instance::rebuild_transforms does.
//
// The game turns a point through each of its pieces up to the root, three
// plane turns a piece (xy, yz, then xz), and moves it by the piece's offset
// from its parent and its script translation. A plane turn multiplies each
// coordinate by a sine or cosine kept at a 64-bit significand, rounds each
// product to a double, rounds their sum to a double and rounds that to the
// nearest integer, ties to even (base::game_math::rotate_pair and llrint).
// Float matrices on the card would move vertices by a few 1/65536 of a pixel;
// these functions do what the processor does, bit for bit, without a 64-bit
// or floating-point operation, which the card's shading languages lack on
// some devices. src/totala/app/shaders/card_transform_compute.glsl is the same code
// line for line, and the card-transform check holds the two to each other.

#include "oa/formats/objects3d.hpp"
#include "oa/sim/model_runtime/instance.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace oa::present::gpu_world {

/// Angle words the card's table holds: 0 to 32768. A negative word turns by
/// its magnitude's cosine and the negative of its sine.
inline constexpr std::size_t card_angle_entries = 32769;
/// Words of one table entry: the sine's significand (low word, high word),
/// the cosine's significand (low, high), and a word holding the sine's
/// exponent plus card_angle_exponent_bias in bits 0 to 7, the cosine's in
/// bits 8 to 15 and the cosine's sign in bit 16.
inline constexpr std::size_t card_angle_words = 5;
/// Added to an exponent to keep it in a byte. Every angle word's sine and
/// cosine has an exponent from -64 to 0.
inline constexpr int32_t card_angle_exponent_bias = 128;

/// Words of one piece record (card_piece_records).
inline constexpr std::size_t card_piece_words = 8;
/// The parent word of a piece with no parent.
inline constexpr uint32_t card_no_piece = 0xffff'ffffU;
/// Bit of a record's third word: the piece is not under the instance's
/// root, so its vertices keep their loaded orientation and are not placed.
inline constexpr uint32_t card_piece_unplaced = 0x1'0000U;

/// Builds the card's table of every angle word's sine and cosine, from
/// base::game_math::angle_word_sine_cosine.
///
/// @return card_angle_entries entries of card_angle_words words each
[[nodiscard]] std::vector<uint32_t> card_angle_table();

/// Two coordinates turned in their plane.
struct CardPair {
    int32_t first{};
    int32_t second{};
};

/// Turns a pair by an angle word as the model runtime does: unchanged for a
/// zero word or a zero pair, otherwise base::game_math::rotate_pair with each
/// result rounded to the nearest integer, ties to even, and kept to its low
/// 32 bits.
///
/// @param table card_angle_table()
/// @param first first coordinate
/// @param second second coordinate
/// @param angle angle word, 65536 per turn
/// @return the turned pair
[[nodiscard]] CardPair card_rotate_pair(
    std::span<const uint32_t> table, int32_t first, int32_t second, int16_t angle
) noexcept;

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

/// Words of one vertex of a type's list (card_type_vertices).
inline constexpr std::size_t card_type_vertex_words = 4;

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

/// Places a vertex as rebuild_transforms does: from its loaded orientation
/// (x and z negated) through its piece and each parent up to the root.
///
/// @param table card_angle_table()
/// @param records card_piece_records
/// @param piece the vertex's piece's record
/// @param point the vertex in its loaded orientation
/// @return the placed vertex in signed 16.16, or `point` for a piece not
///     under the root or a record outside `records`
[[nodiscard]] formats::objects3d::FixedVector3 card_place_point(
    std::span<const uint32_t> table,
    std::span<const uint32_t> records,
    uint32_t piece,
    formats::objects3d::FixedVector3 point
) noexcept;

} // namespace oa::present::gpu_world
