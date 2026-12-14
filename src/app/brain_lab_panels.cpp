// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Brain Lab panels' layout and drawing (brain_lab_panels.hpp).

#include "oa/app/brain_lab_panels.hpp"

#include "oa/ui/kit/text_area.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace oa::app::brain_lab_panels {
namespace {

namespace kit = oa::ui::kit;
namespace colour = oa::ui::kit::colour;

/// The least width of each column, in points, in Column's order.
constexpr std::array<int32_t, column_count> kLeastColumn{34, 34, 26, 34, 26, 28, 52, 36, 42};
/// The least width of the names' column, in points; the columns give way
/// to it down to their least widths.
constexpr int32_t kLeastName = 64;
/// The width of the stop mark's column, in points; on the heading row it
/// holds the seat bar's collapse button, the title inset from the right.
constexpr int32_t kMarkWidth = kit::mini_button_side + kit::mini_title_inset + kit::mini_button_gap;
/// Points either side of a cell's text.
constexpr int32_t kCellPadding = 2;
/// Points between a panel's body's edges and its text at the left and the
/// right: the dialogs' title inset, which the panels' titles keep too.
constexpr int32_t kBodyInset = kit::mini_title_inset;
/// Points either side of a button's words: a chip's padding.
constexpr int32_t kButtonPadding = kit::compact_metrics.chip_padding;
/// Points between two buttons or two filters: the chips' gap.
constexpr int32_t kGap = kit::mini_button_gap;
/// The digits the run-to field makes room for.
constexpr std::string_view kTickRoom = "0000000";
/// Points between the editor's title band, its lines and its status line:
/// the room the kit keeps round a control.
constexpr int32_t kTextGap = kit::mini_inset;
/// The least room the clock's line keeps on the clock strip's first row, in
/// points; with less, the line takes a second row of its own.
constexpr int32_t kLeastClock = 120;
/// Points between a graph and the next.
constexpr int32_t kGraphGap = 2;
/// The console's columns: the tick's width, the seat's swatch and number,
/// and how far a traceback line is indented, in points.
constexpr int32_t kTickWidth = 34;
constexpr int32_t kSwatchWidth = 4;
constexpr int32_t kSeatNumberWidth = 14;
constexpr int32_t kTracebackIndent = 8;
/// Points between an inspector row's label and its value: the kit's label gap.
constexpr int32_t kLabelGap = kit::compact_metrics.label_gap;
/// A blend that lays its colour on whole, in 256ths: a blend leaves the
/// text-fit records of a build with checks alone, where a fill walks them.
constexpr uint32_t kSolid = 256;
/// The selected row's accent marker: its width and its distance from the
/// row's top and bottom, in points, as a nav list marks its open section.
constexpr int32_t kMarkerWidth = 2;
constexpr int32_t kMarkerInset = 2;
/// A seat row's swatch: its left, at the body's inset, its side, and the
/// name's left after it, in points from the row's left.
constexpr int32_t kSwatchLeft = kBodyInset;
constexpr int32_t kSwatchSide = 6;
constexpr int32_t kNameLeft = kSwatchLeft + kSwatchSide + kit::mini_inset * 2;
/// Points a text may pass its measured width by as the canvas draws it,
/// at a scale that rounds each glyph's pixels up, before it is shortened.
constexpr int32_t kFitSlack = 2;
/// How wide the smooth form draws a title's capitals against the game font's
/// measure of them, in percent, at most.
constexpr int32_t kSmoothCapitals = 125;
/// A character's width when no fonts measure it, in points.
constexpr int32_t kCharacterGuess = 6;
/// The text a cell shows when the seat has nothing there.
constexpr std::string_view kNothing = "-";
/// The stop mark's colour, and the colours of the marks and the lines.
constexpr kit::Colour kStopColour = colour::danger;
constexpr kit::Colour kRefusalColour = colour::lock;
constexpr kit::Colour kSectionColour = colour::information;
constexpr kit::Colour kReloadColour = colour::accent;
/// How opaque a stop's or a reload's line down the graphs is, in 256ths.
constexpr uint32_t kMarkLineOpacity = 128;
/// How opaque a suspend's line down the graphs is, in 256ths.
constexpr uint32_t kSuspendLineOpacity = 72;
/// The side of the flag at a suspend's mark's top, in points.
constexpr int32_t kSuspendFlag = 3;
/// A suspended seat's mark at its row's end: amber, the brain waits.
constexpr kit::Colour kSuspendedColour = colour::lock;
/// The digits the editor's line numbers make room for.
constexpr std::string_view kNumberRoom = "00000";
/// The mark after a changed file's name.
constexpr std::string_view kChangedMark = " *";
/// A collapsed console's or timeline's strip: its title's room past the
/// title's own width, in points: the title inset at both ends, the collapse
/// button and its gap.
constexpr int32_t kStripRoom =
    2 * kit::mini_title_inset + kit::mini_button_side + kit::mini_button_gap;
/// The words between the parts of a field in the preference.
constexpr char kFieldSeparator = ' ';

/// Returns a text's width in the small font.
///
/// @param fonts the fonts; null guesses kCharacterGuess points a byte
/// @param text the text
/// @return the width, in points
int32_t small_width(const kit::Fonts* fonts, std::string_view text) {
    if (fonts == nullptr)
        return static_cast<int32_t>(text.size()) * kCharacterGuess;
    return kit::text_width(*fonts, kit::FontRole::small, text);
}

/// Returns a panel's title's width: the regular font's tracked capitals, as
/// a mini window's title and a dialog's are drawn.
///
/// @param fonts the fonts; null guesses
/// @param text the text
/// @return the width, in points
int32_t title_width(const kit::Fonts* fonts, std::string_view text) {
    const int32_t tracked = kit::mini_title_width(fonts, text, true);
    if (fonts == nullptr)
        return tracked;
    // The smooth form draws capitals in the modern fonts, wider than the
    // game font measures them.
    const std::string capitals = kit::mini_capitals(text);
    const auto characters = static_cast<int32_t>(kit::character_count(capitals));
    const int32_t tracking = characters > 1 ? kit::mini_title_tracking * (characters - 1) : 0;
    return std::max(
               tracked,
               kit::text_width(*fonts, kit::FontRole::regular, capitals) * kSmoothCapitals / 100 +
                   tracking
           ) +
           kFitSlack;
}

/// Returns a filter chip's width for its words, as the kit sizes a filter.
///
/// @param fonts the fonts; null guesses
/// @param text the words
/// @return the width, in points
int32_t filter_width(const kit::Fonts* fonts, std::string_view text) {
    return kit::mini_filter_width(fonts, text) + kFitSlack;
}

/// Returns a text field's width for a text: the text in the regular font,
/// as the kit's field draws it, and the field's inset either side.
///
/// @param fonts the fonts; null guesses
/// @param text the text it makes room for
/// @return the width, in points
int32_t field_width(const kit::Fonts* fonts, std::string_view text) {
    const int32_t words = fonts == nullptr ? static_cast<int32_t>(text.size()) * kCharacterGuess
                                           : kit::text_width(*fonts, kit::FontRole::regular, text);
    return words + 2 * kit::compact_metrics.field_inset + kFitSlack;
}

/// Returns a small button's width for its words: the words and a chip's
/// padding either side.
///
/// @param fonts the fonts; null guesses
/// @param text the words
/// @return the width, in points
int32_t button_width(const kit::Fonts* fonts, std::string_view text) {
    return small_width(fonts, text) + 2 * kButtonPadding + kFitSlack;
}

/// Returns the right edge of a rectangle.
///
/// @param rect the rectangle
/// @return its left plus its width
int32_t right_of(const kit::Rect& rect) noexcept {
    return rect.x + rect.width;
}

/// Returns the bottom edge of a rectangle.
///
/// @param rect the rectangle
/// @return its top plus its height
int32_t bottom_of(const kit::Rect& rect) noexcept {
    return rect.y + rect.height;
}

/// Adds a control to a layout's list.
///
/// @param[in,out] list the list
/// @param id its number
/// @param rect where it lies
/// @param kind what it is
/// @param name its automation name, after the screen's name and a dot
/// @param text its caption or value
void add_control(
    kit::DisplayList& list,
    kit::ControlId id,
    const kit::Rect& rect,
    kit::ControlKind kind,
    std::string_view name,
    std::string_view text
) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    kit::Control control;
    control.id = id;
    control.rect = rect;
    control.kind = kind;
    control.name = std::string(name);
    control.text = std::string(text);
    control.focusable = kind != kit::ControlKind::area;
    if (control.focusable)
        list.tab_order.push_back(id);
    list.controls.push_back(std::move(control));
}

/// Returns the seat's colour for a line, a swatch or a graph.
///
/// @param view what is shown
/// @param seat the engine player index
/// @return its colour; the hint colour for a seat it lacks
kit::Colour seat_colour(const View& view, std::size_t seat) {
    return seat < view.seats.size() ? view.seats[seat].colour : colour::hint;
}

/// Returns the colour a console line of a kind is drawn in.
///
/// @param kind the kind
/// @return its colour
kit::Colour line_colour(BrainLabLineKind kind) {
    switch (kind) {
    case BrainLabLineKind::print:
        return colour::text;
    case BrainLabLineKind::order:
        return colour::text_secondary;
    case BrainLabLineKind::refused:
        return kRefusalColour;
    case BrainLabLineKind::section:
    case BrainLabLineKind::debug:
        return kSectionColour;
    case BrainLabLineKind::stop:
        return kStopColour;
    case BrainLabLineKind::call:
    case BrainLabLineKind::draw:
        return colour::hint;
    }
    return colour::hint;
}

/// Draws a small button: the kit's button at a tool's size.
///
/// @param canvas where it is drawn
/// @param rect the button
/// @param words its words
/// @param hovered the pointer is over it
/// @param on a panel's button while the panel is open: pressed in
void draw_button_face(
    const kit::Canvas& canvas, const kit::Rect& rect, std::string_view words, bool hovered, bool on
) {
    kit::MiniButtonLook look;
    look.text = std::string(words);
    look.hovered = hovered;
    look.on = on;
    kit::draw_mini_button(canvas, rect, look);
}

/// Draws a filter: the kit's filter chip, on or off.
///
/// @param canvas where it is drawn
/// @param rect the filter's room
/// @param words its words
/// @param hovered the pointer is over it
/// @param on the filter is on
void draw_filter_face(
    const kit::Canvas& canvas, const kit::Rect& rect, std::string_view words, bool hovered, bool on
) {
    kit::MiniFilterLook look;
    look.text = std::string(words);
    look.hovered = hovered;
    look.on = on;
    kit::draw_mini_filter(canvas, rect, look);
}

/// Draws a panel's title in a box: the regular font's tracked capitals in the
/// text colour, as a mini window's and a dialog's title.
///
/// @param canvas where it is drawn
/// @param box the title's room
/// @param title the title, already looked up
void draw_title(const kit::Canvas& canvas, const kit::Rect& box, std::string_view title) {
    if (box.width <= 0 || box.height <= 0 || title.empty())
        return;
    kit::box_text(
        kit::clipped(canvas, box),
        kit::FontRole::regular,
        kit::mini_fit(
            canvas,
            kit::mini_capitals(title),
            box.width,
            kit::mini_title_tracking,
            kit::FontRole::regular
        ),
        box,
        kit::Align::left,
        colour::text,
        kit::mini_title_tracking
    );
}

/// Draws one line of text in a box, cut at the box's edges. A text wider
/// than the box starts at its left whatever the alignment, so its first
/// words show. The editor draws its lines this way.
///
/// @param canvas where it is drawn
/// @param box the box
/// @param text the text
/// @param align where it sits
/// @param ink its colour
void draw_cut_text(
    const kit::Canvas& canvas,
    const kit::Rect& box,
    std::string_view text,
    kit::Align align,
    kit::Colour ink
) {
    if (box.width <= 0 || box.height <= 0 || text.empty())
        return;
    if (align != kit::Align::left &&
        kit::measure_text(canvas, kit::FontRole::small, text) > box.width)
        align = kit::Align::left;
    kit::box_text(kit::clipped(canvas, box), kit::FontRole::small, text, box, align, ink);
}

/// Draws one line of text in a box, shortened with an ellipsis where it is
/// wider: a tip shows it whole.
///
/// @param canvas where it is drawn
/// @param box the box
/// @param text the text
/// @param align where it sits
/// @param ink its colour
void draw_fit_text(
    const kit::Canvas& canvas,
    const kit::Rect& box,
    std::string_view text,
    kit::Align align,
    kit::Colour ink
) {
    if (box.width <= 0 || box.height <= 0 || text.empty())
        return;
    kit::box_text(
        kit::clipped(canvas, box),
        kit::FontRole::small,
        kit::mini_fit(canvas, text, box.width),
        box,
        align,
        ink
    );
}

/// Returns the value a graph plots of a point.
///
/// @param point the point
/// @param graph the graph
/// @return the value
int64_t graph_value(const BrainLabPoint& point, Graph graph) noexcept {
    switch (graph) {
    case Graph::metal:
        return point.metal;
    case Graph::energy:
        return point.energy;
    case Graph::units:
        return point.units;
    case Graph::instructions:
        return static_cast<int64_t>(std::min<uint64_t>(point.instructions, INT64_MAX));
    }
    return 0;
}

/// Returns the column a tick falls in across a rectangle.
///
/// @param rect the rectangle
/// @param first the first tick drawn, at its left
/// @param last the last tick drawn, at its right
/// @param tick the tick
/// @return the column, in points, inside the rectangle
int32_t tick_column(const kit::Rect& rect, uint32_t first, uint32_t last, uint32_t tick) noexcept {
    if (rect.width <= 1 || last <= first || tick <= first)
        return rect.x;
    const uint64_t span = last - first;
    const uint64_t along = std::min<uint64_t>(tick - first, span);
    return rect.x + static_cast<int32_t>(along * static_cast<uint64_t>(rect.width - 1) / span);
}

/// Draws one seat's line across a graph: in each column the values that
/// fall there, joined to the last value of the column before. A value
/// above the top is drawn at the top. The columns are laid on as blends:
/// a graph draws thousands of them, and in a build with checks each fill
/// walks the text-fit records of the text drawn before it.
///
/// @param canvas where it is drawn
/// @param plot the graph's plotting room
/// @param points the seat's timeline
/// @param graph which value
/// @param first the first tick drawn
/// @param last the last tick drawn
/// @param most the value at the top
/// @param ink the seat's colour
void draw_series(
    const kit::Canvas& canvas,
    const kit::Rect& plot,
    const std::vector<BrainLabPoint>& points,
    Graph graph,
    uint32_t first,
    uint32_t last,
    int64_t most,
    kit::Colour ink
) {
    if (points.empty() || plot.height <= 1 || most <= 0)
        return;
    const auto row_of = [&](int64_t value) {
        const int64_t kept = std::clamp<int64_t>(value, 0, most);
        return bottom_of(plot) - 1 -
               static_cast<int32_t>(kept * static_cast<int64_t>(plot.height - 1) / most);
    };
    int32_t column = -1;
    int32_t top = 0;
    int32_t bottom = 0;
    int32_t last_row = 0;
    const auto flush = [&] {
        if (column >= 0)
            kit::blend_rect(canvas, {column, top, 1, bottom - top + 1}, ink, kSolid);
    };
    for (const BrainLabPoint& point : points) {
        const int32_t at = tick_column(plot, first, last, point.last_tick);
        const int32_t row = row_of(graph_value(point, graph));
        if (at != column) {
            flush();
            if (column >= 0 && at > column + 1)
                kit::blend_rect(canvas, {column + 1, last_row, at - column - 1, 1}, ink, kSolid);
            // The new column starts from where the line was, so a jump is drawn whole.
            top = column >= 0 ? std::min(last_row, row) : row;
            bottom = column >= 0 ? std::max(last_row, row) : row;
            column = at;
        } else {
            top = std::min(top, row);
            bottom = std::max(bottom, row);
        }
        last_row = row;
    }
    flush();
}

/// Returns the top of a graph's scale: the largest value any shown seat's
/// points hold, the instructions of a brain's opening points left out
/// while any other point counts, so one opening does not flatten the rest.
///
/// @param streams the streams
/// @param seats how many seats are laid out
/// @param view what is shown
/// @param graph the graph
/// @return the value at the top
int64_t
graph_most(const BrainLabStreams& streams, std::size_t seats, const View& view, Graph graph) {
    int64_t most = 0;
    int64_t most_opening = 0;
    for (std::size_t seat = 0; seat < seats; ++seat) {
        if (graph == Graph::instructions && seat < view.seats.size() && !view.seats[seat].brain)
            continue;
        for (const BrainLabPoint& point : streams.timeline(static_cast<uint8_t>(seat))) {
            if (graph == Graph::instructions && point.opening)
                most_opening = std::max(most_opening, graph_value(point, graph));
            else
                most = std::max(most, graph_value(point, graph));
        }
    }
    return most > 0 ? most : most_opening;
}

/// Returns the widths of the inspector's labels: each part's labels take one
/// column, as wide as the part's widest label and at most half the rows'
/// width; a heading takes none.
///
/// @param rows the rows
/// @param measure a label's width
/// @param room the rows' width, in points
/// @return each row's label width
std::vector<int32_t>
label_widths(const std::vector<BrainLabRow>& rows, const kit::Measure& measure, int32_t room) {
    std::vector<int32_t> widths(rows.size(), 0);
    for (std::size_t first = 0; first < rows.size();) {
        std::size_t end = first + 1;
        while (end < rows.size() && rows[end].tone != BrainLabRowTone::heading)
            ++end;
        int32_t widest = 0;
        for (std::size_t index = first; index < end; ++index)
            if (rows[index].tone != BrainLabRowTone::heading)
                widest = std::max(widest, measure(rows[index].label));
        for (std::size_t index = first; index < end; ++index)
            widths[index] =
                rows[index].tone == BrainLabRowTone::heading ? 0 : std::min(widest, room / 2);
        first = end;
    }
    return widths;
}

/// Returns the colour an inspector row's value is drawn in.
///
/// @param tone the row's tone
/// @return the colour
kit::Colour value_colour(BrainLabRowTone tone) {
    if (tone == BrainLabRowTone::quiet)
        return colour::hint;
    if (tone == BrainLabRowTone::refused)
        return kRefusalColour;
    if (tone == BrainLabRowTone::gone)
        return kStopColour;
    return colour::text;
}

/// Returns the unit inspector's title: the unit's number, its name and its type.
///
/// @param unit the unit
/// @return such as `#1 Commander · ARMCOM`
std::string inspector_title(const BrainLabUnit& unit) {
    std::string heading = "#" + std::to_string(unit.id) + " " + unit.name;
    if (!unit.type.empty() && unit.type != unit.name)
        heading += " · " + unit.type;
    return heading;
}

/// Draws the unit inspector as a mini window: its title bar, and its rows
/// from the first one not scrolled out, each part under a header that
/// collapses it, a label and a value a row, each shortened with an ellipsis
/// where it is wider than its room.
///
/// @param canvas where it is drawn
/// @param layout where everything is
/// @param view what is shown
/// @param words the words
void draw_inspector(
    const kit::Canvas& canvas, const Layout& layout, const View& view, const Words& words
) {
    if (layout.inspector.width <= 0 || view.unit == nullptr || view.unit->id == 0)
        return;
    const BrainLabUnit& unit = *view.unit;
    const kit::MiniWindowParts& parts = layout.inspector_window;
    kit::MiniWindowLook look;
    look.title = inspector_title(unit);
    look.capitals = false;
    look.swatch = seat_colour(view, unit.owner);
    look.collapsed = layout.memory.collapsed[static_cast<std::size_t>(LabPanel::inspector)];
    look.floating = layout.inspector_floats;
    look.grip_hovered = view.hovered == inspector_area;
    look.collapse_hovered = view.hovered == inspector_collapse;
    look.close_hovered = view.hovered == inspector_close;
    look.resize_hovered = view.hovered == inspector_resize;
    look.dragged = view.dragged == inspector_area || view.dragged == inspector_resize;
    if (unit.gone)
        look.title_ink = kStopColour;
    kit::draw_mini_window(canvas, parts, look);
    const kit::Rect& area = layout.inspector_rows;
    if (area.width <= 0 || area.height <= 0)
        return;

    const std::vector<BrainLabRow> rows = inspector_lines(view, words);
    const kit::Measure measure = [&canvas](std::string_view text) {
        return kit::measure_text(canvas, kit::FontRole::small, text);
    };
    const std::vector<int32_t> widths = label_widths(rows, measure, area.width - 2 * kBodyInset);
    const std::size_t skip = std::min(view.inspector_skip, rows.size());
    const std::size_t shown = std::min(rows.size() - skip, layout.inspector_row_count);
    // The rows' words keep the body's inset at both ends; the scroll bar lies in the right one.
    const int32_t left = area.x + kBodyInset;
    const int32_t right = right_of(area) - kBodyInset;
    // Each part's rows lie on the list's surface; the unit's own rows on the face.
    int32_t row_y = area.y;
    for (std::size_t index = skip; index < skip + shown; ++index) {
        const BrainLabRow& row = rows[index];
        const kit::Rect line{area.x, row_y, area.width, row_height};
        if (row.tone == BrainLabRowTone::heading) {
            kit::MiniSectionLook section;
            section.title = row.label;
            section.count = row.count;
            section.collapsed = (view.collapsed_sections & brain_lab_section_bit(row.section)) != 0;
            section.hovered = view.hovered == section_header + static_cast<int32_t>(row.section);
            kit::draw_mini_section(canvas, line, section);
        } else {
            if (row.section != BrainLabSection::unit)
                kit::draw_mini_section_body(canvas, line);
            if (row.tone == BrainLabRowTone::gone) {
                draw_fit_text(
                    canvas,
                    {left, row_y, right - left, row_height},
                    row.label,
                    kit::Align::left,
                    kStopColour
                );
            } else {
                const int32_t label_width = widths[index];
                draw_fit_text(
                    canvas,
                    {left, row_y, label_width, row_height},
                    row.label,
                    kit::Align::left,
                    colour::hint
                );
                const int32_t value_x = left + label_width + (label_width > 0 ? kLabelGap : 0);
                draw_fit_text(
                    canvas,
                    {value_x, row_y, std::max(right - value_x, int32_t{0}), row_height},
                    row.value,
                    kit::Align::left,
                    value_colour(row.tone)
                );
            }
        }
        row_y += row_height;
    }
    kit::draw_mini_scroll(canvas, area, skip, shown, rows.size());
    // The rows below the bottom, counted in the foot.
    const kit::Rect& foot = parts.foot;
    if (rows.size() > skip + shown && foot.height > 0)
        draw_fit_text(
            canvas,
            {foot.x + kBodyInset,
             foot.y - 2,
             foot.width - parts.resize.width - kBodyInset,
             foot.height + 3},
            "+" + std::to_string(rows.size() - skip - shown),
            kit::Align::left,
            colour::hint
        );
}

/// Draws the editor: its frame and title bar (the brain and the file shown,
/// find, its buttons, collapse and close), then its contents
/// (draw_editor_body).
///
/// @param canvas where it is drawn
/// @param layout where everything is
/// @param view what is shown
/// @param words the words
void draw_editor(
    const kit::Canvas& canvas, const Layout& layout, const View& view, const Words& words
) {
    if (layout.editor.width <= 0)
        return;
    const BrainLabEditor* editor = view.editor;
    const BrainLabBuffer* buffer = editor != nullptr ? brain_lab_current(*editor) : nullptr;

    // The frame, and the title: the brain, and the file shown with a mark
    // while it has changes.
    std::string title = editor != nullptr ? editor->id : std::string();
    if (buffer != nullptr) {
        title += " · " + buffer->path;
        if (brain_lab_changed(*buffer))
            title += kChangedMark;
    }
    kit::MiniWindowLook look;
    look.capitals = false;
    look.collapsed = layout.memory.collapsed[static_cast<std::size_t>(LabPanel::editor)];
    look.collapse_hovered = view.hovered == editor_collapse;
    look.close_hovered = view.hovered == editor_close;
    kit::draw_mini_window(canvas, layout.editor_window, look);
    // The title is the window's: the regular font, as it is (a file's path).
    if (layout.editor_title.width > 0 && !title.empty())
        kit::box_text(
            kit::clipped(canvas, layout.editor_title),
            kit::FontRole::regular,
            kit::mini_fit(canvas, title, layout.editor_title.width, 0, kit::FontRole::regular),
            layout.editor_title,
            kit::Align::left,
            colour::text
        );
    draw_cut_text(
        canvas, layout.editor_find_label, words.find, kit::Align::right, colour::text_secondary
    );
    kit::draw_mini_field(
        canvas,
        layout.editor_find,
        editor != nullptr ? std::string_view(editor->find) : std::string_view(),
        editor != nullptr && editor->find_focused,
        false,
        view.hovered == editor_find
    );
    draw_button_face(
        canvas, layout.editor_previous, words.previous, view.hovered == editor_previous, false
    );
    draw_button_face(canvas, layout.editor_next, words.next, view.hovered == editor_next, false);
    draw_button_face(canvas, layout.editor_save, words.save, view.hovered == editor_save, false);
    if (layout.editor_files.width <= 0)
        return;

    // The files, the gutter, the lines and the status (brain_lab_editor_view.cpp).
    draw_editor_body(canvas, layout, view, words);

    // A suspended brain's choices: the seat they act on, in its colour, and
    // Reload and continue as the action offered.
    const kit::Rect& band = layout.editor_choices;
    if (band.width <= 0 || editor == nullptr || editor->errors.empty())
        return;
    kit::blend_rect(canvas, band, colour::danger_tint, kSolid);
    const BrainLabSuspend& chosen =
        editor->errors[std::min(editor->error_chosen, editor->errors.size() - 1)];
    // The seat, where the buttons leave room for it.
    const kit::Rect& label = layout.editor_choice_label;
    const int32_t label_x = label.x + kSwatchSide + kit::mini_mark_gap;
    if (right_of(label) > label_x) {
        kit::blend_rect(
            canvas,
            {label.x, label.y + (label.height - kSwatchSide) / 2, kSwatchSide, kSwatchSide},
            seat_colour(view, chosen.seat),
            kSolid
        );
        std::string named = words.seat_suspended;
        const std::size_t mark = named.find("{number}");
        if (mark != std::string::npos)
            named.replace(
                mark, std::string_view("{number}").size(), std::to_string(chosen.seat + 1)
            );
        draw_fit_text(
            canvas,
            {label_x, label.y, right_of(label) - label_x, label.height},
            named,
            kit::Align::left,
            colour::text
        );
    }
    kit::MiniButtonLook reload_look;
    reload_look.text = words.reload_continue;
    reload_look.hovered = view.hovered == editor_reload_continue;
    reload_look.primary = true;
    kit::draw_mini_button(canvas, layout.editor_reload_continue, reload_look);
    draw_button_face(
        canvas, layout.editor_continue, words.continue_on, view.hovered == editor_continue, false
    );
    draw_button_face(
        canvas, layout.editor_engine, words.engine_plays, view.hovered == editor_engine, false
    );
}

/// Lays a strip out: a mini window as high as the strip, collapsed to its
/// title bar, its buttons centred on the strip's height.
///
/// @param strip the strip, in points
/// @param spec what it has
/// @return its parts
kit::MiniWindowParts strip_parts(const kit::Rect& strip, const kit::MiniWindowSpec& spec) {
    kit::MiniWindowParts parts = kit::mini_window_parts(strip, spec, true);
    const int32_t shift = (strip.height - parts.title_bar.height) / 2;
    parts.frame = strip;
    parts.title_bar = strip;
    for (kit::Rect* part : {&parts.grip, &parts.title})
        if (part->height > 0)
            *part = {part->x, strip.y, part->width, strip.height};
    for (kit::Rect* button : {&parts.collapse, &parts.close})
        if (button->height > 0)
            button->y += shift;
    return parts;
}

/// Where a part flows to: its left, in points from its container's, and its
/// row, from 0.
struct Flowed {
    int32_t x{};   ///< the part's left
    int32_t row{}; ///< its row
};

/// Flows parts along rows, left to right, each kGap after the one before;
/// a part that would pass its row's end starts the next row. The first row
/// has its own room, as a title band holds a title and a button too.
///
/// @param widths each part's width, in points
/// @param first_x where the first row's parts start
/// @param first_end where the first row ends
/// @param next_x where each later row's parts start
/// @param next_end where each later row ends
/// @param[out] rows how many rows the parts take
/// @param[out] end_x where the last row's parts end, past the gap
/// @return each part's place
std::vector<Flowed> flow(
    const std::vector<int32_t>& widths,
    int32_t first_x,
    int32_t first_end,
    int32_t next_x,
    int32_t next_end,
    int32_t& rows,
    int32_t& end_x
) {
    std::vector<Flowed> places;
    rows = 1;
    int32_t x = first_x;
    for (const int32_t width : widths) {
        if (x + width > (rows == 1 ? first_end : next_end) && x > next_x) {
            ++rows;
            x = next_x;
        }
        places.push_back({x, rows - 1});
        x += width + kGap;
    }
    end_x = x;
    return places;
}

/// Reads a whole number of decimal digits.
///
/// @param text the digits
/// @param least the least value allowed
/// @param most the largest value allowed
/// @return the number; none when the text is anything else or out of bounds
std::optional<int32_t> whole_of(std::string_view text, int32_t least, int32_t most) {
    if (text.empty() || text.size() > 9)
        return std::nullopt;
    int64_t value = 0;
    for (const char digit : text) {
        if (digit < '0' || digit > '9')
            return std::nullopt;
        value = value * 10 + (digit - '0');
    }
    if (value < least || value > most)
        return std::nullopt;
    return static_cast<int32_t>(value);
}

/// Reads one axis of a place: a letter for its edge and a distance.
///
/// @param text such as `r12`
/// @param start the letter for the left or the top
/// @param end the letter for the right or the bottom
/// @return the place; none for anything else
std::optional<AxisPlace> axis_of(std::string_view text, char start, char end) {
    if (text.empty() || (text.front() != start && text.front() != end))
        return std::nullopt;
    const std::optional<int32_t> points = whole_of(text.substr(1), 0, 1000000);
    if (!points)
        return std::nullopt;
    return AxisPlace{text.front() == end, *points};
}

/// Writes one axis of a place.
///
/// @param axis the place
/// @param start the letter for the left or the top
/// @param end the letter for the right or the bottom
/// @return such as `r12`
std::string axis_text(const AxisPlace& axis, char start, char end) {
    return std::string(1, axis.from_end ? end : start) + std::to_string(axis.points);
}

/// Returns a place's axis for a span along an axis of a length: from the
/// nearer edge.
///
/// @param length the battlefield along the axis
/// @param start the span's start
/// @param extent the span's length
/// @return the place on that axis
AxisPlace axis_at(int32_t length, int32_t start, int32_t extent) noexcept {
    const int32_t before = start;
    const int32_t after = length - start - extent;
    if (after < before)
        return {true, std::max(after, int32_t{0})};
    return {false, std::max(before, int32_t{0})};
}

/// Returns where a span of a length lies along an axis at a place, kept in
/// the axis.
///
/// @param length the battlefield along the axis
/// @param extent the span's length
/// @param axis the place
/// @return the span's start
int32_t start_at(int32_t length, int32_t extent, const AxisPlace& axis) noexcept {
    const int32_t start = axis.from_end ? length - axis.points - extent : axis.points;
    return std::clamp(start, int32_t{0}, std::max(length - extent, int32_t{0}));
}

/// Draws the timeline: its window, the marks' strip, and each graph with
/// every seat's line, a stop's and a reload's tick down it, its title and
/// its top.
///
/// @param canvas where it is drawn
/// @param layout where everything is
/// @param view what is shown
/// @param words the words
void draw_timeline(
    const kit::Canvas& canvas, const Layout& layout, const View& view, const Words& words
) {
    if (layout.timeline_window.frame.width > 0) {
        kit::MiniWindowLook timeline_look;
        timeline_look.title = words.timeline;
        timeline_look.collapsed =
            layout.memory.collapsed[static_cast<std::size_t>(LabPanel::timeline)];
        timeline_look.collapse_hovered = view.hovered == timeline_collapse;
        kit::draw_mini_window(canvas, layout.timeline_window, timeline_look);
    }
    // The wells are opaque fills: in a build with checks they drop the text
    // drawn under them from the text-fit records before the graphs' many
    // column fills walk those records.
    if (layout.timeline.width > 0) {
        kit::fill_rect(canvas, layout.marks, colour::well);
        for (const kit::Rect& graph : layout.graphs)
            kit::fill_rect(canvas, graph, colour::well);
    }
    const BrainLabStreams* streams = view.streams;
    if (streams != nullptr && layout.timeline.width > 0) {
        const uint32_t first = streams->first_tick();
        const uint32_t last = streams->last_tick();
        for (const BrainLabMark& mark : streams->marks()) {
            if (mark.seat >= layout.seats || (view.console_seats & (1U << mark.seat)) == 0)
                continue;
            const int32_t x = tick_column(layout.marks, first, last, mark.tick);
            int32_t height = layout.marks.height / 3;
            kit::Colour ink = kSectionColour;
            if (mark.kind == BrainLabMarkKind::stop) {
                height = layout.marks.height;
                ink = kStopColour;
            } else if (mark.kind == BrainLabMarkKind::reload) {
                height = layout.marks.height;
                ink = kReloadColour;
            } else if (mark.kind == BrainLabMarkKind::refusal) {
                height = layout.marks.height * 2 / 3;
                ink = kRefusalColour;
            } else if (mark.kind == BrainLabMarkKind::suspend) {
                // A stop's colour with a flag at its top: the brain waited
                // there for the person's choice.
                height = layout.marks.height;
                ink = kStopColour;
                kit::blend_rect(
                    canvas, {x, layout.marks.y, kSuspendFlag, kSuspendFlag}, ink, kSolid
                );
            }
            kit::blend_rect(canvas, {x, bottom_of(layout.marks) - height, 1, height}, ink, kSolid);
        }
        for (std::size_t index = 0; index < graph_count; ++index) {
            const kit::Rect& graph = layout.graphs[index];
            if (graph.height <= 2)
                continue;
            const auto shown_graph = static_cast<Graph>(index);
            const int64_t most = graph_most(*streams, layout.seats, view, shown_graph);
            const kit::Rect plot{graph.x + 1, graph.y + 1, graph.width - 2, graph.height - 2};
            for (std::size_t seat = 0; seat < layout.seats; ++seat) {
                if (shown_graph == Graph::instructions && seat < view.seats.size() &&
                    !view.seats[seat].brain)
                    continue;
                draw_series(
                    canvas,
                    plot,
                    streams->timeline(static_cast<uint8_t>(seat)),
                    shown_graph,
                    first,
                    last,
                    most,
                    seat_colour(view, seat)
                );
            }
            // A stop's tick, a suspend's and a reload's run down every graph.
            for (const BrainLabMark& mark : streams->marks())
                if ((mark.kind == BrainLabMarkKind::stop ||
                     mark.kind == BrainLabMarkKind::suspend ||
                     mark.kind == BrainLabMarkKind::reload) &&
                    mark.seat < layout.seats)
                    kit::blend_rect(
                        canvas,
                        {tick_column(plot, first, last, mark.tick), plot.y, 1, plot.height},
                        mark.kind == BrainLabMarkKind::reload ? kReloadColour : kStopColour,
                        mark.kind == BrainLabMarkKind::suspend ? kSuspendLineOpacity
                                                               : kMarkLineOpacity
                    );
            // The graph's name and its top keep the body's inset from the panel's edges.
            const kit::Rect& frame = layout.timeline_window.frame;
            const int32_t middle = graph.x + graph.width / 2;
            draw_fit_text(
                canvas,
                {frame.x + kBodyInset,
                 graph.y,
                 std::max(middle - frame.x - kBodyInset, int32_t{0}),
                 std::min(row_height, graph.height)},
                words.graphs[index],
                kit::Align::left,
                colour::hint
            );
            draw_fit_text(
                canvas,
                {middle,
                 graph.y,
                 std::max(right_of(frame) - kBodyInset - middle, int32_t{0}),
                 std::min(row_height, graph.height)},
                short_number(most),
                kit::Align::right,
                colour::hint
            );
        }
    }
}

} // namespace

std::string_view panel_word(LabPanel panel) noexcept {
    switch (panel) {
    case LabPanel::seats:
        return "seats";
    case LabPanel::dock:
        return "dock";
    case LabPanel::console:
        return "console";
    case LabPanel::timeline:
        return "timeline";
    case LabPanel::inspector:
        return "inspector";
    case LabPanel::editor:
        return "editor";
    }
    return "seats";
}

std::string memory_text(const Memory& memory) {
    std::vector<std::string> fields;
    std::string collapsed;
    for (std::size_t panel = 0; panel < panel_count; ++panel)
        if (memory.collapsed[panel]) {
            if (!collapsed.empty())
                collapsed += ',';
            collapsed += panel_word(static_cast<LabPanel>(panel));
        }
    if (!collapsed.empty())
        fields.push_back("collapsed=" + collapsed);
    std::string sections;
    for (std::size_t section = 0; section < brain_lab_sections; ++section)
        if ((memory.collapsed_sections & (1U << section)) != 0) {
            if (!sections.empty())
                sections += ',';
            sections += brain_lab_section_word(static_cast<BrainLabSection>(section));
        }
    if (!sections.empty())
        fields.push_back("sections=" + sections);
    if (memory.dock_height > 0)
        fields.push_back("dock=" + std::to_string(memory.dock_height));
    if (memory.console_share > 0)
        fields.push_back("split=" + std::to_string(memory.console_share));
    if (memory.inspector_place)
        fields.push_back(
            "inspector=" + axis_text(memory.inspector_place->across, 'l', 'r') + "," +
            axis_text(memory.inspector_place->down, 't', 'b')
        );
    if (memory.inspector_size.x > 0 && memory.inspector_size.y > 0)
        fields.push_back(
            "size=" + std::to_string(memory.inspector_size.x) + "x" +
            std::to_string(memory.inspector_size.y)
        );
    std::string text;
    for (const std::string& field : fields) {
        if (!text.empty())
            text += kFieldSeparator;
        text += field;
    }
    return text;
}

Memory memory_of(std::string_view text) {
    Memory memory;
    while (!text.empty()) {
        const std::size_t space = text.find(kFieldSeparator);
        const std::string_view field = text.substr(0, space);
        text = space == std::string_view::npos ? std::string_view() : text.substr(space + 1);
        const std::size_t equals = field.find('=');
        if (equals == std::string_view::npos)
            continue;
        const std::string_view key = field.substr(0, equals);
        std::string_view value = field.substr(equals + 1);
        if (key == "collapsed" || key == "sections") {
            while (!value.empty()) {
                const std::size_t comma = value.find(',');
                const std::string_view word = value.substr(0, comma);
                value =
                    comma == std::string_view::npos ? std::string_view() : value.substr(comma + 1);
                if (key == "collapsed") {
                    for (std::size_t panel = 0; panel < panel_count; ++panel)
                        if (panel_word(static_cast<LabPanel>(panel)) == word)
                            memory.collapsed[panel] = true;
                } else {
                    for (std::size_t section = 0; section < brain_lab_sections; ++section)
                        if (brain_lab_section_word(static_cast<BrainLabSection>(section)) == word)
                            memory.collapsed_sections |=
                                static_cast<BrainLabSections>(1U << section);
                }
            }
        } else if (key == "dock") {
            memory.dock_height = whole_of(value, least_dock, 100000).value_or(0);
        } else if (key == "split") {
            memory.console_share =
                whole_of(value, least_console_share, most_console_share).value_or(0);
        } else if (key == "inspector") {
            const std::size_t comma = value.find(',');
            if (comma == std::string_view::npos)
                continue;
            const std::optional<AxisPlace> across = axis_of(value.substr(0, comma), 'l', 'r');
            const std::optional<AxisPlace> down = axis_of(value.substr(comma + 1), 't', 'b');
            if (across && down)
                memory.inspector_place = Place{*across, *down};
        } else if (key == "size") {
            const std::size_t times = value.find('x');
            if (times == std::string_view::npos)
                continue;
            const std::optional<int32_t> width =
                whole_of(value.substr(0, times), least_floating_width, 100000);
            const std::optional<int32_t> height =
                whole_of(value.substr(times + 1), least_floating_height, 100000);
            if (width && height)
                memory.inspector_size = {*width, *height};
        }
    }
    return memory;
}

Place place_at(kit::Point size, const kit::Rect& shown) noexcept {
    return {axis_at(size.x, shown.x, shown.width), axis_at(size.y, shown.y, shown.height)};
}

kit::Rect rect_at(kit::Point size, kit::Point extent, const Place& place) noexcept {
    return {
        start_at(size.x, extent.x, place.across),
        start_at(size.y, extent.y, place.down),
        extent.x,
        extent.y
    };
}

std::string short_number(int64_t number) {
    if (number < 0)
        return "-" + short_number(number == INT64_MIN ? INT64_MAX : -number);
    if (number < 10000)
        return std::to_string(number);
    const auto scaled = [](int64_t value, int64_t unit, std::string_view mark) {
        std::string text = std::to_string(value / unit);
        // A tenth's digit while the number is under a hundred units.
        if (value < unit * 100) {
            const int64_t tenth = value % unit / (unit / 10);
            if (tenth != 0)
                text += "." + std::to_string(tenth);
        }
        text += mark;
        return text;
    };
    if (number < 1000000)
        return scaled(number, 1000, "k");
    if (number < 1000000000)
        return scaled(number, 1000000, "M");
    return scaled(number, 1000000000, "G");
}

std::string short_bytes(uint64_t bytes) {
    constexpr uint64_t kibi = 1024;
    constexpr uint64_t mebi = kibi * kibi;
    if (bytes < mebi)
        return std::to_string(bytes / kibi) + " KiB";
    std::string text = std::to_string(bytes / mebi);
    const uint64_t tenth = bytes % mebi * 10 / mebi;
    if (tenth != 0)
        text += "." + std::to_string(tenth);
    return text + " MiB";
}

std::string cell_text(const BrainLabSeatTotals& totals, Column column) {
    if (!totals.sampled)
        return std::string(kNothing);
    const BrainLabSample& latest = totals.latest;
    switch (column) {
    case Column::metal:
        return short_number(latest.metal);
    case Column::energy:
        return short_number(latest.energy);
    case Column::units:
        return std::to_string(latest.units);
    case Column::army:
        return short_number(latest.army);
    case Column::orders:
        return std::to_string(latest.orders);
    case Column::refused:
        return short_number(static_cast<int64_t>(std::min<uint64_t>(totals.refused, INT64_MAX)));
    case Column::instructions:
        // The most one tick of the last window used: a brain that works in
        // bursts reads its bursts, not the idle tick between them.
        if (!latest.brain || !latest.sandbox)
            return std::string(kNothing);
        return short_number(
                   static_cast<int64_t>(std::min<uint64_t>(totals.recent_instructions, INT64_MAX))
               ) +
               "/" +
               short_number(static_cast<int64_t>(std::min<uint64_t>(latest.budget, INT64_MAX)));
    case Column::bank:
        if (!latest.brain || !latest.sandbox || latest.bank_limit == 0)
            return std::string(kNothing);
        return std::to_string(
                   std::min<uint64_t>(latest.bank, latest.bank_limit) * 100 / latest.bank_limit
               ) +
               "%";
    case Column::memory:
        if (!latest.brain || !latest.sandbox)
            return std::string(kNothing);
        return short_bytes(latest.memory);
    }
    return std::string(kNothing);
}

std::string_view kind_word(BrainLabLineKind kind) noexcept {
    switch (kind) {
    case BrainLabLineKind::print:
        return "print";
    case BrainLabLineKind::call:
        return "calls";
    case BrainLabLineKind::order:
        return "orders";
    case BrainLabLineKind::refused:
        return "refused";
    case BrainLabLineKind::section:
        return "sections";
    case BrainLabLineKind::draw:
        return "draws";
    case BrainLabLineKind::stop:
        return "stops";
    case BrainLabLineKind::debug:
        return "debug";
    }
    return "print";
}

Layout lay_out(
    kit::Point size,
    std::size_t seats,
    const Words& words,
    const kit::Fonts* fonts,
    bool inspector,
    bool editor,
    const Memory& memory,
    bool choices
) {
    Layout laid;
    laid.size = size;
    laid.seats = std::min(seats, brain_lab_stream_seats);
    laid.memory = memory;
    const auto collapsed = [&memory](LabPanel panel) {
        return memory.collapsed[static_cast<std::size_t>(panel)];
    };
    const int32_t inner = std::max(size.x - 2 * margin, int32_t{0});
    const std::string screen(screen_name);

    // The seat bar: a heading row that is its title band (its title, the
    // whole map's filter, each column's heading and the collapse button),
    // then one row a seat.
    const auto seat_rows = static_cast<int32_t>(laid.seats);
    const bool seats_open = !collapsed(LabPanel::seats);
    const int32_t heading_height = kit::mini_title_height;
    laid.seat_bar = {
        margin, margin, inner, heading_height + row_height * (seats_open ? seat_rows : 0)
    };
    laid.seat_window = kit::mini_window_parts(laid.seat_bar, {}, !seats_open);
    laid.heading = {margin, margin, inner, heading_height};
    std::array<int32_t, column_count> widths{};
    int32_t columns_total = 0;
    for (std::size_t index = 0; index < column_count; ++index) {
        const int32_t wanted = small_width(fonts, words.columns[index]) + 2 * kCellPadding;
        widths[index] = std::max(wanted, kLeastColumn[index]);
        columns_total += widths[index];
    }
    // The columns give way to the names down to their least widths.
    for (std::size_t index = 0;
         index < column_count && inner - columns_total - kMarkWidth < kLeastName;
         ++index) {
        const int32_t short_by = kLeastName - (inner - columns_total - kMarkWidth);
        const int32_t give = std::min(short_by, widths[index] - kLeastColumn[index]);
        widths[index] -= give;
        columns_total -= give;
    }
    const int32_t name_width = std::max(inner - columns_total - kMarkWidth, int32_t{0});
    laid.name_column = {margin, margin, name_width, heading_height};
    int32_t column_x = margin + name_width;
    for (std::size_t index = 0; index < column_count; ++index) {
        laid.columns[index] = {column_x, margin, widths[index], heading_height};
        column_x += widths[index];
    }
    // The title at the dialogs' title inset, where the name column has room
    // for it beside the filter.
    const int32_t control_top = margin + (heading_height - kit::mini_control_height) / 2;
    const int32_t whole_width = filter_width(fonts, words.whole_map);
    const int32_t seats_title = title_width(fonts, words.seats);
    int32_t whole_x = margin + kit::mini_title_inset;
    if (!words.seats.empty() &&
        kit::mini_title_inset + seats_title + kit::mini_mark_gap + whole_width + kGap <=
            name_width) {
        laid.seats_title = {margin + kit::mini_title_inset, margin, seats_title, heading_height};
        whole_x = right_of(laid.seats_title) + kit::mini_mark_gap;
    }
    laid.whole_map = {
        whole_x,
        control_top,
        std::min(whole_width, margin + name_width - kGap - whole_x),
        kit::mini_control_height
    };
    if (seats_open)
        for (int32_t seat = 0; seat < seat_rows; ++seat)
            laid.rows.push_back(
                {margin, margin + heading_height + row_height * seat, inner, row_height}
            );

    // The dock's width: the battlefield's, less a unit inspector's column
    // docked beside it where the dock keeps least_dock_width.
    const bool inspector_open = !collapsed(LabPanel::inspector);
    const int32_t inspector_width = std::min(
        std::clamp(inner * inspector_share / 100, least_inspector, most_inspector), inner / 2
    );
    const bool inspector_beside = inner - inspector_width - margin >= least_dock_width;
    const int32_t dock_width =
        inspector && !memory.inspector_place && inspector_beside && inspector_open
            ? inner - inspector_width - margin
            : inner;

    // The clock strip's controls, left to right: pause, step, Ignore pauses,
    // Stop on errors, the run-to label, field and button, the editor and reload, flowing
    // onto a row under the first where they reach its collapse button. The
    // clock's line follows them, or takes a row of its own where it would
    // keep less than kLeastClock.
    const std::vector<int32_t> clock_widths{
        std::max(button_width(fonts, words.pause), button_width(fonts, words.resume)),
        button_width(fonts, words.step),
        kit::mini_switch_width + kit::mini_mark_gap + small_width(fonts, words.ignore_pauses) +
            kFitSlack,
        kit::mini_switch_width + kit::mini_mark_gap + small_width(fonts, words.stop_on_errors) +
            kFitSlack,
        small_width(fonts, words.run_to) + kCellPadding,
        field_width(fonts, kTickRoom),
        button_width(fonts, words.run),
        button_width(fonts, words.editor),
        button_width(fonts, words.reload),
    };
    const auto row_end = [&](int32_t row) {
        return row == 1
                   ? dock_width - kit::mini_title_inset - kit::mini_button_side - kit::mini_mark_gap
                   : dock_width - kit::mini_title_inset;
    };
    int32_t clock_rows = 1;
    int32_t clock_text_x = 0;
    const std::vector<Flowed> clock_places = flow(
        clock_widths,
        kit::mini_title_inset + kit::grip_width + kit::mini_mark_gap,
        row_end(1),
        kit::mini_title_inset,
        row_end(2),
        clock_rows,
        clock_text_x
    );
    if (row_end(clock_rows) - clock_text_x < kLeastClock) {
        ++clock_rows;
        clock_text_x = kit::mini_title_inset;
    }
    const int32_t clock_text_row = clock_rows - 1;
    const int32_t strip_height = clock_height * clock_rows;

    // The console's filters, each kind, every seat and each seat, flow
    // along rows after its title: the first on its title band, the rest
    // under it from the title's inset. The dock keeps room for them and
    // least_console_lines lines while the console shows.
    const bool dock_open = !collapsed(LabPanel::dock);
    const bool console_open = dock_open && !collapsed(LabPanel::console);
    const bool timeline_open = dock_open && !collapsed(LabPanel::timeline);
    const int32_t share = memory.console_share > 0 ? memory.console_share : console_share;
    const int32_t console_strip = title_width(fonts, words.console) + kStripRoom;
    const int32_t timeline_strip = title_width(fonts, words.timeline) + kStripRoom;
    const int32_t console_width =
        timeline_open ? (dock_width - margin) * share / 100 : dock_width - timeline_strip - margin;
    std::vector<int32_t> filter_widths;
    for (std::size_t kind = 0; kind < brain_lab_line_kinds; ++kind)
        filter_widths.push_back(filter_width(fonts, words.kinds[kind]));
    filter_widths.push_back(filter_width(fonts, words.all_seats));
    for (std::size_t seat = 0; seat < laid.seats; ++seat)
        filter_widths.push_back(
            kit::mini_filter_width(fonts, std::to_string(seat + 1), true) + kFitSlack
        );
    const int32_t console_title_width = title_width(fonts, words.console);
    int32_t filter_rows = 1;
    int32_t filters_end = 0;
    const std::vector<Flowed> filter_places = flow(
        filter_widths,
        kit::mini_title_inset + console_title_width + kit::mini_mark_gap,
        console_width - kit::mini_title_inset - kit::mini_button_side - kit::mini_mark_gap,
        kit::mini_title_inset,
        console_width - 1 - kit::mini_title_inset,
        filter_rows,
        filters_end
    );
    const int32_t least_console = strip_height + kGap + filter_rows * kit::mini_title_height +
                                  least_console_lines * row_height + 1;

    // The dock: half of what the seat bar leaves, from least_dock to
    // most_dock, or the height a person dragged it to; the clock strip alone
    // while it is collapsed, and the strip and the two title bands while both
    // its panels are.
    const int32_t left_over = size.y - bottom_of(laid.seat_bar) - 2 * margin;
    int32_t dock_height = std::clamp(left_over / 2, least_dock, most_dock);
    if (memory.dock_height > 0)
        dock_height = std::clamp(
            memory.dock_height, least_dock, std::max(left_over * most_dock_share / 100, least_dock)
        );
    if (console_open)
        dock_height = std::max(dock_height, least_console);
    if (!dock_open)
        dock_height = strip_height;
    else if (!console_open && !timeline_open)
        dock_height = strip_height + kGap + kit::mini_title_height;
    dock_height = std::max(std::min(dock_height, left_over), int32_t{0});
    laid.dock = {margin, size.y - margin - dock_height, inner, dock_height};

    // The unit inspector: a column at the right, from under the seat bar,
    // or a window at its place. Where the dock keeps least_dock_width
    // beside the column, it runs down to the bottom and the dock narrows;
    // elsewhere it stops above the dock.
    if (inspector) {
        const int32_t width = inspector_width;
        const int32_t top = bottom_of(laid.seat_bar) + margin;
        const int32_t least_height =
            kit::mini_title_height + row_height * least_inspector_rows + kit::mini_foot_height + 1;
        kit::Rect column{};
        bool beside = false;
        if (inspector_beside) {
            column = {right_of(laid.seat_bar) - width, top, width, bottom_of(laid.dock) - top};
            beside = true;
        } else if (laid.dock.y - margin - top >= least_height) {
            column = {right_of(laid.seat_bar) - width, top, width, laid.dock.y - margin - top};
        }
        if (memory.inspector_place) {
            kit::Point extent = memory.inspector_size;
            if (extent.x <= 0 || extent.y <= 0)
                extent = {
                    column.width > 0 ? column.width : least_inspector,
                    column.height > 0 ? column.height : std::max(size.y / 2, least_height)
                };
            extent = {std::min(extent.x, size.x), std::min(extent.y, size.y)};
            laid.inspector = rect_at(size, extent, *memory.inspector_place);
            laid.inspector_floats = true;
        } else if (column.width > 0) {
            laid.inspector = column;
            // A collapsed column leaves the dock its width.
            if (beside && inspector_open)
                laid.dock.width = inner - width - margin;
        }
    }
    if (laid.inspector.width > 0) {
        laid.inspector_window =
            kit::mini_window_parts(laid.inspector, {true, true, true, true}, !inspector_open);
        const kit::MiniWindowParts& parts = laid.inspector_window;
        laid.inspector = parts.frame;
        laid.inspector_close = parts.close;
        laid.inspector_title = {
            parts.frame.x,
            parts.frame.y,
            std::max(parts.collapse.x - kit::mini_button_gap - parts.frame.x, int32_t{0}),
            parts.title_bar.height
        };
        laid.inspector_rows = parts.body;
        laid.inspector_row_count =
            static_cast<std::size_t>(std::max(parts.body.height, int32_t{0}) / row_height);
    }

    // The editor: between the seat bar and the dock, left of the inspector.
    if (editor) {
        const int32_t top = bottom_of(laid.seat_bar) + margin;
        const int32_t bottom = laid.dock.y - margin;
        const bool docked_beside = laid.inspector.width > 0 && !laid.inspector_floats;
        const int32_t right = docked_beside ? laid.inspector.x - margin : right_of(laid.seat_bar);
        const int32_t width = right - margin;
        // The title bar, the lines, the status line and the gaps between.
        const int32_t least_height =
            kit::mini_title_height + 1 + row_height * (least_editor_rows + 1) + 2 * kTextGap;
        const int32_t files_width =
            std::clamp(width * editor_files_share / 100, least_editor_files, most_editor_files);
        const int32_t numbers_width = small_width(fonts, kNumberRoom) + 2 * kCellPadding;
        if (bottom - top >= least_height &&
            width >= files_width + editor_gutter_width + numbers_width + least_editor_files)
            laid.editor = {margin, top, width, bottom - top};
    }
    if (laid.editor.width > 0) {
        const bool editor_open = !collapsed(LabPanel::editor);
        laid.editor_window =
            kit::mini_window_parts(laid.editor, {true, true, false, false}, !editor_open);
        laid.editor = laid.editor_window.frame;
        const kit::Rect& panel = laid.editor;
        laid.editor_close = laid.editor_window.close;
        // The title band, its controls from the right: the window's own,
        // save, next, previous, the find field and its label.
        int32_t button_x = laid.editor_window.collapse.x - kit::mini_mark_gap;
        const int32_t band_control_top =
            panel.y + (kit::mini_title_height - kit::mini_control_height) / 2;
        const auto title_part = [&](int32_t width) {
            button_x -= width;
            const kit::Rect part{button_x, band_control_top, width, kit::mini_control_height};
            button_x -= kGap;
            return part;
        };
        laid.editor_save = title_part(button_width(fonts, words.save));
        laid.editor_next = title_part(button_width(fonts, words.next));
        laid.editor_previous = title_part(button_width(fonts, words.previous));
        laid.editor_find = title_part(editor_find_width);
        laid.editor_find_label = title_part(small_width(fonts, words.find) + kCellPadding);
        const int32_t title_x = panel.x + kit::mini_title_inset;
        laid.editor_title = {
            title_x, panel.y, std::max(button_x - title_x, int32_t{0}), kit::mini_title_height
        };
        if (editor_open) {
            // The status line along the bottom; the files, the gutter, the
            // numbers and the lines between.
            const kit::Rect& body = laid.editor_window.body;
            laid.editor_status = {body.x, bottom_of(body) - row_height, body.width, row_height};
            const int32_t body_y = body.y + kTextGap;
            int32_t lines_bottom = laid.editor_status.y - kTextGap;
            // A suspended brain's choices, over the status line, where the
            // lines keep least_editor_rows above them: the buttons at the
            // right, from Let the engine play to Reload and continue, and
            // the seat they act on at the left.
            const int32_t band_top = lines_bottom - kit::mini_title_height;
            if (choices && band_top - kTextGap - body_y >= row_height * least_editor_rows) {
                laid.editor_choices = {body.x, band_top, body.width, kit::mini_title_height};
                int32_t choice_x = right_of(body) - kBodyInset;
                const int32_t choice_top =
                    band_top + (kit::mini_title_height - kit::mini_control_height) / 2;
                // Where the three do not fit at their words' widths, they
                // share the band's width, their words shortened.
                const int32_t room = std::max(body.width - 2 * kBodyInset - 2 * kGap, int32_t{3});
                const bool shared = button_width(fonts, words.reload_continue) +
                                        button_width(fonts, words.continue_on) +
                                        button_width(fonts, words.engine_plays) >
                                    room;
                const auto choice_part = [&](std::string_view text) {
                    const int32_t width = shared ? room / 3 : button_width(fonts, text);
                    choice_x -= width;
                    const kit::Rect part{choice_x, choice_top, width, kit::mini_control_height};
                    choice_x -= kGap;
                    return part;
                };
                laid.editor_engine = choice_part(words.engine_plays);
                laid.editor_continue = choice_part(words.continue_on);
                laid.editor_reload_continue = choice_part(words.reload_continue);
                laid.editor_choice_label = {
                    body.x + kBodyInset,
                    band_top,
                    std::max(choice_x - body.x - kBodyInset, int32_t{0}),
                    kit::mini_title_height
                };
                lines_bottom = band_top - kTextGap;
            }
            const int32_t body_height = std::max(lines_bottom - body_y, int32_t{0});
            const int32_t files_width = std::clamp(
                body.width * editor_files_share / 100, least_editor_files, most_editor_files
            );
            laid.editor_files = {body.x, body_y, files_width, body_height};
            laid.editor_file_rows = static_cast<std::size_t>(body_height / row_height);
            laid.editor_gutter = {
                right_of(laid.editor_files) + margin, body_y, editor_gutter_width, body_height
            };
            laid.editor_numbers = {
                right_of(laid.editor_gutter),
                body_y,
                small_width(fonts, kNumberRoom) + 2 * kCellPadding,
                body_height
            };
            laid.editor_text = {
                right_of(laid.editor_numbers),
                body_y,
                std::max(right_of(body) - right_of(laid.editor_numbers), int32_t{0}),
                body_height
            };
            laid.editor_rows = static_cast<std::size_t>(body_height / row_height);
        }
    }
    // The fold marks between the breakpoints and the numbers, and the
    // scroll bar at the lines' right.
    if (laid.editor_text.width > editor_fold_width + editor_scroll_width) {
        laid.editor_folds = {
            right_of(laid.editor_gutter),
            laid.editor_text.y,
            editor_fold_width,
            laid.editor_text.height
        };
        laid.editor_numbers.x += editor_fold_width;
        laid.editor_text.x += editor_fold_width;
        laid.editor_text.width -= editor_fold_width + editor_scroll_width;
        laid.editor_scroll = {
            right_of(laid.editor_text),
            laid.editor_text.y,
            editor_scroll_width,
            laid.editor_text.height
        };
    }

    // The clock strip: the grip that resizes the dock, pause, step, the
    // run-to field and its button, the editor and reload, the tick, and the
    // button that collapses the dock under it.
    // The strip's buttons lie on its first row; a second row, where there
    // is one, holds the clock's line.
    laid.clock = {laid.dock.x, laid.dock.y, laid.dock.width, strip_height};
    laid.clock_window = strip_parts(
        {laid.dock.x, laid.dock.y, laid.dock.width, clock_height}, {true, false, true, false}
    );
    laid.clock_window.frame.height = strip_height;
    laid.clock_window.title_bar.height = strip_height;
    const auto clock_part = [&](std::size_t index) {
        const Flowed place = clock_places[index];
        return kit::Rect{
            laid.dock.x + place.x,
            laid.dock.y + place.row * clock_height + (clock_height - kit::mini_control_height) / 2,
            clock_widths[index],
            kit::mini_control_height
        };
    };
    laid.pause = clock_part(0);
    laid.step = clock_part(1);
    laid.ignore_pauses = clock_part(2);
    laid.stop_on_errors = clock_part(3);
    laid.run_to_label = clock_part(4);
    laid.run_to = clock_part(5);
    laid.run = clock_part(6);
    laid.editor_open = clock_part(7);
    laid.reload = clock_part(8);
    laid.clock_text = {
        laid.dock.x + clock_text_x,
        laid.dock.y + clock_text_row * clock_height,
        std::max(row_end(clock_text_row + 1) - clock_text_x, int32_t{0}),
        clock_height
    };

    // The console on the left and the timeline on the right, each a window
    // whose title bar is a strip at the dock's top while it is collapsed.
    const int32_t body_top = laid.dock.y + strip_height + kGap;
    const int32_t body_height = std::max(bottom_of(laid.dock) - body_top, int32_t{0});
    if (dock_open) {
        if (console_open && timeline_open) {
            laid.console = {laid.dock.x, body_top, console_width, body_height};
            laid.dock_split = {right_of(laid.console), body_top, margin, body_height};
        } else if (console_open) {
            laid.console = {laid.dock.x, body_top, console_width, body_height};
        } else {
            laid.console = {laid.dock.x, body_top, console_strip, kit::mini_title_height};
        }
        const int32_t timeline_x = right_of(laid.console) + margin;
        laid.timeline_window = kit::mini_window_parts(
            timeline_open
                ? kit::
                      Rect{timeline_x, body_top, std::max(right_of(laid.dock) - timeline_x, int32_t{0}), body_height}
                : kit::
                      Rect{right_of(laid.dock) - timeline_strip, body_top, timeline_strip, kit::mini_title_height},
            {},
            !timeline_open
        );
        laid.console_window = kit::mini_window_parts(laid.console, {}, !console_open);
    }

    // The console's filters where they flowed, and its lines under them.
    if (console_open) {
        const kit::MiniWindowParts& parts = laid.console_window;
        laid.console_title = {
            parts.title.x, parts.title.y, console_title_width, parts.title.height
        };
        const auto filter_part = [&](std::size_t index) {
            const Flowed place = filter_places[index];
            return kit::Rect{
                laid.console.x + place.x,
                parts.title_bar.y + place.row * kit::mini_title_height +
                    (kit::mini_title_height - kit::mini_control_height) / 2,
                filter_widths[index],
                kit::mini_control_height
            };
        };
        for (std::size_t kind = 0; kind < brain_lab_line_kinds; ++kind)
            laid.kind_filters[kind] = filter_part(kind);
        laid.all_seats = filter_part(brain_lab_line_kinds);
        for (std::size_t seat = 0; seat < laid.seats; ++seat)
            laid.seat_filters.push_back(filter_part(brain_lab_line_kinds + 1 + seat));
        const int32_t lines_top = parts.title_bar.y + filter_rows * kit::mini_title_height;
        laid.lines = {
            parts.body.x,
            lines_top,
            parts.body.width,
            std::max(bottom_of(parts.body) - lines_top, int32_t{0})
        };
        laid.line_rows = static_cast<std::size_t>(laid.lines.height / row_height);
    } else {
        laid.seat_filters.assign(laid.seats, kit::Rect{});
    }

    // The timeline: the marks' strip, then the graphs one under another.
    if (timeline_open) {
        const kit::Rect& body = laid.timeline_window.body;
        laid.timeline = {
            body.x + 1,
            body.y + 1,
            std::max(body.width - 2, int32_t{0}),
            std::max(body.height - 1, int32_t{0})
        };
        laid.marks = {laid.timeline.x, laid.timeline.y, laid.timeline.width, marks_height};
        const int32_t graphs_top = bottom_of(laid.marks) + kGraphGap;
        const int32_t graphs_room = std::max(bottom_of(laid.timeline) - graphs_top, int32_t{0});
        const int32_t graph_height = std::max(
            (graphs_room - kGraphGap * static_cast<int32_t>(graph_count - 1)) /
                static_cast<int32_t>(graph_count),
            int32_t{0}
        );
        for (std::size_t graph = 0; graph < graph_count; ++graph)
            laid.graphs[graph] = {
                laid.timeline.x,
                graphs_top + static_cast<int32_t>(graph) * (graph_height + kGraphGap),
                laid.timeline.width,
                graph_height
            };
    }

    // The controls, the small ones first so a press finds them before the areas.
    kit::DisplayList& list = laid.list;
    const auto button = [&](kit::ControlId id,
                            const kit::Rect& rect,
                            std::string_view name,
                            std::string_view text) {
        add_control(
            list, id, rect, kit::ControlKind::button, screen + "." + std::string(name), text
        );
    };
    const auto handle = [&](kit::ControlId id,
                            const kit::Rect& rect,
                            std::string_view name,
                            std::string_view text) {
        add_control(list, id, rect, kit::ControlKind::area, screen + "." + std::string(name), text);
    };
    button(
        seats_collapse,
        laid.seat_window.collapse,
        "seats.collapse",
        seats_open ? words.collapse : words.expand
    );
    handle(dock_grip, laid.clock_window.grip, "dock.grip", words.resize);
    button(
        dock_collapse,
        laid.clock_window.collapse,
        "dock.collapse",
        dock_open ? words.collapse : words.expand
    );
    button(pause_button, laid.pause, "pause", words.pause);
    button(step_button, laid.step, "step", words.step);
    add_control(
        list,
        ignore_pauses_box,
        laid.ignore_pauses,
        kit::ControlKind::toggle,
        screen + ".ignore-pauses",
        words.ignore_pauses
    );
    add_control(
        list,
        stop_on_errors_box,
        laid.stop_on_errors,
        kit::ControlKind::toggle,
        screen + ".stop-on-errors",
        words.stop_on_errors
    );
    add_control(
        list,
        run_to_field,
        laid.run_to,
        kit::ControlKind::text_field,
        screen + ".run-to",
        words.run_to
    );
    button(run_button, laid.run, "run", words.run);
    button(editor_button, laid.editor_open, "editor", words.editor);
    button(reload_button, laid.reload, "reload", words.reload);
    if (dock_open) {
        button(
            console_collapse,
            laid.console_window.collapse,
            "console.collapse",
            console_open ? words.collapse : words.expand
        );
        button(
            timeline_collapse,
            laid.timeline_window.collapse,
            "timeline.collapse",
            timeline_open ? words.collapse : words.expand
        );
    }
    if (laid.inspector.width > 0) {
        button(
            inspector_collapse,
            laid.inspector_window.collapse,
            "inspector.collapse",
            inspector_open ? words.collapse : words.expand
        );
        button(inspector_close, laid.inspector_close, "inspector.close", words.inspector.close);
    }
    if (laid.editor.width > 0) {
        button(
            editor_collapse,
            laid.editor_window.collapse,
            "editor.collapse",
            collapsed(LabPanel::editor) ? words.expand : words.collapse
        );
        add_control(
            list,
            editor_find,
            laid.editor_find,
            kit::ControlKind::text_field,
            screen + ".editor.find",
            words.find
        );
        button(editor_previous, laid.editor_previous, "editor.previous", words.previous);
        button(editor_next, laid.editor_next, "editor.next", words.next);
        button(editor_save, laid.editor_save, "editor.save", words.save);
        button(editor_close, laid.editor_close, "editor.close", words.inspector.close);
        if (laid.editor_choices.width > 0) {
            button(
                editor_reload_continue,
                laid.editor_reload_continue,
                "editor.reload-continue",
                words.reload_continue
            );
            button(editor_continue, laid.editor_continue, "editor.continue", words.continue_on);
            button(editor_engine, laid.editor_engine, "editor.engine", words.engine_plays);
        }
    }
    if (console_open) {
        for (std::size_t kind = 0; kind < brain_lab_line_kinds; ++kind)
            add_control(
                list,
                static_cast<kit::ControlId>(kind_filter + static_cast<int32_t>(kind)),
                laid.kind_filters[kind],
                kit::ControlKind::toggle,
                screen + ".kind." + std::string(kind_word(static_cast<BrainLabLineKind>(kind))),
                words.kinds[kind]
            );
        button(all_seats_filter, laid.all_seats, "seats.all", words.all_seats);
        for (std::size_t seat = 0; seat < laid.seats; ++seat)
            add_control(
                list,
                static_cast<kit::ControlId>(seat_filter + static_cast<int32_t>(seat)),
                laid.seat_filters[seat],
                kit::ControlKind::toggle,
                screen + ".seats." + std::to_string(seat + 1),
                std::to_string(seat + 1)
            );
    }
    button(whole_map, laid.whole_map, "whole-map", words.whole_map);
    for (std::size_t seat = 0; seat < laid.rows.size(); ++seat)
        add_control(
            list,
            static_cast<kit::ControlId>(seat_row + static_cast<int32_t>(seat)),
            laid.rows[seat],
            kit::ControlKind::list_item,
            screen + ".seat." + std::to_string(seat + 1),
            std::to_string(seat + 1)
        );
    if (console_open)
        handle(console_area, laid.lines, "console", words.console);
    handle(dock_split, laid.dock_split, "dock.split", words.resize);
    handle(clock_state, laid.clock_text, "clock", {});
    if (timeline_open)
        handle(timeline_area, laid.timeline, "timeline", words.timeline);
    if (laid.inspector.width > 0) {
        handle(inspector_area, laid.inspector_title, "inspector", words.inspector.inspector);
        handle(inspector_resize, laid.inspector_window.resize, "inspector.resize", words.resize);
    }
    if (laid.editor.width > 0) {
        handle(editor_files, laid.editor_files, "editor.files", words.editor);
        if (laid.editor_text.width > 0)
            handle(
                editor_text,
                {laid.editor_numbers.x,
                 laid.editor_text.y,
                 right_of(laid.editor_text) - laid.editor_numbers.x,
                 laid.editor_text.height},
                "editor.text",
                words.editor
            );
    }
    if (laid.editor.width > 0 && laid.editor_folds.width > 0) {
        add_control(
            list,
            editor_folds,
            laid.editor_folds,
            kit::ControlKind::area,
            screen + ".editor.folds",
            words.editor
        );
        add_control(
            list,
            editor_scroll,
            laid.editor_scroll,
            kit::ControlKind::scroll_bar,
            screen + ".editor.scroll",
            words.editor
        );
    }
    return laid;
}

kit::Rect docked_inspector(const Layout& layout) {
    if (layout.size.x <= 0)
        return {};
    Memory docked = layout.memory;
    docked.inspector_place.reset();
    docked.collapsed[static_cast<std::size_t>(LabPanel::inspector)] = false;
    // The column depends on the seat bar and the dock alone: no words or
    // fonts change it.
    const Layout column = lay_out(layout.size, layout.seats, Words{}, nullptr, true, false, docked);
    return column.inspector;
}

bool covers(const Layout& layout, kit::Point at) noexcept {
    return kit::contains(layout.seat_bar, at) || kit::contains(layout.clock, at) ||
           kit::contains(layout.console_window.frame, at) ||
           kit::contains(layout.timeline_window.frame, at) ||
           kit::contains(layout.dock_split, at) || kit::contains(layout.inspector, at) ||
           kit::contains(layout.editor, at);
}

std::optional<std::size_t>
editor_file_at(const Layout& layout, const BrainLabEditor& editor, kit::Point at) noexcept {
    if (!kit::contains(layout.editor_files, at))
        return std::nullopt;
    const std::size_t row = static_cast<std::size_t>((at.y - layout.editor_files.y) / row_height);
    if (row >= layout.editor_file_rows)
        return std::nullopt;
    const std::size_t index = editor.files_skip + row;
    if (index >= editor.files.size())
        return std::nullopt;
    return index;
}

std::vector<ConsoleRow>
console_rows(const Layout& layout, const View& view, const kit::Fonts* fonts) {
    std::vector<ConsoleRow> rows;
    if (view.streams == nullptr || layout.line_rows == 0)
        return rows;
    const std::vector<const BrainLabLine*> lines = view.streams->lines(
        view.console_seats, view.console_kinds, view.console_skip, layout.line_rows
    );
    const kit::Measure measure = [fonts](std::string_view text) {
        return small_width(fonts, text);
    };
    const int32_t text_x =
        kBodyInset + kTickWidth + kCellPadding + kSwatchWidth + 1 + kSeatNumberWidth;
    // From the newest line up, each whole, until the rows are full.
    std::vector<std::vector<ConsoleRow>> wrapped;
    std::size_t used = 0;
    for (auto line = lines.rbegin(); line != lines.rend(); ++line) {
        const int32_t room =
            layout.lines.width - text_x - ((*line)->traceback ? kTracebackIndent : 0) - kBodyInset;
        std::vector<std::string> pieces =
            kit::wrap(brain_lab_shown_text(**line), std::max(room, kCharacterGuess), measure);
        if (pieces.empty())
            pieces.emplace_back();
        if (used + pieces.size() > layout.line_rows) {
            // A line taller than the console shows its first rows alone.
            if (wrapped.empty()) {
                pieces.resize(layout.line_rows);
                used = layout.line_rows;
            } else {
                break;
            }
        } else {
            used += pieces.size();
        }
        std::vector<ConsoleRow> parts;
        for (std::size_t piece = 0; piece < pieces.size(); ++piece)
            parts.push_back({*line, std::move(pieces[piece]), piece == 0});
        wrapped.push_back(std::move(parts));
        if (used >= layout.line_rows)
            break;
    }
    for (auto line = wrapped.rbegin(); line != wrapped.rend(); ++line)
        for (ConsoleRow& row : *line)
            rows.push_back(std::move(row));
    return rows;
}

const BrainLabLine*
console_line_at(const Layout& layout, const View& view, kit::Point at, const kit::Fonts* fonts) {
    if (view.streams == nullptr || layout.line_rows == 0 || !kit::contains(layout.lines, at))
        return nullptr;
    const std::size_t row = static_cast<std::size_t>((at.y - layout.lines.y) / row_height);
    const std::vector<ConsoleRow> shown = console_rows(layout, view, fonts);
    return row < shown.size() ? shown[row].line : nullptr;
}

std::optional<uint32_t>
timeline_tick_at(const Layout& layout, const View& view, kit::Point at) noexcept {
    if (view.streams == nullptr || !kit::contains(layout.timeline, at))
        return std::nullopt;
    const BrainLabStreams& streams = *view.streams;
    const uint32_t first = streams.first_tick();
    const uint32_t last = streams.last_tick();
    if (last < first || streams.timeline(0).empty())
        return std::nullopt;
    // A mark in the marks' strip within three points takes its own tick.
    constexpr int32_t reach = 3;
    if (kit::contains(layout.marks, at)) {
        std::optional<uint32_t> nearest;
        int32_t best = reach + 1;
        for (const BrainLabMark& mark : streams.marks()) {
            if (mark.seat >= layout.seats || (view.console_seats & (1U << mark.seat)) == 0)
                continue;
            const int32_t away = std::abs(tick_column(layout.marks, first, last, mark.tick) - at.x);
            if (away < best) {
                best = away;
                nearest = mark.tick;
            }
        }
        if (nearest)
            return nearest;
    }
    // Elsewhere the column's tick: tick_column turned round.
    const kit::Rect& span = layout.marks;
    if (span.width <= 1 || last == first)
        return first;
    const int64_t along = std::clamp<int64_t>(at.x - span.x, 0, span.width - 1);
    const uint64_t ticks = static_cast<uint64_t>(last - first);
    return first + static_cast<uint32_t>(
                       (static_cast<uint64_t>(along) * ticks + (span.width - 1) / 2) /
                       static_cast<uint64_t>(span.width - 1)
                   );
}

std::vector<BrainLabRow> inspector_rows(const View& view, const Words& words) {
    if (view.unit == nullptr || view.unit->id == 0)
        return {};
    static const std::deque<BrainLabLine> none;
    const std::string_view owner = view.unit->owner < view.seats.size()
                                       ? std::string_view(view.seats[view.unit->owner].name)
                                       : std::string_view();
    return brain_lab_inspector_rows(
        *view.unit,
        owner,
        view.streams != nullptr ? view.streams->unit_orders(view.unit->id) : none,
        words.inspector
    );
}

std::vector<BrainLabRow> inspector_lines(const View& view, const Words& words) {
    std::vector<BrainLabRow> rows = inspector_rows(view, words);
    std::erase_if(rows, [&view](const BrainLabRow& row) {
        return row.tone != BrainLabRowTone::heading &&
               (view.collapsed_sections & brain_lab_section_bit(row.section)) != 0;
    });
    return rows;
}

std::optional<std::size_t>
inspector_line_at(const Layout& layout, const View& view, const Words& words, kit::Point at) {
    if (!kit::contains(layout.inspector_rows, at))
        return std::nullopt;
    const std::size_t row = static_cast<std::size_t>((at.y - layout.inspector_rows.y) / row_height);
    if (row >= layout.inspector_row_count)
        return std::nullopt;
    const std::size_t index = view.inspector_skip + row;
    if (index >= inspector_lines(view, words).size())
        return std::nullopt;
    return index;
}

std::vector<kit::Control>
section_controls(const Layout& layout, const View& view, const Words& words) {
    std::vector<kit::Control> controls;
    const kit::Rect& area = layout.inspector_rows;
    if (area.width <= 0 || area.height <= 0)
        return controls;
    const std::vector<BrainLabRow> rows = inspector_lines(view, words);
    const std::size_t skip = std::min(view.inspector_skip, rows.size());
    const std::size_t shown = std::min(rows.size() - skip, layout.inspector_row_count);
    for (std::size_t index = skip; index < skip + shown; ++index) {
        const BrainLabRow& row = rows[index];
        if (row.tone != BrainLabRowTone::heading)
            continue;
        kit::Control control;
        control.id = section_header + static_cast<int32_t>(row.section);
        control.rect = {
            area.x,
            area.y + static_cast<int32_t>(index - skip) * row_height,
            area.width - kit::mini_scroll_width,
            row_height
        };
        control.kind = kit::ControlKind::list_item;
        control.name = std::string(screen_name) + ".inspector.section." +
                       std::string(brain_lab_section_word(row.section));
        control.text = row.label;
        control.expanded = (view.collapsed_sections & brain_lab_section_bit(row.section)) == 0;
        controls.push_back(std::move(control));
    }
    return controls;
}

std::string tip_text(
    const Layout& layout,
    const View& view,
    const Words& words,
    const kit::Fonts* fonts,
    kit::Point at
) {
    if (!covers(layout, at))
        return {};
    // A handle or a window's button: what it does.
    switch (kit::hit(layout.list, at)) {
    case seats_collapse:
    case dock_collapse:
    case console_collapse:
    case timeline_collapse:
    case inspector_collapse:
    case editor_collapse:
        for (const kit::Control& control : layout.list.controls)
            if (kit::contains(control.rect, at))
                return control.text;
        return {};
    case inspector_area:
        return words.move;
    case dock_grip:
    case dock_split:
    case inspector_resize:
        return words.resize;
    default:
        break;
    }
    // The clock's line, where it was shortened.
    if (kit::contains(layout.clock_text, at) &&
        small_width(fonts, view.clock) > layout.clock_text.width)
        return view.clock;
    // The editor's status line, where it was shortened; a row listed over
    // its lines, and an error's line, their whole words.
    if (view.editor != nullptr) {
        const BrainLabEditor& editor = *view.editor;
        if (kit::contains(layout.editor_status, at))
            return small_width(fonts, editor.status) > layout.editor_status.width / 2
                       ? editor.status
                       : std::string();
        if (const std::optional<std::size_t> row = editor_listed_at(layout, editor, at))
            return brain_lab_listed(editor)[*row].text;
        const BrainLabBuffer* buffer = brain_lab_current(editor);
        if (const std::optional<kit::AreaPlace> place = editor_place(layout, editor, at, fonts);
            place && buffer != nullptr)
            for (const BrainLabSuspend& error : editor.errors)
                if ((view.editor_seats & (1U << error.seat)) != 0 && error.path == buffer->path &&
                    error.line > 0 && static_cast<std::size_t>(error.line) == place->line + 1)
                    return error.message;
    }
    // The instructions column: what it counts.
    const kit::Rect& instructions = layout.columns[static_cast<std::size_t>(Column::instructions)];
    if (at.x >= instructions.x && at.x < right_of(instructions) &&
        kit::contains(layout.seat_bar, at)) {
        std::string tip = words.instructions_tip;
        constexpr std::string_view ticks = "{ticks}";
        const std::size_t mark = tip.find(ticks);
        if (mark != std::string::npos)
            tip.replace(mark, ticks.size(), std::to_string(BrainLabStreams::instruction_window));
        return tip;
    }
    // A seat's name, where it was shortened.
    for (std::size_t seat = 0; seat < layout.rows.size() && seat < view.seats.size(); ++seat)
        if (kit::contains(layout.rows[seat], at) && at.x < right_of(layout.name_column)) {
            const int32_t room = layout.name_column.width - kNameLeft - 1;
            return small_width(fonts, view.seats[seat].name) > room ? view.seats[seat].name
                                                                    : std::string();
        }
    // An inspector row, where its label or value was shortened.
    if (const std::optional<std::size_t> index = inspector_line_at(layout, view, words, at)) {
        const std::vector<BrainLabRow> rows = inspector_lines(view, words);
        const BrainLabRow& row = rows[*index];
        if (row.tone == BrainLabRowTone::heading)
            return {};
        const kit::Measure measure = [fonts](std::string_view text) {
            return small_width(fonts, text);
        };
        const kit::Rect& area = layout.inspector_rows;
        const int32_t room = area.width - 2 * kBodyInset;
        const int32_t label_width = label_widths(rows, measure, room)[*index];
        const int32_t value_room = room - label_width - (label_width > 0 ? kLabelGap : 0);
        const bool label_cut =
            measure(row.label) > (row.tone == BrainLabRowTone::gone ? room : label_width);
        const bool value_cut = measure(row.value) > value_room;
        if (!label_cut && !value_cut)
            return {};
        if (row.value.empty())
            return row.label;
        if (row.label.empty())
            return row.value;
        std::string tip = words.label_value;
        for (const auto& [mark, text] :
             {std::pair<std::string_view, std::string_view>{"{label}", row.label},
              std::pair<std::string_view, std::string_view>{"{value}", row.value}}) {
            const std::size_t found = tip.find(mark);
            if (found != std::string::npos)
                tip.replace(found, mark.size(), text);
        }
        return tip;
    }
    return {};
}

void draw(const kit::Canvas& canvas, const Layout& layout, const View& view, const Words& words) {
    if (layout.seat_bar.width <= 0)
        return;
    const BrainLabStreams* streams = view.streams;
    // The timeline first, before the other panels' text: its graphs fill
    // many columns, and each fill walks the text drawn before it in a build
    // with checks.
    draw_timeline(canvas, layout, view, words);

    // The seat bar: a window whose title bar is its heading row.
    kit::MiniWindowLook seat_look;
    seat_look.collapsed = layout.memory.collapsed[static_cast<std::size_t>(LabPanel::seats)];
    seat_look.collapse_hovered = view.hovered == seats_collapse;
    kit::draw_mini_window(canvas, layout.seat_window, seat_look);
    draw_title(canvas, layout.seats_title, words.seats);
    draw_filter_face(
        canvas, layout.whole_map, words.whole_map, view.hovered == whole_map, view.viewed < 0
    );
    if (!seat_look.collapsed)
        for (std::size_t index = 0; index < column_count; ++index) {
            const kit::Rect& cell = layout.columns[index];
            draw_fit_text(
                canvas,
                {cell.x + kCellPadding - kFitSlack,
                 cell.y,
                 cell.width - 2 * kCellPadding + kFitSlack,
                 cell.height},
                words.columns[index],
                kit::Align::right,
                colour::hint
            );
        }

    // One row a seat.
    for (std::size_t seat = 0; seat < layout.rows.size(); ++seat) {
        const kit::Rect& row = layout.rows[seat];
        const bool viewed = view.viewed == static_cast<int32_t>(seat);
        const auto row_id = static_cast<int32_t>(seat_row + static_cast<int32_t>(seat));
        const kit::Rect face{row.x + 1, row.y, row.width - 2, row.height};
        // The seat whose view shows, as a nav list shows its open section:
        // the selected surface and the accent's marker at its left.
        if (viewed) {
            kit::blend_rect(canvas, face, colour::list_selected, kSolid);
            kit::blend_rect(
                canvas,
                {face.x, face.y + kMarkerInset, kMarkerWidth, face.height - 2 * kMarkerInset},
                colour::accent,
                kSolid
            );
        } else if (view.hovered == row_id) {
            kit::blend_rect(canvas, face, colour::hover, kSolid);
        }
        const BrainLabSeatTotals totals =
            streams != nullptr ? streams->totals(static_cast<uint8_t>(seat)) : BrainLabSeatTotals{};
        const kit::Colour ink = seat_colour(view, seat);
        kit::blend_rect(
            canvas,
            {row.x + kSwatchLeft, row.y + (row_height - kSwatchSide) / 2, kSwatchSide, kSwatchSide},
            ink,
            kSolid
        );
        const std::string_view name =
            seat < view.seats.size() ? std::string_view(view.seats[seat].name) : std::string_view();
        draw_fit_text(
            canvas,
            {row.x + kNameLeft, row.y, layout.name_column.width - kNameLeft - 1, row_height},
            name,
            kit::Align::left,
            totals.stopped || totals.suspended ? kStopColour
                                               : (viewed ? colour::text : colour::text_secondary)
        );
        for (std::size_t index = 0; index < column_count; ++index) {
            const kit::Rect& column = layout.columns[index];
            draw_fit_text(
                canvas,
                {column.x + kCellPadding - kFitSlack,
                 row.y,
                 column.width - 2 * kCellPadding + kFitSlack,
                 row_height},
                cell_text(totals, static_cast<Column>(index)),
                kit::Align::right,
                static_cast<Column>(index) == Column::refused && totals.refused > 0 ? kRefusalColour
                                                                                    : colour::text
            );
        }
        // A stop: a red dot under the seat bar's collapse button; a
        // suspend, an amber one while the brain waits.
        if (totals.stopped || totals.suspended) {
            const int32_t dot = row_height - 6;
            const kit::Rect& button = layout.seat_window.collapse;
            kit::blend_corner_rect(
                canvas,
                {button.x + (button.width - dot) / 2, row.y + 3, dot, dot},
                dot / 2,
                totals.stopped ? kStopColour : kSuspendedColour,
                kSolid
            );
        }
    }

    // The clock strip.
    if (layout.dock.height > 0) {
        // The strip shows a minus while the dock under it shows.
        kit::MiniWindowLook clock_look;
        clock_look.collapsed = layout.memory.collapsed[static_cast<std::size_t>(LabPanel::dock)];
        clock_look.grip_hovered = view.hovered == dock_grip;
        clock_look.collapse_hovered = view.hovered == dock_collapse;
        clock_look.dragged = view.dragged == dock_grip;
        kit::draw_mini_window(canvas, layout.clock_window, clock_look);
        // While the match is paused, Resume is the action offered: the accent's face.
        kit::MiniButtonLook pause_look;
        pause_look.text = view.paused ? words.resume : words.pause;
        pause_look.hovered = view.hovered == pause_button;
        pause_look.primary = view.paused;
        kit::draw_mini_button(canvas, layout.pause, pause_look);
        draw_button_face(canvas, layout.step, words.step, view.hovered == step_button, false);
        // Ignore pauses: a switch, on while the match runs past each pause, and its words.
        kit::draw_mini_switch(
            canvas,
            layout.ignore_pauses,
            words.ignore_pauses,
            view.ignore_pauses,
            view.hovered == ignore_pauses_box
        );
        // Stop on errors: on while an error suspends its brain for a choice.
        kit::draw_mini_switch(
            canvas,
            layout.stop_on_errors,
            words.stop_on_errors,
            view.stop_on_errors,
            view.hovered == stop_on_errors_box
        );
        draw_cut_text(
            canvas, layout.run_to_label, words.run_to, kit::Align::right, colour::text_secondary
        );
        kit::draw_mini_field(
            canvas,
            layout.run_to,
            view.run_to,
            view.run_to_focused,
            view.run_to_focused && view.run_to_selected,
            view.hovered == run_to_field
        );
        draw_button_face(canvas, layout.run, words.run, view.hovered == run_button, false);
        draw_button_face(
            canvas,
            layout.editor_open,
            words.editor,
            view.hovered == editor_button,
            layout.editor.width > 0
        );
        // Reload is the action offered while a brain's files changed, and
        // disabled otherwise.
        kit::MiniButtonLook reload_look;
        reload_look.text = words.reload;
        reload_look.hovered = view.hovered == reload_button;
        reload_look.primary = view.reload_offered;
        reload_look.enabled = view.reload_offered;
        kit::draw_mini_button(canvas, layout.reload, reload_look);
        draw_fit_text(
            canvas, layout.clock_text, view.clock, kit::Align::right, colour::text_secondary
        );
    }

    // The console: its title band with the first filters, more filters, and its lines.
    if (layout.console_window.frame.width > 0) {
        kit::MiniWindowLook console_look;
        console_look.collapsed =
            layout.memory.collapsed[static_cast<std::size_t>(LabPanel::console)];
        console_look.collapse_hovered = view.hovered == console_collapse;
        console_look.title = console_look.collapsed ? words.console : std::string();
        kit::draw_mini_window(canvas, layout.console_window, console_look);
        if (!console_look.collapsed) {
            draw_title(canvas, layout.console_title, words.console);
            for (std::size_t kind = 0; kind < brain_lab_line_kinds; ++kind)
                draw_filter_face(
                    canvas,
                    layout.kind_filters[kind],
                    words.kinds[kind],
                    view.hovered == kind_filter + static_cast<int32_t>(kind),
                    (view.console_kinds & (1U << kind)) != 0
                );
            const BrainLabSeats every = static_cast<BrainLabSeats>((1U << layout.seats) - 1U);
            draw_filter_face(
                canvas,
                layout.all_seats,
                words.all_seats,
                view.hovered == all_seats_filter,
                (view.console_seats & every) == every
            );
            for (std::size_t seat = 0; seat < layout.seat_filters.size(); ++seat) {
                kit::MiniFilterLook chip;
                chip.text = std::to_string(seat + 1);
                chip.hovered = view.hovered == seat_filter + static_cast<int32_t>(seat);
                chip.on = (view.console_seats & (1U << seat)) != 0;
                chip.swatch = seat_colour(view, seat);
                kit::draw_mini_filter(canvas, layout.seat_filters[seat], chip);
            }

            // The console's lines, oldest at the top, each wrapped to the
            // width, on an opaque well that drops the text under it from a
            // build with checks' text-fit records.
            kit::fill_rect(canvas, layout.lines, colour::well);
            if (streams != nullptr && layout.line_rows > 0) {
                const kit::Canvas inside = kit::clipped(canvas, layout.lines);
                int32_t row_y = layout.lines.y;
                for (const ConsoleRow& row : console_rows(layout, view, canvas.fonts)) {
                    const BrainLabLine& line = *row.line;
                    const int32_t x = layout.lines.x + kBodyInset;
                    const int32_t swatch_x = x + kTickWidth + kCellPadding;
                    if (row.first) {
                        kit::box_text(
                            inside,
                            kit::FontRole::small,
                            std::to_string(line.tick),
                            {x, row_y, kTickWidth, row_height},
                            kit::Align::right,
                            colour::hint
                        );
                        kit::blend_rect(
                            inside,
                            {swatch_x, row_y + 2, kSwatchWidth, row_height - 4},
                            seat_colour(view, line.seat),
                            kSolid
                        );
                        kit::box_text(
                            inside,
                            kit::FontRole::small,
                            std::to_string(line.seat + 1),
                            {swatch_x + kSwatchWidth + 1, row_y, kSeatNumberWidth, row_height},
                            kit::Align::left,
                            colour::hint
                        );
                    }
                    const int32_t text_x = swatch_x + kSwatchWidth + 1 + kSeatNumberWidth +
                                           (line.traceback ? kTracebackIndent : 0);
                    kit::box_text(
                        inside,
                        kit::FontRole::small,
                        row.text,
                        {text_x,
                         row_y,
                         std::max(right_of(layout.lines) - text_x, int32_t{0}),
                         row_height},
                        kit::Align::left,
                        line_colour(line.kind)
                    );
                    row_y += row_height;
                }
                if (view.console_skip > 0) {
                    const std::size_t total =
                        streams->count(view.console_seats, view.console_kinds);
                    const std::size_t newest = std::min(view.console_skip, total);
                    kit::draw_mini_scroll(
                        canvas,
                        layout.lines,
                        total - newest - std::min(layout.line_rows, total - newest),
                        layout.line_rows,
                        total
                    );
                    draw_fit_text(
                        canvas,
                        {layout.lines.x,
                         bottom_of(layout.lines) - row_height,
                         layout.lines.width - kBodyInset,
                         row_height},
                        "+" + std::to_string(view.console_skip),
                        kit::Align::right,
                        colour::hint
                    );
                }
            }
        }
    }
    if (layout.dock_split.width > 0 && view.dragged == dock_split)
        kit::blend_rect(canvas, layout.dock_split, colour::accent, kMarkLineOpacity);

    draw_editor(canvas, layout, view, words);
    draw_inspector(canvas, layout, view, words);

    // A tip beside the pointer, over everything.
    if (!view.tip.empty()) {
        const kit::Measure measure = [&canvas](std::string_view text) {
            return kit::measure_text(canvas, kit::FontRole::small, text);
        };
        const std::vector<std::string> lines = kit::mini_tip_lines(measure, view.tip);
        const kit::Point size = kit::mini_tip_size(measure, lines, row_height);
        kit::draw_mini_tip(
            canvas,
            kit::mini_tip_rect({0, 0, layout.size.x, layout.size.y}, view.tip_at, size),
            lines,
            row_height
        );
    }
}

} // namespace oa::app::brain_lab_panels
