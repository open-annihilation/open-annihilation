// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// World shots: pictures of the whole map a headless brain match writes as it
// plays (--world-shots). The ticks that take one, the scale a map is pictured
// at, how map pixels are reduced into the picture, and the names and index
// lines of the files. Pure: no drawing and no files.
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace oa::app {

/// The longest side a world shot may have, in picture pixels.
inline constexpr int32_t world_shot_longest_side = 8192;
/// Map pixels a picture pixel covers on each side when the command names no
/// scale: the map at half size.
inline constexpr int32_t world_shot_default_scale = 2;
/// The largest scale: one picture pixel for eight map pixels a side.
inline constexpr int32_t world_shot_largest_scale = 8;
/// The index a run writes beside its pictures, one line a picture.
inline constexpr std::string_view world_shot_index_name = "world-shots.jsonl";

/// One picture, as its index line describes it.
struct WorldShot {
    uint32_t tick{};      ///< the tick the picture shows
    int32_t width{};      ///< picture pixels across
    int32_t height{};     ///< picture pixels down
    int32_t scale{};      ///< map pixels a picture pixel covers on each side
    int32_t map_x{};      ///< map column of the picture's left edge
    int32_t map_z{};      ///< map row of the picture's top edge
    int32_t map_width{};  ///< map pixels the picture covers across
    int32_t map_height{}; ///< map pixels the picture covers down
};

/// Tells whether a scale is one the command may name: 1, 2, 4 or 8.
///
/// @param scale map pixels a picture pixel covers on each side
/// @return true for 1, 2, 4 and 8
[[nodiscard]] bool world_shot_scale_allowed(int32_t scale) noexcept;

/// Chooses the scale a map is pictured at.
///
/// The scale asked for is doubled, up to world_shot_largest_scale, until the
/// picture's longer side is at most world_shot_longest_side.
///
/// @param map_width map pixels across
/// @param map_height map pixels down
/// @param asked the scale the command named, or the default
/// @return the scale, or 0 when the map has no pixels, `asked` is not a scale
///         the command may name, or no scale brings the picture within the
///         longest side
[[nodiscard]] int32_t
world_shot_fitted_scale(int32_t map_width, int32_t map_height, int32_t asked) noexcept;

/// Returns the picture pixels that cover a run of map pixels at a scale.
///
/// A last picture pixel that fewer than `scale` map pixels are left for is
/// still counted.
///
/// @param map_pixels map pixels across or down
/// @param scale map pixels a picture pixel covers on each side, at least 1
/// @return the picture pixels, or 0 when either number is below 1
[[nodiscard]] int32_t world_shot_side(int32_t map_pixels, int32_t scale) noexcept;

/// Tells whether the tick just played takes a picture.
///
/// @param tick the tick just played
/// @param spacing ticks between two pictures; 0 takes none on a spacing
/// @return true on each multiple of `spacing` after tick 0
[[nodiscard]] bool world_shot_due(uint32_t tick, uint32_t spacing) noexcept;

/// Reduces a drawn piece of the map into the picture.
///
/// Each picture pixel is the mean of the `scale` by `scale` map pixels it
/// covers, each channel rounded to the nearest whole number, halves upward.
/// At the piece's right and bottom edges it is the mean of the map pixels
/// the piece holds there. Scale 1 copies the piece.
///
/// @param piece the drawn piece, three bytes a map pixel, row by row
/// @param piece_width map pixels across the piece
/// @param piece_height map pixels down the piece
/// @param map_x map pixels from the picture's left edge to the piece's, a
///        multiple of `scale`
/// @param map_z map pixels from the picture's top edge to the piece's, a
///        multiple of `scale`
/// @param scale map pixels a picture pixel covers on each side, at least 1
/// @param[out] picture the picture, three bytes a pixel, row by row; left
///        unchanged when the piece is refused
/// @param picture_width picture pixels across
/// @param picture_height picture pixels down
/// @return false when a size does not match its buffer, the piece does not
///         start on a picture pixel, or it reaches past the picture
[[nodiscard]] bool reduce_world_shot_piece(
    std::span<const uint8_t> piece,
    int32_t piece_width,
    int32_t piece_height,
    int32_t map_x,
    int32_t map_z,
    int32_t scale,
    std::span<uint8_t> picture,
    int32_t picture_width,
    int32_t picture_height
) noexcept;

/// Names the picture of a tick: `world-` and the tick in nine digits, as
/// `world-000018000.png`. A tick of more than nine digits is written whole.
///
/// @param tick the tick the picture shows
/// @return the file's name, without a folder
[[nodiscard]] std::string world_shot_file_name(uint32_t tick);

/// Writes the index line of one picture, without a line end.
///
/// The line is one JSON object: `tick`, `file` (world_shot_file_name),
/// `width` and `height` in picture pixels, `scale`, and `world`, the
/// rectangle of map pixels the picture covers as `x`, `z`, `width` and
/// `height`.
///
/// @param shot the picture
/// @return the line
[[nodiscard]] std::string world_shot_index_line(const WorldShot& shot);

} // namespace oa::app
