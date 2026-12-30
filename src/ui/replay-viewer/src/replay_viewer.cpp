// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The playback bar's layout, hit testing and drawing.

#include "oa/ui/replay_viewer/interface_words.hpp"
#include "oa/ui/replay_viewer/replay_viewer.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/theme.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace oa::ui::replay_viewer {
namespace {

namespace kit = oa::ui::kit;

/// Looks a word up and copies it, so the catalogue may move afterwards.
///
/// @param english the English word
/// @return the text to show
std::string shown(std::string_view english) {
    return std::string(oa::data::languages::interface_text(english));
}

/// Fills the places of a pattern that has already been looked up.
///
/// @param pattern the looked-up pattern
/// @param places each place's name, without braces, and the text that replaces it
/// @return the filled text
std::string fill(
    std::string_view pattern,
    std::initializer_list<std::pair<std::string_view, std::string_view>> places
) {
    std::string out;
    out.reserve(pattern.size());
    for (std::size_t at = 0; at < pattern.size();) {
        if (pattern[at] != '{') {
            out.push_back(pattern[at]);
            ++at;
            continue;
        }
        const std::size_t end = pattern.find('}', at + 1);
        if (end == std::string_view::npos) {
            out.push_back(pattern[at]);
            ++at;
            continue;
        }
        const std::string_view name = pattern.substr(at + 1, end - at - 1);
        bool found = false;
        for (const auto& place : places) {
            if (place.first != name)
                continue;
            out.append(place.second);
            found = true;
            break;
        }
        if (!found)
            out.append(pattern.substr(at, end - at + 1));
        at = end + 1;
    }
    return out;
}

/// Tells whether a rectangle holds any point.
///
/// @param rect the rectangle
/// @return true when it has a width and a height
bool live(const kit::Rect& rect) noexcept {
    return rect.width > 0 && rect.height > 0;
}

/// The column of a tick along a track. A tick past the length sits at the end.
///
/// @param track the track
/// @param tick the game tick
/// @param length the recording's length
/// @return the column
int32_t column_of(const kit::Rect& track, uint32_t tick, uint32_t length) noexcept {
    if (track.width <= 1 || length == 0)
        return track.x;
    const uint32_t clamped = std::min(tick, length);
    const auto span = static_cast<uint64_t>(track.width - 1);
    const auto at = static_cast<uint64_t>(clamped) * span / length;
    return track.x + static_cast<int32_t>(at);
}

/// Adds one control.
///
/// @param[in,out] list the display list
/// @param id the control's number
/// @param rect where it sits
/// @param name its automation name, after "replay-viewer."
/// @param kind what it is
/// @param text its caption
/// @param checked whether it is on
/// @param enabled a press reaches it
/// @param row a menu item’s own focus stop
void add_control(
    kit::DisplayList& list,
    Control id,
    const kit::Rect& rect,
    std::string_view name,
    kit::ControlKind kind,
    std::string text,
    bool checked,
    bool enabled = true,
    kit::ControlId row = kit::no_control
) {
    if (!live(rect))
        return;
    kit::Control control;
    control.id = row == kit::no_control ? static_cast<kit::ControlId>(id) : row;
    control.rect = rect;
    control.name = std::string("replay-viewer.") + std::string(name);
    control.kind = kind;
    control.label = text;
    control.text = std::move(text);
    control.checked = checked;
    control.enabled = enabled;
    control.focusable =
        id != Control::timeline && id != Control::keys_card && id != Control::end_card;
    const bool focusable = control.focusable;
    const kit::ControlId control_id = control.id;
    list.controls.push_back(std::move(control));
    if (focusable && enabled)
        list.tab_order.push_back(control_id);
}

/// Draws a diamond of stacked rows, for a commander's death.
///
/// @param canvas where it is drawn
/// @param box the diamond's bounds
/// @param ink its colour
void fill_diamond(const kit::Canvas& canvas, const kit::Rect& box, kit::Colour ink) {
    if (box.width < 2 || box.height < 2)
        return;
    const int32_t mid_row = box.height / 2;
    const int32_t mid_column = box.width / 2;
    for (int32_t row = 0; row < box.height; ++row) {
        const int32_t from_mid = row < mid_row ? mid_row - row : row - mid_row;
        const int32_t half = mid_column - (mid_column * from_mid) / std::max(mid_row, int32_t{1});
        if (half <= 0)
            continue;
        kit::fill_rect(canvas, {box.x + mid_column - half, box.y + row, half * 2, 1}, ink);
    }
}

/// Draws a small flag, for the end of the recording.
///
/// @param canvas where it is drawn
/// @param at the flag's pole, at the track
/// @param ink its colour
void fill_flag(const kit::Canvas& canvas, kit::Point at, kit::Colour ink) {
    kit::fill_rect(canvas, {at.x, at.y - 12, 1, 12}, ink);
    kit::fill_rect(canvas, {at.x + 1, at.y - 12, 7, 5}, ink);
}

/// Draws a button's face: the whole rectangle, with a small corner radius.
///
/// @param canvas where it is drawn
/// @param rect the button
/// @param lit the button is on
/// @param enabled a press reaches it
void draw_face(const kit::Canvas& canvas, const kit::Rect& rect, bool lit, bool enabled) {
    oa::ui::paint::Rgba fill = canvas.rgba(lit ? kit::hud_colour::lit : kit::hud_colour::panel);
    // Opaque, so the whole face is the fill even where the bar already painted.
    fill.a = 255;
    if (!enabled)
        fill.a = static_cast<uint8_t>(255U * 2U / 5U);
    kit::fill_corner_rect(canvas, rect, 4, fill);
    kit::outline_corner_rect(canvas, rect, 4, kit::hud_colour::edge);
}

/// Draws one button and its words.
///
/// @param canvas where it is drawn
/// @param rect the button
/// @param text its caption, already looked up
/// @param lit the button is on
/// @param enabled a press reaches it
void draw_button(
    const kit::Canvas& canvas,
    const kit::Rect& rect,
    std::string_view text,
    bool lit,
    bool enabled = true
) {
    const kit::Colour ink = !enabled ? kit::hud_colour::quiet
                            : lit    ? kit::hud_colour::ink
                                     : kit::hud_colour::label;
    draw_face(canvas, rect, lit, enabled);
    kit::box_text(canvas, kit::FontRole::small, text, rect, kit::Align::centre, ink);
}

/// Draws one button and its mark, the kit's tool icon in a square of
/// `side` points at the button's middle.
///
/// @param canvas where it is drawn
/// @param rect the button
/// @param icon which mark
/// @param side the mark's square, in points
/// @param lit the button is on
void draw_icon_button(
    const kit::Canvas& canvas, const kit::Rect& rect, kit::ToolIcon icon, int32_t side, bool lit
) {
    const kit::Colour ink = lit ? kit::hud_colour::ink : kit::hud_colour::label;
    draw_face(canvas, rect, lit, true);
    const int32_t square = std::min({side, rect.width, rect.height});
    const kit::Rect mark{
        rect.x + (rect.width - square) / 2, rect.y + (rect.height - square) / 2, square, square
    };
    kit::draw_tool_icon(canvas, mark, icon, ink);
}

/// The English pattern a marker's hover uses.
///
/// @param marker the marker
/// @return the pattern
std::string_view marker_pattern(const Marker& marker) noexcept {
    switch (marker.kind) {
    case MarkerKind::commander_death:
        return words::commander_destroyed;
    case MarkerKind::dropped:
        return words::dropped;
    case MarkerKind::left:
        return words::left;
    case MarkerKind::defeated:
        return words::defeated;
    case MarkerKind::alliance:
        return marker.allied ? words::allied : words::broke;
    case MarkerKind::chat:
        return words::chat_line;
    case MarkerKind::pause:
        return words::paused;
    case MarkerKind::end:
        return words::end_marker;
    }
    return words::end_marker;
}

/// Draws the thin track: watched, ready, the rest, pauses and the heat.
///
/// @param canvas where it is drawn
/// @param layout the layout
/// @param model what the bar shows
void draw_track(const kit::Canvas& canvas, const Layout& layout, const Model& model) {
    const kit::Colour rest{0x14, 0x16, 0x12, 255};
    const kit::Colour ready_ink{182, 224, 90, 210};
    const kit::Colour watched = kit::hud_colour::lit;
    kit::fill_corner_rect(canvas, layout.track, 2, rest);
    const auto span_of = [&](uint32_t begin, uint32_t end) {
        const int32_t left = column_of(layout.track, begin, model.length);
        const int32_t right = column_of(layout.track, end, model.length);
        return kit::Rect{
            left, layout.track.y, std::max(right - left, int32_t{1}), layout.track.height
        };
    };
    for (const ReadySpan& span : model.ready) {
        if (span.end < span.begin)
            continue;
        kit::fill_rect(canvas, span_of(span.begin, span.end), ready_ink);
    }
    if (model.length > 0 && model.tick > 0)
        kit::fill_rect(canvas, span_of(0, model.tick), watched);
    for (const Marker& marker : model.markers) {
        if (marker.kind != MarkerKind::pause)
            continue;
        const uint32_t end = std::max(marker.end_tick, marker.tick);
        const kit::Rect gap = span_of(marker.tick, end);
        for (int32_t column = gap.x; column < gap.x + gap.width; column += 3)
            kit::fill_rect(canvas, {column, gap.y, 1, gap.height}, rest);
    }
    if (!model.heat.empty() && live(layout.heat)) {
        uint32_t peak = 1;
        for (const uint32_t sample : model.heat)
            peak = std::max(peak, sample);
        const int32_t bucket =
            std::max(layout.heat.width / static_cast<int32_t>(model.heat.size()), int32_t{1});
        for (std::size_t index = 0; index < model.heat.size(); ++index) {
            const uint32_t sample = model.heat[index];
            const uint8_t hot = static_cast<uint8_t>(40 + (sample * 180) / peak);
            const kit::Colour ink{hot, static_cast<uint8_t>(48 + hot / 5), 32, 230};
            const int32_t left = layout.heat.x + static_cast<int32_t>(index) * layout.heat.width /
                                                     static_cast<int32_t>(model.heat.size());
            kit::fill_rect(canvas, {left, layout.heat.y, bucket, layout.heat.height}, ink);
        }
    }
}

/// Draws the marks over the track.
///
/// @param canvas where it is drawn
/// @param layout the layout
/// @param model what the bar shows
void draw_markers(const kit::Canvas& canvas, const Layout& layout, const Model& model) {
    for (const Marker& marker : model.markers) {
        const int32_t column = column_of(layout.track, marker.tick, model.length);
        const int32_t mid = layout.track.y + layout.track.height / 2;
        switch (marker.kind) {
        case MarkerKind::commander_death:
            fill_diamond(canvas, {column - 5, mid - 5, 10, 10}, marker.colour);
            break;
        case MarkerKind::dropped:
        case MarkerKind::left:
        case MarkerKind::defeated:
            kit::fill_rect(canvas, {column - 3, mid - 3, 6, 6}, marker.colour);
            break;
        case MarkerKind::alliance:
            kit::fill_rect(
                canvas, {column - 1, layout.track.y - 3, 2, layout.track.height + 6}, marker.colour
            );
            break;
        case MarkerKind::chat:
            kit::fill_rect(
                canvas, {column, layout.track.y, 2, layout.track.height}, kit::hud_colour::quiet
            );
            break;
        case MarkerKind::pause:
            break;
        case MarkerKind::end:
            fill_flag(canvas, {column, layout.track.y}, kit::hud_colour::label);
            break;
        }
    }
    kit::fill_round_rect(canvas, layout.knob, layout.knob.height / 2, kit::hud_colour::label);
    kit::outline_round_rect(canvas, layout.knob, layout.knob.height / 2, kit::hud_colour::ink);
}

/// Draws a card's panel.
///
/// @param canvas where it is drawn
/// @param rect the card
void draw_card(const kit::Canvas& canvas, const kit::Rect& rect) {
    kit::fill_corner_rect(canvas, rect, 6, card_fill);
    kit::outline_corner_rect(canvas, rect, 6, kit::hud_colour::edge);
}

/// Draws the speed menu.
///
/// @param canvas where it is drawn
/// @param layout the layout
/// @param model what the bar shows
void draw_speed_menu(const kit::Canvas& canvas, const Layout& layout, const Model& model) {
    if (!live(layout.speed_menu))
        return;
    draw_card(canvas, layout.speed_menu);
    for (std::size_t index = 0; index < layout.speed_items.size() && index < speed_count; ++index) {
        const bool chosen = model.asked_milli == speed_milli[index];
        draw_button(
            canvas, layout.speed_items[index], shown(speed_word(speed_milli[index])), chosen, true
        );
    }
}

/// The shortcut card's actions, used when the app has not filled the rows.
constexpr std::string_view kKeyActions[] = {
    "Play or pause",
    "Back 10 seconds",
    "Forward 10 seconds",
    "Back a minute",
    "Forward a minute",
    "Previous marker",
    "Next marker",
    "Go to the start",
    "Go to the end",
    "Pin the bar",
    "Shortcut card",
};

/// Draws the shortcut card. Each row's keys are the ones the app resolved.
///
/// @param canvas where it is drawn
/// @param layout the layout
/// @param model what the bar shows
void draw_keys(const kit::Canvas& canvas, const Layout& layout, const Model& model) {
    if (!live(layout.keys_card))
        return;
    draw_card(canvas, layout.keys_card);
    const std::size_t count =
        model.key_chords.empty() ? std::size(kKeyActions) : model.key_chords.size();
    const int32_t row_h =
        std::max((layout.keys_card.height - 16) / static_cast<int32_t>(count), int32_t{12});
    for (std::size_t index = 0; index < count; ++index) {
        const int32_t top = layout.keys_card.y + 8 + static_cast<int32_t>(index) * row_h;
        const kit::Rect name{layout.keys_card.x + 10, top, layout.keys_card.width / 2, row_h};
        const kit::Rect chord{
            name.x + name.width, top, layout.keys_card.width - name.width - 20, row_h
        };
        const std::string action = index < model.key_chords.size()
                                       ? model.key_chords[index].action
                                       : std::string(kKeyActions[index]);
        const std::string keys =
            index < model.key_chords.size() ? model.key_chords[index].chord : std::string{};
        kit::box_text(
            canvas,
            kit::FontRole::small,
            shown(action),
            name,
            kit::Align::left,
            kit::hud_colour::label
        );
        kit::box_text(
            canvas, kit::FontRole::small, keys, chord, kit::Align::right, kit::hud_colour::quiet
        );
    }
}

/// Draws the time under the pointer, and a marker's line when the point names one.
///
/// @param canvas where it is drawn
/// @param layout the layout
/// @param model what the bar shows
void draw_hover(const kit::Canvas& canvas, const Layout& layout, const Model& model) {
    if (!model.pointer_over || !layout.shown)
        return;
    const kit::Point at{model.pointer_x, model.pointer_y};
    std::string line;
    const int found = marker_index(layout, at);
    if (found >= 0 && static_cast<std::size_t>(found) < model.markers.size())
        line = marker_caption(model.markers[static_cast<std::size_t>(found)]);
    else if (model.catch_up_percent < 0 && kit::contains(layout.timeline, at))
        line = time_text(tick_at(layout.timeline, at.x, model.length), model.length);
    if (line.empty())
        return;
    const int32_t tip_width =
        std::min(kit::measure_text(canvas, kit::FontRole::small, line) + 16, layout.bar.width);
    int32_t left = at.x - tip_width / 2;
    if (left < layout.bar.x)
        left = layout.bar.x;
    if (left + tip_width > layout.bar.x + layout.bar.width)
        left = std::max(layout.bar.x + layout.bar.width - tip_width, layout.bar.x);
    // Above the timeline, so it covers neither the playhead nor the marks.
    const kit::Rect tip{left, std::max(layout.timeline.y - 20, int32_t{0}), tip_width, 18};
    kit::fill_corner_rect(canvas, tip, 3, card_fill);
    kit::box_text(
        canvas, kit::FontRole::small, line, tip, kit::Align::centre, kit::hud_colour::label
    );
}

/// Who the end card says won, or that the recording has no result.
///
/// @param model what the bar shows
/// @return the card's title
std::string result_title(const Model& model) {
    if (!model.winner.empty())
        return fill(shown(words::winner), {{"name", model.winner}});
    if (model.no_result)
        return shown(words::no_result);
    return shown(words::undecided);
}

/// Draws the end card.
///
/// @param canvas where it is drawn
/// @param layout the layout
/// @param model what the bar shows
void draw_end(const kit::Canvas& canvas, const Layout& layout, const Model& model) {
    if (!live(layout.end))
        return;
    draw_card(canvas, layout.end);
    const std::string title = result_title(model);
    kit::box_text(
        canvas,
        kit::FontRole::regular,
        title,
        {layout.end.x + 16, layout.end.y + 12, layout.end.width - 32, 24},
        kit::Align::left,
        kit::hud_colour::label
    );
    kit::box_text(
        canvas,
        kit::FontRole::small,
        clock_text(model.length),
        {layout.end.x + 16, layout.end.y + 36, layout.end.width - 32, 16},
        kit::Align::left,
        kit::hud_colour::quiet
    );
    int32_t notes = 0;
    if (model.damaged)
        notes += 18;
    if (!model.can_export)
        notes += 18;
    const int32_t top = layout.end.y + 58;
    draw_figures(
        canvas, {layout.end.x, top, layout.end.width, layout.watch_again.y - 8 - notes - top}, model
    );
    int32_t note_y = layout.watch_again.y;
    if (!model.can_export) {
        note_y -= 18;
        kit::box_text(
            canvas,
            kit::FontRole::small,
            shown(words::export_outside),
            {layout.end.x + 16, note_y, layout.end.width - 32, 16},
            kit::Align::left,
            kit::hud_colour::quiet
        );
    }
    if (model.damaged) {
        note_y -= 18;
        kit::box_text(
            canvas,
            kit::FontRole::small,
            damaged_caption(model.damage_tick),
            {layout.end.x + 16, note_y, layout.end.width - 32, 16},
            kit::Align::left,
            kit::hud_colour::danger_label
        );
    }
    draw_button(canvas, layout.watch_again, shown(words::watch_again), false);
    draw_button(canvas, layout.library, shown(words::back_to_library), false);
    draw_button(canvas, layout.export_button, shown("Export…"), false, model.can_export);
}

/// Places one menu above a button.
///
/// @param[out] menu the menu's rectangle
/// @param[out] items one rectangle per row
/// @param button the button it opens from
/// @param rows how many rows
/// @param width the menu's width
void place_menu(
    kit::Rect& menu,
    std::vector<kit::Rect>& items,
    const kit::Rect& button,
    int32_t rows,
    int32_t width,
    int32_t window_width
) {
    if (rows <= 0)
        return;
    constexpr int32_t kItem = 22;
    const int32_t menu_h = kItem * rows + 4;
    int32_t menu_y = button.y - menu_h - 4;
    if (menu_y < 4)
        menu_y = 4;
    int32_t menu_x = button.x + button.width - width;
    if (menu_x < 4)
        menu_x = 4;
    if (menu_x + width > window_width - 4)
        menu_x = std::max(window_width - 4 - width, int32_t{4});
    menu = {menu_x, menu_y, width, menu_h};
    items.reserve(static_cast<std::size_t>(rows));
    for (int32_t index = 0; index < rows; ++index) {
        items.push_back(
            {menu.x + 4,
             menu.y + 2 + index * kItem,
             std::max(menu.width - 8, int32_t{1}),
             kItem - 2}
        );
    }
}

/// Draws the mark that opens a menu, at the button's right.
///
/// @param canvas where it is drawn
/// @param rect the button
/// @param ink its colour
void draw_menu_mark(const kit::Canvas& canvas, const kit::Rect& rect, kit::Colour ink) {
    const int32_t cx = rect.x + rect.width - 8;
    const int32_t cy = rect.y + rect.height / 2;
    kit::fill_rect(canvas, {cx - 3, cy - 1, 7, 1}, ink);
    kit::fill_rect(canvas, {cx - 2, cy, 5, 1}, ink);
    kit::fill_rect(canvas, {cx - 1, cy + 1, 3, 1}, ink);
    kit::fill_rect(canvas, {cx, cy + 2, 1, 1}, ink);
}

/// Draws a button whose caption leaves room for a menu mark.
///
/// @param canvas where it is drawn
/// @param rect the button
/// @param text its caption
/// @param lit the button is on
void draw_menu_button(
    const kit::Canvas& canvas, const kit::Rect& rect, std::string_view text, bool lit
) {
    const kit::Colour ink = lit ? kit::hud_colour::ink : kit::hud_colour::label;
    draw_face(canvas, rect, lit, true);
    const int32_t room = std::max(rect.width - menu_mark_points, int32_t{1});
    const kit::Rect words{rect.x, rect.y, room, rect.height};
    // The control's name keeps the full caption. What is drawn is shortened
    // when the slot cannot hold it.
    const kit::Measure measure = [&canvas](std::string_view line) {
        return kit::measure_text(canvas, kit::FontRole::small, line);
    };
    const std::string fitted = kit::fit(text, room, measure);
    kit::box_text(canvas, kit::FontRole::small, fitted, words, kit::Align::centre, ink);
    draw_menu_mark(canvas, rect, ink);
}

/// Draws a colour chip, or a ring for every player.
///
/// @param canvas where it is drawn
/// @param box the chip
/// @param ink its colour
/// @param ring a ring, for every player
void draw_swatch(const kit::Canvas& canvas, const kit::Rect& box, kit::Colour ink, bool ring) {
    if (ring) {
        kit::outline_corner_rect(canvas, box, box.width / 2, ink);
        return;
    }
    kit::fill_corner_rect(canvas, box, 2, ink);
}

/// Draws the view menu: each player's colour, name and, once they have
/// gone, when they went. The row on show is marked as the camera menu marks
/// its own.
///
/// @param canvas where it is drawn
/// @param layout the layout
/// @param model what the bar shows
void draw_view_menu(const kit::Canvas& canvas, const Layout& layout, const Model& model) {
    if (!live(layout.view_menu))
        return;
    kit::fill_corner_rect(canvas, layout.view_menu, 4, card_fill);
    kit::outline_corner_rect(canvas, layout.view_menu, 4, kit::hud_colour::edge);
    const kit::Measure measure = [&canvas](std::string_view line) {
        return kit::measure_text(canvas, kit::FontRole::small, line);
    };
    for (std::size_t index = 0; index < layout.view_items.size() && index < model.watch.size();
         ++index) {
        const kit::Rect& item = layout.view_items[index];
        const WatchRow& row = model.watch[index];
        const bool current = static_cast<int>(index) == model.viewed;
        if (current)
            kit::fill_rect(
                canvas, {item.x, item.y + item.height / 2 - 1, 6, 3}, kit::hud_colour::lit
            );
        const kit::Rect swatch{item.x + 10, item.y + (item.height - 12) / 2, 12, 12};
        draw_swatch(canvas, swatch, row.colour, row.slot == -1);
        const int32_t text_x = swatch.x + swatch.width + 6;
        int32_t room = std::max(item.x + item.width - text_x - 4, int32_t{1});
        if (!row.departed.empty()) {
            const int32_t gone_w = std::min(measure(row.departed), room / 2);
            kit::box_text(
                canvas,
                kit::FontRole::small,
                kit::fit(row.departed, gone_w, measure),
                {item.x + item.width - 4 - gone_w, item.y, gone_w, item.height},
                kit::Align::right,
                kit::hud_colour::quiet
            );
            room = std::max(room - gone_w - 8, int32_t{1});
        }
        kit::box_text(
            canvas,
            kit::FontRole::small,
            kit::fit(row.name, room, measure),
            {text_x, item.y, room, item.height},
            kit::Align::left,
            current ? kit::hud_colour::lit : kit::hud_colour::label
        );
    }
}

/// Draws the view menu or the camera menu.
///
/// @param canvas where it is drawn
/// @param menu the menu
/// @param items its rows
/// @param captions one caption per row
void draw_choice_menu(
    const kit::Canvas& canvas,
    const kit::Rect& menu,
    const std::vector<kit::Rect>& items,
    const std::vector<std::string>& captions,
    int selected
) {
    if (!live(menu))
        return;
    kit::fill_corner_rect(canvas, menu, 4, card_fill);
    kit::outline_corner_rect(canvas, menu, 4, kit::hud_colour::edge);
    for (std::size_t index = 0; index < items.size() && index < captions.size(); ++index) {
        const bool current = static_cast<int>(index) == selected;
        if (current)
            kit::fill_rect(
                canvas,
                {items[index].x, items[index].y + items[index].height / 2 - 1, 6, 3},
                kit::hud_colour::lit
            );
        const kit::Rect words = current
                                    ? kit::Rect{
                                          items[index].x + 10,
                                          items[index].y,
                                          std::max(items[index].width - 10, int32_t{1}),
                                          items[index].height}
                                    : items[index];
        kit::box_text(
            canvas,
            kit::FontRole::small,
            captions[index],
            words,
            kit::Align::left,
            current ? kit::hud_colour::lit : kit::hud_colour::label
        );
    }
}

} // namespace

void BarVisibility::advance(
    uint32_t dt_ms, int32_t pointer_y, int32_t window_height, int32_t bar_top
) {
    if (pinned_) {
        shown_ = true;
        idle_ms_ = 0;
        return;
    }
    const int32_t band = bar_top - edge_band_points;
    const bool over = pointer_y >= band && pointer_y >= 0 && pointer_y < window_height;
    if (over) {
        shown_ = true;
        idle_ms_ = 0;
        return;
    }
    if (!shown_)
        return;
    const uint64_t waited = static_cast<uint64_t>(idle_ms_) + dt_ms;
    idle_ms_ = waited > hide_after_ms ? hide_after_ms : static_cast<uint32_t>(waited);
    if (idle_ms_ >= hide_after_ms)
        shown_ = false;
}

void BarVisibility::show() {
    shown_ = true;
    idle_ms_ = 0;
}

void BarVisibility::toggle_pin() {
    pinned_ = !pinned_;
    if (pinned_) {
        shown_ = true;
        idle_ms_ = 0;
    }
}

std::string clock_text(uint32_t tick) {
    const uint32_t seconds_total = tick / ticks_per_second;
    const uint32_t minutes = seconds_total / 60;
    const uint32_t seconds = seconds_total % 60;
    std::string text = std::to_string(minutes);
    text.push_back(':');
    if (seconds < 10)
        text.push_back('0');
    text += std::to_string(seconds);
    return text;
}

std::string time_text(uint32_t tick, uint32_t length) {
    return clock_text(tick) + " / " + clock_text(length);
}

std::string speed_word(uint32_t milli) {
    if (milli == 500)
        return std::string(words::half_speed);
    if (milli < 2000) {
        const uint32_t tenths = (milli + 50) / 100;
        const uint32_t whole = tenths / 10;
        const uint32_t fraction = tenths % 10;
        if (fraction == 0)
            return std::to_string(whole) + "×";
        return std::to_string(whole) + "." + std::to_string(fraction) + "×";
    }
    const uint32_t whole = (milli + 500) / 1000;
    return std::to_string(whole) + "×";
}

std::string
speed_caption(uint32_t asked_milli, uint32_t reached_milli, bool reached_lower, bool skipping) {
    if (skipping)
        return shown("Skip");
    const std::string asked = shown(speed_word(asked_milli));
    const std::string reached = shown(speed_word(reached_milli));
    if (!reached_lower || asked == reached)
        return asked;
    return fill(shown(words::speed_behind), {{"asked", asked}, {"reached", reached}});
}

std::string fitted_speed_caption(const Model& model, SpeedForm form) {
    // The catch-up's own line says it is catching up, so a button without
    // room for the full caption keeps the asked speed during a catch-up.
    if (form == SpeedForm::full)
        return speed_caption(
            model.asked_milli, model.reached_milli, model.reached_lower, model.skipping
        );
    const std::string asked = shown(speed_word(model.asked_milli));
    const std::string reached = shown(speed_word(model.reached_milli));
    if (form == SpeedForm::asked || model.skipping || !model.reached_lower || asked == reached)
        return asked;
    return asked + " · " + reached;
}

int player_colour(int live, int remembered, int recorded, int number) noexcept {
    if (live >= 0)
        return live;
    if (remembered >= 0)
        return remembered;
    if (recorded >= 0)
        return recorded;
    if (number < 0)
        return -1;
    const int wrapped = number % 10;
    return wrapped < 0 ? wrapped + 10 : wrapped;
}

kit::Colour player_ink(int colour) noexcept {
    // The ten player colours, in colour-number order. The library draws the
    // same swatches for a recording's dots.
    static constexpr kit::Colour swatches[] = {
        {0x1f, 0x4f, 0xd6},
        {0xd6, 0x2c, 0x1f},
        {0xe8, 0xe8, 0xe8},
        {0x23, 0xa0, 0x3a},
        {0x1b, 0x2d, 0x8c},
        {0x8e, 0x3f, 0xb8},
        {0xe8, 0xd2, 0x1f},
        {0x2b, 0x2b, 0x2b},
        {0x9f, 0xd4, 0xe8},
        {0xb0, 0x7a, 0x3a},
    };
    if (colour < 0)
        return kit::hud_colour::label;
    const int wrapped = colour % static_cast<int>(std::size(swatches));
    const int index = wrapped < 0 ? wrapped + static_cast<int>(std::size(swatches)) : wrapped;
    return swatches[index];
}

/// A chat line without the `<name>` the recording puts in front of it.
///
/// The hover already names the player, so the prefix would say the name twice.
///
/// @param marker the chat marker
/// @return the line a player typed
std::string chat_body(const Marker& marker) {
    const std::string_view line = marker.line;
    if (!marker.name.empty()) {
        const std::string wrapped = "<" + marker.name + "> ";
        if (line.starts_with(wrapped))
            return std::string(line.substr(wrapped.size()));
    }
    if (line.starts_with('<')) {
        const std::size_t end = line.find("> ");
        if (end != std::string_view::npos)
            return std::string(line.substr(end + 2));
    }
    return marker.line;
}

std::string marker_caption(const Marker& marker) {
    const std::string time = clock_text(marker.tick);
    const std::string line = marker.kind == MarkerKind::chat ? chat_body(marker) : marker.line;
    return fill(
        shown(marker_pattern(marker)), {{"time", time}, {"name", marker.name}, {"line", line}}
    );
}

/// The empty-timeline line while markers are still being found.
///
/// @param percent how far the pass has come
/// @return the line
std::string finding_caption(int32_t percent) {
    const int32_t clamped = std::clamp(percent, int32_t{0}, int32_t{99});
    return fill(shown(words::finding), {{"percent", std::to_string(clamped)}});
}

std::string catching_up_caption(int32_t percent) {
    const int32_t clamped = std::clamp(percent, int32_t{0}, int32_t{100});
    return fill(shown(words::catching_up), {{"percent", std::to_string(clamped)}});
}

std::string damaged_caption(uint32_t tick) {
    return fill(shown(words::damaged), {{"time", clock_text(tick)}});
}

Layout lay_out(int32_t width, int32_t height, const Model& model, bool shown) {
    Layout layout;
    layout.shown = shown;
    if (model.live_figures && !model.end_card) {
        constexpr int32_t table_width = 254;
        layout.figures = {
            width - table_width - 8,
            8,
            table_width,
            figures_row * (1 + static_cast<int32_t>(model.players.size()))
        };
    }
    layout.export_enabled = model.can_export;
    const bool compact = height < 700;
    const int32_t icon = compact ? 26 : 30;
    // The icon buttons' marks: the "10" in Back and Forward stays open at 18.
    layout.glyph = compact ? 18 : 20;
    const int32_t play_w = compact ? 30 : 36;
    const int32_t play_h = compact ? 28 : 34;
    int32_t view_w = compact ? 96 : 128;
    int32_t camera_w = compact ? 64 : 80;
    const int32_t pad = 8;
    const int32_t gap = 4;
    const int32_t top_pad = 6;
    const int32_t mid_gap = 4;
    const int32_t bottom_pad = 6;
    const int32_t timeline_h = compact ? 22 : 26;
    const int32_t control_h = std::max(play_h, icon);
    const int32_t bar_h = top_pad + timeline_h + mid_gap + control_h + bottom_pad;
    int32_t time_w = compact ? 108 : 132;
    int32_t speed_w = compact ? 72 : 96;
    // What the text needs, measured by the app, with a little room inside the
    // button. Unmeasured widths are 0 and leave the defaults alone.
    const TextWidths& need = model.widths;
    const auto padded = [](int32_t text, int32_t room) { return text > 0 ? text + room : 0; };
    const int32_t time_need = padded(need.time, 4);
    const int32_t skip_need = padded(need.skip, 2);
    const int32_t full_need = std::max(padded(need.speed_full, 2), skip_need);
    const int32_t brief_need = padded(need.speed_brief, 2);
    const int32_t asked_need = padded(need.speed_asked, 2);
    const int32_t view_need = need.view > 0 ? need.view + 4 : 0;
    const int32_t camera_need = need.camera > 0 ? need.camera + 4 : 0;
    // The view and camera stay at their asked width until the time has kept
    // its text and the speed button has taken its form. Growing them first
    // pushes Keys and Leave off a 640-wide window. The time grows to its
    // text before anything else gives way.
    if (time_need > time_w)
        time_w = time_need;
    if (full_need > speed_w)
        speed_w = full_need;
    const int32_t safe_width = std::max(width, int32_t{1});
    const int32_t safe_height = std::max(height, int32_t{1});
    // Six icons, play, the view slot and the camera slot, and the gaps between
    // them. Time and speed give up width before those slots do: the time down
    // to what its text needs, then the speed button to its full caption, its
    // brief caption and the asked speed alone. Only past all of those do both
    // shrink to their least.
    const int32_t icons = model.offer_photo ? 6 : 5;
    const int32_t gaps = icons + 3 + (model.offer_camera ? 1 : 0);
    const int32_t fixed =
        pad * 2 + icon * icons + play_w + view_w + (model.offer_camera ? camera_w : 0) + gap * gaps;
    int32_t spare = safe_width - fixed - time_w - speed_w;
    const auto give = [&spare](int32_t& from, int32_t floor) {
        if (spare >= 0)
            return;
        const int32_t given = std::min(-spare, std::max(from - floor, int32_t{0}));
        from -= given;
        spare += given;
    };
    give(time_w, std::max(int32_t{48}, time_need));
    give(speed_w, std::max(int32_t{36}, full_need));
    if (spare < 0 && full_need > 0) {
        layout.speed_form = SpeedForm::brief;
        give(speed_w, std::max(int32_t{36}, brief_need));
    }
    if (spare < 0 && brief_need > 0) {
        layout.speed_form = SpeedForm::asked;
        give(speed_w, std::max(int32_t{36}, asked_need));
    }
    give(time_w, std::max(int32_t{48}, time_need));
    give(speed_w, 36);
    // A long clock on a narrow battlefield can still hang past the bar after
    // the speed button has taken its asked form. The padding inside those two
    // buttons gives way before a control leaves the bar. The words themselves
    // stay whole.
    if (spare < 0 &&
        (need.speed_asked > 0 || need.speed_brief > 0 || need.speed_full > 0 || need.skip > 0)) {
        int32_t caption = need.speed_asked;
        if (layout.speed_form == SpeedForm::brief)
            caption = need.speed_brief;
        else if (layout.speed_form == SpeedForm::full)
            caption = std::max(need.speed_full, need.skip);
        if (caption > 0)
            give(speed_w, caption);
    }
    if (spare < 0 && need.time > 0)
        give(time_w, need.time);
    // Ten gaps. Pull them in only by what still sticks out past the bar.
    int32_t row_gap = gap;
    if (spare < -pad) {
        const int32_t stick = -spare - pad;
        const int32_t per = std::min(gap, (stick + gaps - 1) / gaps);
        row_gap = gap - per;
        spare += per * gaps;
    }
    // The view and the camera never shrink below the slot they were given.
    // They grow only into width the row still has, and never past the caption.
    int32_t room = std::max(spare, int32_t{0});
    if (view_need > view_w && room > 0) {
        const int32_t taken = std::min(room, view_need - view_w);
        view_w += taken;
        room -= taken;
    }
    if (model.offer_camera && camera_need > camera_w && room > 0) {
        const int32_t taken = std::min(room, camera_need - camera_w);
        camera_w += taken;
        room -= taken;
    }
    const int32_t grow = room;
    layout.bar = {0, safe_height - bar_h, safe_width, bar_h};
    const int32_t timeline_y = layout.bar.y + top_pad;
    layout.timeline = {pad, timeline_y, std::max(safe_width - pad * 2, int32_t{1}), timeline_h};
    const int32_t track_h = 6;
    const int32_t heat_h = 4;
    layout.track = {layout.timeline.x, timeline_y + 2, layout.timeline.width, track_h};
    layout.heat = {layout.timeline.x, layout.track.y + track_h + 2, layout.timeline.width, heat_h};
    const int32_t row_y = timeline_y + timeline_h + mid_gap;
    const int32_t icon_y = row_y + (control_h - icon) / 2;
    const int32_t play_y = row_y + (control_h - play_h) / 2;
    int32_t x = pad;
    layout.back = {x, icon_y, icon, icon};
    x += icon + row_gap;
    layout.play = {x, play_y, play_w, play_h};
    x += play_w + row_gap;
    layout.forward = {x, icon_y, icon, icon};
    x += icon + row_gap;
    layout.time = {x, row_y, time_w, control_h};
    x += time_w + row_gap;
    layout.speed = {x, row_y, speed_w, control_h};
    x += speed_w + row_gap + grow;
    layout.view = {x, row_y, view_w, control_h};
    x += view_w + row_gap;
    if (model.offer_camera) {
        layout.camera = {x, row_y, camera_w, control_h};
        x += camera_w + row_gap;
    }
    if (model.offer_photo) {
        layout.photo = {x, icon_y, icon, icon};
        x += icon + row_gap;
    }
    layout.chat = {x, icon_y, icon, icon};
    x += icon + row_gap;
    layout.keys = {x, icon_y, icon, icon};
    x += icon + row_gap;
    layout.leave = {x, icon_y, icon, icon};
    const int32_t button = control_h;
    const int32_t knob_w = 12;
    const int32_t knob_h = track_h + 4;
    const int32_t knob_x = column_of(layout.track, model.tick, model.length) - knob_w / 2;
    layout.knob = {
        std::clamp(
            knob_x,
            layout.track.x,
            std::max(layout.track.x + layout.track.width - knob_w, layout.track.x)
        ),
        layout.track.y - 2,
        knob_w,
        knob_h,
    };
    layout.marker_hits.reserve(model.markers.size());
    for (const Marker& marker : model.markers) {
        const int32_t column = column_of(layout.track, marker.tick, model.length);
        const int32_t hit_w = marker_reach_points * 2;
        layout.marker_hits.push_back(
            {column - marker_reach_points, layout.track.y - 4, hit_w, layout.track.height + 8}
        );
    }
    if (shown && model.speed_open) {
        const int32_t item_h = 26;
        const int32_t menu_h = item_h * static_cast<int32_t>(speed_count);
        const int32_t menu_w = std::max(layout.speed.width, int32_t{88});
        int32_t menu_y = layout.speed.y - menu_h - 4;
        if (menu_y < 4)
            menu_y = 4;
        layout.speed_menu = {layout.speed.x + layout.speed.width - menu_w, menu_y, menu_w, menu_h};
        layout.speed_items.reserve(speed_count);
        for (std::size_t index = 0; index < speed_count; ++index) {
            layout.speed_items.push_back(
                {layout.speed_menu.x + 4,
                 layout.speed_menu.y + 2 + static_cast<int32_t>(index) * item_h,
                 layout.speed_menu.width - 8,
                 item_h - 2}
            );
        }
    }
    if (shown && model.keys_open) {
        const int32_t card_w = std::min(int32_t{360}, std::max(safe_width - 16, int32_t{120}));
        const int32_t card_h = std::min(int32_t{240}, std::max(layout.bar.y - 16, int32_t{80}));
        int32_t card_x = layout.keys.x + layout.keys.width - card_w;
        if (card_x < 8)
            card_x = 8;
        if (card_x + card_w > safe_width - 8)
            card_x = std::max(safe_width - 8 - card_w, int32_t{8});
        layout.keys_card = {
            card_x, std::max(layout.bar.y - card_h - 8, int32_t{8}), card_w, card_h
        };
    }
    if (model.end_card) {
        constexpr int32_t kMargin = 8;
        const int32_t card_w = std::min(int32_t{520}, std::max(safe_width - 32, int32_t{200}));
        const int32_t card_room = std::max(layout.bar.y - kMargin * 2, int32_t{80});
        int32_t card_h = std::min(int32_t{340}, card_room);
        int32_t card_y = layout.bar.y - card_h - kMargin;
        if (card_y < kMargin) {
            card_y = kMargin;
            card_h = std::max(layout.bar.y - kMargin - card_y, int32_t{80});
        }
        layout.end = {(safe_width - card_w) / 2, card_y, card_w, card_h};
        const int32_t button_w = std::max((card_w - 16 * 2 - 8 * 2) / 3, int32_t{40});
        const int32_t button_y = layout.end.y + layout.end.height - 16 - button;
        layout.watch_again = {layout.end.x + 16, button_y, button_w, button};
        layout.library = {layout.watch_again.x + button_w + 8, button_y, button_w, button};
        layout.export_button = {layout.library.x + button_w + 8, button_y, button_w, button};
    }
    if (shown && model.view_open) {
        // Room for a swatch, a name and when the player went.
        constexpr int32_t kViewMenuWidth = 240;
        place_menu(
            layout.view_menu,
            layout.view_items,
            layout.view,
            static_cast<int32_t>(model.watch.size()),
            std::min(
                std::max(layout.view.width, kViewMenuWidth), std::max(safe_width - 8, int32_t{1})
            ),
            safe_width
        );
    }
    if (shown && model.camera_open) {
        layout.camera_modes.push_back(CameraMode::free);
        if (model.offer_follow_camera)
            layout.camera_modes.push_back(CameraMode::follow_theirs);
        if (model.offer_director)
            layout.camera_modes.push_back(CameraMode::director);
        place_menu(
            layout.camera_menu,
            layout.camera_items,
            layout.camera,
            static_cast<int32_t>(layout.camera_modes.size()),
            std::max(layout.camera.width, int32_t{168}),
            safe_width
        );
    }
    return layout;
}

Control hit_control(const Layout& layout, kit::Point at) {
    const auto in = [&](Control id, const kit::Rect& rect) {
        return live(rect) && kit::contains(rect, at) ? id : Control::none;
    };
    // The speed menu and the shortcut card are drawn over the end card, so
    // they take a press first.
    for (std::size_t index = 0; index < layout.speed_items.size() && index < speed_count; ++index) {
        if (kit::contains(layout.speed_items[index], at))
            return static_cast<Control>(
                static_cast<int32_t>(Control::speed_500) + static_cast<int32_t>(index)
            );
    }
    if (const Control hit = in(Control::keys_card, layout.keys_card); hit != Control::none)
        return hit;
    if (const Control hit = in(Control::watch_again, layout.watch_again); hit != Control::none)
        return hit;
    if (const Control hit = in(Control::library, layout.library); hit != Control::none)
        return hit;
    if (live(layout.export_button) && kit::contains(layout.export_button, at))
        return layout.export_enabled ? Control::export_replay : Control::none;
    if (const Control hit = in(Control::end_card, layout.end); hit != Control::none)
        return hit;
    if (!layout.shown)
        return Control::none;
    if (const Control hit = in(Control::back, layout.back); hit != Control::none)
        return hit;
    if (const Control hit = in(Control::play, layout.play); hit != Control::none)
        return hit;
    if (const Control hit = in(Control::forward, layout.forward); hit != Control::none)
        return hit;
    if (const Control hit = in(Control::timeline, layout.timeline); hit != Control::none)
        return hit;
    if (const Control hit = in(Control::speed, layout.speed); hit != Control::none)
        return hit;
    if (const Control hit = in(Control::view, layout.view); hit != Control::none)
        return hit;
    if (const Control hit = in(Control::camera, layout.camera); hit != Control::none)
        return hit;
    if (const Control hit = in(Control::photo, layout.photo); hit != Control::none)
        return hit;
    if (const Control hit = in(Control::chat, layout.chat); hit != Control::none)
        return hit;
    if (const Control hit = in(Control::keys, layout.keys); hit != Control::none)
        return hit;
    if (const Control hit = in(Control::leave, layout.leave); hit != Control::none)
        return hit;
    return Control::none;
}

int marker_index(const Layout& layout, kit::Point at) {
    int found = -1;
    int64_t best = 0;
    for (std::size_t index = 0; index < layout.marker_hits.size(); ++index) {
        const kit::Rect& rect = layout.marker_hits[index];
        if (!kit::contains(rect, at))
            continue;
        const int64_t dx = static_cast<int64_t>(at.x) - (rect.x + rect.width / 2);
        const int64_t dy = static_cast<int64_t>(at.y) - (rect.y + rect.height / 2);
        const int64_t distance = dx * dx + dy * dy;
        if (found < 0 || distance < best) {
            found = static_cast<int>(index);
            best = distance;
        }
    }
    return found;
}

uint32_t tick_at(const kit::Rect& timeline, int32_t x, uint32_t length) {
    if (timeline.width <= 1 || length == 0)
        return 0;
    int32_t local = x - timeline.x;
    if (local < 0)
        local = 0;
    if (local >= timeline.width)
        local = timeline.width - 1;
    return static_cast<uint32_t>(
        (static_cast<uint64_t>(local) * length) / static_cast<uint64_t>(timeline.width - 1)
    );
}

uint32_t milli_of(Control control) noexcept {
    const auto index = static_cast<int32_t>(control) - static_cast<int32_t>(Control::speed_500);
    if (index < 0 || static_cast<std::size_t>(index) >= speed_count)
        return 0;
    return speed_milli[index];
}

void fill_controls(const Layout& layout, const Model& model, kit::DisplayList& list) {
    list.controls.clear();
    list.tab_order.clear();
    list.items.clear();
    if (model.end_card) {
        add_control(
            list,
            Control::watch_again,
            layout.watch_again,
            "watch-again",
            kit::ControlKind::button,
            shown(words::watch_again),
            false
        );
        add_control(
            list,
            Control::library,
            layout.library,
            "library",
            kit::ControlKind::button,
            shown(words::back_to_library),
            false
        );
        add_control(
            list,
            Control::export_replay,
            layout.export_button,
            "export",
            kit::ControlKind::button,
            shown("Export…"),
            false,
            layout.export_enabled
        );
        std::string card = result_title(model);
        card.push_back('\n');
        card += clock_text(model.length);
        add_control(
            list,
            Control::end_card,
            layout.end,
            "end-card",
            kit::ControlKind::area,
            std::move(card),
            false
        );
    }
    if (layout.shown && model.speed_open) {
        const std::string_view names[] = {
            "speed-500", "speed-1000", "speed-2000", "speed-4000", "speed-8000", "speed-16000"
        };
        for (std::size_t index = 0; index < layout.speed_items.size() && index < speed_count;
             ++index) {
            add_control(
                list,
                static_cast<Control>(
                    static_cast<int32_t>(Control::speed_500) + static_cast<int32_t>(index)
                ),
                layout.speed_items[index],
                names[index],
                kit::ControlKind::button,
                speed_word(speed_milli[index]),
                model.asked_milli == speed_milli[index]
            );
        }
    }
    if (layout.shown && model.keys_open) {
        std::string chords;
        for (const KeyChord& row : model.key_chords) {
            if (row.chord.empty())
                continue;
            if (!chords.empty())
                chords.push_back('\n');
            chords += row.chord;
        }
        add_control(
            list,
            Control::keys_card,
            layout.keys_card,
            "keys-card",
            kit::ControlKind::area,
            std::move(chords),
            false
        );
    }
    // Menu rows need their own focus stops, separate from their buttons.
    constexpr auto first_row = static_cast<kit::ControlId>(Control::photo) + 1;
    if (layout.shown && model.view_open) {
        for (std::size_t index = 0; index < layout.view_items.size() && index < model.watch.size();
             ++index) {
            const WatchRow& row = model.watch[index];
            std::string caption = row.name;
            if (!row.departed.empty()) {
                caption.push_back(' ');
                caption += row.departed;
            }
            add_control(
                list,
                Control::view,
                layout.view_items[index],
                "view-item." + std::to_string(index),
                kit::ControlKind::button,
                std::move(caption),
                static_cast<int>(index) == model.viewed,
                true,
                first_row + static_cast<kit::ControlId>(index)
            );
        }
    }
    if (layout.shown && model.camera_open) {
        for (std::size_t index = 0;
             index < layout.camera_items.size() && index < layout.camera_modes.size();
             ++index) {
            add_control(
                list,
                Control::camera,
                layout.camera_items[index],
                "camera-item." + std::to_string(index),
                kit::ControlKind::button,
                camera_button_caption(layout.camera_modes[index]),
                layout.camera_modes[index] == model.camera,
                true,
                first_row + static_cast<kit::ControlId>(model.watch.size() + index)
            );
        }
    }
    if (live(layout.figures)) {
        auto row = layout.figures;
        row.height = figures_row;
        int32_t seat = 0;
        for (const auto& player : model.players) {
            ++seat;
            row.y += row.height;
            auto& item = list.controls.emplace_back();
            item.id = first_row + static_cast<int32_t>(layout.camera_items.size()) +
                      static_cast<int32_t>(model.watch.size()) + seat;
            item.name = "replay-viewer.player." + std::to_string(seat);
            item.rect = row;
            item.kind = kit::ControlKind::area;
            item.focusable = false;
            item.label = player.name;
            item.text = player.name + " " + std::to_string(player.kills) + " / " +
                        std::to_string(player.losses);
            if (player.colour_index >= 0)
                item.description = "colour " + std::to_string(player.colour_index);
        }
    }
    if (layout.shown && live(layout.bar)) {
        auto& bar = list.controls.emplace_back();
        bar.name = "replay-viewer.bar";
        bar.rect = layout.bar;
        bar.kind = kit::ControlKind::area;
        bar.focusable = false;
    }
    if (!layout.shown)
        return;
    add_control(
        list,
        Control::back,
        layout.back,
        "back",
        kit::ControlKind::button,
        shown("Back 10 seconds"),
        false
    );
    add_control(
        list,
        Control::play,
        layout.play,
        "play",
        kit::ControlKind::button,
        model.paused ? shown("Play") : shown("Pause"),
        !model.paused
    );
    add_control(
        list,
        Control::forward,
        layout.forward,
        "forward",
        kit::ControlKind::button,
        shown("Forward 10 seconds"),
        false
    );
    add_control(
        list,
        Control::timeline,
        layout.timeline,
        "timeline",
        kit::ControlKind::slider,
        time_text(model.tick, model.length),
        false
    );
    add_control(
        list,
        Control::speed,
        layout.speed,
        "speed",
        kit::ControlKind::button,
        speed_caption(model.asked_milli, model.reached_milli, model.reached_lower, model.skipping),
        model.speed_open
    );
    add_control(
        list,
        Control::view,
        layout.view,
        "view",
        kit::ControlKind::button,
        view_button_caption(model),
        model.view_open
    );
    add_control(
        list,
        Control::camera,
        layout.camera,
        "camera",
        kit::ControlKind::button,
        camera_button_caption(model.camera),
        model.camera_open
    );
    add_control(
        list,
        Control::photo,
        layout.photo,
        "photo",
        kit::ControlKind::button,
        shown(words::photo),
        false
    );
    add_control(
        list,
        Control::chat,
        layout.chat,
        "chat",
        kit::ControlKind::toggle,
        shown(words::chat),
        model.chat_shown
    );
    add_control(
        list,
        Control::keys,
        layout.keys,
        "keys",
        kit::ControlKind::button,
        shown(words::keys),
        model.keys_open
    );
    add_control(
        list,
        Control::leave,
        layout.leave,
        "leave",
        kit::ControlKind::button,
        shown(words::leave),
        false
    );
}

void draw_figures(const kit::Canvas& canvas, kit::Rect area, const Model& model) {
    int32_t row = area.y;
    const int32_t row_h = figures_row;
    kit::box_text(
        canvas,
        kit::FontRole::small,
        shown(words::kills),
        {area.x + area.width - 120, row, 50, row_h},
        kit::Align::right,
        kit::hud_colour::quiet
    );
    kit::box_text(
        canvas,
        kit::FontRole::small,
        shown(words::losses),
        {area.x + area.width - 64, row, 48, row_h},
        kit::Align::right,
        kit::hud_colour::quiet
    );
    row += row_h;
    for (const PlayerRow& player : model.players) {
        if (player.watcher)
            continue;
        if (row + row_h > area.y + area.height)
            break;
        kit::fill_rect(canvas, {area.x + 16, row + 4, 8, 8}, player.colour);
        kit::box_text(
            canvas,
            kit::FontRole::small,
            player.name,
            {area.x + 30, row, area.width - 160, row_h},
            kit::Align::left,
            kit::hud_colour::label
        );
        kit::box_text(
            canvas,
            kit::FontRole::small,
            std::to_string(player.kills),
            {area.x + area.width - 120, row, 50, row_h},
            kit::Align::right,
            kit::hud_colour::label
        );
        kit::box_text(
            canvas,
            kit::FontRole::small,
            std::to_string(player.losses),
            {area.x + area.width - 64, row, 48, row_h},
            kit::Align::right,
            kit::hud_colour::label
        );
        row += row_h;
    }
}

void draw(const kit::Canvas& canvas, const Layout& layout, const Model& model) {
    if (live(layout.figures)) {
        kit::fill_rect(canvas, layout.figures, card_fill);
        draw_figures(canvas, layout.figures, model);
    }
    if (layout.shown) {
        kit::fill_rect(canvas, layout.bar, kit::hud_colour::panel);
        kit::fill_rect(
            canvas, {layout.bar.x, layout.bar.y, layout.bar.width, 1}, kit::hud_colour::edge
        );
        draw_icon_button(canvas, layout.back, kit::ToolIcon::back_ten, layout.glyph, false);
        draw_icon_button(
            canvas,
            layout.play,
            model.paused ? kit::ToolIcon::play : kit::ToolIcon::pause,
            layout.glyph,
            !model.paused
        );
        draw_icon_button(canvas, layout.forward, kit::ToolIcon::forward_ten, layout.glyph, false);
        kit::box_text(
            canvas,
            kit::FontRole::small,
            time_text(model.tick, model.length),
            layout.time,
            kit::Align::centre,
            kit::hud_colour::label
        );
        draw_track(canvas, layout, model);
        draw_markers(canvas, layout, model);
        draw_button(
            canvas, layout.speed, fitted_speed_caption(model, layout.speed_form), model.speed_open
        );
        draw_menu_button(canvas, layout.view, view_button_caption(model), model.view_open);
        if (model.offer_camera)
            draw_menu_button(
                canvas, layout.camera, camera_button_caption(model.camera), model.camera_open
            );
        if (model.offer_photo)
            draw_icon_button(canvas, layout.photo, kit::ToolIcon::camera, layout.glyph, false);
        draw_icon_button(
            canvas,
            layout.chat,
            model.chat_shown ? kit::ToolIcon::chat : kit::ToolIcon::chat_hidden,
            layout.glyph,
            model.chat_shown
        );
        draw_icon_button(
            canvas, layout.keys, kit::ToolIcon::keyboard, layout.glyph, model.keys_open
        );
        draw_icon_button(canvas, layout.leave, kit::ToolIcon::leave, layout.glyph, false);
        if (model.finding) {
            const std::string line = finding_caption(model.finding_percent);
            const kit::Rect tip{
                layout.timeline.x,
                layout.timeline.y,
                std::min(layout.timeline.width, int32_t{360}),
                layout.timeline.height
            };
            kit::fill_corner_rect(canvas, tip, 3, card_fill);
            kit::box_text(
                canvas, kit::FontRole::small, line, tip, kit::Align::centre, kit::hud_colour::label
            );
        }
        if (model.catch_up_percent >= 0) {
            const std::string line = catching_up_caption(model.catch_up_percent);
            const kit::Rect tip{
                layout.timeline.x,
                std::max(layout.timeline.y - 20, int32_t{0}),
                std::min(layout.timeline.width, int32_t{220}),
                18
            };
            kit::fill_corner_rect(canvas, tip, 3, card_fill);
            kit::box_text(
                canvas, kit::FontRole::small, line, tip, kit::Align::centre, kit::hud_colour::label
            );
        }
    }
    // The end card sits where the speed menu and the shortcut card open, so
    // those, and the hover, are drawn over it.
    draw_end(canvas, layout, model);
    if (layout.shown) {
        draw_hover(canvas, layout, model);
        draw_speed_menu(canvas, layout, model);
        draw_keys(canvas, layout, model);
        if (model.view_open)
            draw_view_menu(canvas, layout, model);
        if (model.camera_open) {
            std::vector<std::string> captions;
            captions.reserve(layout.camera_modes.size());
            int camera_selected = -1;
            for (std::size_t index = 0; index < layout.camera_modes.size(); ++index) {
                captions.push_back(camera_button_caption(layout.camera_modes[index]));
                if (layout.camera_modes[index] == model.camera)
                    camera_selected = static_cast<int>(index);
            }
            draw_choice_menu(
                canvas, layout.camera_menu, layout.camera_items, captions, camera_selected
            );
        }
    }
}

namespace {

/// The first rectangle that holds a point.
///
/// @param rects the rectangles
/// @param at the point
/// @return the rectangle's place, or -1
int index_in(const std::vector<kit::Rect>& rects, kit::Point at) {
    for (std::size_t index = 0; index < rects.size(); ++index)
        if (kit::contains(rects[index], at))
            return static_cast<int>(index);
    return -1;
}

} // namespace

std::string view_button_caption(const Model& model) {
    if (model.viewed >= 0 && static_cast<std::size_t>(model.viewed) < model.watch.size())
        return model.watch[static_cast<std::size_t>(model.viewed)].name;
    return shown(words::all_players);
}

std::string camera_button_caption(CameraMode mode) {
    switch (mode) {
    case CameraMode::follow_theirs:
        return shown(words::follow_their_camera);
    case CameraMode::follow_unit:
        return shown(words::follow_a_unit);
    case CameraMode::director:
        return shown(words::director);
    case CameraMode::free:
        break;
    }
    return shown(words::free_camera);
}

std::string departed_caption(bool defeated, std::string_view time) {
    return fill(shown(defeated ? words::defeated_at : words::left_at), {{"time", time}});
}

int watch_slot(std::span<const int> numbers, int number, int slot_count) noexcept {
    if (number < 0 || slot_count <= 0)
        return -1;
    for (int place = 0; place < static_cast<int>(numbers.size()); ++place) {
        if (numbers[static_cast<std::size_t>(place)] != number)
            continue;
        if (place < slot_count)
            return place;
    }
    if (number < slot_count)
        return number;
    if (number > 0 && number - 1 < slot_count)
        return number - 1;
    return -1;
}

int view_menu_index(const Layout& layout, kit::Point at) {
    return index_in(layout.view_items, at);
}

int camera_menu_index(const Layout& layout, kit::Point at) {
    return index_in(layout.camera_items, at);
}

bool over_watch_chrome(const Layout& layout, kit::Point at) {
    return kit::contains(layout.view_menu, at) || kit::contains(layout.camera_menu, at);
}

} // namespace oa::ui::replay_viewer
