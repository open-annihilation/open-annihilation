// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstddef>
#include <cstdint>

namespace oa::present::drawing {

/// Describes a pair of adjacent indexed planes in caller-owned storage.
/// @param[out] picture receives the dimensions and references to both planes
/// @param width columns per row
/// @param height rows per plane
/// @param allocate takes a byte count and returns the first pixel reference
template <class Picture, class Allocate>
void create_two_planes(Picture& picture, int32_t width, int32_t height, Allocate allocate) {
    const auto plane = static_cast<uint32_t>(width) * static_cast<uint32_t>(height);
    picture.width = static_cast<uint16_t>(width);
    picture.height = static_cast<uint16_t>(height);
    const auto start = allocate(static_cast<std::size_t>(plane) * 2);
    picture.data = start;
    picture.aux = plane ? start + plane : start;
}

/// Blends each horizontal pair before combining the two rows of a two-by-two block.
/// The caller supplies the palette operation, including its treatment of transparent pixels.
template <class Blend>
void halve_plane(
    const uint8_t* pixels, int32_t pitch, uint8_t* out, int32_t width, int32_t height, Blend blend
) noexcept {
    for (int32_t y = 0; y < height; ++y) {
        const auto* top = pixels + static_cast<std::ptrdiff_t>(2 * y) * pitch;
        const auto* bottom = top + pitch;
        for (int32_t x = 0; x < width; ++x) {
            const auto upper = blend(top[2 * x], top[2 * x + 1]);
            const auto lower = blend(bottom[2 * x], bottom[2 * x + 1]);
            *out++ = blend(upper, lower);
        }
    }
}

/// Keeps the first depth of each four-sample block. The source has two rows per output row.
inline void copy_sparse_depth(
    const uint8_t* in, int32_t pitch, uint8_t* out, int32_t width, int32_t height
) noexcept {
    if (!out || !in)
        return;
    for (int32_t y = 0; y < height; ++y) {
        for (int32_t x = 0; x < width; ++x) {
            *out++ = *in;
            in += 2;
        }
        in += pitch;
    }
}

} // namespace oa::present::drawing
