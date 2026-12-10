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
constexpr std::array<int32_t, column_count> kLeastColumn{34, 34, 26, 34, 26, 28, 52, 28, 42};
/// The least width of the names' column, in points; the columns give way
/// to it down to their least widths.
constexpr int32_t kLeastName = 64;
/// The width of the stop mark's column, in points.
constexpr int32_t kMarkWidth = 10;
/// Points either side of a cell's text.
constexpr int32_t kCellPadding = 2;
/// Points either side of a button's or a filter's words.
constexpr int32_t kButtonPadding = 5;
/// Points between two buttons or two filters.
constexpr int32_t kGap = 3;
/// The run-to field's width, in points.
constexpr int32_t kFieldWidth = 52;
/// The console's share of the dock's width, in percent.
constexpr int32_t kConsoleShare = 58;
/// Points between a graph and the next.
constexpr int32_t kGraphGap = 2;
/// The console's columns: the tick's width, the seat's swatch and number,
/// and how far a traceback line is indented, in points.
constexpr int32_t kTickWidth = 34;
constexpr int32_t kSwatchWidth = 4;
constexpr int32_t kSeatNumberWidth = 14;
constexpr int32_t kTracebackIndent = 8;
/// Points between an inspector row's label and its value.
constexpr int32_t kLabelGap = 6;
/// How opaque the panels' ground is, in 256ths.
constexpr uint32_t kGroundOpacity = 212;
/// How opaque the selected row's face is, in 256ths.
constexpr uint32_t kSelectedOpacity = 200;
/// A character's width when no fonts measure it, in points.
constexpr int32_t kCharacterGuess = 6;
/// The text a cell shows when the seat has nothing there.
constexpr std::string_view kNothing = "-";
/// The stop mark's colour, and the colours of the marks and the lines.
constexpr kit::Colour kStopColour = colour::danger;
constexpr kit::Colour kRefusalColour = colour::lock;
constexpr kit::Colour kSectionColour = colour::information;
constexpr kit::Colour kReloadColour = colour::accent;
/// How opaque the band across the line of a mistake is, in 256ths.
constexpr uint32_t kMistakeOpacity = 56;
/// The digits the editor's line numbers make room for.
constexpr std::string_view kNumberRoom = "00000";
/// The mark after a changed file's name.
constexpr std::string_view kChangedMark = " *";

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
/// @return its colour; the tertiary text colour for a seat it lacks
kit::Colour seat_colour(const View& view, std::size_t seat) {
    return seat < view.seats.size() ? view.seats[seat].colour : colour::text_tertiary;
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
        return colour::text_tertiary;
    }
    return colour::text_tertiary;
}

/// Draws a button's face and its words.
///
/// @param canvas where it is drawn
/// @param rect the button
/// @param words its words
/// @param hovered the pointer is over it
/// @param on it is a filter that is on, or the chosen row
void draw_button_face(
    const kit::Canvas& canvas, const kit::Rect& rect, std::string_view words, bool hovered, bool on
) {
    if (on)
        kit::fill_rect(canvas, rect, colour::filled);
    else
        kit::fill_rect(canvas, rect, hovered ? colour::raised_hover : colour::raised);
    kit::outline_rect(canvas, rect, on ? colour::accent : colour::raised_border);
    kit::box_text(
        kit::clipped(canvas, rect),
        kit::FontRole::small,
        words,
        rect,
        kit::Align::centre,
        on ? colour::text : colour::button_text
    );
}

/// Draws one line of text in a box, cut at the box's edges. A text wider
/// than the box starts at its left whatever the alignment, so its first
/// words show.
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
/// fall there, joined to the last value of the column before.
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
            kit::fill_rect(canvas, {column, top, 1, bottom - top + 1}, ink);
    };
    for (const BrainLabPoint& point : points) {
        const int32_t at = tick_column(plot, first, last, point.last_tick);
        const int32_t row = row_of(graph_value(point, graph));
        if (at != column) {
            flush();
            if (column >= 0 && at > column + 1)
                kit::fill_rect(canvas, {column + 1, last_row, at - column - 1, 1}, ink);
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

/// Draws the unit inspector: its title, its close button and its rows from
/// the first one not scrolled out. Each part's labels take one column, as
/// wide as the part's widest label and at most half the rows' width.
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
    kit::blend_rect(canvas, layout.inspector, colour::band, kGroundOpacity);

    // The title: the owner's swatch, the unit's number, its name and its type.
    const kit::Rect& title = layout.inspector_title;
    kit::fill_rect(
        canvas,
        {title.x + kCellPadding, title.y + 3, 6, row_height - 6},
        seat_colour(view, unit.owner)
    );
    std::string heading = "#" + std::to_string(unit.id) + " " + unit.name;
    if (!unit.type.empty() && unit.type != unit.name)
        heading += " · " + unit.type;
    draw_cut_text(
        canvas,
        {title.x + kCellPadding + 9, title.y, title.width - kCellPadding - 9, row_height},
        heading,
        kit::Align::left,
        unit.gone ? kStopColour : colour::text
    );
    draw_button_face(
        canvas,
        layout.inspector_close,
        words.inspector.close,
        view.hovered == inspector_close,
        false
    );

    // The rows, each part's labels in a column of their own.
    const kit::Rect& area = layout.inspector_rows;
    kit::fill_rect(canvas, area, colour::well);
    const std::vector<BrainLabRow> rows = inspector_rows(view, words);
    std::vector<int32_t> label_widths(rows.size(), 0);
    for (std::size_t first = 0; first < rows.size();) {
        std::size_t end = first + 1;
        while (end < rows.size() && rows[end].tone != BrainLabRowTone::heading)
            ++end;
        int32_t widest = 0;
        for (std::size_t index = first; index < end; ++index)
            if (rows[index].tone != BrainLabRowTone::heading)
                widest = std::max(
                    widest, kit::measure_text(canvas, kit::FontRole::small, rows[index].label)
                );
        for (std::size_t index = first; index < end; ++index)
            label_widths[index] = std::min(widest, area.width / 2);
        first = end;
    }
    const std::size_t skip = std::min(view.inspector_skip, rows.size());
    const std::size_t shown = std::min(rows.size() - skip, layout.inspector_row_count);
    const int32_t left = area.x + kCellPadding;
    const int32_t right = right_of(area) - kCellPadding;
    int32_t row_y = area.y;
    for (std::size_t index = skip; index < skip + shown; ++index) {
        const BrainLabRow& row = rows[index];
        if (row.tone == BrainLabRowTone::heading || row.tone == BrainLabRowTone::gone) {
            draw_cut_text(
                canvas,
                {left, row_y, right - left, row_height},
                row.label,
                kit::Align::left,
                row.tone == BrainLabRowTone::gone ? kStopColour : colour::accent
            );
        } else {
            const int32_t label_width = label_widths[index];
            draw_cut_text(
                canvas,
                {left, row_y, label_width, row_height},
                row.label,
                kit::Align::left,
                colour::text_tertiary
            );
            const int32_t value_x = left + label_width + (label_width > 0 ? kLabelGap : 0);
            kit::Colour ink = colour::text;
            if (row.tone == BrainLabRowTone::quiet)
                ink = colour::text_tertiary;
            else if (row.tone == BrainLabRowTone::refused)
                ink = kRefusalColour;
            draw_cut_text(
                canvas,
                {value_x, row_y, std::max(right - value_x, int32_t{0}), row_height},
                row.value,
                kit::Align::left,
                ink
            );
        }
        row_y += row_height;
    }
    // The rows below the bottom, counted at its right.
    if (rows.size() > skip + shown)
        draw_cut_text(
            canvas,
            {area.x, bottom_of(area) - row_height, area.width - kCellPadding, row_height},
            "+" + std::to_string(rows.size() - skip - shown),
            kit::Align::right,
            colour::accent
        );
}

/// Returns the colour a piece of a Lua line is drawn in.
///
/// @param ink the piece's colour
/// @return the colour
kit::Colour lua_colour(LuaInk ink) {
    switch (ink) {
    case LuaInk::plain:
        return colour::text;
    case LuaInk::keyword:
        return colour::category_groups;
    case LuaInk::global:
        return colour::information;
    case LuaInk::string:
        return colour::brand_light;
    case LuaInk::number:
        return colour::category_camera;
    case LuaInk::comment:
        return colour::text_tertiary;
    }
    return colour::text;
}

/// Tells whether a file is a Lua file, whose lines are coloured.
///
/// @param path the file's path
/// @return true for a `.lua` file
bool lua_file(std::string_view path) {
    return path.size() > 4 && path.substr(path.size() - 4) == ".lua";
}

/// Returns the byte of a line's shown text a byte of the line falls on: the
/// same byte, moved on by the spaces each tab before it shows as.
///
/// @param line the line
/// @param byte a byte of it, or its end
/// @return the byte of shown_line(line)
std::size_t shown_byte(std::string_view line, std::size_t byte) {
    std::size_t shown = 0;
    std::size_t column = 0;
    for (std::size_t at = 0; at < byte && at < line.size(); ++at) {
        const char next = line[at];
        if (next == '\t') {
            const std::size_t spaces = kit::tab_width - column % kit::tab_width;
            shown += spaces;
            column += spaces;
            continue;
        }
        ++shown;
        if ((static_cast<unsigned char>(next) & 0xC0U) != 0x80U)
            ++column;
    }
    return shown;
}

/// Draws a text field: its well, its outline, its words and, while it takes
/// the keys, the caret after them.
///
/// @param canvas where it is drawn
/// @param field the field
/// @param text its words
/// @param focused it takes the keys
void draw_field(
    const kit::Canvas& canvas, const kit::Rect& field, std::string_view text, bool focused
) {
    kit::fill_rect(canvas, field, colour::well);
    kit::outline_rect(canvas, field, focused ? colour::accent : colour::control_border);
    const kit::Rect inside{
        field.x + kCellPadding, field.y, field.width - 2 * kCellPadding, field.height
    };
    draw_cut_text(canvas, inside, text, kit::Align::left, colour::text);
    if (focused) {
        const int32_t caret = std::min(
            inside.x + kit::measure_text(canvas, kit::FontRole::small, text) + 1,
            right_of(inside) - 1
        );
        kit::fill_rect(canvas, {caret, field.y + 2, 1, field.height - 4}, colour::text);
    }
}

/// Draws the editor: its title and buttons, the folder's files, the lines
/// of the file shown with their numbers, colours and caret, the band across
/// a line with a mistake, and the status line.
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
    kit::blend_rect(canvas, layout.editor, colour::band, kGroundOpacity);
    const BrainLabEditor* editor = view.editor;
    const BrainLabBuffer* buffer = editor != nullptr ? brain_lab_current(*editor) : nullptr;

    // The title: the brain, and the file shown with a mark while it has changes.
    std::string title = editor != nullptr ? editor->id : std::string();
    if (buffer != nullptr) {
        title += " · " + buffer->path;
        if (brain_lab_changed(*buffer))
            title += kChangedMark;
    }
    draw_cut_text(
        canvas,
        {layout.editor_title.x + kCellPadding,
         layout.editor_title.y,
         layout.editor_title.width - kCellPadding,
         row_height},
        title,
        kit::Align::left,
        colour::text
    );
    draw_cut_text(
        canvas, layout.editor_find_label, words.find, kit::Align::right, colour::text_secondary
    );
    draw_field(
        canvas,
        layout.editor_find,
        editor != nullptr ? std::string_view(editor->find) : std::string_view(),
        editor != nullptr && editor->find_focused
    );
    draw_button_face(
        canvas, layout.editor_previous, words.previous, view.hovered == editor_previous, false
    );
    draw_button_face(canvas, layout.editor_next, words.next, view.hovered == editor_next, false);
    draw_button_face(canvas, layout.editor_save, words.save, view.hovered == editor_save, false);
    draw_button_face(
        canvas, layout.editor_close, words.inspector.close, view.hovered == editor_close, false
    );

    // The folder's files, the one shown on the chosen row's face.
    kit::fill_rect(canvas, layout.editor_files, colour::well);
    if (editor != nullptr) {
        const std::size_t skip = std::min(editor->files_skip, editor->files.size());
        int32_t row_y = layout.editor_files.y;
        for (std::size_t index = skip;
             index < editor->files.size() && index < skip + layout.editor_file_rows;
             ++index) {
            const std::string& path = editor->files[index];
            const kit::Rect row{
                layout.editor_files.x, row_y, layout.editor_files.width, row_height
            };
            const bool shown = buffer != nullptr && buffer->path == path;
            if (shown)
                kit::blend_rect(canvas, row, colour::list_selected, kSelectedOpacity);
            std::string name = path;
            for (const BrainLabBuffer& opened : editor->buffers)
                if (opened.path == path && brain_lab_changed(opened))
                    name += kChangedMark;
            kit::Colour ink = colour::text_secondary;
            if (shown)
                ink = colour::text;
            else if (!brain_lab_text_file(path))
                ink = colour::text_tertiary;
            draw_cut_text(
                canvas,
                {row.x + kCellPadding, row.y, row.width - 2 * kCellPadding, row_height},
                name,
                kit::Align::left,
                ink
            );
            row_y += row_height;
        }
    }

    // The gutter waits for the debugger's breakpoints; the numbers and the lines.
    kit::fill_rect(canvas, layout.editor_gutter, colour::list);
    kit::fill_rect(canvas, layout.editor_numbers, colour::well);
    kit::fill_rect(canvas, layout.editor_text, colour::well);
    if (buffer == nullptr) {
        draw_cut_text(
            canvas,
            {layout.editor_text.x + kCellPadding,
             layout.editor_text.y,
             layout.editor_text.width - kCellPadding,
             row_height},
            words.no_file,
            kit::Align::left,
            colour::text_tertiary
        );
    } else {
        const kit::TextArea& area = buffer->area;
        const bool lua = lua_file(buffer->path);
        // The colours carried into the first line shown, from the lines above.
        LuaCarry carry;
        if (lua)
            for (std::size_t line = 0; line < area.top && line < area.lines.size(); ++line)
                std::ignore = lua_spans(area.lines[line], carry);
        const kit::Canvas lines = kit::clipped(canvas, layout.editor_text);
        int32_t row_y = layout.editor_text.y;
        const int32_t text_x = layout.editor_text.x + kCellPadding;
        for (std::size_t row = 0; row < layout.editor_rows; ++row) {
            const std::size_t line = area.top + row;
            if (line >= area.lines.size())
                break;
            const std::string& raw = area.lines[line];
            const bool mistaken = buffer->mistake_line > 0 &&
                                  static_cast<std::size_t>(buffer->mistake_line) == line + 1;
            if (mistaken)
                kit::blend_rect(
                    canvas,
                    {layout.editor_numbers.x,
                     row_y,
                     right_of(layout.editor_text) - layout.editor_numbers.x,
                     row_height},
                    kStopColour,
                    kMistakeOpacity
                );
            draw_cut_text(
                canvas,
                {layout.editor_numbers.x,
                 row_y,
                 layout.editor_numbers.width - kCellPadding,
                 row_height},
                std::to_string(line + 1),
                kit::Align::right,
                mistaken ? kStopColour : colour::text_tertiary
            );
            const std::string shown = kit::shown_line(raw);
            if (lua) {
                int32_t x = text_x;
                for (const LuaSpan& span : lua_spans(raw, carry)) {
                    const std::size_t from = shown_byte(raw, span.start);
                    const std::size_t to = shown_byte(raw, span.start + span.length);
                    const std::string_view piece = std::string_view(shown).substr(from, to - from);
                    const int32_t width = kit::measure_text(canvas, kit::FontRole::small, piece);
                    if (piece.find_first_not_of(' ') != std::string_view::npos)
                        kit::box_text(
                            lines,
                            kit::FontRole::small,
                            piece,
                            {x, row_y, std::max(width + 1, int32_t{1}), row_height},
                            kit::Align::left,
                            lua_colour(span.ink)
                        );
                    x += width;
                }
            } else if (!shown.empty()) {
                kit::box_text(
                    lines,
                    kit::FontRole::small,
                    shown,
                    {text_x,
                     row_y,
                     std::max(right_of(layout.editor_text) - text_x, int32_t{0}),
                     row_height},
                    kit::Align::left,
                    colour::text
                );
            }
            if (editor->focused && area.caret.line == line) {
                const std::string_view before =
                    std::string_view(shown).substr(0, shown_byte(raw, area.caret.column));
                const int32_t caret_x =
                    text_x + kit::measure_text(canvas, kit::FontRole::small, before);
                kit::fill_rect(lines, {caret_x, row_y + 1, 1, row_height - 2}, colour::text);
            }
            row_y += row_height;
        }
    }

    // The status line: the last save, a mistake, or a change on disk.
    if (editor != nullptr)
        draw_cut_text(
            canvas,
            {layout.editor_status.x + kCellPadding,
             layout.editor_status.y,
             layout.editor_status.width - kCellPadding,
             row_height},
            editor->status,
            kit::Align::left,
            editor->status_mistake ? kStopColour : colour::text_secondary
        );
}

} // namespace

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
        if (!latest.brain || !latest.sandbox)
            return std::string(kNothing);
        return short_number(
                   static_cast<int64_t>(std::min<uint64_t>(latest.instructions, INT64_MAX))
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
    bool editor
) {
    Layout laid;
    laid.size = size;
    laid.seats = std::min(seats, brain_lab_stream_seats);
    const int32_t inner = std::max(size.x - 2 * margin, int32_t{0});
    const std::string screen(screen_name);

    // The seat bar: a heading row, then one row a seat.
    const auto seat_rows = static_cast<int32_t>(laid.seats);
    laid.seat_bar = {margin, margin, inner, row_height * (seat_rows + 1)};
    laid.heading = {margin, margin, inner, row_height};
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
    laid.name_column = {margin, margin, name_width, row_height};
    int32_t column_x = margin + name_width;
    for (std::size_t index = 0; index < column_count; ++index) {
        laid.columns[index] = {column_x, margin, widths[index], row_height};
        column_x += widths[index];
    }
    for (int32_t seat = 0; seat < seat_rows; ++seat)
        laid.rows.push_back({margin, margin + row_height * (seat + 1), inner, row_height});

    // The dock: half of what the seat bar leaves, from least_dock to most_dock.
    const int32_t left_over = size.y - bottom_of(laid.seat_bar) - 2 * margin;
    int32_t dock_height = std::clamp(left_over / 2, least_dock, most_dock);
    dock_height = std::max(std::min(dock_height, left_over), int32_t{0});
    laid.dock = {margin, size.y - margin - dock_height, inner, dock_height};

    // The unit inspector: a column at the right, from under the seat bar.
    // Where the dock keeps least_dock_width beside it, it runs down to the
    // bottom and the dock narrows; elsewhere it stops above the dock.
    if (inspector) {
        const int32_t width = std::min(
            std::clamp(inner * inspector_share / 100, least_inspector, most_inspector), inner / 2
        );
        const int32_t top = bottom_of(laid.seat_bar) + margin;
        const int32_t least_height = row_height * (least_inspector_rows + 1) + kGap;
        if (inner - width - margin >= least_dock_width) {
            laid.dock.width = inner - width - margin;
            laid.inspector = {
                right_of(laid.seat_bar) - width, top, width, bottom_of(laid.dock) - top
            };
        } else if (laid.dock.y - margin - top >= least_height) {
            laid.inspector = {
                right_of(laid.seat_bar) - width, top, width, laid.dock.y - margin - top
            };
        }
    }
    if (laid.inspector.width > 0) {
        const kit::Rect& column = laid.inspector;
        const int32_t close_width = small_width(fonts, words.inspector.close) + 2 * kButtonPadding;
        laid.inspector_close = {
            right_of(column) - close_width - 1, column.y + 1, close_width, row_height - 1
        };
        laid.inspector_title = {
            column.x,
            column.y,
            std::max(laid.inspector_close.x - kGap - column.x, int32_t{0}),
            row_height
        };
        const int32_t rows_top = column.y + row_height + kGap;
        laid.inspector_rows = {column.x, rows_top, column.width, bottom_of(column) - rows_top};
        laid.inspector_row_count =
            static_cast<std::size_t>(laid.inspector_rows.height / row_height);
    }

    // The editor: between the seat bar and the dock, left of the inspector.
    if (editor) {
        const int32_t top = bottom_of(laid.seat_bar) + margin;
        const int32_t bottom = laid.dock.y - margin;
        const int32_t right =
            laid.inspector.width > 0 ? laid.inspector.x - margin : right_of(laid.seat_bar);
        const int32_t width = right - margin;
        const int32_t least_height = row_height * (least_editor_rows + 2) + 2 * kGap;
        const int32_t files_width =
            std::clamp(width * editor_files_share / 100, least_editor_files, most_editor_files);
        const int32_t numbers_width = small_width(fonts, kNumberRoom) + 2 * kCellPadding;
        if (bottom - top >= least_height &&
            width >= files_width + editor_gutter_width + numbers_width + least_editor_files)
            laid.editor = {margin, top, width, bottom - top};
    }
    if (laid.editor.width > 0) {
        const kit::Rect& panel = laid.editor;
        // The title row, its buttons from the right: close, save, next,
        // previous, the find field and its label.
        int32_t button_x = right_of(panel);
        const auto title_part = [&](int32_t width) {
            button_x -= width;
            const kit::Rect part{button_x, panel.y + 1, width, row_height - 1};
            button_x -= kGap;
            return part;
        };
        laid.editor_close =
            title_part(small_width(fonts, words.inspector.close) + 2 * kButtonPadding);
        laid.editor_save = title_part(small_width(fonts, words.save) + 2 * kButtonPadding);
        laid.editor_next = title_part(small_width(fonts, words.next) + 2 * kButtonPadding);
        laid.editor_previous = title_part(small_width(fonts, words.previous) + 2 * kButtonPadding);
        laid.editor_find = title_part(editor_find_width);
        laid.editor_find_label = title_part(small_width(fonts, words.find) + kCellPadding);
        laid.editor_title = {
            panel.x, panel.y, std::max(button_x - panel.x, int32_t{0}), row_height
        };
        // The status line along the bottom; the files, the gutter, the
        // numbers and the lines between.
        laid.editor_status = {panel.x, bottom_of(panel) - row_height, panel.width, row_height};
        const int32_t body_y = panel.y + row_height + kGap;
        const int32_t body_height = std::max(laid.editor_status.y - kGap - body_y, int32_t{0});
        const int32_t files_width = std::clamp(
            panel.width * editor_files_share / 100, least_editor_files, most_editor_files
        );
        laid.editor_files = {panel.x, body_y, files_width, body_height};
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
            std::max(right_of(panel) - right_of(laid.editor_numbers), int32_t{0}),
            body_height
        };
        laid.editor_rows = static_cast<std::size_t>(body_height / row_height);
    }

    // The clock: pause, step, the run-to field and its button, then the tick.
    laid.clock = {laid.dock.x, laid.dock.y, laid.dock.width, clock_height};
    int32_t clock_x = laid.dock.x;
    const auto clock_part = [&](int32_t width) {
        const kit::Rect part{clock_x, laid.dock.y + 1, width, clock_height - 2};
        clock_x += width + kGap;
        return part;
    };
    laid.pause = clock_part(
        std::max(small_width(fonts, words.pause), small_width(fonts, words.resume)) +
        2 * kButtonPadding
    );
    laid.step = clock_part(small_width(fonts, words.step) + 2 * kButtonPadding);
    laid.run_to_label = clock_part(small_width(fonts, words.run_to) + kCellPadding);
    laid.run_to = clock_part(kFieldWidth);
    laid.run = clock_part(small_width(fonts, words.run) + 2 * kButtonPadding);
    laid.editor_open = clock_part(small_width(fonts, words.editor) + 2 * kButtonPadding);
    laid.reload = clock_part(small_width(fonts, words.reload) + 2 * kButtonPadding);
    laid.clock_text = {
        clock_x, laid.dock.y, std::max(right_of(laid.clock) - clock_x, int32_t{0}), clock_height
    };

    // The console on the left, the timeline on the right.
    const int32_t body_top = laid.dock.y + clock_height + kGap;
    const int32_t body_height = std::max(bottom_of(laid.dock) - body_top, int32_t{0});
    const int32_t console_width = (laid.dock.width - margin) * kConsoleShare / 100;
    laid.console = {laid.dock.x, body_top, console_width, body_height};
    laid.timeline = {
        right_of(laid.console) + margin,
        body_top,
        std::max(right_of(laid.dock) - right_of(laid.console) - margin, int32_t{0}),
        body_height
    };

    // The console's filters flow along rows: each kind, every seat, each seat.
    int32_t filter_x = laid.console.x;
    int32_t filter_y = laid.console.y;
    const auto filter_part = [&](int32_t width) {
        if (filter_x > laid.console.x && filter_x + width > right_of(laid.console)) {
            filter_x = laid.console.x;
            filter_y += row_height;
        }
        const kit::Rect part{filter_x, filter_y, width, row_height - 1};
        filter_x += width + kGap;
        return part;
    };
    for (std::size_t kind = 0; kind < brain_lab_line_kinds; ++kind)
        laid.kind_filters[kind] =
            filter_part(small_width(fonts, words.kinds[kind]) + 2 * kButtonPadding);
    laid.all_seats = filter_part(small_width(fonts, words.all_seats) + 2 * kButtonPadding);
    for (std::size_t seat = 0; seat < laid.seats; ++seat)
        laid.seat_filters.push_back(
            filter_part(small_width(fonts, std::to_string(seat + 1)) + 2 * kButtonPadding)
        );
    const int32_t lines_top = filter_y + row_height + 1;
    laid.lines = {
        laid.console.x,
        lines_top,
        laid.console.width,
        std::max(bottom_of(laid.console) - lines_top, int32_t{0})
    };
    laid.line_rows = static_cast<std::size_t>(laid.lines.height / row_height);

    // The timeline: the marks' strip, then the graphs one under another.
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

    // The controls, the small ones first so a press finds them before the areas.
    kit::DisplayList& list = laid.list;
    add_control(
        list, pause_button, laid.pause, kit::ControlKind::button, screen + ".pause", words.pause
    );
    add_control(
        list, step_button, laid.step, kit::ControlKind::button, screen + ".step", words.step
    );
    add_control(
        list,
        run_to_field,
        laid.run_to,
        kit::ControlKind::text_field,
        screen + ".run-to",
        words.run_to
    );
    add_control(list, run_button, laid.run, kit::ControlKind::button, screen + ".run", words.run);
    add_control(
        list,
        editor_button,
        laid.editor_open,
        kit::ControlKind::button,
        screen + ".editor",
        words.editor
    );
    add_control(
        list, reload_button, laid.reload, kit::ControlKind::button, screen + ".reload", words.reload
    );
    if (laid.inspector.width > 0)
        add_control(
            list,
            inspector_close,
            laid.inspector_close,
            kit::ControlKind::button,
            screen + ".inspector.close",
            words.inspector.close
        );
    if (laid.editor.width > 0) {
        add_control(
            list,
            editor_find,
            laid.editor_find,
            kit::ControlKind::text_field,
            screen + ".editor.find",
            words.find
        );
        add_control(
            list,
            editor_previous,
            laid.editor_previous,
            kit::ControlKind::button,
            screen + ".editor.previous",
            words.previous
        );
        add_control(
            list,
            editor_next,
            laid.editor_next,
            kit::ControlKind::button,
            screen + ".editor.next",
            words.next
        );
        add_control(
            list,
            editor_save,
            laid.editor_save,
            kit::ControlKind::button,
            screen + ".editor.save",
            words.save
        );
        add_control(
            list,
            editor_close,
            laid.editor_close,
            kit::ControlKind::button,
            screen + ".editor.close",
            words.inspector.close
        );
    }
    for (std::size_t kind = 0; kind < brain_lab_line_kinds; ++kind)
        add_control(
            list,
            static_cast<kit::ControlId>(kind_filter + static_cast<int32_t>(kind)),
            laid.kind_filters[kind],
            kit::ControlKind::toggle,
            screen + ".kind." + std::string(kind_word(static_cast<BrainLabLineKind>(kind))),
            words.kinds[kind]
        );
    add_control(
        list,
        all_seats_filter,
        laid.all_seats,
        kit::ControlKind::button,
        screen + ".seats.all",
        words.all_seats
    );
    for (std::size_t seat = 0; seat < laid.seats; ++seat)
        add_control(
            list,
            static_cast<kit::ControlId>(seat_filter + static_cast<int32_t>(seat)),
            laid.seat_filters[seat],
            kit::ControlKind::toggle,
            screen + ".seats." + std::to_string(seat + 1),
            std::to_string(seat + 1)
        );
    add_control(
        list,
        whole_map,
        laid.name_column,
        kit::ControlKind::button,
        screen + ".whole-map",
        words.whole_map
    );
    for (std::size_t seat = 0; seat < laid.seats; ++seat)
        add_control(
            list,
            static_cast<kit::ControlId>(seat_row + static_cast<int32_t>(seat)),
            laid.rows[seat],
            kit::ControlKind::list_item,
            screen + ".seat." + std::to_string(seat + 1),
            std::to_string(seat + 1)
        );
    add_control(
        list, console_area, laid.lines, kit::ControlKind::area, screen + ".console", words.console
    );
    add_control(
        list,
        timeline_area,
        laid.timeline,
        kit::ControlKind::area,
        screen + ".timeline",
        words.timeline
    );
    if (laid.inspector.width > 0)
        add_control(
            list,
            inspector_area,
            laid.inspector_rows,
            kit::ControlKind::area,
            screen + ".inspector",
            words.inspector.inspector
        );
    if (laid.editor.width > 0) {
        add_control(
            list,
            editor_files,
            laid.editor_files,
            kit::ControlKind::area,
            screen + ".editor.files",
            words.editor
        );
        add_control(
            list,
            editor_text,
            {laid.editor_numbers.x,
             laid.editor_text.y,
             right_of(laid.editor_text) - laid.editor_numbers.x,
             laid.editor_text.height},
            kit::ControlKind::area,
            screen + ".editor.text",
            words.editor
        );
    }
    return laid;
}

bool covers(const Layout& layout, kit::Point at) noexcept {
    return kit::contains(layout.seat_bar, at) || kit::contains(layout.dock, at) ||
           kit::contains(layout.inspector, at) || kit::contains(layout.editor, at);
}

std::optional<kit::AreaPlace> editor_place(
    const Layout& layout, const BrainLabEditor& editor, kit::Point at, const kit::Fonts* fonts
) {
    const BrainLabBuffer* buffer = brain_lab_current(editor);
    const kit::Rect lines{
        layout.editor_numbers.x,
        layout.editor_text.y,
        right_of(layout.editor_text) - layout.editor_numbers.x,
        layout.editor_text.height
    };
    if (buffer == nullptr || !kit::contains(lines, at))
        return std::nullopt;
    const kit::TextArea& area = buffer->area;
    const std::size_t row = static_cast<std::size_t>((at.y - layout.editor_text.y) / row_height);
    const std::size_t line = std::min(area.top + row, area.lines.size() - 1);
    const std::string& raw = area.lines[line];
    // The character whose middle lies past the point, measured as drawn.
    const int32_t along = at.x - (layout.editor_text.x + kCellPadding);
    const std::string shown = kit::shown_line(raw);
    std::size_t column = 0;
    while (column < raw.size()) {
        std::size_t next = column + 1;
        while (next < raw.size() && (static_cast<unsigned char>(raw[next]) & 0xC0U) == 0x80U)
            ++next;
        const int32_t left =
            small_width(fonts, std::string_view(shown).substr(0, shown_byte(raw, column)));
        const int32_t right =
            small_width(fonts, std::string_view(shown).substr(0, shown_byte(raw, next)));
        if (along < (left + right) / 2)
            break;
        column = next;
    }
    return kit::AreaPlace{line, column};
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

const BrainLabLine* console_line_at(const Layout& layout, const View& view, kit::Point at) {
    if (view.streams == nullptr || layout.line_rows == 0 || !kit::contains(layout.lines, at))
        return nullptr;
    const std::size_t row = static_cast<std::size_t>((at.y - layout.lines.y) / row_height);
    const std::vector<const BrainLabLine*> shown = view.streams->lines(
        view.console_seats, view.console_kinds, view.console_skip, layout.line_rows
    );
    return row < shown.size() ? shown[row] : nullptr;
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

void draw(const kit::Canvas& canvas, const Layout& layout, const View& view, const Words& words) {
    if (layout.seat_bar.width <= 0)
        return;
    draw_inspector(canvas, layout, view, words);
    draw_editor(canvas, layout, view, words);
    const BrainLabStreams* streams = view.streams;
    kit::blend_rect(canvas, layout.seat_bar, colour::band, kGroundOpacity);
    if (layout.dock.height > 0)
        kit::blend_rect(canvas, layout.dock, colour::band, kGroundOpacity);

    // The seat bar's heading: the whole map's button, then each column's heading.
    const bool whole = view.viewed < 0;
    if (whole)
        kit::blend_rect(canvas, layout.name_column, colour::list_selected, kSelectedOpacity);
    else if (view.hovered == whole_map)
        kit::blend_rect(canvas, layout.name_column, colour::hover, kSelectedOpacity);
    draw_cut_text(
        canvas,
        {layout.name_column.x + kCellPadding,
         layout.name_column.y,
         layout.name_column.width - 2 * kCellPadding,
         row_height},
        words.whole_map,
        kit::Align::left,
        whole ? colour::accent : colour::text_secondary
    );
    for (std::size_t index = 0; index < column_count; ++index) {
        const kit::Rect& cell = layout.columns[index];
        draw_cut_text(
            canvas,
            {cell.x + kCellPadding, cell.y, cell.width - 2 * kCellPadding, cell.height},
            words.columns[index],
            kit::Align::right,
            colour::text_tertiary
        );
    }
    kit::rule_rect(
        canvas,
        {layout.heading.x, bottom_of(layout.heading) - 1, layout.heading.width, 1},
        colour::rule
    );

    // One row a seat.
    for (std::size_t seat = 0; seat < layout.rows.size(); ++seat) {
        const kit::Rect& row = layout.rows[seat];
        const bool viewed = view.viewed == static_cast<int32_t>(seat);
        const auto row_id = static_cast<int32_t>(seat_row + static_cast<int32_t>(seat));
        if (viewed)
            kit::blend_rect(canvas, row, colour::list_selected, kSelectedOpacity);
        else if (view.hovered == row_id)
            kit::blend_rect(canvas, row, colour::hover, kSelectedOpacity);
        const BrainLabSeatTotals totals =
            streams != nullptr ? streams->totals(static_cast<uint8_t>(seat)) : BrainLabSeatTotals{};
        const kit::Colour ink = seat_colour(view, seat);
        kit::fill_rect(canvas, {row.x + kCellPadding, row.y + 3, 6, row_height - 6}, ink);
        const std::string_view name =
            seat < view.seats.size() ? std::string_view(view.seats[seat].name) : std::string_view();
        draw_cut_text(
            canvas,
            {row.x + kCellPadding + 9,
             row.y,
             layout.name_column.width - kCellPadding - 11,
             row_height},
            name,
            kit::Align::left,
            totals.stopped ? kStopColour : (viewed ? colour::text : colour::text_secondary)
        );
        for (std::size_t index = 0; index < column_count; ++index) {
            const kit::Rect& column = layout.columns[index];
            draw_cut_text(
                canvas,
                {column.x + kCellPadding, row.y, column.width - 2 * kCellPadding, row_height},
                cell_text(totals, static_cast<Column>(index)),
                kit::Align::right,
                static_cast<Column>(index) == Column::refused && totals.refused > 0 ? kRefusalColour
                                                                                    : colour::text
            );
        }
        if (totals.stopped)
            kit::fill_round_rect(
                canvas,
                {right_of(row) - kMarkWidth + 2, row.y + 3, row_height - 6, row_height - 6},
                (row_height - 6) / 2,
                kStopColour
            );
    }
    if (layout.dock.height <= 0)
        return;

    // The clock.
    draw_button_face(
        canvas,
        layout.pause,
        view.paused ? words.resume : words.pause,
        view.hovered == pause_button,
        view.paused
    );
    draw_button_face(canvas, layout.step, words.step, view.hovered == step_button, false);
    draw_cut_text(
        canvas, layout.run_to_label, words.run_to, kit::Align::right, colour::text_secondary
    );
    kit::fill_rect(canvas, layout.run_to, colour::well);
    kit::outline_rect(
        canvas, layout.run_to, view.run_to_focused ? colour::accent : colour::control_border
    );
    const kit::Rect field_text{
        layout.run_to.x + kCellPadding,
        layout.run_to.y,
        layout.run_to.width - 2 * kCellPadding,
        layout.run_to.height
    };
    draw_cut_text(canvas, field_text, view.run_to, kit::Align::left, colour::text);
    if (view.run_to_focused) {
        const int32_t caret = std::min(
            field_text.x + kit::measure_text(canvas, kit::FontRole::small, view.run_to) + 1,
            right_of(field_text) - 1
        );
        kit::fill_rect(
            canvas, {caret, layout.run_to.y + 2, 1, layout.run_to.height - 4}, colour::text
        );
    }
    draw_button_face(canvas, layout.run, words.run, view.hovered == run_button, false);
    draw_button_face(
        canvas,
        layout.editor_open,
        words.editor,
        view.hovered == editor_button,
        layout.editor.width > 0
    );
    // Reload is lit while a brain's files changed, and quiet otherwise.
    if (view.reload_offered) {
        draw_button_face(canvas, layout.reload, words.reload, view.hovered == reload_button, true);
    } else {
        kit::outline_rect(canvas, layout.reload, colour::control_border);
        draw_cut_text(
            canvas, layout.reload, words.reload, kit::Align::centre, colour::text_tertiary
        );
    }
    draw_cut_text(canvas, layout.clock_text, view.clock, kit::Align::right, colour::text_secondary);

    // The console's filters.
    for (std::size_t kind = 0; kind < brain_lab_line_kinds; ++kind)
        draw_button_face(
            canvas,
            layout.kind_filters[kind],
            words.kinds[kind],
            view.hovered == kind_filter + static_cast<int32_t>(kind),
            (view.console_kinds & (1U << kind)) != 0
        );
    const BrainLabSeats every = static_cast<BrainLabSeats>((1U << layout.seats) - 1U);
    draw_button_face(
        canvas,
        layout.all_seats,
        words.all_seats,
        view.hovered == all_seats_filter,
        (view.console_seats & every) == every
    );
    for (std::size_t seat = 0; seat < layout.seat_filters.size(); ++seat) {
        const kit::Rect& chip = layout.seat_filters[seat];
        draw_button_face(
            canvas,
            chip,
            std::to_string(seat + 1),
            view.hovered == seat_filter + static_cast<int32_t>(seat),
            (view.console_seats & (1U << seat)) != 0
        );
        kit::fill_rect(
            canvas, {chip.x + 1, bottom_of(chip) - 2, chip.width - 2, 1}, seat_colour(view, seat)
        );
    }

    // The console's lines, oldest at the top.
    kit::fill_rect(canvas, layout.lines, colour::well);
    if (streams != nullptr && layout.line_rows > 0) {
        const kit::Canvas inside = kit::clipped(canvas, layout.lines);
        const std::vector<const BrainLabLine*> shown = streams->lines(
            view.console_seats, view.console_kinds, view.console_skip, layout.line_rows
        );
        int32_t row_y = layout.lines.y;
        for (const BrainLabLine* line : shown) {
            const int32_t x = layout.lines.x + kCellPadding;
            kit::box_text(
                inside,
                kit::FontRole::small,
                std::to_string(line->tick),
                {x, row_y, kTickWidth, row_height},
                kit::Align::right,
                colour::text_tertiary
            );
            const int32_t swatch_x = x + kTickWidth + kCellPadding;
            kit::fill_rect(
                inside,
                {swatch_x, row_y + 2, kSwatchWidth, row_height - 4},
                seat_colour(view, line->seat)
            );
            kit::box_text(
                inside,
                kit::FontRole::small,
                std::to_string(line->seat + 1),
                {swatch_x + kSwatchWidth + 1, row_y, kSeatNumberWidth, row_height},
                kit::Align::left,
                colour::text_tertiary
            );
            const int32_t text_x = swatch_x + kSwatchWidth + 1 + kSeatNumberWidth +
                                   (line->traceback ? kTracebackIndent : 0);
            kit::box_text(
                inside,
                kit::FontRole::small,
                line->text,
                {text_x, row_y, std::max(right_of(layout.lines) - text_x, int32_t{0}), row_height},
                kit::Align::left,
                line_colour(line->kind)
            );
            row_y += row_height;
        }
        if (view.console_skip > 0)
            draw_cut_text(
                canvas,
                {layout.lines.x,
                 bottom_of(layout.lines) - row_height,
                 layout.lines.width - kCellPadding,
                 row_height},
                "+" + std::to_string(view.console_skip),
                kit::Align::right,
                colour::accent
            );
    }

    // The timeline: the marks, then each graph with every seat's line.
    kit::fill_rect(canvas, layout.marks, colour::well);
    for (const kit::Rect& graph : layout.graphs)
        kit::fill_rect(canvas, graph, colour::well);
    if (streams == nullptr)
        return;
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
        }
        kit::fill_rect(canvas, {x, bottom_of(layout.marks) - height, 1, height}, ink);
    }
    for (std::size_t index = 0; index < graph_count; ++index) {
        const kit::Rect& graph = layout.graphs[index];
        if (graph.height <= 2)
            continue;
        const auto shown_graph = static_cast<Graph>(index);
        int64_t most = 0;
        for (std::size_t seat = 0; seat < layout.seats; ++seat)
            for (const BrainLabPoint& point : streams->timeline(static_cast<uint8_t>(seat)))
                most = std::max(most, graph_value(point, shown_graph));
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
        // A stop's tick and a reload's run down every graph.
        for (const BrainLabMark& mark : streams->marks())
            if ((mark.kind == BrainLabMarkKind::stop || mark.kind == BrainLabMarkKind::reload) &&
                mark.seat < layout.seats)
                kit::blend_rect(
                    canvas,
                    {tick_column(plot, first, last, mark.tick), plot.y, 1, plot.height},
                    mark.kind == BrainLabMarkKind::stop ? kStopColour : kReloadColour,
                    128
                );
        draw_cut_text(
            canvas,
            {graph.x + kCellPadding, graph.y, graph.width / 2, std::min(row_height, graph.height)},
            words.graphs[index],
            kit::Align::left,
            colour::text_tertiary
        );
        draw_cut_text(
            canvas,
            {graph.x + graph.width / 2,
             graph.y,
             graph.width / 2 - kCellPadding,
             std::min(row_height, graph.height)},
            short_number(most),
            kit::Align::right,
            colour::text_tertiary
        );
    }
}

} // namespace oa::app::brain_lab_panels
