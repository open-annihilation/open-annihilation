// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The window on the painted territory map: what it shows, what lies under
// the pointer, and the small map that moves it.
#include "map_view.hpp"

#include <algorithm>
#include <cstddef>

namespace oa::boneyards::kingdoms_ui_screens_by_meta {
namespace {

using kingdoms_crusades::ColourPicture;
using kingdoms_crusades::kNoTerritory;
using kingdoms_crusades::PaintedMap;

/// Red, green and blue added to a pixel of the selected territory.
constexpr uint32_t kSelectedTint[3] = {7, 2, 16};
/// Rows the window stops short of the map's bottom.
constexpr int32_t kBottomMargin = 5;

/// Returns the territory noted for a pixel; none past the painted map.
uint16_t noted(const PaintedMap& map, int32_t x, int32_t y) noexcept {
    const auto cell = static_cast<std::size_t>((y / 2 * map.width) / 2 + x / 2);
    return cell < map.territories.size() ? map.territories[cell] : kNoTerritory;
}

/// Returns a window corner along one axis: the pressed place less half the
/// frame, kept on the small map and scaled up; `last` when it is at the end.
int32_t aimed(int32_t at, int32_t frame, int32_t small, int32_t whole, int32_t last) noexcept {
    const int32_t from = std::max(0, at - frame / 2);
    if (from > small - frame)
        return last;
    return static_cast<int32_t>(static_cast<double>(whole) / small * from);
}

} // namespace

std::optional<uint16_t> territory_at(const PaintedMap& map, MapPlace view, MapPlace at) noexcept {
    if (at.x < 0 || at.y < 0 || at.x > kMapWindowWidth || at.y > kMapWindowHeight)
        return std::nullopt;
    const auto found = static_cast<uint16_t>(noted(map, view.x + at.x, view.y + at.y) & 0x7fff);
    return found == kNoTerritory ? std::nullopt : std::optional{found};
}

std::optional<MapPlace> aim_view(const PaintedMap& map, MapPlace frame, MapPlace at) noexcept {
    if (map.width < kMapWindowWidth || map.height < kMapWindowHeight + kBottomMargin)
        return std::nullopt;
    if (at.x < 0 || at.y < 0 || at.x > kSmallMapWidth || at.y > kSmallMapHeight)
        return std::nullopt;
    return MapPlace{
        aimed(at.x, frame.x, kSmallMapWidth, map.width, map.width - kMapWindowWidth),
        aimed(
            at.y,
            frame.y,
            kSmallMapHeight,
            map.height,
            map.height - kMapWindowHeight - kBottomMargin
        ),
    };
}

MapPlace on_small_map(const PaintedMap& map, MapPlace at) noexcept {
    if (map.width <= 0 || map.height <= 0)
        return {};
    return {
        static_cast<int32_t>(at.x / (static_cast<double>(map.width) / kSmallMapWidth)),
        static_cast<int32_t>(at.y / (static_cast<double>(map.height) / kSmallMapHeight)),
    };
}

ColourPicture map_window(const PaintedMap& map, MapPlace view) {
    ColourPicture window;
    window.width = std::clamp(map.width - view.x, 0, kMapWindowWidth);
    window.height = std::clamp(map.height - view.y, 0, kMapWindowHeight);
    for (int32_t row = 0; row < window.height; ++row) {
        const auto first =
            map.pixels.begin() + static_cast<std::ptrdiff_t>(view.y + row) * map.width + view.x;
        window.pixels.insert(window.pixels.end(), first, first + window.width);
    }
    return window;
}

ColourPicture small_map(const PaintedMap& map, int32_t selected, int32_t width, int32_t height) {
    if (width <= 0 || height <= 0 || map.width < width || map.height < height)
        return {};
    ColourPicture small;
    small.width = width;
    small.height = height;
    small.pixels.reserve(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    const auto across = static_cast<float>(static_cast<double>(map.width) / width);
    const auto down = static_cast<float>(static_cast<double>(map.height) / height);
    const int32_t columns = map.width / width, rows = map.height / height;
    const auto count = static_cast<uint32_t>(columns * rows);
    for (int32_t y = 0; y < height; ++y)
        for (int32_t x = 0; x < width; ++x) {
            const auto left = static_cast<int32_t>(static_cast<double>(x) * across);
            const auto top = static_cast<int32_t>(static_cast<double>(y) * down);
            uint32_t red{}, green{}, blue{};
            for (int32_t row = top; row < top + rows; ++row)
                for (int32_t column = left; column < left + columns; ++column) {
                    const uint32_t colour =
                        map.pixels
                            [static_cast<std::size_t>(row) * static_cast<std::size_t>(map.width) +
                             static_cast<std::size_t>(column)];
                    red += colour >> 10 & 0x1f;
                    green += colour >> 5 & 0x1f;
                    blue += colour & 0x1f;
                    if (noted(map, column, row) == selected) {
                        red += kSelectedTint[0];
                        green += kSelectedTint[1];
                        blue += kSelectedTint[2];
                    }
                }
            // A mean past a channel's five bits runs into the next one up.
            const uint32_t mixed =
                ((red / count | 0xffe0) << 5 | green / count) << 5 | blue / count;
            small.pixels.push_back(static_cast<uint16_t>(mixed));
        }
    return small;
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_meta
