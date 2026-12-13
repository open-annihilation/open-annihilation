// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The "+stats" overlay's panel: where the table frame_stats_table describes
// and the graph of the latest frames sit, in the source pixels the match's
// labels are drawn at; where the panel sits on the canvas and at what
// scale; how tall each frame's bar is and where the graph's lines sit; and
// the colour each grade shows in. The layout is made from the widest texts
// the table shows (frame_stats_widest_table), so the columns and the panel
// keep their places from frame to frame.
#pragma once

#include "oa/app/shell/frame_pacing.hpp"
#include "oa/ui/display_layout.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace oa::app::frame_stats_panel {

/// Source pixels between the panel and the battlefield's right and bottom edges.
inline constexpr int kInset = 4;
/// Source pixels of the panel's edge: a black outline, and inside it a 3.1c
/// gadget's raised edge, light at the top and left and dark at the bottom
/// and right.
inline constexpr int kBevel = 2;
/// Source pixels between the panel's edge and its table and graph.
inline constexpr int kPadding = 3;
/// Source pixels between two of the table's columns.
inline constexpr int kColumnGap = 8;
/// Source pixels between the rule under the column names and the row under it.
inline constexpr int kRuleGap = 2;
/// Source pixels between the table's last row and the graph's edge.
inline constexpr int kGraphGap = 2;
/// Source pixels of the sunken edge round the graph.
inline constexpr int kGraphEdge = 1;
/// Source pixels across each column of the graph.
inline constexpr int kBarWidth = 1;
/// Source pixels of the graph's height: three for every four milliseconds up
/// to kGraphTopNs, so that the whole panel fits a quarter of a 1280x720
/// battlefield at scale 1.
inline constexpr int kGraphHeight = 30;
/// The frame time a bar of the graph's whole height stands for, in
/// nanoseconds; a longer frame's bar stops there.
inline constexpr uint64_t kGraphTopNs = uint64_t{40} * frame_pacing::kNanosecondsPerMillisecond;
/// Source pixels from one dot of the graph's line at the frame's allowance
/// to the next.
inline constexpr int kDotPitch = 2;
/// Source pixels a tinted cell reaches past the time it sits behind, on
/// every side.
inline constexpr int kCellMargin = 1;
/// How much of the battlefield's light the panel's fill takes away, in 256ths.
inline constexpr uint32_t kPanelOpacity = 232;
/// How much more of it the graph's fill takes away, in 256ths.
inline constexpr uint32_t kGraphOpacity = 128;

/// GUI palette slot of a time within the frame's allowance: a mid green,
/// darker than the health bar's, so that it stands apart from the yellow.
inline constexpr uint8_t kWithinFrameSlot = 240;

/// Returns the GUI palette slot a graded time shows in.
///
/// @param severity the time's grade
/// @param ungraded the slot for frame_pacing::TimeSeverity::none
/// @return kWithinFrameSlot within the frame's allowance; the health bar's
///     yellow (oa::ui::hud::kHealthMidColor) within a tick; its red
///     (oa::ui::hud::kHealthLowColor) over a tick; `ungraded` otherwise
[[nodiscard]] uint8_t severity_slot(frame_pacing::TimeSeverity severity, uint8_t ungraded) noexcept;

/// A rectangle in source pixels from the panel's top left corner.
struct Box {
    int x{};      ///< left edge
    int y{};      ///< top edge
    int width{};  ///< columns
    int height{}; ///< rows
};

/// Where the panel's parts sit, in source pixels from its top left corner.
struct PanelLayout {
    int width{};      ///< the whole panel, its edge included
    int height{};     ///< the whole panel, its edge included
    int row_height{}; ///< from one row of the table to the next
    /// Each row's top: the tops of its glyphs.
    std::array<int, frame_pacing::kFrameStatsRowsMost> row_y{};
    /// The row of the rule under each section heading; negative under the
    /// other rows.
    std::array<int, frame_pacing::kFrameStatsRowsMost> rule_y{};
    int label_x{};    ///< the labels' and the headings' left edge, and the rules'
    int rule_width{}; ///< columns of the rule, as wide as the table and graph
    /// Each value column's right edge, where its values end.
    std::array<int, frame_pacing::kFrameStatsValueColumns> value_right{};
    /// Where each row's note starts: kColumnGap after the last value the
    /// row shows, or after a section heading's name where it has no column
    /// names; label_x for the rows that run on (frame_pacing::runs_on),
    /// whose notes are placed after their labels where they are drawn
    /// (fit_run_on_row).
    std::array<int, frame_pacing::kFrameStatsRowsMost> note_x{};
    /// The bars' area, inside the graph's sunken edge; 0 by 0 where the
    /// panel leaves the graph out.
    Box graph{};
};

/// Measures the table's texts as the drawing draws them.
struct TextWidthHooks {
    void* context{}; ///< handed back to width
    /// Returns a text's width in source pixels; null measures every text as 0 wide.
    int (*width)(void* context, std::string_view text){};
};

/// Lays the panel out for the widest texts its table shows.
///
/// Inside the panel's edge (kBevel) and padding (kPadding), the rows follow
/// each other a row_height apart, with a rule under each section heading
/// (FrameStatsRowKind::heading) and kRuleGap under the rule. The labels take
/// the left column, as wide as the widest label; a heading's name runs on
/// across it and sets none of it. The three value columns follow,
/// kColumnGap apart, each as wide as its widest text, every value ending at
/// its column's right edge. A row's note starts kColumnGap after the last
/// value column the row fills, or after the labels in a row that fills
/// none, or after a heading's name. The rows that run on
/// (frame_pacing::runs_on) set no width: their labels and notes run on from
/// the labels' left edge and are cut to the panel's width where they are
/// drawn (fit_run_on_row). Under the table, kGraphGap below its last row,
/// the graph holds a column kBarWidth across for each column of the frame
/// history (frame_pacing::kFrameGraphColumns), whatever span of frames the
/// history covers, and is kGraphHeight high, inside a sunken edge of
/// kGraphEdge. The panel is as wide as the wider of the table and the
/// graph, with the graph or without it: when the graph is wider, the value
/// columns and the notes move right together, so that the widest row ends
/// at the panel's padding and the labels stay at the left; when the table
/// is wider, the graph ends at the right padding.
///
/// @param table the rows, each text the widest its cell shows
///     (frame_pacing::frame_stats_widest_table)
/// @param measure the widths of the table's texts
/// @param row_height source pixels from one row to the next: the font's
///     line height
/// @param graph the panel shows the graph; without it the panel ends
///     kPadding under the table
/// @return the layout
[[nodiscard]] PanelLayout lay_out_panel(
    const frame_pacing::FrameStatsTable& table,
    const TextWidthHooks& measure,
    int row_height,
    bool graph = true
) noexcept;

/// How much of a row that runs on fits the panel, and where its note starts.
struct RunOnFit {
    std::size_t label_bytes{}; ///< the bytes of the label drawn, from the labels' left edge
    int note_x{};              ///< where the note starts: kColumnGap after the label drawn
    /// the bytes left out at the note's start: its maker's name, where the
    /// whole note does not fit (frame_pacing::adapter_model); 0 otherwise
    std::size_t note_start{};
    std::size_t note_bytes{}; ///< the bytes of the note drawn; 0 when the label was cut
};

/// Fits a row that runs on, the renderer's, the turned view's device's, the
/// display's or the draw target's (frame_pacing::runs_on), to a panel laid
/// out by lay_out_panel, whose width it never changes: its label from the
/// labels' left edge (label_x), and its note kColumnGap after the label.
/// Each is cut, never inside a character (frame_pacing::whole_characters),
/// where it would pass the panel's padding at the right; a cut label leaves
/// no room for the note. A note that does not fit whole leaves out its
/// maker's name first (frame_pacing::adapter_model), so that an adapter
/// reads "Tesla T4" rather than "NVIDIA Tesla T".
///
/// @param row the row as frame_stats_table describes it
/// @param measure the widths of the table's texts, as the drawing draws them
/// @param layout the panel's layout
/// @return how much of each text is drawn, and where the note starts
[[nodiscard]] RunOnFit fit_run_on_row(
    const frame_pacing::FrameStatsRow& row, const TextWidthHooks& measure, const PanelLayout& layout
) noexcept;

/// How the mode's line, the panel's top line, fits the panel.
struct ModeFit {
    int mode_x{};                ///< where the game mode starts
    std::size_t mode_bytes{};    ///< the bytes of the mode drawn
    int version_x{};             ///< where the build's version starts
    std::size_t version_bytes{}; ///< the bytes of the version drawn
    /// the bytes of the note, the mod, drawn from the labels' left edge; 0
    /// when none of it fits
    std::size_t note_bytes{};
};

/// Fits the mode's line (frame_pacing::FrameStatsRowKind::mode) to a panel
/// laid out by lay_out_panel, whose width it never changes. The game mode
/// (the row's label) and, a space after it, the build's version (its last
/// value) end at the panel's padding at the right; the mod (its note)
/// starts at the labels' left edge and is cut, never inside a character
/// (frame_pacing::whole_characters), kColumnGap before the mode. Where the
/// mode and the version are wider together than the room, they start at
/// the labels' left edge and are cut at the right padding as a row that
/// runs on is, and the mod is left out.
///
/// @param row the row as frame_stats_table describes it
/// @param measure the widths of the table's texts, as the drawing draws them
/// @param layout the panel's layout
/// @return where the mode and the version start, and how much of each text
///     is drawn
[[nodiscard]] ModeFit fit_mode_row(
    const frame_pacing::FrameStatsRow& row, const TextWidthHooks& measure, const PanelLayout& layout
) noexcept;

/// Returns the battlefield's bottom right quarter on a canvas.
///
/// @param match the canvas's layout
/// @return canvas pixels: from the battlefield's middle to its right edge
///     and to the bottom bar, the odd pixel of an odd width or height in it
[[nodiscard]] oa::ui::display_layout::Rect
battlefield_quarter(const oa::ui::display_layout::MatchLayout& match) noexcept;

/// Where the panel sits on a canvas.
struct PanelPlace {
    oa::ui::display_layout::Rect panel{}; ///< canvas pixels, its edge included
    int scale{};                          ///< canvas pixels to a source pixel
};

/// Places the panel at the battlefield's bottom right, kInset in from its
/// right edge and from the bottom bar.
///
/// The scale is the largest whole one, up to `text_scale`, at which the
/// panel and its inset fit the battlefield's bottom right quarter
/// (battlefield_quarter), and 1 when none does.
///
/// @param layout the panel's layout
/// @param match the canvas's layout
/// @param text_scale the HUD's text scale (Runtime::hud_text_scale)
/// @return the panel's place
[[nodiscard]] PanelPlace place_panel(
    const PanelLayout& layout, const oa::ui::display_layout::MatchLayout& match, int text_scale
) noexcept;

/// Tells whether a panel and its inset fit the battlefield's bottom right
/// quarter (battlefield_quarter) at a scale.
///
/// @param layout the panel's layout
/// @param match the canvas's layout
/// @param scale canvas pixels to a source pixel
/// @return true when it fits
[[nodiscard]] bool fits_quarter(
    const PanelLayout& layout, const oa::ui::display_layout::MatchLayout& match, int scale
) noexcept;

/// The panel fitted to a canvas: the detail it leaves out, its layout and
/// its place.
struct PanelFit {
    /// Kinds of detail left out, in frame_pacing::FrameStatsDetail's order
    /// (frame_pacing::detail_shown): 0 for none.
    std::size_t left_out{};
    PanelLayout layout{}; ///< laid out for the rows and graph that show
    PanelPlace place{};   ///< where it sits and at what scale
};

/// Fits the panel to the battlefield's bottom right quarter: the whole
/// panel at the largest whole scale up to `text_scale` at which it fits
/// (place_panel); where it fits at none, at scale 1 with detail left out in
/// frame_pacing::FrameStatsDetail's order, the graph first, until it fits;
/// and with every kind left out where even that does not, kInset in from
/// the battlefield's bottom right corner as place_panel puts it.
///
/// @param widest the table with the widest texts it shows
///     (frame_pacing::frame_stats_widest_table), every row in it
/// @param measure the widths of the table's texts
/// @param row_height source pixels from one row to the next
/// @param match the canvas's layout
/// @param text_scale the HUD's text scale (Runtime::hud_text_scale)
/// @return the fit; the drawing leaves the same detail out of the shown
///     table (frame_pacing::leave_out_detail)
[[nodiscard]] PanelFit fit_panel(
    const frame_pacing::FrameStatsTable& widest,
    const TextWidthHooks& measure,
    int row_height,
    const oa::ui::display_layout::MatchLayout& match,
    int text_scale
) noexcept;

/// Returns the height of a frame's bar in the graph.
///
/// @param frame_ns the frame's time, nanoseconds
/// @return source pixels: frame_ns in milliseconds rounded to the nearest
///     (kGraphHeight for kGraphTopNs), at least 1 and at most kGraphHeight
[[nodiscard]] int bar_height(uint64_t frame_ns) noexcept;

/// Returns how high above the graph's bottom the line at a time sits: on
/// the row just above a bar of that time, so that a bar of a longer time
/// rises over it.
///
/// @param time_ns the line's time, nanoseconds
/// @return source pixels from the graph's bottom to the line's row's top:
///     bar_height(time_ns) + 1
[[nodiscard]] int line_rise(uint64_t time_ns) noexcept;

} // namespace oa::app::frame_stats_panel
