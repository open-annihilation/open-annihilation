// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The panels a windowed Brain Lab match draws over its battlefield: the
// seat bar across the top (one row per seat: metal and energy, units and
// army, orders this turn, refused orders, instructions against the budget,
// bank, Lua memory and a red mark on a stop), and a dock along the bottom
// with the clock (pause, step one tick, run to a tick), the console (every
// seat's lines, filtered by seat and kind) and the timeline (each seat's
// metal, energy, units and instructions, with marks for stops, refusals
// and brain.section labels). The layout is in the battlefield's points;
// the words come in already in the language shown, and the streams hold
// what is drawn. Nothing here reads the match or the window.
#pragma once

#include "oa/app/brain_lab_streams.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/theme.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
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
    std::size_t console_skip{}; ///< the newest lines scrolled out below the console
    bool paused{};              ///< the match is paused
    std::string clock{};        ///< the clock's line: the tick, and paused or running
    std::string run_to{};       ///< the digits in the run-to field
    bool run_to_focused{};      ///< the run-to field takes the keys
    int32_t hovered{-1};        ///< the control under the pointer, or -1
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
    oa::ui::kit::DisplayList list{}; ///< the controls, for a press and for automation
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

/// Lays the panels out over a battlefield.
///
/// The seat bar takes the top, a heading row and one row per seat. The
/// dock takes the bottom, half of what the seat bar leaves, from least_dock
/// to most_dock points: the clock strip, then the console on the left and
/// the timeline on the right. The columns take their headings' width, at
/// least their own least widths, and the names' column what is left, the
/// columns giving way to it down to their least widths. A filter row that
/// is full goes on in a second row.
///
/// @param size the battlefield, in points
/// @param seats the match's seats, 2 to 10
/// @param words the words, for the controls' widths and names
/// @param fonts the fonts the words are measured in; null measures six
///     points a character
/// @return the layout, with its controls
[[nodiscard]] Layout lay_out(
    oa::ui::kit::Point size, std::size_t seats, const Words& words, const oa::ui::kit::Fonts* fonts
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
/// @return true on the seat bar or the dock
[[nodiscard]] bool covers(const Layout& layout, oa::ui::kit::Point at) noexcept;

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
/// @return print, calls, orders, refused, sections, draws or stops
[[nodiscard]] std::string_view kind_word(BrainLabLineKind kind) noexcept;

} // namespace oa::app::brain_lab_panels
