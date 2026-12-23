// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/frame_stats_panel.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace oa::app::frame_stats_panel {

using frame_pacing::FrameStatsRowKind;
using frame_pacing::FrameStatsText;
using frame_pacing::kFrameStatsValueColumns;
using frame_pacing::TimeSeverity;

namespace {

/// Returns a text's width, 0 for an empty one.
///
/// @param measure the widths of the table's texts
/// @param view the text
/// @return source pixels
int text_width(const TextWidthHooks& measure, std::string_view view) {
    if (view.empty() || measure.width == nullptr)
        return 0;
    return std::max(0, measure.width(measure.context, view));
}

/// Returns a table text's width, 0 for an empty one.
///
/// @param measure the widths of the table's texts
/// @param text the text
/// @return source pixels
int text_width(const TextWidthHooks& measure, const FrameStatsText& text) {
    return text_width(measure, text.view());
}

/// Returns how many bytes of a text's start fit in a width without ending
/// inside a character (frame_pacing::whole_characters).
///
/// @param measure the widths of the table's texts
/// @param text the text
/// @param room source pixels the start may take
/// @return bytes of the longest start that fits; 0 when none does
std::size_t fitting_bytes(const TextWidthHooks& measure, std::string_view text, int room) {
    std::size_t fits = 0;
    for (std::size_t end = 1; end <= text.size(); ++end) {
        const auto start = frame_pacing::whole_characters(text, end);
        if (start.size() != end)
            continue;
        if (text_width(measure, start) > room)
            break;
        fits = end;
    }
    return fits;
}

} // namespace

PanelColour severity_colour(TimeSeverity severity, PanelColour ungraded) noexcept {
    switch (severity) {
    case TimeSeverity::within_frame:
        return PanelColour::within_frame;
    case TimeSeverity::within_tick:
        return PanelColour::within_tick;
    case TimeSeverity::over_tick:
        return PanelColour::over_tick;
    case TimeSeverity::none:
        break;
    }
    return ungraded;
}

PanelLayout lay_out_panel(
    const frame_pacing::FrameStatsTable& table,
    const TextWidthHooks& measure,
    int row_height,
    bool graph
) noexcept {
    PanelLayout layout{};
    layout.row_height = row_height;
    layout.rule_y.fill(-1);
    const std::size_t rows = std::min(table.row_count, table.rows.size());
    // The columns' widths, then where they end with the labels at 0. The
    // section headings' names run across the label column and set none of
    // it; the rows that run on set nothing, as their texts are fitted where
    // they are drawn.
    int labels = 0;
    std::array<int, kFrameStatsValueColumns> widths{};
    std::array<int, frame_pacing::kFrameStatsRowsMost> notes{};
    for (std::size_t row = 0; row < rows; ++row) {
        const auto& cells = table.rows[row];
        if (frame_pacing::runs_on(cells.kind))
            continue;
        if (cells.kind != FrameStatsRowKind::heading)
            labels = std::max(labels, text_width(measure, cells.label));
        for (std::size_t column = 0; column < kFrameStatsValueColumns; ++column)
            widths[column] = std::max(widths[column], text_width(measure, cells.values[column]));
    }
    std::array<int, kFrameStatsValueColumns> ends{};
    int end = labels;
    for (std::size_t column = 0; column < kFrameStatsValueColumns; ++column) {
        end += kColumnGap + widths[column];
        ends[column] = end;
    }
    // Each row's note follows the last value it shows; the widest row sets
    // the table's width.
    int table_width = 0;
    for (std::size_t row = 0; row < rows; ++row) {
        const auto& cells = table.rows[row];
        if (frame_pacing::runs_on(cells.kind))
            continue;
        int last =
            cells.kind == FrameStatsRowKind::heading ? text_width(measure, cells.label) : labels;
        for (std::size_t column = 0; column < kFrameStatsValueColumns; ++column)
            if (!cells.values[column].view().empty())
                last = ends[column];
        notes[row] = last + kColumnGap;
        const int note = text_width(measure, cells.note);
        table_width = std::max(table_width, note != 0 ? notes[row] + note : last);
    }
    // The graph's width is kept without the graph too, so the panel keeps
    // its width whatever detail it leaves out.
    const int graph_width = static_cast<int>(frame_pacing::kFrameGraphColumns) * kBarWidth;
    const int framed_graph = graph_width + 2 * kGraphEdge;
    const int content = std::max(table_width, framed_graph);
    const int inner = kBevel + kPadding;
    // A graph wider than the table moves the values and notes right by the
    // difference, keeping the labels at the left.
    const int shift = content - table_width;
    layout.label_x = inner;
    layout.rule_width = content;
    for (std::size_t column = 0; column < kFrameStatsValueColumns; ++column)
        layout.value_right[column] = inner + ends[column] + shift;
    // The rows, each section's under the rule below its heading and the
    // rule's gap.
    int y = inner;
    for (std::size_t row = 0; row < rows; ++row) {
        const FrameStatsRowKind kind = table.rows[row].kind;
        // A heading's note follows its column names, or its name without them.
        const auto& values = table.rows[row].values;
        const bool named_only =
            kind == FrameStatsRowKind::heading &&
            std::all_of(values.begin(), values.end(), [](const FrameStatsText& value) {
                return value.view().empty();
            });
        layout.note_x[row] = frame_pacing::runs_on(kind) ? inner
                             : named_only                ? inner + notes[row]
                                                         : inner + notes[row] + shift;
        layout.row_y[row] = y;
        y += row_height;
        if (kind == FrameStatsRowKind::heading) {
            layout.rule_y[row] = y;
            y += 1 + kRuleGap;
        }
    }
    if (graph) {
        layout.graph.x = inner + content - framed_graph + kGraphEdge;
        layout.graph.y = y + kGraphGap + kGraphEdge;
        layout.graph.width = graph_width;
        layout.graph.height = kGraphHeight;
        y = layout.graph.y + kGraphHeight + kGraphEdge;
    }
    layout.width = 2 * inner + content;
    layout.height = y + inner;
    return layout;
}

RunOnFit fit_run_on_row(
    const frame_pacing::FrameStatsRow& row, const TextWidthHooks& measure, const PanelLayout& layout
) noexcept {
    const int right = layout.width - kBevel - kPadding;
    const auto label = row.label.view();
    const auto note = row.note.view();
    RunOnFit fit{};
    fit.label_bytes = fitting_bytes(measure, label, right - layout.label_x);
    fit.note_x =
        layout.label_x + text_width(measure, label.substr(0, fit.label_bytes)) + kColumnGap;
    if (fit.label_bytes == label.size()) {
        fit.note_bytes = fitting_bytes(measure, note, right - fit.note_x);
        if (fit.note_bytes < note.size()) {
            const auto model = frame_pacing::adapter_model(note);
            fit.note_start = note.size() - model.size();
            fit.note_bytes = fitting_bytes(measure, model, right - fit.note_x);
        }
    }
    return fit;
}

ModeFit fit_mode_row(
    const frame_pacing::FrameStatsRow& row, const TextWidthHooks& measure, const PanelLayout& layout
) noexcept {
    const int right = layout.width - kBevel - kPadding;
    const auto mode = row.label.view();
    const auto version = row.values[frame_pacing::kFrameStatsMostColumn].view();
    const int space = version.empty() ? 0 : text_width(measure, " ");
    const int version_width = text_width(measure, version);
    const int whole = text_width(measure, mode) + space + version_width;
    ModeFit fit{};
    if (whole <= right - layout.label_x) {
        // At the top right, with the mod at the left up to a gap before it.
        fit.mode_x = right - whole;
        fit.mode_bytes = mode.size();
        fit.version_x = right - version_width;
        fit.version_bytes = version.size();
        fit.note_bytes =
            fitting_bytes(measure, row.note.view(), fit.mode_x - kColumnGap - layout.label_x);
        return fit;
    }
    fit.mode_x = layout.label_x;
    fit.mode_bytes = fitting_bytes(measure, mode, right - layout.label_x);
    fit.version_x = layout.label_x + text_width(measure, mode.substr(0, fit.mode_bytes)) + space;
    if (fit.mode_bytes == mode.size())
        fit.version_bytes = fitting_bytes(measure, version, right - fit.version_x);
    return fit;
}

oa::ui::display_layout::Rect battlefield_quarter(const PanelGround& ground) noexcept {
    const auto& field = ground.battlefield;
    const int half_width = field.width / 2;
    const int half_height = field.height / 2;
    const bool top = ground.corner == PanelCorner::top_right;
    return {
        field.x + half_width,
        top ? field.y : field.y + half_height,
        field.width - half_width,
        top ? half_height : field.height - half_height
    };
}

PanelPlace
place_panel(const PanelLayout& layout, const PanelGround& ground, int text_scale) noexcept {
    int scale = std::max(text_scale, 1);
    while (scale > 1 && !fits_quarter(layout, ground, scale))
        --scale;
    const auto& field = ground.battlefield;
    PanelPlace place{};
    place.scale = scale;
    place.panel.width = layout.width * scale;
    place.panel.height = layout.height * scale;
    place.panel.x = field.x + field.width - kInset * scale - place.panel.width;
    const int inset = ground.kept_rows + kInset * scale;
    place.panel.y = ground.corner == PanelCorner::top_right
                        ? field.y + inset
                        : field.y + field.height - inset - place.panel.height;
    return place;
}

bool fits_quarter(const PanelLayout& layout, const PanelGround& ground, int scale) noexcept {
    const auto quarter = battlefield_quarter(ground);
    return (layout.width + kInset) * scale <= quarter.width &&
           (layout.height + kInset) * scale + ground.kept_rows <= quarter.height;
}

PanelFit fit_panel(
    const frame_pacing::FrameStatsTable& widest,
    const TextWidthHooks& measure,
    int row_height,
    const PanelGround& ground,
    int text_scale
) noexcept {
    PanelFit fit{};
    for (std::size_t left_out = 0; left_out <= frame_pacing::kFrameStatsDetails; ++left_out) {
        fit.left_out = left_out;
        fit.layout = lay_out_panel(
            frame_pacing::leave_out_detail(widest, left_out),
            measure,
            row_height,
            frame_pacing::detail_shown(frame_pacing::FrameStatsDetail::graph, left_out)
        );
        // The whole panel takes the largest scale it fits at; with detail
        // left out, scale 1.
        fit.place = place_panel(fit.layout, ground, left_out == 0 ? text_scale : 1);
        if (fits_quarter(fit.layout, ground, fit.place.scale))
            break;
    }
    return fit;
}

int bar_height(uint64_t frame_ns) noexcept {
    const uint64_t capped = std::min(frame_ns, kGraphTopNs);
    const uint64_t rounded = (capped * kGraphHeight + kGraphTopNs / 2) / kGraphTopNs;
    return static_cast<int>(std::max<uint64_t>(rounded, 1));
}

int line_rise(uint64_t time_ns) noexcept {
    return bar_height(time_ns) + 1;
}

std::string_view build_version() {
    static const std::string version = [] {
        std::string text = "v" OA_ENGINE_VERSION;
        constexpr std::string_view label = OA_ENGINE_VERSION_LABEL;
        if (!label.empty())
            text.append("-").append(label);
        return text;
    }();
    return version;
}

void take_census(const FrameStatsSource& source) {
    auto& census = *source.census;
    const uint64_t second = source.window->measuring_since_ns;
    if (census.taken && census.match == source.match && census.second_ns == second)
        return;
    census = {};
    census.taken = true;
    census.second_ns = second;
    census.match = source.match;
    source.count(source.context, census);
}

frame_pacing::FrameStatsTable read_table(const FrameStatsSource& source) {
    take_census(source);
    return frame_pacing::frame_stats_table(
        *source.window,
        source.notes(source.context),
        source.renderer(source.context),
        source.display(source.context),
        source.game(source.context)
    );
}

DrawnPanel drawn_place(const PanelFit& fit, std::size_t rows) noexcept {
    const auto& layout = fit.layout;
    const int scale = fit.place.scale;
    DrawnPanel place{};
    place.panel = fit.place.panel;
    if (layout.graph.width > 0)
        place.graph = {
            place.panel.x + layout.graph.x * scale,
            place.panel.y + layout.graph.y * scale,
            layout.graph.width * scale,
            layout.graph.height * scale
        };
    place.scale = scale;
    place.left_out = fit.left_out;
    for (std::size_t column = 0; column < place.value_right.size(); ++column)
        place.value_right[column] = place.panel.x + layout.value_right[column] * scale;
    for (std::size_t row = 0; row < std::min(rows, place.row_top.size()); ++row)
        place.row_top[row] = place.panel.y + layout.row_y[row] * scale;
    return place;
}

namespace {

/// The painter with the panel's layout: it takes canvas pixels from the
/// panel's corner, and runs and texts in source pixels.
struct PanelBrush {
    const PanelPainter& painter;
    const PanelLayout& layout;
    int scale{};

    /// Blends a colour over canvas pixels.
    void fill(int x, int y, int w, int h, PanelColour colour, uint32_t opacity) const {
        painter.fill(painter.context, {x, y, w, h}, colour, opacity);
    }

    /// Fills a run of an edge, in source pixels.
    void run(int x, int y, int w, int h, PanelColour colour) const {
        fill(x * scale, y * scale, w * scale, h * scale, colour, kOpaque);
    }

    /// Draws a text at a place in source pixels.
    void text(int x, int y, std::string_view view, PanelColour colour) const {
        if (!view.empty())
            painter.text(painter.context, x * scale, y * scale, view, colour, scale);
    }
};

/// Draws the panel's ground: the battlefield darkened under it, a black
/// outline, and inside it the raised edge of a 3.1c gadget, light at the top
/// and left and dark at the bottom and right, the two meeting on the
/// diagonal at the corners.
///
/// @param brush the painter
void draw_ground(const PanelBrush& brush) {
    static_assert(kBevel == 2);
    const int width = brush.layout.width;
    const int height = brush.layout.height;
    const int scale = brush.scale;
    brush.fill(0, 0, width * scale, height * scale, PanelColour::dark_edge, kPanelOpacity);
    brush.run(0, 0, width, 1, PanelColour::dark_edge);
    brush.run(0, 1, 1, height - 1, PanelColour::dark_edge);
    brush.run(width - 1, 1, 1, height - 1, PanelColour::dark_edge);
    brush.run(1, height - 1, width - 2, 1, PanelColour::dark_edge);
    brush.run(1, 1, width - 2, 1, PanelColour::light_edge);
    brush.run(1, 2, 1, height - 3, PanelColour::light_edge);
    brush.run(width - 2, 2, 1, height - 3, PanelColour::dark_edge);
    brush.run(2, height - 2, width - 4, 1, PanelColour::dark_edge);
}

/// Draws the graph: a darker well in a 3.1c gadget's one-pixel sunken edge,
/// dark at the top and left and light at the bottom and right; behind the
/// bars, a line at a tick and a fainter dotted one at the frame's allowance;
/// and a bar for each column of the latest frames, the newest at the right,
/// capped where it stops at the graph's top.
///
/// @param brush the painter
/// @param window the statistics
void draw_graph(const PanelBrush& brush, const frame_pacing::FrameStatsWindow& window) {
    static_assert(kGraphEdge == 1);
    const Box& graph = brush.layout.graph;
    const int scale = brush.scale;
    const int left = graph.x - 1;
    const int top = graph.y - 1;
    const int right = graph.x + graph.width;
    const int bottom = graph.y + graph.height;
    brush.fill(
        left * scale,
        top * scale,
        (right - left + 1) * scale,
        (bottom - top + 1) * scale,
        PanelColour::dark_edge,
        kGraphOpacity
    );
    brush.run(left, top, right - left + 1, 1, PanelColour::dark_edge);
    brush.run(left, top, 1, bottom - top + 1, PanelColour::dark_edge);
    brush.run(right, top + 1, 1, bottom - top, PanelColour::light_edge);
    brush.run(left + 1, bottom, right - left, 1, PanelColour::light_edge);
    const int graph_x = graph.x * scale;
    const int graph_width = graph.width * scale;
    const int floor_y = bottom * scale;
    const auto line_y = [&](uint64_t ns) { return floor_y - line_rise(ns) * scale; };
    brush.fill(
        graph_x,
        line_y(frame_pacing::kTickBudgetNs),
        graph_width,
        scale,
        PanelColour::graph_line,
        kTickLineOpacity
    );
    const uint64_t allowance = window.allowance_ns;
    if (allowance < frame_pacing::kTickBudgetNs)
        for (int x = 0; x < graph_width; x += kDotPitch * scale)
            brush.fill(
                graph_x + x,
                line_y(allowance),
                scale,
                scale,
                PanelColour::graph_line,
                kAllowanceLineOpacity
            );
    const int bar = kBarWidth * scale;
    const std::size_t columns = std::min(
        frame_pacing::kFrameGraphColumns, static_cast<std::size_t>(graph.width / kBarWidth)
    );
    for (std::size_t age = 0; age < columns; ++age) {
        const auto column = frame_pacing::frame_history_column(window.history, age);
        if (column.severity == TimeSeverity::none)
            continue;
        const int rise = bar_height(column.frame_ns) * scale;
        const int x = graph_x + graph_width - static_cast<int>(age + 1) * bar;
        brush.fill(
            x,
            floor_y - rise,
            bar,
            rise,
            severity_colour(column.severity, PanelColour::note),
            kOpaque
        );
        if (column.frame_ns >= kGraphTopNs)
            brush.fill(x, floor_y - rise, bar, scale, PanelColour::graph_cap, kOpaque);
    }
}

/// Draws the game mode's row: the mode and the build's version at the top
/// right, with the mod at the left.
///
/// @param brush the painter
/// @param row the row
/// @param y the row's top, source pixels
/// @param measure the widths of the table's texts
void draw_mode_row(
    const PanelBrush& brush,
    const frame_pacing::FrameStatsRow& row,
    int y,
    const TextWidthHooks& measure
) {
    const auto fit = fit_mode_row(row, measure, brush.layout);
    const auto version = row.values[frame_pacing::kFrameStatsMostColumn].view();
    brush.text(
        brush.layout.label_x, y, row.note.view().substr(0, fit.note_bytes), PanelColour::note
    );
    brush.text(fit.mode_x, y, row.label.view().substr(0, fit.mode_bytes), PanelColour::label);
    brush.text(fit.version_x, y, version.substr(0, fit.version_bytes), PanelColour::note);
}

/// Draws a row of a section: its heading and the rule under it, or its label
/// and its values, right-aligned in their columns, each graded one in its
/// grade's colour and one over a tick on a red cell as well, and its note.
///
/// @param brush the painter
/// @param row the row
/// @param index which row it is
/// @param measure the widths of the table's texts
void draw_value_row(
    const PanelBrush& brush,
    const frame_pacing::FrameStatsRow& row,
    std::size_t index,
    const TextWidthHooks& measure
) {
    const auto& layout = brush.layout;
    const int scale = brush.scale;
    const int y = layout.row_y[index];
    const bool heading = row.kind == FrameStatsRowKind::heading;
    if (heading && layout.rule_y[index] >= 0)
        brush.run(layout.label_x, layout.rule_y[index], layout.rule_width, 1, PanelColour::rule);
    brush.text(
        layout.label_x, y, row.label.view(), heading ? PanelColour::note : PanelColour::label
    );
    const PanelColour ungraded =
        row.kind == FrameStatsRowKind::count ? PanelColour::label : PanelColour::note;
    for (std::size_t column = 0; column < row.values.size(); ++column) {
        const auto& value = row.values[column];
        const auto view = value.view();
        if (view.empty())
            continue;
        const int right = layout.value_right[column];
        const int left = right - text_width(measure, view);
        if (value.severity == TimeSeverity::over_tick)
            brush.fill(
                (left - kCellMargin) * scale,
                y * scale,
                (right - left + kCellMargin) * scale,
                (layout.row_height - kLineGapRows) * scale,
                PanelColour::over_tick,
                kOverTickCellOpacity
            );
        brush.text(
            left, y, view, heading ? PanelColour::note : severity_colour(value.severity, ungraded)
        );
    }
    brush.text(layout.note_x[index], y, row.note.view(), PanelColour::note);
}

} // namespace

void draw_panel(
    const frame_pacing::FrameStatsTable& table,
    const frame_pacing::FrameStatsWindow& window,
    const PanelFit& fit,
    const TextWidthHooks& measure,
    const PanelPainter& painter
) {
    const auto& layout = fit.layout;
    const PanelBrush brush{painter, layout, fit.place.scale};
    draw_ground(brush);
    if (layout.graph.width > 0)
        draw_graph(brush, window);
    const std::size_t rows = std::min(table.row_count, table.rows.size());
    for (std::size_t index = 0; index < rows; ++index) {
        const auto& row = table.rows[index];
        const int y = layout.row_y[index];
        if (row.kind == FrameStatsRowKind::mode) {
            draw_mode_row(brush, row, y, measure);
        } else if (frame_pacing::runs_on(row.kind)) {
            // The renderer's names, the turned view's device's, the
            // display's and the draw target's, cut where they would pass
            // the panel.
            const auto run_on = fit_run_on_row(row, measure, layout);
            brush.text(
                layout.label_x,
                y,
                row.label.view().substr(0, run_on.label_bytes),
                PanelColour::label
            );
            brush.text(
                run_on.note_x,
                y,
                row.note.view().substr(run_on.note_start, run_on.note_bytes),
                PanelColour::note
            );
        } else {
            draw_value_row(brush, row, index, measure);
        }
    }
}

} // namespace oa::app::frame_stats_panel
