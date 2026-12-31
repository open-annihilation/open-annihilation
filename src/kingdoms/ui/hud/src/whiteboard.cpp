// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The allied whiteboard's marks, submitted as the rings of orders are.

#include "oa/kingdoms/ui/hud/whiteboard.hpp"

#include "oa/kingdoms/present/core/drawing_lock.hpp"
#include "oa/kingdoms/present/core/interface_drawing.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/ui/hud.hpp"

#include <vector>

namespace oa::kingdoms::ui::hud {

namespace {

namespace board = oa::ui::whiteboard;
using present::core::HandlerVertex;
using present::core::PicturePoint;
using sim::map::CellPoint;

constexpr int32_t fraction_bits = 16;
constexpr uint32_t white = 0xffffffff;
constexpr uint32_t line_list = 2;
constexpr uint32_t line_mode = 1;
constexpr int32_t text_font = -1;
constexpr int32_t text_bytes = 0x200;
/// Pixels between a dot and its text.
constexpr int32_t text_gap = 2;

/// Lines gathered for one submission, with their map places.
struct Strokes {
    std::vector<HandlerVertex> vertices{};
    std::vector<CellPoint> places{};
};

/// The map point drawn at a battlefield pixel by a view from above.
CellPoint place_of(int32_t x, int32_t y) {
    return {x << fraction_bits, 0, y << fraction_bits};
}

/// Adds a line between two battlefield pixels.
void add_line(
    Strokes& strokes, const OrderFrame& frame, PicturePoint from, PicturePoint to, uint32_t colour
) {
    for (const auto& end : {from, to}) {
        const auto place = place_of(end.x, end.y);
        const auto at = present::view::project_order_point(place, frame);
        strokes.vertices.push_back(
            {static_cast<float>(at.x), static_cast<float>(at.y), 0.0f, 1.0f, colour, 0, 0.0f, 0.0f}
        );
        strokes.places.push_back(place);
    }
}

/// Prints text beside a battlefield pixel.
void print(
    const MarkView& view,
    const OrderFrame& frame,
    PicturePoint place,
    PicturePoint offset,
    const std::string& text
) {
    const auto& hooks = view.hooks;
    if (text.empty() || hooks.label == nullptr)
        return;
    const auto point = place_of(place.x, place.y);
    PicturePoint pen = present::view::project_order_point(point, frame);
    if (hooks.screen != nullptr && !hooks.screen(hooks.context, point, pen))
        return;
    pen.x += offset.x;
    pen.y += offset.y;
    if (pen.x < view.clip.x1 || pen.x > view.clip.x2 || pen.y < view.clip.y1 ||
        pen.y > view.clip.y2)
        return;
    hooks.label(hooks.context, pen.x, pen.y, text.c_str(), text_font, text_bytes);
}

} // namespace

void draw_whiteboard(
    const MarkView& view, const OrderFrame& frame, const WhiteboardPicture& shown
) {
    const auto& input = shown.input;
    if (shown.board.lines.empty() && shown.board.markers.empty() && !input.editing)
        return;
    const auto ink = [&](uint8_t colour) {
        return colour < shown.colours.size() ? shown.colours[colour] : white;
    };
    const auto near_view = [&](int32_t x, int32_t y) {
        const auto at = present::view::project_order_point(place_of(x, y), frame);
        constexpr int32_t margin = board::kWhiteboardMargin;
        return at.x >= view.clip.x1 - margin && at.x <= view.clip.x2 + margin &&
               at.y >= view.clip.y1 - margin && at.y <= view.clip.y2 + margin;
    };
    Strokes strokes;
    for (const auto& line : shown.board.lines)
        if (near_view(line.x1, line.y1) || near_view(line.x2, line.y2))
            add_line(strokes, frame, {line.x1, line.y1}, {line.x2, line.y2}, ink(line.color));
    constexpr int32_t half = board::kWhiteboardDotSide / 2;
    for (const auto& marker : shown.board.markers)
        if (near_view(marker.x, marker.y))
            for (int32_t row = -half; row < half; ++row)
                add_line(
                    strokes,
                    frame,
                    {marker.x - half, marker.y + row},
                    {marker.x + half, marker.y + row},
                    ink(marker.color)
                );
    const auto& hooks = view.hooks;
    if (!strokes.vertices.empty() && hooks.state != nullptr && hooks.submit != nullptr) {
        const present::core::DrawingLock lock(hooks.draw, not_implemented);
        hooks.state(hooks.context, lock.device, line_mode, 0);
        if (hooks.draw.places != nullptr)
            hooks.draw.places(hooks.draw.context, strokes.places);
        hooks.submit(hooks.context, lock.device, line_list, strokes.vertices);
    }
    for (const auto& marker : shown.board.markers) {
        if (!near_view(marker.x, marker.y))
            continue;
        const bool edited = input.editing && input.editing_marker && input.edit_x == marker.x &&
                            input.edit_y == marker.y;
        print(
            view,
            frame,
            {marker.x, marker.y},
            {half + text_gap, -half},
            edited ? shown.edited : marker.text
        );
    }
    if (input.editing && !input.editing_marker)
        print(view, frame, {input.edit_x, input.edit_y}, {}, shown.edited);
}

} // namespace oa::kingdoms::ui::hud
