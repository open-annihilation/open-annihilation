// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The window on the painted territory map: what it shows, what lies under
// the pointer, and the small map that moves it.
#include "map_view.hpp"

#include <algorithm>
#include <cmath>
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

/// Pixels from the panel's edges that move the map window.
constexpr int32_t kPanEdge = 20;
/// What each tick at an edge adds to the speed.
constexpr float kPanGrowth = 0.1F;
/// Ticks' worth of pixels one arrow key moves the window.
constexpr int32_t kKeySteps = 5;
/// Ticks the tint stays on in a flash.
constexpr int32_t kLitTicks = 20;
/// The farthest a territory's fire is from the window while it is tinted.
constexpr int32_t kTintReach = 200;
/// The map's border, where a territory ends.
constexpr uint16_t kBorder = 0xff20;

/// Moves one side of the window's place back or on, when the whole pixels of
/// the step fit on the map.
///
/// @param[in,out] at the place along this axis
/// @param way -1 back, 1 on, 0 to stay
/// @param step pixels, of which the fraction counts too
/// @param whole the step in whole pixels
/// @param last the first place the window cannot reach
/// @return true when it moved
bool move_side(int32_t& at, int32_t way, double step, int32_t whole, int32_t last) noexcept {
    if (way == 0 || (way < 0 ? at < whole : at + whole >= last))
        return false;
    at = static_cast<int32_t>(at + way * step);
    return true;
}

/// Tells whether a window along one axis reaches near a territory's fire.
bool near_fire(int32_t fire, int32_t view, int32_t extent) noexcept {
    return fire - kTintReach <= view + extent && view <= fire + kTintReach;
}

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

bool pan_view(const PaintedMap& map, MapPlace& view, MapPlace pointer, float& speed) noexcept {
    const auto side = [](int32_t at, int32_t extent) {
        return at < kPanEdge ? -1 : at >= extent - kPanEdge ? 1 : 0;
    };
    const auto whole = static_cast<int32_t>(speed);
    const bool across =
        move_side(view.x, side(pointer.x, kPanelWidth), speed, whole, map.width - kMapWindowWidth);
    const bool down = move_side(
        view.y, side(pointer.y, kPanelHeight), speed, whole, map.height - kMapWindowHeight
    );
    speed = across || down ? speed + kPanGrowth : kFirstPanSpeed;
    return across || down;
}

bool step_view(
    const PaintedMap& map, MapPlace& view, int32_t across, int32_t down, float speed
) noexcept {
    const double step = static_cast<double>(speed) * kKeySteps;
    const int32_t whole = static_cast<int32_t>(speed) * kKeySteps;
    // Up alone counts the fraction of the step: the row it needs is the next whole one.
    const int32_t rows = down < 0 ? static_cast<int32_t>(std::ceil(step)) : whole;
    const bool moved_across = move_side(view.x, across, step, whole, map.width - kMapWindowWidth);
    return move_side(view.y, down, step, rows, map.height - kMapWindowHeight) || moved_across;
}

bool step_flash(MapFlash& flash) noexcept {
    if (flash.kept || flash.left == 0)
        return false;
    if (flash.wait != 0) {
        --flash.wait;
        return false;
    }
    flash.lit = flash.left % 2 == 0;
    if (flash.lit)
        flash.wait = kLitTicks;
    --flash.left;
    return true;
}

void tint_territory(
    ColourPicture& window,
    const PaintedMap& map,
    MapPlace view,
    const kingdoms_crusades::Territory& territory,
    MapTint tint
) {
    if (tint == MapTint{} || !near_fire(territory.fire_x, view.x, kMapWindowWidth) ||
        !near_fire(territory.fire_y, view.y, kMapWindowHeight))
        return;
    constexpr uint16_t white = 0xffff;
    // The walk goes down as far as the row before the map's last.
    const kingdoms_crusades::RunWalk walk{map.width, map.height, map.height - 1, false};
    const auto runs = kingdoms_crusades::joined_runs(
        walk, territory.fire_x, territory.fire_y, [&](std::size_t place) {
            return map.pixels[place] != kBorder && map.pixels[place] != white;
        }
    );
    const auto brighter = [](uint32_t channel, uint8_t more) {
        return static_cast<uint8_t>(std::min<uint32_t>((channel & 0x1f) * 8 + more, 0xff));
    };
    for (const auto& run : runs) {
        const int32_t row = run.y - view.y;
        if (row < 0 || row >= window.height)
            continue;
        const int32_t first = std::max(run.left, view.x);
        const int32_t end = std::min(run.right, view.x + window.width);
        for (int32_t column = first; column < end; ++column) {
            const auto place = [](int32_t y, int32_t width, int32_t x) {
                return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                       static_cast<std::size_t>(x);
            };
            const uint32_t colour = map.pixels[place(run.y, map.width, column)];
            window.pixels[place(row, window.width, column - view.x)] =
                kingdoms_crusades::picture_colour16(
                    brighter(colour >> 10, tint.red),
                    brighter(colour >> 5, tint.green),
                    brighter(colour, tint.blue)
                );
        }
    }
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
