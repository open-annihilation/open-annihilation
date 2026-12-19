// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The ticks that take a world shot, the scale a map is pictured at, the
// reduction of map pixels into the picture, and the files' names and index
// lines.
#include "oa/app/world_shots.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace oa::app {
namespace {

/// Bytes of one pixel: red, green and blue.
constexpr std::size_t kPixelBytes = 3;
/// Digits a picture's name gives its tick.
constexpr int kTickDigits = 9;

/// Tells whether a buffer holds `width` by `height` pixels.
///
/// @param bytes the buffer's size
/// @param width pixels across, above 0
/// @param height pixels down, above 0
/// @return true when the sizes agree
[[nodiscard]] bool holds_pixels(std::size_t bytes, int32_t width, int32_t height) noexcept {
    return bytes ==
           static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * kPixelBytes;
}

} // namespace

bool world_shot_scale_allowed(int32_t scale) noexcept {
    return scale == 1 || scale == 2 || scale == 4 || scale == world_shot_largest_scale;
}

int32_t world_shot_fitted_scale(int32_t map_width, int32_t map_height, int32_t asked) noexcept {
    if (map_width < 1 || map_height < 1 || !world_shot_scale_allowed(asked))
        return 0;
    const int32_t longer = std::max(map_width, map_height);
    int32_t scale = asked;
    while (world_shot_side(longer, scale) > world_shot_longest_side &&
           scale < world_shot_largest_scale)
        scale *= 2;
    if (world_shot_side(longer, scale) > world_shot_longest_side)
        return 0;
    return scale;
}

int32_t world_shot_side(int32_t map_pixels, int32_t scale) noexcept {
    if (map_pixels < 1 || scale < 1)
        return 0;
    return (map_pixels - 1) / scale + 1;
}

bool world_shot_due(uint32_t tick, uint32_t spacing) noexcept {
    return spacing != 0 && tick != 0 && tick % spacing == 0;
}

bool reduce_world_shot_piece(
    std::span<const uint8_t> piece,
    int32_t piece_width,
    int32_t piece_height,
    int32_t map_x,
    int32_t map_z,
    int32_t scale,
    std::span<uint8_t> picture,
    int32_t picture_width,
    int32_t picture_height
) noexcept {
    if (scale < 1 || piece_width < 1 || piece_height < 1 || picture_width < 1 ||
        picture_height < 1 || map_x < 0 || map_z < 0 || map_x % scale != 0 || map_z % scale != 0)
        return false;
    if (!holds_pixels(piece.size(), piece_width, piece_height) ||
        !holds_pixels(picture.size(), picture_width, picture_height))
        return false;
    const int32_t left = map_x / scale;
    const int32_t top = map_z / scale;
    const int32_t across = world_shot_side(piece_width, scale);
    const int32_t down = world_shot_side(piece_height, scale);
    if (left > picture_width - across || top > picture_height - down)
        return false;
    const std::size_t piece_row_bytes = static_cast<std::size_t>(piece_width) * kPixelBytes;
    const std::size_t picture_row_bytes = static_cast<std::size_t>(picture_width) * kPixelBytes;
    for (int32_t row = 0; row < down; ++row) {
        uint8_t* to = picture.data() + static_cast<std::size_t>(top + row) * picture_row_bytes +
                      static_cast<std::size_t>(left) * kPixelBytes;
        const int32_t first_row = row * scale;
        const int32_t rows = std::min(scale, piece_height - first_row);
        const uint8_t* from = piece.data() + static_cast<std::size_t>(first_row) * piece_row_bytes;
        if (scale == 1) {
            std::memcpy(to, from, piece_row_bytes);
            continue;
        }
        for (int32_t column = 0; column < across; ++column) {
            const int32_t first_column = column * scale;
            const int32_t columns = std::min(scale, piece_width - first_column);
            uint32_t sums[kPixelBytes] = {0, 0, 0};
            for (int32_t y = 0; y < rows; ++y) {
                const uint8_t* pixel = from + static_cast<std::size_t>(y) * piece_row_bytes +
                                       static_cast<std::size_t>(first_column) * kPixelBytes;
                for (int32_t x = 0; x < columns; ++x) {
                    sums[0] += pixel[0];
                    sums[1] += pixel[1];
                    sums[2] += pixel[2];
                    pixel += kPixelBytes;
                }
            }
            const auto count = static_cast<uint32_t>(rows * columns);
            for (std::size_t channel = 0; channel < kPixelBytes; ++channel)
                to[channel] = static_cast<uint8_t>((sums[channel] + count / 2) / count);
            to += kPixelBytes;
        }
    }
    return true;
}

std::string world_shot_file_name(uint32_t tick) {
    char digits[16] = {};
    std::snprintf(digits, sizeof digits, "%0*u", kTickDigits, static_cast<unsigned>(tick));
    return std::string("world-") + digits + ".png";
}

std::string world_shot_index_line(const WorldShot& shot) {
    std::string line = "{\"tick\":" + std::to_string(shot.tick);
    line += ",\"file\":\"" + world_shot_file_name(shot.tick) + "\"";
    line += ",\"width\":" + std::to_string(shot.width);
    line += ",\"height\":" + std::to_string(shot.height);
    line += ",\"scale\":" + std::to_string(shot.scale);
    line += ",\"world\":{\"x\":" + std::to_string(shot.map_x);
    line += ",\"z\":" + std::to_string(shot.map_z);
    line += ",\"width\":" + std::to_string(shot.map_width);
    line += ",\"height\":" + std::to_string(shot.map_height);
    line += "}}";
    return line;
}

} // namespace oa::app
