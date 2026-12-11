// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The editor's contents as the Brain Lab panels draw them, under its title
// row (brain_lab_panels.hpp): the folder's files, the gutter, the numbers,
// the lines with their colours and folds, the scroll bar, the
// brain.debug.pause calls that stopped the match, and the status line; and
// what a point of them falls on. Everything is drawn with blends.

#include "oa/app/brain_lab_panels.hpp"

#include "oa/app/brain_lab_editor.hpp"
#include "oa/ui/kit/text_area.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace oa::app::brain_lab_panels {
namespace {

namespace kit = oa::ui::kit;
namespace colour = oa::ui::kit::colour;

/// Points either side of a cell's text.
constexpr int32_t kPadding = 2;
/// A character's width when no fonts measure it, in points.
constexpr int32_t kCharacterGuess = 6;
/// How opaque a blend that paints its colour whole is, in 256ths.
constexpr uint32_t kOpaque = 255;
/// How opaque the editor's ground is, in 256ths.
constexpr uint32_t kGroundOpacity = 212;
/// How opaque the band across the caret's line is, in 256ths.
constexpr uint32_t kCaretLineOpacity = 56;
/// How opaque the band across a mistake's line is, in 256ths.
constexpr uint32_t kMistakeOpacity = 56;
/// How opaque the mark behind the words found is, in 256ths.
constexpr uint32_t kFoundOpacity = 120;
/// How opaque the file shown's row is, in 256ths.
constexpr uint32_t kSelectedOpacity = 200;
/// How opaque a listed pause's row is, in 256ths.
constexpr uint32_t kPauseOpacity = 72;
/// The scroll bar's track's opacity, in 256ths.
constexpr uint32_t kTrackOpacity = 160;
/// The least height of the scroll bar's thumb, in points.
constexpr int32_t kLeastThumb = 8;
/// The width of the bar at the left of the file shown's row, in points.
constexpr int32_t kShownBar = 2;
/// The width of a listed pause's seat swatch, in points.
constexpr int32_t kSwatchWidth = 3;
/// A fold mark's side, in points: a triangle of five rows.
constexpr int32_t kArrowSide = 5;
/// Points between a folded line's text and its marker, and around the marker's dots.
constexpr int32_t kMarkerGap = 4;
/// The mark after a changed file's name.
constexpr std::string_view kChangedMark = " *";
/// What a folded block shows after its first line.
constexpr std::string_view kFoldedMark = "\xE2\x80\xA6";
/// The colour of a mistake's line, and of a brain.debug.pause's.
constexpr kit::Colour kStopColour = colour::danger;
constexpr kit::Colour kPauseColour = colour::lock;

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

/// Draws one line of text in a box, cut at the box's edges; a text wider
/// than the box starts at its left whatever the alignment.
///
/// @param canvas where it is drawn
/// @param box the box
/// @param text the text
/// @param align where it sits
/// @param ink its colour
void cut_text(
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

/// Paints a rectangle whole, as a blend that leaves nothing of the ground.
///
/// @param canvas where it is drawn
/// @param rect the rectangle
/// @param ink its colour
void paint(const kit::Canvas& canvas, const kit::Rect& rect, kit::Colour ink) {
    kit::blend_rect(canvas, rect, ink, kOpaque);
}

/// Draws a rectangle's one-point edge with blends.
///
/// @param canvas where it is drawn
/// @param rect the rectangle
/// @param ink its colour
void edge(const kit::Canvas& canvas, const kit::Rect& rect, kit::Colour ink) {
    if (rect.width <= 0 || rect.height <= 0)
        return;
    paint(canvas, {rect.x, rect.y, rect.width, 1}, ink);
    paint(canvas, {rect.x, bottom_of(rect) - 1, rect.width, 1}, ink);
    paint(canvas, {rect.x, rect.y, 1, rect.height}, ink);
    paint(canvas, {right_of(rect) - 1, rect.y, 1, rect.height}, ink);
}

/// Draws a fold mark: a triangle pointing right for a folded block, down
/// for one that shows whole.
///
/// @param canvas where it is drawn
/// @param at the mark's top left, in points
/// @param folded the block is folded
/// @param ink its colour
void fold_mark(const kit::Canvas& canvas, kit::Point at, bool folded, kit::Colour ink) {
    for (int32_t step = 0; step < kArrowSide; ++step) {
        // Five rows (or columns) of 1, 2, 3, 2 and 1 points.
        const int32_t length = step <= kArrowSide / 2 ? step + 1 : kArrowSide - step;
        if (folded)
            paint(canvas, {at.x + 1, at.y + step, length, 1}, ink);
        else
            paint(canvas, {at.x + step, at.y + 1, 1, length}, ink);
    }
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

/// Returns a line's words without the spaces and tabs at its ends.
///
/// @param line the line
/// @return the words
std::string_view trimmed(std::string_view line) noexcept {
    const std::size_t first = line.find_first_not_of(" \t");
    if (first == std::string_view::npos)
        return {};
    const std::size_t last = line.find_last_not_of(" \t");
    return line.substr(first, last - first + 1);
}

/// Returns the text rows of the editor's lines that show, from the top.
///
/// @param layout where everything is
/// @param editor the editor
/// @return how many rows the text has under the pauses
std::size_t text_rows(const Layout& layout, const BrainLabEditor& editor) noexcept {
    const std::size_t listed = std::min(brain_lab_pause_rows_shown(editor), layout.editor_rows);
    return layout.editor_rows - listed;
}

/// Draws the folder's files, the one shown on the chosen row's face with a
/// bar at its left, each folder's part of a path quieter than the name.
///
/// @param canvas where it is drawn
/// @param layout where everything is
/// @param editor the editor
void draw_files(const kit::Canvas& canvas, const Layout& layout, const BrainLabEditor& editor) {
    const kit::Rect& list = layout.editor_files;
    kit::blend_rect(canvas, list, colour::well, kGroundOpacity);
    paint(canvas, {right_of(list) - 1, list.y, 1, list.height}, colour::rule);
    const BrainLabBuffer* buffer = brain_lab_current(editor);
    const std::size_t skip = std::min(editor.files_skip, editor.files.size());
    int32_t row_y = list.y;
    for (std::size_t index = skip;
         index < editor.files.size() && index < skip + layout.editor_file_rows;
         ++index) {
        const std::string& path = editor.files[index];
        const kit::Rect row{list.x, row_y, list.width - 1, row_height};
        const bool shown = buffer != nullptr && buffer->path == path;
        if (shown) {
            kit::blend_rect(canvas, row, colour::list_selected, kSelectedOpacity);
            paint(canvas, {row.x, row.y + 1, kShownBar, row_height - 2}, colour::accent);
        }
        bool changed = false;
        for (const BrainLabBuffer& opened : editor.buffers)
            changed = changed || (opened.path == path && brain_lab_changed(opened));
        // The folders before the name, then the name, then the change mark.
        const std::size_t slash = path.rfind('/');
        const std::string_view folder = slash == std::string::npos
                                            ? std::string_view()
                                            : std::string_view(path).substr(0, slash + 1);
        const std::string_view name = std::string_view(path).substr(folder.size());
        kit::Colour ink = shown ? colour::text : colour::text_secondary;
        if (!brain_lab_text_file(path))
            ink = colour::text_tertiary;
        const kit::Canvas cell = kit::clipped(canvas, row);
        int32_t x = row.x + kShownBar + kPadding;
        const int32_t folder_width = kit::measure_text(canvas, kit::FontRole::small, folder);
        if (!folder.empty())
            kit::box_text(
                cell,
                kit::FontRole::small,
                folder,
                {x, row_y, folder_width + 1, row_height},
                kit::Align::left,
                colour::text_tertiary
            );
        x += folder_width;
        const int32_t name_width = kit::measure_text(canvas, kit::FontRole::small, name);
        kit::box_text(
            cell,
            kit::FontRole::small,
            name,
            {x, row_y, std::max(name_width + 1, int32_t{1}), row_height},
            kit::Align::left,
            ink
        );
        if (changed)
            kit::box_text(
                cell,
                kit::FontRole::small,
                kChangedMark,
                {x + name_width,
                 row_y,
                 kit::measure_text(canvas, kit::FontRole::small, kChangedMark) + 2,
                 row_height},
                kit::Align::left,
                colour::accent
            );
        row_y += row_height;
    }
}

/// Draws the brain.debug.pause calls that stopped the match over the
/// lines: each call's seat, place and message, and how many more when they
/// do not all fit.
///
/// @param canvas where it is drawn
/// @param layout where everything is
/// @param view what is shown
/// @param words the words
void draw_pauses(
    const kit::Canvas& canvas, const Layout& layout, const View& view, const Words& words
) {
    const BrainLabEditor& editor = *view.editor;
    const std::size_t rows = std::min(brain_lab_pause_rows_shown(editor), layout.editor_rows);
    if (rows == 0)
        return;
    const std::size_t total = editor.pauses.size() + editor.pauses_dropped;
    const bool more = total > rows;
    const int32_t left = layout.editor_gutter.x;
    const int32_t right = right_of(layout.editor_scroll);
    for (std::size_t row = 0; row < rows; ++row) {
        const int32_t row_y = layout.editor_text.y + static_cast<int32_t>(row) * row_height;
        const kit::Rect band{left, row_y, right - left, row_height};
        kit::blend_rect(canvas, band, colour::band, kGroundOpacity);
        kit::blend_rect(canvas, band, kPauseColour, kPauseOpacity);
        if (more && row + 1 == rows) {
            std::string text = words.more_pauses;
            const std::size_t mark = text.find("{count}");
            if (mark != std::string::npos)
                text.replace(mark, 7, std::to_string(total - row));
            cut_text(
                canvas,
                {left + kPadding * 2, row_y, band.width - kPadding * 2, row_height},
                text,
                kit::Align::left,
                colour::text_tertiary
            );
            break;
        }
        const BrainLabPause& pause = editor.pauses[row];
        const kit::Colour seat =
            pause.seat < view.seats.size() ? view.seats[pause.seat].colour : colour::text_tertiary;
        paint(canvas, {left + kPadding, row_y + 2, kSwatchWidth, row_height - 4}, seat);
        std::string place = std::to_string(pause.seat + 1) + "  " + pause.path;
        if (pause.line > 0)
            place += ":" + std::to_string(pause.line);
        const int32_t text_x = left + kPadding * 2 + kSwatchWidth;
        const int32_t place_width = kit::measure_text(canvas, kit::FontRole::small, place);
        cut_text(
            canvas,
            {text_x, row_y, std::max(right - text_x, int32_t{0}), row_height},
            place,
            kit::Align::left,
            colour::text
        );
        const int32_t message_x = text_x + place_width + kMarkerGap * 2;
        if (!pause.message.empty() && message_x < right)
            cut_text(
                canvas,
                {message_x, row_y, right - message_x, row_height},
                pause.message,
                kit::Align::left,
                kPauseColour
            );
    }
    // A rule in the pauses' colour under the list parts it from the lines.
    paint(
        canvas,
        {left, layout.editor_text.y + static_cast<int32_t>(rows) * row_height - 1, right - left, 1},
        kPauseColour
    );
}

/// Draws the scroll bar: its track, and a thumb as long as the share of the
/// shown lines the rows show, where the top line lies among them.
///
/// @param canvas where it is drawn
/// @param layout where everything is
/// @param buffer the file shown
/// @param rows the rows of text
void draw_scroll(
    const kit::Canvas& canvas, const Layout& layout, const BrainLabBuffer& buffer, std::size_t rows
) {
    const kit::Rect& track = layout.editor_scroll;
    if (track.width <= 0 || track.height <= 0)
        return;
    kit::blend_rect(canvas, track, colour::list, kTrackOpacity);
    const std::size_t total = brain_lab_shown_count(buffer);
    if (total <= rows || rows == 0)
        return;
    const auto height = static_cast<int64_t>(track.height);
    const int64_t thumb = std::max<int64_t>(
        height * static_cast<int64_t>(rows) / static_cast<int64_t>(total), kLeastThumb
    );
    const auto top = static_cast<int64_t>(brain_lab_shown_index(buffer, buffer.area.top));
    const auto most = static_cast<int64_t>(total - rows);
    const int64_t offset = (height - thumb) * std::min(top, most) / most;
    paint(
        canvas,
        {track.x + 1,
         track.y + static_cast<int32_t>(offset),
         track.width - 2,
         static_cast<int32_t>(thumb)},
        colour::control_hover
    );
}

/// Draws one line of a file: its colours, the words found, a folded
/// block's marker and its closing words.
///
/// @param canvas the lines' picture, clipped to them
/// @param buffer the file
/// @param line the line, from 0
/// @param spans the line's coloured pieces; empty draws it in one colour
/// @param at where the line's text starts and its row's top
void draw_line(
    const kit::Canvas& canvas,
    const BrainLabBuffer& buffer,
    std::size_t line,
    const std::vector<LuaSpan>& spans,
    kit::Point at
) {
    const std::string& raw = buffer.area.lines[line];
    const std::string shown = kit::shown_line(raw);
    const auto x_of = [&](std::size_t byte) {
        return at.x + kit::measure_text(
                          canvas,
                          kit::FontRole::small,
                          std::string_view(shown).substr(0, shown_byte(raw, byte))
                      );
    };
    // The words the last find found, marked behind the text.
    if (buffer.found && buffer.found->line == line) {
        const int32_t from = x_of(buffer.found->column);
        const int32_t to = x_of(buffer.found->column + buffer.found_bytes);
        kit::blend_rect(
            canvas,
            {from, at.y + 1, std::max(to - from, int32_t{2}), row_height - 2},
            colour::accent,
            kFoundOpacity
        );
    }
    int32_t x = at.x;
    if (spans.empty()) {
        const int32_t width = kit::measure_text(canvas, kit::FontRole::small, shown);
        if (!shown.empty())
            kit::box_text(
                canvas,
                kit::FontRole::small,
                shown,
                {x, at.y, std::max(width + 1, int32_t{1}), row_height},
                kit::Align::left,
                colour::text
            );
        x += width;
    }
    for (const LuaSpan& span : spans) {
        const std::size_t from = shown_byte(raw, span.start);
        const std::size_t to = shown_byte(raw, span.start + span.length);
        const std::string_view piece = std::string_view(shown).substr(from, to - from);
        const int32_t width = kit::measure_text(canvas, kit::FontRole::small, piece);
        if (piece.find_first_not_of(' ') != std::string_view::npos)
            kit::box_text(
                canvas,
                kit::FontRole::small,
                piece,
                {x, at.y, std::max(width + 1, int32_t{1}), row_height},
                kit::Align::left,
                lua_colour(span.ink)
            );
        x += width;
    }
    // A folded block: a marker, then the words it closes with.
    if (!brain_lab_folded(buffer, line))
        return;
    const LuaFold* fold = brain_lab_fold_at(buffer, line);
    if (fold == nullptr)
        return;
    const int32_t marker_width =
        kit::measure_text(canvas, kit::FontRole::small, kFoldedMark) + kMarkerGap * 2;
    const kit::Rect marker{x + kMarkerGap, at.y + 1, marker_width, row_height - 2};
    kit::blend_rect(canvas, marker, colour::raised, kOpaque);
    edge(canvas, marker, colour::raised_border);
    kit::box_text(
        canvas,
        kit::FontRole::small,
        kFoldedMark,
        marker,
        kit::Align::centre,
        colour::text_secondary
    );
    if (fold->kind == LuaFoldKind::arm)
        return;
    const std::string_view closer = trimmed(buffer.area.lines[fold->last]);
    if (closer.empty())
        return;
    const int32_t closer_x = right_of(marker) + kMarkerGap;
    kit::box_text(
        canvas,
        kit::FontRole::small,
        closer,
        {closer_x, at.y, kit::measure_text(canvas, kit::FontRole::small, closer) + 1, row_height},
        kit::Align::left,
        colour::text_tertiary
    );
}

} // namespace

kit::Rect editor_lines(const Layout& layout, const BrainLabEditor& editor) noexcept {
    const std::size_t listed = layout.editor_rows - text_rows(layout, editor);
    const int32_t top = layout.editor_text.y + static_cast<int32_t>(listed) * row_height;
    return {
        layout.editor_numbers.x,
        top,
        std::max(right_of(layout.editor_text) - layout.editor_numbers.x, int32_t{0}),
        std::max(bottom_of(layout.editor_text) - top, int32_t{0})
    };
}

void draw_editor_body(
    const kit::Canvas& canvas, const Layout& layout, const View& view, const Words& words
) {
    if (layout.editor_text.width <= 0)
        return;
    const BrainLabEditor* editor = view.editor;
    const BrainLabBuffer* buffer = editor != nullptr ? brain_lab_current(*editor) : nullptr;
    if (editor != nullptr)
        draw_files(canvas, layout, *editor);

    // The gutter, the numbers and the lines.
    const kit::Rect gutter{
        layout.editor_gutter.x,
        layout.editor_text.y,
        right_of(layout.editor_numbers) - layout.editor_gutter.x,
        layout.editor_text.height
    };
    kit::blend_rect(canvas, gutter, colour::list, kGroundOpacity);
    kit::blend_rect(
        canvas,
        {layout.editor_text.x,
         layout.editor_text.y,
         right_of(layout.editor_scroll) - layout.editor_text.x,
         layout.editor_text.height},
        colour::well,
        kGroundOpacity
    );
    paint(
        canvas,
        {right_of(layout.editor_numbers) - 1, layout.editor_text.y, 1, layout.editor_text.height},
        colour::rule
    );
    const kit::Rect lines_box =
        editor != nullptr ? editor_lines(layout, *editor) : layout.editor_text;
    const int32_t text_x = layout.editor_text.x + kPadding;
    if (buffer == nullptr) {
        cut_text(
            canvas,
            {text_x, lines_box.y, layout.editor_text.width - kPadding, row_height},
            words.no_file,
            kit::Align::left,
            colour::text_tertiary
        );
    } else {
        const std::size_t rows = text_rows(layout, *editor);
        const kit::TextArea& area = buffer->area;
        const bool lua = lua_file(buffer->path);
        const std::vector<std::size_t> shown = brain_lab_shown_lines(*buffer, rows);
        const kit::Canvas text_canvas = kit::clipped(
            canvas, {layout.editor_text.x, lines_box.y, layout.editor_text.width, lines_box.height}
        );
        // The colours carried into each line shown, from every line above it.
        LuaCarry carry;
        std::size_t coloured = 0;
        int32_t row_y = lines_box.y;
        for (const std::size_t line : shown) {
            if (lua)
                for (; coloured < line; ++coloured)
                    std::ignore = lua_spans(area.lines[coloured], carry);
            const std::vector<LuaSpan> spans =
                lua ? lua_spans(area.lines[line], carry) : std::vector<LuaSpan>{};
            coloured = line + 1;
            const bool caret_line = area.caret.line == line;
            const bool mistaken = buffer->mistake_line > 0 &&
                                  static_cast<std::size_t>(buffer->mistake_line) == line + 1;
            const kit::Rect band{
                layout.editor_numbers.x,
                row_y,
                right_of(layout.editor_text) - layout.editor_numbers.x,
                row_height
            };
            if (caret_line)
                kit::blend_rect(canvas, band, colour::raised, kCaretLineOpacity);
            if (mistaken)
                kit::blend_rect(canvas, band, kStopColour, kMistakeOpacity);
            // A pause's line is marked where the debugger's breakpoints will be.
            bool paused = false;
            for (const BrainLabPause& pause : editor->pauses)
                paused = paused || ((view.editor_seats & (1U << pause.seat)) != 0 &&
                                    pause.path == buffer->path && pause.line > 0 &&
                                    static_cast<std::size_t>(pause.line) == line + 1);
            if (paused)
                paint(
                    canvas,
                    {layout.editor_gutter.x + 2,
                     row_y + 2,
                     layout.editor_gutter.width - 4,
                     row_height - 4},
                    kPauseColour
                );
            kit::Colour number_ink = caret_line ? colour::text : colour::text_tertiary;
            if (mistaken)
                number_ink = kStopColour;
            cut_text(
                canvas,
                {layout.editor_numbers.x,
                 row_y,
                 layout.editor_numbers.width - kPadding * 2,
                 row_height},
                std::to_string(line + 1),
                kit::Align::right,
                number_ink
            );
            if (brain_lab_fold_at(*buffer, line) != nullptr) {
                const bool folded = brain_lab_folded(*buffer, line);
                fold_mark(
                    canvas,
                    {layout.editor_folds.x + (layout.editor_folds.width - kArrowSide) / 2,
                     row_y + (row_height - kArrowSide) / 2},
                    folded,
                    folded ? colour::accent : colour::text_tertiary
                );
            }
            draw_line(text_canvas, *buffer, line, spans, {text_x, row_y});
            if (caret_line) {
                const std::string text = kit::shown_line(area.lines[line]);
                const int32_t caret_x =
                    text_x + kit::measure_text(
                                 canvas,
                                 kit::FontRole::small,
                                 std::string_view(text).substr(
                                     0, shown_byte(area.lines[line], area.caret.column)
                                 )
                             );
                // A clear caret while the lines take the keys; a quiet one otherwise.
                kit::blend_rect(
                    text_canvas,
                    {caret_x, row_y + 1, editor->focused ? 2 : 1, row_height - 2},
                    editor->focused ? colour::text : colour::text_tertiary,
                    kOpaque
                );
            }
            row_y += row_height;
        }
        draw_scroll(canvas, layout, *buffer, rows);
    }
    if (editor == nullptr)
        return;
    draw_pauses(canvas, layout, view, words);
    // A frame round the lines while they take the keys.
    if (editor->focused)
        edge(
            canvas,
            {layout.editor_gutter.x,
             lines_box.y,
             right_of(layout.editor_scroll) - layout.editor_gutter.x,
             lines_box.height},
            colour::accent
        );

    // The status line: the last save, a mistake, a change on disk or a
    // pause; at its right, who has the keys.
    const kit::Rect& status = layout.editor_status;
    const std::string_view hint =
        editor->focused || editor->find_focused ? words.editor_typing : words.editor_click;
    const int32_t hint_width = std::min(
        kit::measure_text(canvas, kit::FontRole::small, hint) + kPadding * 2, status.width / 2
    );
    cut_text(
        canvas,
        {status.x + kPadding, status.y, status.width - hint_width - kPadding * 3, row_height},
        editor->status,
        kit::Align::left,
        editor->status_mistake ? kStopColour : colour::text_secondary
    );
    cut_text(
        canvas,
        {right_of(status) - hint_width, status.y, hint_width - kPadding, row_height},
        hint,
        kit::Align::right,
        editor->focused || editor->find_focused ? colour::accent : colour::text_tertiary
    );
}

std::optional<kit::AreaPlace> editor_place(
    const Layout& layout, const BrainLabEditor& editor, kit::Point at, const kit::Fonts* fonts
) {
    const BrainLabBuffer* buffer = brain_lab_current(editor);
    const kit::Rect lines = editor_lines(layout, editor);
    if (buffer == nullptr || !kit::contains(lines, at))
        return std::nullopt;
    const std::size_t row = static_cast<std::size_t>((at.y - lines.y) / row_height);
    const std::vector<std::size_t> shown = brain_lab_shown_lines(*buffer, row + 1);
    if (shown.empty())
        return std::nullopt;
    const std::size_t line = shown.back();
    const std::string& raw = buffer->area.lines[line];
    // The character whose middle lies past the point, measured as drawn.
    const int32_t along = at.x - (layout.editor_text.x + kPadding);
    const std::string text = kit::shown_line(raw);
    std::size_t column = 0;
    while (column < raw.size()) {
        std::size_t next = column + 1;
        while (next < raw.size() && (static_cast<unsigned char>(raw[next]) & 0xC0U) == 0x80U)
            ++next;
        const int32_t left =
            small_width(fonts, std::string_view(text).substr(0, shown_byte(raw, column)));
        const int32_t right =
            small_width(fonts, std::string_view(text).substr(0, shown_byte(raw, next)));
        if (along < (left + right) / 2)
            break;
        column = next;
    }
    return kit::AreaPlace{line, column};
}

std::optional<std::size_t>
editor_fold_at(const Layout& layout, const BrainLabEditor& editor, kit::Point at) {
    const BrainLabBuffer* buffer = brain_lab_current(editor);
    const kit::Rect lines = editor_lines(layout, editor);
    if (buffer == nullptr || !kit::contains(layout.editor_folds, at) || at.y < lines.y)
        return std::nullopt;
    const std::size_t row = static_cast<std::size_t>((at.y - lines.y) / row_height);
    const std::vector<std::size_t> shown = brain_lab_shown_lines(*buffer, row + 1);
    if (shown.size() != row + 1 || brain_lab_fold_at(*buffer, shown.back()) == nullptr)
        return std::nullopt;
    return shown.back();
}

std::optional<std::size_t>
editor_pause_at(const Layout& layout, const BrainLabEditor& editor, kit::Point at) noexcept {
    const std::size_t rows = layout.editor_rows - text_rows(layout, editor);
    const kit::Rect listed{
        layout.editor_gutter.x,
        layout.editor_text.y,
        right_of(layout.editor_scroll) - layout.editor_gutter.x,
        static_cast<int32_t>(rows) * row_height
    };
    if (rows == 0 || !kit::contains(listed, at))
        return std::nullopt;
    const std::size_t row = static_cast<std::size_t>((at.y - listed.y) / row_height);
    const bool more = editor.pauses.size() + editor.pauses_dropped > rows;
    if (row >= editor.pauses.size() || (more && row + 1 == rows))
        return std::nullopt;
    return row;
}

std::optional<std::size_t>
editor_scroll_at(const Layout& layout, const BrainLabEditor& editor, kit::Point at) {
    const BrainLabBuffer* buffer = brain_lab_current(editor);
    const kit::Rect& track = layout.editor_scroll;
    if (buffer == nullptr || !kit::contains(track, at) || track.height <= 0)
        return std::nullopt;
    const std::size_t rows = text_rows(layout, editor);
    const std::size_t total = brain_lab_shown_count(*buffer);
    if (total <= rows)
        return std::nullopt;
    // The point's share of the bar picks the shown line at the top.
    const auto along = static_cast<std::size_t>(at.y - track.y);
    const std::size_t wanted = (total - rows) * along / static_cast<std::size_t>(track.height);
    return brain_lab_step_shown(*buffer, 0, wanted, true);
}

} // namespace oa::app::brain_lab_panels
