// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Packed changes and full-map minimum filters for movement costs.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::sim::movement_grid {

/// Exclusive right and bottom edges of a movement cost update.
struct Bounds {
    int32_t west{};
    int32_t north{};
    int32_t east{};
    int32_t south{};
};

/// Expands a changed footprint and clips it to a class grid.
///
/// @param cell signed halves of the plot origin, x then z
/// @param extent signed halves of the change in each axis
/// @param fx class width
/// @param fz class height
/// @param width grid columns
/// @param height grid rows
/// @return the origin range to resample
/// @quirk A negative end compares above the unsigned grid limit.
[[nodiscard]] inline Bounds changed_bounds(
    uint32_t cell, uint32_t extent, int16_t fx, int16_t fz, uint32_t width, uint32_t height
) noexcept {
    const int32_t x = static_cast<int16_t>(cell);
    const int32_t z = static_cast<int16_t>(cell >> 16);
    const auto end_x = static_cast<uint32_t>(x + static_cast<int16_t>(extent) + 1);
    const auto end_z = static_cast<uint32_t>(z + static_cast<int16_t>(extent >> 16) + 1);
    return {
        std::max<int32_t>(0, x - fx),
        std::max<int32_t>(0, z - fz),
        static_cast<int32_t>(std::min(end_x, width)),
        static_cast<int32_t>(std::min(end_z, height))
    };
}

/// Space for the longer padded row or column.
[[nodiscard]] inline std::size_t
line_size(uint32_t width, uint32_t height, uint32_t fx, uint32_t fz) noexcept {
    return static_cast<std::size_t>(std::max(uint64_t{width} + fx, uint64_t{height} + fz) + 3);
}

namespace detail {
/// A line holds its first cell at offset two. Recompute the minimum only
/// when the outgoing cell could have supplied it.
template <typename Write>
void filter_line(
    std::span<uint8_t> line,
    uint32_t length,
    uint32_t footprint,
    uint8_t clear,
    uint8_t edge,
    Write&& write
) {
    line[0] = line[1] = 0;
    for (uint32_t i = 0; i <= footprint; ++i)
        line[2 + length + i] = 0;
    uint8_t running = 0;
    for (uint32_t i = 0; i < length; ++i) {
        const auto end = i + footprint + 1;
        const auto entering = line[end];
        if (entering <= running) {
            running = entering;
        } else if (line[i + 1] <= running) {
            running = line[i + 2];
            for (auto j = i + 3; j <= end; ++j)
                running = std::min(running, line[j]);
        }
        const bool fringe = line[i + 1] < clear || line[end + 1] < clear;
        write(i, running >= clear && fringe ? edge : running);
    }
}
} // namespace detail

/// Builds the cost grid in two separable passes.
///
/// @param width grid columns
/// @param height grid rows
/// @param fx footprint columns
/// @param fz footprint rows
/// @param clear lowest clear grade
/// @param edge grade for a clear footprint touching a worse cell
/// @param[in,out] line scratch of at least line_size bytes
/// @param sample plot grade for x and z
/// @param read first pass grade for x and z
/// @param write store a grade at x and z, with a flag for the final pass
template <typename Sample, typename Read, typename Write>
void rebuild(
    uint32_t width,
    uint32_t height,
    uint32_t fx,
    uint32_t fz,
    uint8_t clear,
    uint8_t edge,
    std::span<uint8_t> line,
    Sample&& sample,
    Read&& read,
    Write&& write
) {
    for (uint32_t z = 0; z < height; ++z) {
        for (uint32_t x = 0; x < width; ++x)
            line[2 + x] = sample(x, z);
        detail::filter_line(line, width, fx, clear, edge, [&](uint32_t x, uint8_t value) {
            write(x, z, value, false);
        });
    }
    for (uint32_t x = 0; x < width; ++x) {
        for (uint32_t z = 0; z < height; ++z)
            line[2 + z] = read(x, z);
        detail::filter_line(line, height, fz, clear, edge, [&](uint32_t z, uint8_t value) {
            write(x, z, value, true);
        });
    }
}

} // namespace oa::sim::movement_grid
