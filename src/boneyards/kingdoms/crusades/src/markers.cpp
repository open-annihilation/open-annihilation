// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The marker sets of the Crusades map.
#include "oa/boneyards/kingdoms_crusades_markers.hpp"

#include <algorithm>

namespace oa::boneyards::kingdoms_crusades {
namespace {

using Markers = std::vector<MapMarker>;

/// Places a sprite when at least one corner lies strictly inside the window.
/// A clipped far edge names the last pixel still visible.
std::optional<MapMarker>
sprite(MarkerKind kind, int32_t index, const Territory& t, const MarkerView& view) {
    constexpr int32_t extent = marker_radius * 2;
    const int64_t x = int64_t{t.fire_x} - view.x - marker_radius;
    const int64_t y = int64_t{t.fire_y} - view.y - marker_radius;
    if (x <= -extent || x >= marker_window_width || y <= -extent || y >= marker_window_height)
        return std::nullopt;
    MapMarker mark{kind, index, static_cast<int32_t>(x), static_cast<int32_t>(y)};
    mark.clip.left = std::max(0, -mark.x);
    mark.clip.top = std::max(0, -mark.y);
    if (mark.x + extent > marker_window_width)
        mark.clip.right = marker_window_width - 1 - mark.x;
    if (mark.y + extent > marker_window_height)
        mark.clip.bottom = marker_window_height - 1 - mark.y;
    return mark;
}

/// Shows activity on contested ground except under the selection.
void gui_paint_marker_mode(Markers& out, const DarienMap& map, const MarkerView& view) {
    constexpr uint32_t counts_per_level = 5;
    for (std::size_t i = 0; i < map.territories.size(); ++i) {
        const auto& t = map.territories[i];
        const auto index = static_cast<int32_t>(i);
        if (index == view.selected || t.owner != Owner::contested || t.activity_count == 0)
            continue;
        if (auto fire = sprite(MarkerKind::fire, index, t, view)) {
            fire->level = static_cast<uint32_t>(t.activity_count) / counts_per_level;
            out.push_back(*fire);
        }
    }
}

/// Shows the busiest territories even when they are outside the window.
void gui_paint_marker_badge(Markers& out, const CrusadesData& data, const MarkerView& view) {
    const auto frames = data.markers.mini_fire.frames.size();
    if (frames == 0)
        return;
    for (const int32_t index : data.map.mini_fires) {
        const auto i = static_cast<std::size_t>(index);
        if (i >= data.map.territories.size())
            continue;
        const auto& t = data.map.territories[i];
        const auto at = view.project({t.fire_x, t.fire_y});
        MapMarker badge{MarkerKind::badge, index, at.x - marker_radius, at.y - marker_radius};
        badge.frame =
            static_cast<uint32_t>((view.tick / static_cast<uint32_t>(t.fire_step)) % frames);
        out.push_back(badge);
    }
}

/// Places a whole capture scale on each contested territory that has room.
void gui_paint_marker_case(Markers& out, const DarienMap& map, const MarkerView& view) {
    constexpr int32_t before_x = 10, before_y = 2, strongest = 6;
    for (std::size_t i = 0; i < map.territories.size(); ++i) {
        const auto& t = map.territories[i];
        const int64_t x = int64_t{t.fire_x} - view.x - before_x;
        const int64_t y = int64_t{t.fire_y} - view.y - before_y;
        if (t.owner != Owner::contested || x <= 0 || x + bar_width >= marker_window_width ||
            y <= 0 || y + bar_height >= marker_window_height)
            continue;
        MapMarker bar{
            MarkerKind::bar,
            static_cast<int32_t>(i),
            static_cast<int32_t>(x),
            static_cast<int32_t>(y)
        };
        bar.side = static_cast<Owner>(t.activity_side);
        bar.count = std::min(t.activity_count, strongest);
        bar.fraction = t.activity_scale;
        out.push_back(bar);
    }
}

/// Places each needed point on the two maps independently.
void gui_load_strategic_point_frames(Markers& out, const DarienMap& map, const MarkerView& view) {
    for (const auto& needed : map.needed) {
        const auto i = static_cast<std::size_t>(needed.index);
        if (i >= map.territories.size())
            continue;
        const auto& t = map.territories[i];
        if (auto point = sprite(MarkerKind::point, needed.index, t, view)) {
            point->side = needed.side;
            out.push_back(*point);
        }
        const auto at = view.project({t.fire_x, t.fire_y});
        MapMarker small{
            MarkerKind::small_point, needed.index, at.x - marker_radius, at.y - marker_radius
        };
        small.side = needed.side;
        out.push_back(small);
    }
}

/// Centres the name, with a column to spare on either side.
void gui_paint_marker_caption(Markers& out, const DarienMap& map, const MarkerView& view) {
    constexpr int32_t lift = 5, padding = 2;
    for (std::size_t i = 0; i < map.territories.size(); ++i) {
        const auto& t = map.territories[i];
        const auto size = view.measure(t.name);
        const int64_t width = int64_t{size.x} + padding;
        const int64_t x = int64_t{t.text_x} - view.x - width / 2;
        const int64_t y = int64_t{t.text_y} - view.y - lift;
        if (x > 0 && x + width < marker_window_width && y > 0 && y + size.y < marker_window_height)
            out.push_back(
                {MarkerKind::caption,
                 static_cast<int32_t>(i),
                 static_cast<int32_t>(x),
                 static_cast<int32_t>(y)}
            );
    }
}

/// Keeps the selection on top of every set of markers.
void gui_paint_marker_highlight(Markers& out, const CrusadesData& data, const MarkerView& view) {
    constexpr uint32_t ticks_per_frame = 10;
    const auto frames = data.markers.attack.frames.size();
    const auto i = static_cast<std::size_t>(view.selected);
    if (i >= data.map.territories.size() || frames == 0)
        return;
    if (auto mark = sprite(MarkerKind::highlight, view.selected, data.map.territories[i], view)) {
        mark->frame = static_cast<uint32_t>((view.tick / ticks_per_frame) % frames);
        out.push_back(*mark);
    }
}

} // namespace

std::vector<MapMarker> map_markers(const CrusadesData& data, const MarkerView& view) {
    Markers out;
    switch (view.mode) {
    case MarkerMode::fires:
        gui_paint_marker_mode(out, data.map, view);
        gui_paint_marker_badge(out, data, view);
        break;
    case MarkerMode::bars:
        gui_paint_marker_case(out, data.map, view);
        break;
    case MarkerMode::points:
        gui_load_strategic_point_frames(out, data.map, view);
        gui_paint_marker_caption(out, data.map, view);
        break;
    }
    gui_paint_marker_highlight(out, data, view);
    return out;
}

} // namespace oa::boneyards::kingdoms_crusades
