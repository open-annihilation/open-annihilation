// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace oa::sim::sight {

/// Projects plot heights onto the 32-pixel sight grid, column by column.
///
/// @param[out] result at least width/2 by height/2 height pairs, including any padding
/// @param width number of plot columns
/// @param height number of plot rows
/// @param minimum_height sea level, the minimum of both weighted heights
/// @param sample reads the height of a row-major plot by value
/// @quirk Unvisited pairs, including padding, also receive the final weighted heights.
template <class Pair, class Sample>
void project_heights(
    std::span<Pair> result, int32_t width, int32_t height, uint8_t minimum_height, Sample sample
) {
    constexpr int32_t plot_size = 16;
    constexpr int32_t cell_size = 32;
    constexpr int32_t last = cell_size - 1;
    constexpr uint8_t highest = 255;
    const auto out_width = width / 2, out_height = height / 2;
    std::fill(result.begin(), result.end(), Pair{0, highest});
    const auto apply = [&](std::optional<std::size_t> target, uint8_t value) {
        if (!target)
            return;
        auto& cell = result[*target];
        const uint8_t high = cell.high_height;
        const uint8_t low = cell.low_height;
        cell.high_height = std::max(high, value);
        cell.low_height = std::min(low, value);
    };
    for (int32_t x = 0; x < width; ++x) {
        std::optional<std::size_t> previous_left, previous_right;
        const auto left_x = x == 0 ? -1 : (x - 1) / 2, right_x = x / 2;
        for (int32_t z = 0; z < height; ++z) {
            const auto source = sample(
                static_cast<std::size_t>(z) * static_cast<std::size_t>(width) +
                static_cast<std::size_t>(x)
            );
            const auto projected = z * plot_size - static_cast<int32_t>(source) / 2;
            if (projected >= 0) {
                const auto row = projected / cell_size;
                const auto projected_height = static_cast<uint8_t>(
                    ((row * cell_size + last) * static_cast<int32_t>(source)) / (projected + last)
                );
                apply(previous_left, projected_height);
                apply(previous_right, projected_height);
                previous_left =
                    (left_x >= 0 && left_x < out_width && row < out_height)
                        ? std::optional<std::size_t>(
                              static_cast<std::size_t>(row) * static_cast<std::size_t>(out_width) +
                              static_cast<std::size_t>(left_x)
                          )
                        : std::nullopt;
                previous_right =
                    (right_x != left_x && right_x >= 0 && right_x < out_width && row < out_height)
                        ? std::optional<std::size_t>(
                              static_cast<std::size_t>(row) * static_cast<std::size_t>(out_width) +
                              static_cast<std::size_t>(right_x)
                          )
                        : std::nullopt;
                apply(previous_left, projected_height);
                apply(previous_right, projected_height);
            }
            apply(previous_left, source);
            apply(previous_right, source);
        }
    }
    for (auto& cell : result) {
        const auto high = (static_cast<uint32_t>(cell.low_height) +
                           static_cast<uint32_t>(cell.high_height) * 2U) /
                          3U;
        const auto low = (static_cast<uint32_t>(cell.high_height) +
                          static_cast<uint32_t>(cell.low_height) * 2U) /
                         3U;
        cell.high_height = static_cast<uint8_t>(std::max<uint32_t>(high, minimum_height));
        cell.low_height = static_cast<uint8_t>(std::max<uint32_t>(low, minimum_height));
    }
}

} // namespace oa::sim::sight
