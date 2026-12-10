// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The panels a windowed Brain Lab match draws over its battlefield: the
// seat bar across the top (one row per seat: metal and energy, units and
// army, orders this turn, refused orders, instructions against the budget,
// bank, Lua memory and a red mark on a stop), and a dock along the bottom
// with the clock (pause, step one tick, run to a tick, the editor, reload
// the brains whose files changed), the console (every
// seat's lines, filtered by seat and kind) and the timeline (each seat's
// metal, energy, units and instructions, with marks for stops, refusals,
// brain.section labels and reloads), and, while a unit is inspected, the unit
// inspector in a column at the right under the seat bar, and, while it is
// open, the editor between the seat bar and the dock (a brain's files, the
// lines of the one shown with their numbers and colours, find, and the
// status of the last save). The layout is in the
// battlefield's points; the words come in already in the language shown,
// and the streams and the inspected unit hold what is drawn. Nothing here
// reads the match or the window.
#pragma once

#include "oa/app/brain_lab_editor.hpp"
#include "oa/app/brain_lab_inspector.hpp"
#include "oa/app/brain_lab_streams.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/theme.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::brain_lab_panels {

/// The panels' name on the OA layer, and the first word of their controls' names.
inline constexpr std::string_view screen_name = "brain-lab-panels";

/// The columns of the seat bar after the seat's name, left to right.
enum class Column : uint8_t {
    metal,        ///< metal stored
    energy,       ///< energy stored
    units,        ///< units
    army,         ///< the army's metal cost
    orders,       ///< orders this turn
    refused,      ///< orders refused since the start
    instructions, ///< instructions this tick, against the per-tick budget
    bank,         ///< the bank's balance, in percent of its limit
    memory,       ///< Lua memory
};

/// How many columns follow the seat's name.
inline constexpr std::size_t column_count = 9;

/// The timeline's graphs, top to bottom.
enum class Graph : uint8_t {
    metal,        ///< metal stored
    energy,       ///< energy stored
    units,        ///< units
    instructions, ///< instructions a tick
};

/// How many graphs the timeline has.
inline constexpr std::size_t graph_count = 4;

/// The words the panels show, in the language shown.
struct Words {
    std::string whole_map{};                               ///< the whole map's button
    std::array<std::string, column_count> columns{};       ///< the columns' headings
    std::string console{};                                 ///< the console's title
    std::string timeline{};                                ///< the timeline's title
    std::array<std::string, brain_lab_line_kinds> kinds{}; ///< each line kind's filter
    std::string all_seats{};                               ///< the filter that shows every seat
    std::string pause{};                                   ///< the clock's pause button
    std::string resume{};                                  ///< the clock's resume button
    std::string step{};                                    ///< the clock's step button
    std::string run_to{};                                  ///< the run-to field's label
    std::string run{};                                     ///< the run-to button
    std::array<std::string, graph_count> graphs{};         ///< each graph's title
    BrainLabInspectorWords inspector{};                    ///< the unit inspector's words
    std::string editor{};                                  ///< the clock's editor button
    std::string save{};                                    ///< the editor's save button
    std::string find{};                                    ///< the editor's find field's label
    std::string previous{};                                ///< find the words before the caret
    std::string next{};                                    ///< find the words after the caret
    std::string no_file{};                                 ///< the editor with no file shown
    std::string reload{};                                  ///< the clock's reload button
};

/// One seat as the panels show it.
struct SeatView {
    std::string name{};           ///< the seat's number and player, such as "2 Built-in · Hard"
    oa::ui::kit::Colour colour{}; ///< the seat's colour
    bool brain{};                 ///< a brain plays it
};

/// What the panels show this frame.
struct View {
    const BrainLabStreams* streams{}; ///< every seat's streams; null draws no data
    std::vector<SeatView> seats{};    ///< the match's seats, in player order
    int32_t viewed{-1};               ///< the seat whose view shows, or -1 for the whole map
    BrainLabSeats console_seats{brain_lab_every_seat};  ///< the seats the console shows
    BrainLabKinds console_kinds{brain_lab_shown_kinds}; ///< the kinds the console shows
    std::size_t console_skip{};     ///< the newest lines scrolled out below the console
    bool paused{};                  ///< the match is paused
    std::string clock{};            ///< the clock's line: the tick, and paused or running
    std::string run_to{};           ///< the digits in the run-to field
    bool run_to_focused{};          ///< the run-to field takes the keys
    int32_t hovered{-1};            ///< the control under the pointer, or -1
    const BrainLabUnit* unit{};     ///< the inspected unit; null while none is
    std::size_t inspector_skip{};   ///< the inspector's rows scrolled out above its top
    const BrainLabEditor* editor{}; ///< the editor; null draws it empty
    bool reload_offered{};          ///< a seat's brain changed on disk and can be reloaded
};

/// The controls' numbers. A seat's row is seat_row and its index; a kind's
/// filter kind_filter and the kind; a seat's filter seat_filter and the seat.
enum Control : oa::ui::kit::ControlId {
    whole_map = 1,
    pause_button,
    step_button,
    run_to_field,
    run_button,
    all_seats_filter,
    console_area,
    timeline_area,
    inspector_close,
    inspector_area,
    editor_button,
    editor_save,
    editor_close,
    editor_find,
    editor_previous,
    editor_next,
    editor_files,
    editor_text,
    reload_button,
    seat_row = 32,
    kind_filter = 64,
    seat_filter = 96,
};

/// Where everything is, in the battlefield's points.
struct Layout {
    oa::ui::kit::Point size{};             ///< the battlefield
    std::size_t seats{};                   ///< the seats laid out
    oa::ui::kit::Rect seat_bar{};          ///< the seat bar
    oa::ui::kit::Rect heading{};           ///< its heading row
    std::vector<oa::ui::kit::Rect> rows{}; ///< each seat's row
    oa::ui::kit::Rect name_column{};       ///< the names' column, on the heading row
    std::array<oa::ui::kit::Rect, column_count> columns{}; ///< each column, on the heading row
    oa::ui::kit::Rect dock{};                              ///< the dock along the bottom
    oa::ui::kit::Rect clock{};                             ///< the clock's strip
    oa::ui::kit::Rect pause{};                             ///< pause or resume
    oa::ui::kit::Rect step{};                              ///< step one tick
    oa::ui::kit::Rect run_to_label{};                      ///< the run-to field's label
    oa::ui::kit::Rect run_to{};                            ///< the run-to field
    oa::ui::kit::Rect run{};                               ///< run to the tick
    oa::ui::kit::Rect clock_text{};                        ///< the tick and the clock's state
    oa::ui::kit::Rect console{};                           ///< the console
    std::array<oa::ui::kit::Rect, brain_lab_line_kinds> kind_filters{}; ///< each kind's filter
    oa::ui::kit::Rect all_seats{};                                      ///< the every-seat filter
    std::vector<oa::ui::kit::Rect> seat_filters{};                      ///< each seat's filter
    oa::ui::kit::Rect lines{};                                          ///< the console's lines
    std::size_t line_rows{};                                            ///< the lines that fit
    oa::ui::kit::Rect timeline{};                                       ///< the timeline
    oa::ui::kit::Rect marks{};                                          ///< the marks' strip
    std::array<oa::ui::kit::Rect, graph_count> graphs{};                ///< each graph
    /// The unit inspector, a column at the right under the seat bar, down to
    /// the bottom or above the dock; empty when no unit is inspected or
    /// there is no room for it.
    oa::ui::kit::Rect inspector{};
    oa::ui::kit::Rect inspector_title{}; ///< its title: the unit's number, type and owner
    oa::ui::kit::Rect inspector_close{}; ///< its close button
    oa::ui::kit::Rect inspector_rows{};  ///< its rows
    std::size_t inspector_row_count{};   ///< the rows that fit
    oa::ui::kit::Rect editor_open{};     ///< the clock's button that opens and closes the editor
    oa::ui::kit::Rect reload{}; ///< the clock's button that reloads the brains whose files changed
    /// The editor, between the seat bar and the dock and left of a unit
    /// inspector beside it; empty while it is closed or has no room.
    oa::ui::kit::Rect editor{};
    oa::ui::kit::Rect editor_title{};      ///< its title: the brain and the file shown
    oa::ui::kit::Rect editor_find_label{}; ///< the find field's label
    oa::ui::kit::Rect editor_find{};       ///< the find field
    oa::ui::kit::Rect editor_previous{};   ///< find the words before the caret
    oa::ui::kit::Rect editor_next{};       ///< find the words after the caret
    oa::ui::kit::Rect editor_save{};       ///< save the file shown
    oa::ui::kit::Rect editor_close{};      ///< close the editor
    oa::ui::kit::Rect editor_files{};      ///< the folder's files, one a row
    std::size_t editor_file_rows{};        ///< the files that fit
    /// The breakpoint gutter left of the line numbers. Nothing draws in it
    /// yet: the debugger's breakpoints will.
    oa::ui::kit::Rect editor_gutter{};
    oa::ui::kit::Rect editor_numbers{}; ///< the line numbers
    oa::ui::kit::Rect editor_text{};    ///< the lines of the file shown
    std::size_t editor_rows{};          ///< the lines that fit
    oa::ui::kit::Rect editor_status{};  ///< the status line: the last save, a mistake or a change
    oa::ui::kit::DisplayList list{};    ///< the controls, for a press and for automation
};

/// Points between the panels and the battlefield's edges, and between panels.
inline constexpr int32_t margin = 4;
/// Points a seat bar row, a console line and a filter are high.
inline constexpr int32_t row_height = 12;
/// The clock strip's height, in points.
inline constexpr int32_t clock_height = 14;
/// The marks' strip's height, in points.
inline constexpr int32_t marks_height = 10;
/// The dock's least height, in points.
inline constexpr int32_t least_dock = 96;
/// The dock's greatest height, in points.
inline constexpr int32_t most_dock = 260;
/// The unit inspector's share of the battlefield's width, in percent.
inline constexpr int32_t inspector_share = 30;
/// The unit inspector's least width, in points.
inline constexpr int32_t least_inspector = 180;
/// The unit inspector's greatest width, in points.
inline constexpr int32_t most_inspector = 300;
/// The rows the unit inspector shows at least below its title, or it is
/// not laid out.
inline constexpr int32_t least_inspector_rows = 3;
/// The dock's least width beside a unit inspector that runs down to the
/// bottom, in points; with less, the inspector stops above the dock.
inline constexpr int32_t least_dock_width = 480;
/// The lines the editor shows at least, or it is not laid out.
inline constexpr int32_t least_editor_rows = 4;
/// The editor's file list's share of its width, in percent.
inline constexpr int32_t editor_files_share = 22;
/// The file list's least width, in points.
inline constexpr int32_t least_editor_files = 80;
/// The file list's greatest width, in points.
inline constexpr int32_t most_editor_files = 160;
/// The breakpoint gutter's width, in points.
inline constexpr int32_t editor_gutter_width = 8;
/// The find field's width, in points.
inline constexpr int32_t editor_find_width = 90;

/// Lays the panels out over a battlefield.
///
/// The seat bar takes the top, a heading row and one row per seat. The
/// dock takes the bottom, half of what the seat bar leaves, from least_dock
/// to most_dock points: the clock strip, then the console on the left and
/// the timeline on the right. The columns take their headings' width, at
/// least their own least widths, and the names' column what is left, the
/// columns giving way to it down to their least widths. A filter row that
/// is full goes on in a second row. The unit inspector, when asked for,
/// takes inspector_share of the width, from least_inspector to
/// most_inspector points and at most half, in a column at the right under
/// the seat bar. Where the dock keeps least_dock_width beside it, the
/// column runs down to the bottom and the dock narrows; elsewhere it stops
/// above the dock, if least_inspector_rows rows fit there under its title.
/// The editor, when asked for, takes what lies between the seat bar and the
/// dock and left of the inspector, if least_editor_rows lines fit there
/// under its title and over its status line: the file list on its left,
/// editor_files_share of its width from least_editor_files to
/// most_editor_files points, then the breakpoint gutter, the line numbers
/// and the lines.
///
/// @param size the battlefield, in points
/// @param seats the match's seats, 2 to 10
/// @param words the words, for the controls' widths and names
/// @param fonts the fonts the words are measured in; null measures six
///     points a character
/// @param inspector a unit is inspected
/// @param editor the editor is open
/// @return the layout, with its controls
[[nodiscard]] Layout lay_out(
    oa::ui::kit::Point size,
    std::size_t seats,
    const Words& words,
    const oa::ui::kit::Fonts* fonts,
    bool inspector = false,
    bool editor = false
);

/// Draws the panels.
///
/// @param canvas the battlefield's picture, at its points
/// @param layout where everything is
/// @param view what is shown
/// @param words the words
void draw(
    const oa::ui::kit::Canvas& canvas, const Layout& layout, const View& view, const Words& words
);

/// Tells whether a point lies on a panel, where the pointer is the panels'.
///
/// @param layout where everything is
/// @param at the point, in the battlefield's points
/// @return true on the seat bar, the dock, the unit inspector or the editor
[[nodiscard]] bool covers(const Layout& layout, oa::ui::kit::Point at) noexcept;

/// Returns the line and the column a point of the editor's lines falls on.
///
/// @param layout where everything is
/// @param editor the editor, whose shown buffer's lines and scroll are read
/// @param at the point, in the battlefield's points
/// @param fonts the fonts the lines are measured in; null measures six
///     points a character
/// @return the place, held to the text; none off the lines or with no buffer
[[nodiscard]] std::optional<oa::ui::kit::AreaPlace> editor_place(
    const Layout& layout,
    const BrainLabEditor& editor,
    oa::ui::kit::Point at,
    const oa::ui::kit::Fonts* fonts
);

/// Returns the file of the editor's list a point falls on.
///
/// @param layout where everything is
/// @param editor the editor, whose files and scroll are read
/// @param at the point, in the battlefield's points
/// @return the file's index in `editor.files`, or none
[[nodiscard]] std::optional<std::size_t>
editor_file_at(const Layout& layout, const BrainLabEditor& editor, oa::ui::kit::Point at) noexcept;

/// Returns the console line a point of the console's lines falls on.
///
/// @param layout where everything is
/// @param view what is shown: the streams, the filters and the scroll
/// @param at the point, in the battlefield's points
/// @return the line, or null off the lines
[[nodiscard]] const BrainLabLine*
console_line_at(const Layout& layout, const View& view, oa::ui::kit::Point at);

/// Returns the tick a point of the timeline stands for: the tick of the
/// nearest mark within three points along the marks' strip, and elsewhere
/// the tick of the column, from the first tick sampled at the left to the
/// last at the right.
///
/// @param layout where everything is
/// @param view what is shown: the streams and the seats the console shows
/// @param at the point, in the battlefield's points
/// @return the tick, or none off the timeline or before any sample
[[nodiscard]] std::optional<uint32_t>
timeline_tick_at(const Layout& layout, const View& view, oa::ui::kit::Point at) noexcept;

/// Returns the rows the unit inspector shows for what is shown.
///
/// @param view what is shown; its unit, its seats for the owner, and its
///     streams for the orders the unit was given
/// @param words the words
/// @return the rows; none while no unit is inspected
[[nodiscard]] std::vector<BrainLabRow> inspector_rows(const View& view, const Words& words);

/// Returns a number as a seat bar cell shows it: up to 9,999 whole, then
/// thousands with a k, then millions with an M, a tenth's digit while the
/// number is under a hundred of them.
///
/// @param number the number
/// @return the text, such as "980", "12.5k" or "3M"
[[nodiscard]] std::string short_number(int64_t number);

/// Returns a count of bytes as the seat bar shows it: whole KiB under a
/// MiB, then MiB with a tenth's digit.
///
/// @param bytes the bytes
/// @return the text, such as "640 KiB" or "1.5 MiB"
[[nodiscard]] std::string short_bytes(uint64_t bytes);

/// Returns what a seat's row shows in one column.
///
/// @param totals the seat's totals
/// @param column the column
/// @return the cell's text; "-" before the seat's first sample, and in the
///     instructions, bank and memory columns of the built-in player and of
///     a brain that has stopped
[[nodiscard]] std::string cell_text(const BrainLabSeatTotals& totals, Column column);

/// Returns the automation word of a line kind's filter.
///
/// @param kind the kind
/// @return print, calls, orders, refused, sections, draws, stops or debug
[[nodiscard]] std::string_view kind_word(BrainLabLineKind kind) noexcept;

} // namespace oa::app::brain_lab_panels
