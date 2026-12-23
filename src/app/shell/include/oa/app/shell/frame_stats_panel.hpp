// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The "+stats" overlay's panel: where the table frame_stats_table describes
// and the graph of the latest frames sit, in the source pixels the match's
// labels are drawn at; which corner of the battlefield the panel sits in and
// at what scale; how tall each frame's bar is and where the graph's lines
// sit; and the drawing, through a painter each game supplies in its own font
// and colours. The figures come from a source each game supplies too. The
// layout is made from the widest texts the table shows
// (frame_stats_widest_table), so the columns and the panel keep their places
// from frame to frame.
#pragma once

#include "oa/app/shell/frame_pacing.hpp"
#include "oa/ui/display_layout.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace oa::app::frame_stats_panel {

/// Source pixels between the panel and the two edges of the battlefield it sits at.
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

/// How strongly the graph's line at a tick shows over the graph, in 256ths.
inline constexpr uint32_t kTickLineOpacity = 176;
/// How strongly the dots of its line at the frame's allowance show, in
/// 256ths: fainter than the tick's.
inline constexpr uint32_t kAllowanceLineOpacity = 144;
/// How strongly the cell behind a time over a tick shows its red, in 256ths.
inline constexpr uint32_t kOverTickCellOpacity = 96;
/// The opacity of a fill that hides what is under it, in 256ths.
inline constexpr uint32_t kOpaque = 256;
/// Rows a line of the panel's text keeps under its glyphs.
inline constexpr int kLineGapRows = 2;

/// What each part of the panel is coloured for. A game gives each its colour.
enum class PanelColour : uint8_t {
    light_edge,   ///< the raised edge's top and left, the graph's bottom and right
    dark_edge,    ///< the outline, the other edges, and what the fills darken toward
    label,        ///< the labels and the counts
    note,         ///< the headings, the notes and a missing measure
    rule,         ///< the rule under a heading
    graph_line,   ///< the graph's lines at a tick and at the frame's allowance
    graph_cap,    ///< the top of a bar that stops at the graph's top
    within_frame, ///< a time within the frame's allowance
    within_tick,  ///< a time over it, within a tick
    over_tick,    ///< a time over a tick
};

/// Number of PanelColour values.
inline constexpr std::size_t kPanelColours = 10;

/// Returns the colour a graded time shows in.
///
/// @param severity the time's grade
/// @param ungraded the colour for frame_pacing::TimeSeverity::none
/// @return the grade's colour
[[nodiscard]] PanelColour
severity_colour(frame_pacing::TimeSeverity severity, PanelColour ungraded) noexcept;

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

/// The corner of the battlefield the panel sits in.
enum class PanelCorner : uint8_t {
    bottom_right, ///< over the bottom bar
    top_right,    ///< under whatever the game draws along the top
};

/// The battlefield the panel is placed on, and its corner there.
struct PanelGround {
    oa::ui::display_layout::Rect battlefield{}; ///< canvas pixels
    PanelCorner corner{PanelCorner::bottom_right};
    /// Canvas rows along the corner's edge, the top or the bottom, that the
    /// panel leaves to what the game draws there.
    int kept_rows{};

    /// An empty battlefield.
    PanelGround() = default;

    /// A battlefield and a corner of it.
    ///
    /// @param field the battlefield, canvas pixels
    /// @param at the corner
    /// @param rows PanelGround::kept_rows
    PanelGround(const oa::ui::display_layout::Rect& field, PanelCorner at, int rows = 0) noexcept
        : battlefield(field), corner(at), kept_rows(rows) {}

    /// The bottom right corner of a match's battlefield, over its bottom bar.
    ///
    /// @param match the canvas's layout
    PanelGround(const oa::ui::display_layout::MatchLayout& match) noexcept
        : battlefield{
              match.battlefield_x(),
              match.battlefield_y(),
              match.battlefield_width(),
              match.battlefield_height()
          } {}
};

/// Returns the quarter of the battlefield the panel's corner lies in.
///
/// @param ground the battlefield and the corner
/// @return canvas pixels: from the battlefield's middle to its right edge
///     and to the corner's edge, the odd pixel of an odd width in it, and of
///     an odd height in the bottom quarter
[[nodiscard]] oa::ui::display_layout::Rect battlefield_quarter(const PanelGround& ground) noexcept;

/// Where the panel sits on a canvas.
struct PanelPlace {
    oa::ui::display_layout::Rect panel{}; ///< canvas pixels, its edge included
    int scale{};                          ///< canvas pixels to a source pixel
};

/// Places the panel in its corner, kInset in from the battlefield's right
/// edge and from the corner's edge past its kept rows.
///
/// The scale is the largest whole one, up to `text_scale`, at which the
/// panel and its inset fit the corner's quarter (battlefield_quarter), and 1
/// when none does.
///
/// @param layout the panel's layout
/// @param ground the battlefield and the corner
/// @param text_scale the HUD's text scale
/// @return the panel's place
[[nodiscard]] PanelPlace
place_panel(const PanelLayout& layout, const PanelGround& ground, int text_scale) noexcept;

/// Tells whether a panel and its inset fit the corner's quarter
/// (battlefield_quarter), past the kept rows, at a scale.
///
/// @param layout the panel's layout
/// @param ground the battlefield and the corner
/// @param scale canvas pixels to a source pixel
/// @return true when it fits
[[nodiscard]] bool
fits_quarter(const PanelLayout& layout, const PanelGround& ground, int scale) noexcept;

/// The panel fitted to a canvas: the detail it leaves out, its layout and
/// its place.
struct PanelFit {
    /// Kinds of detail left out, in frame_pacing::FrameStatsDetail's order
    /// (frame_pacing::detail_shown): 0 for none.
    std::size_t left_out{};
    PanelLayout layout{}; ///< laid out for the rows and graph that show
    PanelPlace place{};   ///< where it sits and at what scale
};

/// Fits the panel to its corner's quarter: the whole panel at the largest
/// whole scale up to `text_scale` at which it fits (place_panel); where it
/// fits at none, at scale 1 with detail left out in
/// frame_pacing::FrameStatsDetail's order, the graph first, until it fits;
/// and with every kind left out where even that does not, in its corner as
/// place_panel puts it.
///
/// @param widest the table with the widest texts it shows
///     (frame_pacing::frame_stats_widest_table), every row in it
/// @param measure the widths of the table's texts
/// @param row_height source pixels from one row to the next
/// @param ground the battlefield and the corner
/// @param text_scale the HUD's text scale
/// @return the fit; the drawing leaves the same detail out of the shown
///     table (frame_pacing::leave_out_detail)
[[nodiscard]] PanelFit fit_panel(
    const frame_pacing::FrameStatsTable& widest,
    const TextWidthHooks& measure,
    int row_height,
    const PanelGround& ground,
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

/// What the panel counts once a second rather than each frame: the units,
/// the scripts and the adapters' memory.
struct FrameStatsCensus {
    bool taken{}; ///< it was taken
    /// The start of the statistics' second it was taken in
    /// (frame_pacing::FrameStatsWindow::measuring_since_ns).
    uint64_t second_ns{};
    const void* match{};       ///< the match it counted; null for none
    uint32_t units{};          ///< FrameStatsNotes::units
    bool units_others{};       ///< FrameStatsNotes::units_others
    uint32_t scripted_units{}; ///< FrameStatsNotes::scripted_units
    uint32_t script_threads{}; ///< FrameStatsNotes::script_threads
    /// The window renderer's adapter's memory, as read; not shown for
    /// the Software renderer or where it was not read.
    frame_pacing::FrameStatsMemory memory{};
    /// The turned view's device's adapter's memory, as read.
    frame_pacing::FrameStatsMemory turned_memory{};
};

/// Returns this build's version as the panel names it in every game: "v0.9.4",
/// or "v0.9.4-dev" where the build has a label.
///
/// @return the version (frame_pacing::FrameStatsGame::engine_version)
[[nodiscard]] std::string_view build_version();

/// Where a running game's figures come from. Every hook is set.
struct FrameStatsSource {
    void* context{};                                ///< handed back to each hook
    const frame_pacing::FrameStatsWindow* window{}; ///< the measured seconds
    FrameStatsCensus* census{};                     ///< what was counted last
    const void* match{};                            ///< the match on screen; null for none
    /// Counts the match and reads the memory into an empty census.
    void (*count)(void* context, FrameStatsCensus& census){};
    /// The rates and the counts of the last frame, the census's among them.
    frame_pacing::FrameStatsNotes (*notes)(void* context){};
    /// The renderer, its adapter and the census's memory.
    frame_pacing::FrameStatsRenderer (*renderer)(void* context){};
    /// The window, the display and the draw target.
    frame_pacing::FrameStatsDisplay (*display)(void* context){};
    /// The game mode, the build's version and the mod.
    frame_pacing::FrameStatsGame (*game)(void* context){};
};

/// Counts the match again (FrameStatsSource::count) when the statistics have
/// started another second since the last count, or the match is another, so
/// that the frames of one second show the same figures.
///
/// @param source the game's figures
void take_census(const FrameStatsSource& source);

/// Describes the panel's table from a game's figures, the census taken first
/// (take_census).
///
/// @param source the game's figures
/// @return the table (frame_pacing::frame_stats_table), every row in it
[[nodiscard]] frame_pacing::FrameStatsTable read_table(const FrameStatsSource& source);

/// Where the panel was drawn, in canvas pixels.
struct DrawnPanel {
    oa::ui::display_layout::Rect panel{}; ///< the panel, its edge included
    oa::ui::display_layout::Rect graph{}; ///< the graph's bars' area
    int scale{};                          ///< canvas pixels to a source pixel
    /// Each value column's right edge, where its values end.
    std::array<int, frame_pacing::kFrameStatsValueColumns> value_right{};
    /// Each row's top: the tops of its glyphs, of the rows that show.
    std::array<int, frame_pacing::kFrameStatsRowsMost> row_top{};
    /// Kinds of detail the panel left out to fit (fit_panel); 0 for none.
    /// Without the graph, graph is 0 by 0.
    std::size_t left_out{};
};

/// Tells where a fitted panel's parts land on the canvas.
///
/// @param fit the fitted panel
/// @param rows the rows of the table that show
/// @return the place
[[nodiscard]] DrawnPanel drawn_place(const PanelFit& fit, std::size_t rows) noexcept;

/// Draws the panel's parts in a game's own colours and font. Places are
/// canvas pixels from the panel's top left corner.
struct PanelPainter {
    void* context{}; ///< handed back to each hook
    /// Blends a colour over a rectangle, its opacity in 256ths.
    void (*fill)(
        void* context, const oa::ui::display_layout::Rect& box, PanelColour colour, uint32_t opacity
    ){};
    /// Draws a text that is not empty, its glyphs' tops at `y`, each source
    /// pixel `scale` canvas pixels.
    void (*text)(
        void* context, int x, int y, std::string_view view, PanelColour colour, int scale
    ){};
};

/// Draws the panel: the battlefield darkened under it, an outline and a
/// raised edge, the graph of the latest frames where it shows, and the
/// table, each time in its grade's colour.
///
/// @param table the rows that show (frame_pacing::leave_out_detail)
/// @param window the statistics, for the graph
/// @param fit the fitted panel
/// @param measure the widths of the table's texts, as the painter draws them
/// @param painter the game's drawing
void draw_panel(
    const frame_pacing::FrameStatsTable& table,
    const frame_pacing::FrameStatsWindow& window,
    const PanelFit& fit,
    const TextWidthHooks& measure,
    const PanelPainter& painter
);

} // namespace oa::app::frame_stats_panel
