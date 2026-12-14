// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The editor's contents as the Brain Lab panels draw them, under its title
// row (brain_lab_panels.hpp): the folder's files, the gutter, the numbers,
// the lines with their colours and folds, the scroll bar, the errors and
// brain.debug.pause calls that stopped the match, an error's words beside
// its line, and the status line; and
// what a point of them falls on. Everything is drawn with blends, in the
// kit's colours as OA's dialogs are (the files a nav list, the lines a text
// field's well), Lua's own colours taken from the kit's category tints. The
// kit has no monospaced face and OA ships none, so code is drawn in the
// kit's small text, each space of a line's indentation as wide as a figure
// and each space after it half that, at least the font's own, so that
// indentation and the gaps between words read as they would in a
// monospaced face.

#include "oa/app/brain_lab_panels.hpp"

#include "oa/app/brain_lab_editor.hpp"
#include "oa/ui/kit/mini_window.hpp"
#include "oa/ui/kit/text_area.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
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
/// A rounded blend that lays its colour on whole, in 256ths.
constexpr uint32_t kSolid = 256;
/// How opaque the band across the caret's line is, in 256ths.
constexpr uint32_t kCaretLineOpacity = 128;
/// How opaque the band across a mistake's line is, in 256ths.
constexpr uint32_t kMistakeOpacity = 56;
/// How opaque the mark behind the words found is, in 256ths.
constexpr uint32_t kFoundOpacity = 120;
/// How opaque a listed pause's or error's row is, in 256ths.
constexpr uint32_t kPauseOpacity = 72;
/// How opaque the band across an error's line is, in 256ths.
constexpr uint32_t kErrorLineOpacity = 72;
/// The indent of a listed traceback line past its error's place, in points.
constexpr int32_t kTracebackIndent = 12;
/// The least width of an error's words beside its line, in points: under
/// it, the words lie over the line's end.
constexpr int32_t kLeastErrorNote = 120;
/// The width of the accent's marker at the left of the file shown's row,
/// in points, as a nav list marks its open section.
constexpr int32_t kShownBar = 2;
/// Points between the editor's edges and the words at its left and right
/// (the files' names, the status line): the dialogs' title inset, which
/// the editor's title keeps too.
constexpr int32_t kBodyInset = kit::mini_title_inset;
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

/// The text a space of indentation is as wide as: a figure.
constexpr std::string_view kIndentSpace = "0";

/// A run of a line of code's words between spaces, and where it starts.
struct CodeRun {
    std::size_t from{}; ///< its first byte
    std::size_t to{};   ///< the byte after its last
    int32_t x{};        ///< its left, in points from the line's
};

/// Returns how wide a line of code's spaces are: one of its indentation, a
/// figure; one after it, half a figure, at least the font's own space.
///
/// @param measure a text's width in the small font
/// @return the indentation's space and the inner space, in points
std::pair<int32_t, int32_t> code_spaces(const kit::Measure& measure) {
    const int32_t figure = std::max(measure(kIndentSpace), int32_t{1});
    return {figure, std::max(figure / 2, measure(" "))};
}

/// Returns a line of code's runs of words, each where it starts: each space
/// of its indentation as wide as a figure, each space after it half that.
///
/// @param measure a text's width in the small font
/// @param line the line, its tabs already shown as spaces
/// @param bytes how many of its bytes to lay out
/// @param[out] end where the laid-out bytes end, in points
/// @return the runs, the last cut at bytes
std::vector<CodeRun>
code_runs(const kit::Measure& measure, std::string_view line, std::size_t bytes, int32_t& end) {
    bytes = std::min(bytes, line.size());
    const auto [indent_space, inner_space] = code_spaces(measure);
    std::vector<CodeRun> runs;
    int32_t x = 0;
    bool indenting = true;
    std::size_t at = 0;
    while (at < bytes) {
        if (line[at] == ' ') {
            x += indenting ? indent_space : inner_space;
            ++at;
            continue;
        }
        indenting = false;
        const std::size_t stop = std::min(std::min(line.find(' ', at), line.size()), bytes);
        runs.push_back({at, stop, x});
        x += measure(line.substr(at, stop - at));
        at = stop;
    }
    end = x;
    return runs;
}

/// Returns the width of the start of a line of code, laid out as code_runs
/// lays it out.
///
/// @param measure a text's width in the small font
/// @param line the whole line, its tabs already shown as spaces
/// @param bytes how many of its bytes to measure
/// @return the width, in points
int32_t code_width(const kit::Measure& measure, std::string_view line, std::size_t bytes) {
    int32_t end = 0;
    std::ignore = code_runs(measure, line, bytes, end);
    return end;
}

/// Returns a measure in the small font as a canvas draws it.
///
/// @param canvas the canvas
/// @return the measure
kit::Measure canvas_measure(const kit::Canvas& canvas) {
    return [&canvas](std::string_view text) {
        return kit::measure_text(canvas, kit::FontRole::small, text);
    };
}

/// Draws a piece of a line of code where code_runs puts its words.
///
/// @param canvas where it is drawn, clipped to the lines
/// @param line the whole line, its tabs already shown as spaces
/// @param runs the line's runs (code_runs)
/// @param from the piece's first byte
/// @param to the byte after its last
/// @param at the line's left and its row's top
/// @param ink its colour
void draw_code(
    const kit::Canvas& canvas,
    std::string_view line,
    const std::vector<CodeRun>& runs,
    std::size_t from,
    std::size_t to,
    kit::Point at,
    kit::Colour ink
) {
    const kit::Measure measure = canvas_measure(canvas);
    for (const CodeRun& run : runs) {
        const std::size_t first = std::max(from, run.from);
        const std::size_t last = std::min(to, run.to);
        if (first >= last)
            continue;
        const std::string_view words = line.substr(first, last - first);
        const int32_t width = measure(words);
        const int32_t x = at.x + run.x +
                          (first > run.from ? measure(line.substr(run.from, first - run.from)) : 0);
        kit::box_text(
            canvas,
            kit::FontRole::small,
            words,
            {x, at.y, std::max(width + 1, int32_t{1}), row_height},
            kit::Align::left,
            ink
        );
    }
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
    // The kit's category tints, which the key editor shows on the same
    // surfaces: violet keywords, blue globals, green strings, orange numbers
    // and quiet comments. The brand gold stays the OA mark's alone.
    switch (ink) {
    case LuaInk::plain:
        return colour::text;
    case LuaInk::keyword:
        return colour::category_groups;
    case LuaInk::global:
        return colour::information;
    case LuaInk::string:
        return colour::category_camera;
    case LuaInk::number:
        return colour::category_hacks;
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
/// @return how many rows the text has under the rows listed over it
std::size_t text_rows(const Layout& layout, const BrainLabEditor& editor) {
    const std::size_t listed = std::min(brain_lab_listed_rows_shown(editor), layout.editor_rows);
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
    paint(canvas, list, colour::list);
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
            paint(canvas, row, colour::list_selected);
            paint(canvas, {row.x, row.y + 2, kShownBar, row_height - 4}, colour::accent);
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
            ink = colour::hint;
        const kit::Canvas cell = kit::clipped(canvas, row);
        int32_t x = row.x + kBodyInset;
        const int32_t folder_width = kit::measure_text(canvas, kit::FontRole::small, folder);
        if (!folder.empty())
            kit::box_text(
                cell,
                kit::FontRole::small,
                folder,
                {x, row_y, folder_width + 1, row_height},
                kit::Align::left,
                colour::hint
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

/// Draws the rows listed over the lines: each error that suspended a
/// brain, with its seat, place and words and the lines of its traceback
/// under it, the one the choices act on marked, then each brain.debug.pause
/// call that stopped the match, and how many more when they do not all fit.
///
/// @param canvas where it is drawn
/// @param layout where everything is
/// @param view what is shown
/// @param words the words
void draw_listed(
    const kit::Canvas& canvas, const Layout& layout, const View& view, const Words& words
) {
    const BrainLabEditor& editor = *view.editor;
    const std::size_t rows = std::min(brain_lab_listed_rows_shown(editor), layout.editor_rows);
    if (rows == 0)
        return;
    const std::vector<BrainLabListed> listed = brain_lab_listed(editor);
    const std::size_t total = listed.size() + editor.pauses_dropped;
    const bool more = total > rows;
    const int32_t left = layout.editor_gutter.x;
    const int32_t right = right_of(layout.editor_scroll);
    const kit::Colour rule_ink = editor.errors.empty() ? kPauseColour : kStopColour;
    for (std::size_t row = 0; row < rows; ++row) {
        const int32_t row_y = layout.editor_text.y + static_cast<int32_t>(row) * row_height;
        const kit::Rect band{left, row_y, right - left, row_height};
        paint(canvas, band, colour::panel);
        if (more && row + 1 == rows) {
            kit::blend_rect(canvas, band, rule_ink, kPauseOpacity);
            std::string text = editor.errors.empty() ? words.more_pauses : words.more_listed;
            const std::size_t mark = text.find("{count}");
            if (mark != std::string::npos)
                text.replace(mark, 7, std::to_string(total - row));
            cut_text(
                canvas,
                {left + kPadding * 2, row_y, band.width - kPadding * 2, row_height},
                text,
                kit::Align::left,
                colour::hint
            );
            break;
        }
        const BrainLabListed& shown = listed[row];
        const bool error = shown.kind != BrainLabListedKind::pause;
        const kit::Colour ink = error ? kStopColour : kPauseColour;
        kit::blend_rect(canvas, band, ink, kPauseOpacity);
        // The error the choices act on, as a nav list marks its open section.
        if (error && shown.index == editor.error_chosen && editor.errors.size() > 1)
            paint(canvas, {left, row_y + 2, kShownBar, row_height - 4}, colour::accent);
        const kit::Colour seat =
            shown.seat < view.seats.size() ? view.seats[shown.seat].colour : colour::hint;
        const int32_t text_x = left + kPadding * 2 + kSwatchWidth;
        if (shown.kind == BrainLabListedKind::traceback) {
            // A traceback line, quieter and indented under its error.
            const int32_t indent_x = text_x + kTracebackIndent;
            cut_text(
                canvas,
                {indent_x, row_y, std::max(right - indent_x, int32_t{0}), row_height},
                shown.text,
                kit::Align::left,
                colour::text_secondary
            );
            continue;
        }
        paint(canvas, {left + kPadding, row_y + 2, kSwatchWidth, row_height - 4}, seat);
        std::string place = std::to_string(shown.seat + 1) + "  " + shown.path;
        if (shown.line > 0)
            place += ":" + std::to_string(shown.line);
        const int32_t place_width = kit::measure_text(canvas, kit::FontRole::small, place);
        cut_text(
            canvas,
            {text_x, row_y, std::max(right - text_x, int32_t{0}), row_height},
            place,
            kit::Align::left,
            colour::text
        );
        const int32_t message_x = text_x + place_width + kMarkerGap * 2;
        if (!shown.text.empty() && message_x < right)
            cut_text(
                canvas,
                {message_x, row_y, right - message_x, row_height},
                shown.text,
                kit::Align::left,
                ink
            );
    }
    // A rule in the list's colour under it parts it from the lines.
    paint(
        canvas,
        {left, layout.editor_text.y + static_cast<int32_t>(rows) * row_height - 1, right - left, 1},
        rule_ink
    );
}

/// Draws an error's words beside its line, as a tip: on the danger's tint
/// in its border, after the line's text, or over the line's end where the
/// lines leave too little room after it.
///
/// @param canvas the lines' picture, clipped to them
/// @param lines the lines' rectangle
/// @param line_end where the line's text ends, in points
/// @param row_y the line's row's top
/// @param message the error's words
void draw_error_note(
    const kit::Canvas& canvas,
    const kit::Rect& lines,
    int32_t line_end,
    int32_t row_y,
    std::string_view message
) {
    if (message.empty())
        return;
    const int32_t width = kit::measure_text(canvas, kit::FontRole::small, message) + kMarkerGap * 2;
    const int32_t room = right_of(lines) - kPadding;
    int32_t x = line_end + kMarkerGap * 2;
    if (room - x < std::min(width, kLeastErrorNote))
        x = std::max(room - std::min(width, room - lines.x), lines.x);
    const kit::Rect note{x, row_y + 1, std::min(width, room - x), row_height - 2};
    if (note.width <= kMarkerGap * 2)
        return;
    kit::blend_corner_rect(canvas, note, kit::control_radius_for(note.height), kStopColour, kSolid);
    kit::blend_corner_rect(
        canvas,
        {note.x + 1, note.y + 1, note.width - 2, note.height - 2},
        kit::control_radius_for(note.height) - 1,
        colour::danger_tint,
        kSolid
    );
    cut_text(
        canvas,
        {note.x + kMarkerGap, row_y, note.width - kMarkerGap * 2, row_height},
        message,
        kit::Align::left,
        colour::text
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
    const std::size_t total = brain_lab_shown_count(buffer);
    if (total <= rows || rows == 0)
        return;
    // The kit's scroll bar, centred in the bar's column.
    const int32_t bar = std::min(kit::mini_scroll_width, track.width);
    kit::draw_mini_scroll(
        canvas,
        {track.x, track.y, track.width - (track.width - bar) / 2, track.height},
        brain_lab_shown_index(buffer, buffer.area.top),
        rows,
        total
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
    const kit::Measure measure = canvas_measure(canvas);
    const auto x_of = [&](std::size_t byte) {
        return at.x + code_width(measure, shown, shown_byte(raw, byte));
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
    int32_t line_end = 0;
    const std::vector<CodeRun> runs = code_runs(measure, shown, shown.size(), line_end);
    if (spans.empty())
        draw_code(canvas, shown, runs, 0, shown.size(), at, colour::text);
    for (const LuaSpan& span : spans)
        draw_code(
            canvas,
            shown,
            runs,
            shown_byte(raw, span.start),
            shown_byte(raw, span.start + span.length),
            at,
            lua_colour(span.ink)
        );
    const int32_t x = at.x + line_end;
    // A folded block: a marker, then the words it closes with.
    if (!brain_lab_folded(buffer, line))
        return;
    const LuaFold* fold = brain_lab_fold_at(buffer, line);
    if (fold == nullptr)
        return;
    const int32_t marker_width =
        kit::measure_text(canvas, kit::FontRole::small, kFoldedMark) + kMarkerGap * 2;
    const kit::Rect marker{x + kMarkerGap, at.y + 1, marker_width, row_height - 2};
    // The marker as the kit's label chip: its flat tint inside its border.
    kit::blend_corner_rect(
        canvas, marker, kit::control_radius_for(marker.height), colour::chip_border, kSolid
    );
    kit::blend_corner_rect(
        canvas,
        {marker.x + 1, marker.y + 1, marker.width - 2, marker.height - 2},
        kit::control_radius_for(marker.height) - 1,
        colour::chip_face,
        kSolid
    );
    kit::box_text(
        canvas, kit::FontRole::small, kFoldedMark, marker, kit::Align::centre, colour::hint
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
        colour::hint
    );
}

} // namespace

kit::Rect editor_lines(const Layout& layout, const BrainLabEditor& editor) {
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
    // The gutter on the list's surface, the lines in a text field's well.
    paint(canvas, gutter, colour::list);
    paint(
        canvas,
        {layout.editor_text.x,
         layout.editor_text.y,
         right_of(layout.editor_scroll) - layout.editor_text.x,
         layout.editor_text.height},
        colour::well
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
            colour::hint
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
            // An error that suspended a seat playing this file, on this line.
            const BrainLabSuspend* erred = nullptr;
            for (const BrainLabSuspend& error : editor->errors)
                if (erred == nullptr && (view.editor_seats & (1U << error.seat)) != 0 &&
                    error.path == buffer->path && error.line > 0 &&
                    static_cast<std::size_t>(error.line) == line + 1)
                    erred = &error;
            if (caret_line)
                kit::blend_rect(canvas, band, colour::hover, kCaretLineOpacity);
            if (mistaken)
                kit::blend_rect(canvas, band, kStopColour, kMistakeOpacity);
            if (erred != nullptr)
                kit::blend_rect(canvas, band, kStopColour, kErrorLineOpacity);
            // A pause's line, and an error's, are marked where the
            // debugger's breakpoints will be.
            bool paused = false;
            for (const BrainLabPause& pause : editor->pauses)
                paused = paused || ((view.editor_seats & (1U << pause.seat)) != 0 &&
                                    pause.path == buffer->path && pause.line > 0 &&
                                    static_cast<std::size_t>(pause.line) == line + 1);
            if (paused || erred != nullptr)
                paint(
                    canvas,
                    {layout.editor_gutter.x + 2,
                     row_y + 2,
                     layout.editor_gutter.width - 4,
                     row_height - 4},
                    erred != nullptr ? kStopColour : kPauseColour
                );
            kit::Colour number_ink = caret_line ? colour::text : colour::hint;
            if (mistaken || erred != nullptr)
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
                    folded ? colour::accent : colour::hint
                );
            }
            draw_line(text_canvas, *buffer, line, spans, {text_x, row_y});
            // The error's words beside its line.
            if (erred != nullptr) {
                const std::string text = kit::shown_line(area.lines[line]);
                const int32_t line_end =
                    text_x + code_width(canvas_measure(canvas), text, text.size());
                draw_error_note(
                    text_canvas,
                    {layout.editor_text.x, lines_box.y, layout.editor_text.width, lines_box.height},
                    line_end,
                    row_y,
                    erred->message
                );
            }
            if (caret_line) {
                const std::string text = kit::shown_line(area.lines[line]);
                const int32_t caret_x = text_x + code_width(
                                                     canvas_measure(canvas),
                                                     text,
                                                     shown_byte(area.lines[line], area.caret.column)
                                                 );
                // A clear caret while the lines take the keys; a quiet one otherwise.
                kit::blend_rect(
                    text_canvas,
                    {caret_x, row_y + 1, editor->focused ? 2 : 1, row_height - 2},
                    editor->focused ? colour::text : colour::hint,
                    kOpaque
                );
            }
            row_y += row_height;
        }
        draw_scroll(canvas, layout, *buffer, rows);
    }
    if (editor == nullptr)
        return;
    draw_listed(canvas, layout, view, words);
    // A frame round the lines while they take the keys.
    if (editor->focused)
        edge(
            canvas,
            {layout.editor_gutter.x,
             lines_box.y,
             right_of(layout.editor_scroll) - layout.editor_gutter.x,
             lines_box.height},
            colour::focus
        );

    // The status line: the last save, a mistake, a change on disk or a
    // pause; at its right, who has the keys.
    const kit::Rect& status = layout.editor_status;
    const std::string_view hint =
        editor->focused || editor->find_focused ? words.editor_typing : words.editor_click;
    const int32_t hint_width = std::min(
        kit::measure_text(canvas, kit::FontRole::small, hint) + kPadding, status.width / 2
    );
    cut_text(
        canvas,
        {status.x + kBodyInset,
         status.y,
         status.width - hint_width - 2 * kBodyInset - kPadding,
         row_height},
        editor->status,
        kit::Align::left,
        editor->status_mistake ? kStopColour : colour::text_secondary
    );
    cut_text(
        canvas,
        {right_of(status) - kBodyInset - hint_width, status.y, hint_width, row_height},
        hint,
        kit::Align::right,
        editor->focused || editor->find_focused ? colour::focus : colour::hint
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
    const kit::Measure measure = [fonts](std::string_view words) {
        return small_width(fonts, words);
    };
    std::size_t column = 0;
    while (column < raw.size()) {
        std::size_t next = column + 1;
        while (next < raw.size() && (static_cast<unsigned char>(raw[next]) & 0xC0U) == 0x80U)
            ++next;
        const int32_t left = code_width(measure, text, shown_byte(raw, column));
        const int32_t right = code_width(measure, text, shown_byte(raw, next));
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
editor_listed_at(const Layout& layout, const BrainLabEditor& editor, kit::Point at) {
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
    const std::size_t count = brain_lab_listed(editor).size();
    const bool more = count + editor.pauses_dropped > rows;
    if (row >= count || (more && row + 1 == rows))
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
