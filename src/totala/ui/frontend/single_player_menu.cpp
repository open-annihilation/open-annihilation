// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// SINGLE.GUI entries the loaded game can open, and Any Mission's place.
#include "oa/ui/frontend/single_player_menu.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace oa::ui::frontend {

namespace {

/// The panel's size when its root record has none: the 640 by 480 screen.
constexpr int32_t kScreenWidth = 640;
constexpr int32_t kScreenHeight = 480;

/// A rectangle by its edges; the right and bottom edges are outside it.
struct Box {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
};

/// Tells whether two rectangles share a pixel. Edges that only touch do not.
///
/// @param first one rectangle
/// @param second the other
/// @return true when they overlap
bool meets(const Box& first, const Box& second) noexcept {
    return first.left < second.right && second.left < first.right && first.top < second.bottom &&
           second.top < first.bottom;
}

/// Returns a record's rectangle.
///
/// @param control the record
/// @return its rectangle
Box box_of(const Control& control) noexcept {
    return {
        control.x,
        control.y,
        int32_t{control.x} + control.width,
        int32_t{control.y} + control.height
    };
}

} // namespace

void apply_single_player_offers(Panel& panel, SinglePlayerOffers offers) noexcept {
    if (!offers.saved_games)
        panel_set_grayed(panel, "LoadGame", true);
    if (!offers.any_mission)
        panel_set_active(panel, kAnyMissionControl, 0);
    if (!offers.skirmish)
        panel_set_grayed(panel, "Skirmish", true);
    if (!offers.campaigns) {
        panel_set_grayed(panel, "NewCamp", true);
        panel_set_active(panel, kAnyMissionControl, 0);
    }
    static_cast<void>(keep_any_mission_clear(panel));
}

bool keep_any_mission_clear(Panel& panel) noexcept {
    const int32_t found = panel_find(panel, kAnyMissionControl);
    if (found <= 0)
        return false;
    Control& any = panel.controls[static_cast<std::size_t>(found)];
    const int32_t width = any.width;
    const int32_t height = any.height;
    if (width <= 0 || height <= 0)
        return false;
    const Control& root = panel.controls[0];
    const Box room =
        root.width > 0 && root.height > 0 ? box_of(root) : Box{0, 0, kScreenWidth, kScreenHeight};
    // Every other shown record with the frame painted round it.
    std::array<Box, kPanelControls> frames{};
    std::size_t frame_count = 0;
    for (int32_t index = 1; index <= panel.count && index < static_cast<int32_t>(kPanelControls);
         ++index) {
        const Control& control = panel.controls[static_cast<std::size_t>(index)];
        if (index == found || control.active == 0 || control.width <= 0 || control.height <= 0)
            continue;
        const Box record = box_of(control);
        frames[frame_count++] = {
            record.left - kButtonFrameReach.left,
            record.top - kButtonFrameReach.top,
            record.right + kButtonFrameReach.right,
            record.bottom + kButtonFrameReach.bottom
        };
    }
    const auto clear_at = [&](int32_t x, int32_t y, int32_t gap) noexcept {
        if (x < room.left || y < room.top || x + width > room.right || y + height > room.bottom)
            return false;
        const Box widened{x - gap, y - gap, x + width + gap, y + height + gap};
        for (std::size_t index = 0; index < frame_count; ++index) {
            if (meets(widened, frames[index]))
                return false;
        }
        return true;
    };
    // The layout's own place, when it meets no frame.
    const int32_t own_x = any.x;
    const int32_t own_y = any.y;
    if (clear_at(own_x, own_y, 0))
        return true;
    int64_t nearest = std::numeric_limits<int64_t>::max();
    int32_t best_x = 0;
    int32_t best_y = 0;
    for (int32_t y = room.top; y + height <= room.bottom; ++y) {
        for (int32_t x = room.left; x + width <= room.right; ++x) {
            const int64_t across = int64_t{x} - own_x;
            const int64_t down = int64_t{y} - own_y;
            const int64_t distance = across * across + down * down;
            if (distance < nearest && clear_at(x, y, kAnyMissionGap)) {
                nearest = distance;
                best_x = x;
                best_y = y;
            }
        }
    }
    if (nearest == std::numeric_limits<int64_t>::max()) {
        any.active = 0;
        return false;
    }
    // Centred between the frames on either side of the way it moved, when
    // there is a frame on both sides.
    const Box placed{best_x, best_y, best_x + width, best_y + height};
    if (best_x == own_x || best_y == own_y) {
        const bool down = best_x == own_x;
        int32_t before = std::numeric_limits<int32_t>::min();
        int32_t after = std::numeric_limits<int32_t>::max();
        for (std::size_t index = 0; index < frame_count; ++index) {
            const Box& frame = frames[index];
            const bool beside = down ? frame.left < placed.right && placed.left < frame.right
                                     : frame.top < placed.bottom && placed.top < frame.bottom;
            if (!beside)
                continue;
            const int32_t near_edge = down ? frame.bottom : frame.right;
            const int32_t far_edge = down ? frame.top : frame.left;
            if (near_edge <= (down ? placed.top : placed.left))
                before = std::max(before, near_edge);
            else if (far_edge >= (down ? placed.bottom : placed.right))
                after = std::min(after, far_edge);
        }
        if (before != std::numeric_limits<int32_t>::min() &&
            after != std::numeric_limits<int32_t>::max()) {
            const int32_t size = down ? height : width;
            const int32_t centred = before + (after - before - size) / 2;
            if (down)
                best_y = centred;
            else
                best_x = centred;
        }
    }
    any.x = static_cast<int16_t>(best_x);
    any.y = static_cast<int16_t>(best_y);
    return true;
}

} // namespace oa::ui::frontend
