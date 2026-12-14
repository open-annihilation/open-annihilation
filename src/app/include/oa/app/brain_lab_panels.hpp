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
// lines of the one shown with their numbers and colours, the gutter with
// its fold marks, the caret's line, the words found, a scroll bar, the
// brain.debug.pause calls and the errors that stopped the match, each
// error's line marked with its words beside it, find, the choices for a
// brain an error suspended, and the status of the last save). The clock
// strip has Ignore pauses and Stop on errors beside Pause and Step.
// The layout is in the
// battlefield's points; the words come in already in the language shown,
// and the streams and the inspected unit hold what is drawn. Nothing here
// reads the match or the window.
//
// Each panel is a mini window of the kit (oa/ui/kit/mini_window.hpp), in
// the kit's colours and fonts as OA's dialogs are: a title band with its
// title in tracked capitals and a collapse button, and for the inspector a
// drag handle to move it, a close mark and a corner to resize it. A
// collapsed panel is its title band alone. The clock strip's handle resizes the dock, and the gap between
// the console and the timeline moves the split between them. How a person
// left them (Memory) is kept in the preferences, as memory_text writes it.
#pragma once

#include "oa/app/brain_lab_editor.hpp"
#include "oa/app/brain_lab_inspector.hpp"
#include "oa/app/brain_lab_streams.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/mini_window.hpp"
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

/// The panels a person can collapse, in the order Memory keeps them.
enum class LabPanel : uint8_t {
    seats,     ///< the seat bar
    dock,      ///< the dock under the clock strip: the console and the timeline
    console,   ///< the console
    timeline,  ///< the timeline
    inspector, ///< the unit inspector
    editor,    ///< the editor
};

/// How many panels a person can collapse.
inline constexpr std::size_t panel_count = 6;

/// Returns a panel's word, for automation and the preferences.
///
/// @param panel the panel
/// @return seats, dock, console, timeline, inspector or editor
[[nodiscard]] std::string_view panel_word(LabPanel panel) noexcept;

/// Where a floating panel lies on one axis: its near edge's distance from
/// the battlefield's start (left or top), or its far edge's from the end.
struct AxisPlace {
    bool from_end{};  ///< measured from the right or the bottom
    int32_t points{}; ///< how far, in points, 0 or more
    /// Tells whether two places are the same.
    ///
    /// @return true when both fields are
    bool operator==(const AxisPlace&) const = default;
};

/// Where a floating panel lies, across and down.
struct Place {
    AxisPlace across{}; ///< across the battlefield
    AxisPlace down{};   ///< down the battlefield
    /// Tells whether two places are the same.
    ///
    /// @return true when both axes are
    bool operator==(const Place&) const = default;
};

/// How a person left the panels, kept in the preferences (memory_key).
struct Memory {
    /// Each panel, in LabPanel's order, shows its title bar alone.
    std::array<bool, panel_count> collapsed{};
    /// The dock's height with its console and timeline shown, in points; 0
    /// lays it out as half of what the seat bar leaves.
    int32_t dock_height{};
    /// The console's share of the dock's width, in percent; 0 is
    /// console_share's.
    int32_t console_share{};
    /// Where the inspector floats; none docks it at the right under the
    /// seat bar.
    std::optional<Place> inspector_place{};
    /// The inspector's width and height while it floats, in points; 0 takes
    /// its docked width and its room's height.
    oa::ui::kit::Point inspector_size{};
    /// The inspector's parts whose rows are hidden.
    BrainLabSections collapsed_sections{};

    /// Tells whether two are the same.
    ///
    /// @param other the other
    /// @return true when every field is
    bool operator==(const Memory& other) const {
        return collapsed == other.collapsed && dock_height == other.dock_height &&
               console_share == other.console_share && inspector_place == other.inspector_place &&
               inspector_size.x == other.inspector_size.x &&
               inspector_size.y == other.inspector_size.y &&
               collapsed_sections == other.collapsed_sections;
    }
};

/// The preference that keeps Memory, as memory_text writes it.
inline constexpr std::string_view memory_key = "open-annihilation.brain-lab.panels";

/// Writes how the panels were left as the preference holds it: fields
/// separated by spaces, each a word, `=` and its value, only those not as
/// laid out by default. `collapsed=` names the collapsed panels and
/// `sections=` the collapsed parts of the inspector, separated by commas;
/// `dock=` is the dock's height and `split=` the console's share;
/// `inspector=` is the inspector's place as l or r and a distance, a comma,
/// t or b and a distance; `size=` is its width, x and its height. Such as
/// `collapsed=console sections=pieces,threads dock=180 inspector=r12,t64 size=220x300`.
///
/// @param memory how the panels were left
/// @return the text; empty when everything is as laid out by default
[[nodiscard]] std::string memory_text(const Memory& memory);

/// Reads how the panels were left (memory_text). A field it does not know,
/// or cannot read, is passed over and keeps its default.
///
/// @param text the preference's value
/// @return how the panels were left
[[nodiscard]] Memory memory_of(std::string_view text);

/// Returns the place of a panel that shows at a rectangle: on each axis
/// measured from the nearer edge of the battlefield.
///
/// @param size the battlefield, in points
/// @param shown where the panel shows, in points
/// @return the place
[[nodiscard]] Place place_at(oa::ui::kit::Point size, const oa::ui::kit::Rect& shown) noexcept;

/// Returns where a panel of a size shows at a place, kept inside the
/// battlefield: a panel larger than it on an axis at its near edge.
///
/// @param size the battlefield, in points
/// @param extent the panel's width and height, in points
/// @param place the place
/// @return the panel's rectangle
[[nodiscard]] oa::ui::kit::Rect
rect_at(oa::ui::kit::Point size, oa::ui::kit::Point extent, const Place& place) noexcept;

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
    std::string seats{};                                   ///< the seat bar's title
    std::string collapse{};                                ///< a collapse button's tip
    std::string expand{};                                  ///< a collapsed panel's button's tip
    std::string move{};                                    ///< a grip's tip
    std::string resize{};                                  ///< a resize grip's or a split's tip
    /// The instructions column's tip: `{ticks}` takes the ticks it looks back over.
    std::string instructions_tip{};
    std::string ignore_pauses{}; ///< the clock's box that runs past brain.debug.pause
    /// The clock's box that suspends a brain at its error instead of
    /// handing its seat to the engine.
    std::string stop_on_errors{};
    std::string reload_continue{}; ///< the editor's choice that reloads a suspended brain
    std::string continue_on{};     ///< the editor's choice that lets it play on
    std::string engine_plays{};    ///< the editor's choice that hands its seat to the engine
    /// The choices' label: `{number}` takes the suspended seat's number.
    std::string seat_suspended{};
    /// The last row's words when the list over the editor's lines holds an
    /// error and more rows than it shows: `{count}` takes how many more.
    std::string more_listed{};
    std::string editor_typing{}; ///< the editor's hint while its text or find field has the keys
    std::string editor_click{};  ///< the editor's hint while the match has the keys
    /// The last pause row's words when more calls stopped the match than
    /// the rows show: `{count}` takes how many more.
    std::string more_pauses{};
    /// A shortened row's label and value whole in its tip: `{label}` and `{value}`.
    std::string label_value{"{label}: {value}"};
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
    /// The inspector's parts whose rows are hidden.
    BrainLabSections collapsed_sections{};
    /// The run-to field's digits are selected: typing replaces them.
    bool run_to_selected{};
    /// A tip to show beside the pointer (tip_text): a text the panels had
    /// to shorten, or what a handle does. Empty shows none.
    std::string tip{};
    /// Where the pointer was as the tip was asked for, in the battlefield's points.
    oa::ui::kit::Point tip_at{};
    /// The control a person is dragging (a grip, a split or a resize
    /// grip), or -1.
    int32_t dragged{-1};
    bool ignore_pauses{};  ///< the match runs past every brain.debug.pause
    bool stop_on_errors{}; ///< an error suspends its brain for the person to choose
    /// The seats whose brain plays from the editor's folder: the gutter
    /// marks the lines their listed pauses were called on.
    BrainLabSeats editor_seats{};
};

/// The controls' numbers. A seat's row is seat_row and its index; a kind's
/// filter kind_filter and the kind; a seat's filter seat_filter and the seat;
/// an inspector part's header section_header and the part; a row listed
/// over the editor's lines (an error, a line of its traceback or a pause)
/// editor_pause and the row. The inspector's title bar is inspector_area: a
/// press there moves it.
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
    seats_collapse,
    dock_grip,
    dock_collapse,
    console_collapse,
    timeline_collapse,
    dock_split,
    inspector_collapse,
    inspector_resize,
    editor_collapse,
    clock_state,
    seat_row = 32,
    kind_filter = 64,
    seat_filter = 96,
    section_header = 128,
    editor_folds = 192,
    editor_scroll,
    ignore_pauses_box,
    stop_on_errors_box,
    editor_reload_continue,
    editor_continue,
    editor_engine,
    editor_pause = 224,
};

/// Where everything is, in the battlefield's points.
struct Layout {
    oa::ui::kit::Point size{};                       ///< the battlefield
    std::size_t seats{};                             ///< the seats laid out
    Memory memory{};                                 ///< how the person left the panels
    oa::ui::kit::MiniWindowParts seat_window{};      ///< the seat bar's chrome
    oa::ui::kit::MiniWindowParts clock_window{};     ///< the clock strip's chrome
    oa::ui::kit::MiniWindowParts console_window{};   ///< the console's chrome
    oa::ui::kit::MiniWindowParts timeline_window{};  ///< the timeline's chrome
    oa::ui::kit::MiniWindowParts inspector_window{}; ///< the inspector's chrome
    oa::ui::kit::MiniWindowParts editor_window{};    ///< the editor's chrome
    oa::ui::kit::Rect seats_title{};                 ///< the seat bar's title, on its heading row
    oa::ui::kit::Rect whole_map{};                   ///< the whole map's button, on the heading row
    oa::ui::kit::Rect console_title{};     ///< the console's title, on its first filter row
    oa::ui::kit::Rect dock_split{};        ///< the gap between the console and the timeline
    bool inspector_floats{};               ///< the inspector lies at its place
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
    oa::ui::kit::Rect console{};                           ///< the console's window
    std::array<oa::ui::kit::Rect, brain_lab_line_kinds> kind_filters{}; ///< each kind's filter
    oa::ui::kit::Rect all_seats{};                                      ///< the every-seat filter
    std::vector<oa::ui::kit::Rect> seat_filters{};                      ///< each seat's filter
    oa::ui::kit::Rect lines{};                                          ///< the console's lines
    std::size_t line_rows{};                                            ///< the lines that fit
    oa::ui::kit::Rect timeline{}; ///< the timeline's marks and graphs, under its title bar
    oa::ui::kit::Rect marks{};    ///< the marks' strip
    std::array<oa::ui::kit::Rect, graph_count> graphs{}; ///< each graph
    /// The unit inspector: a column at the right under the seat bar, down to
    /// the bottom or above the dock, or a window at its place; empty when no
    /// unit is inspected or there is no room for it. Its title bar alone
    /// while it is collapsed.
    oa::ui::kit::Rect inspector{};
    oa::ui::kit::Rect
        inspector_title{}; ///< its title bar: the grip and the title, a press moves it
    oa::ui::kit::Rect inspector_close{}; ///< its close button
    oa::ui::kit::Rect inspector_rows{};  ///< its rows; empty while it is collapsed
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
    /// The fold marks, in the gutter between the breakpoints and the numbers.
    oa::ui::kit::Rect editor_folds{};
    oa::ui::kit::Rect editor_scroll{};  ///< the lines' scroll bar, at their right
    oa::ui::kit::Rect ignore_pauses{};  ///< the clock's Ignore pauses box and its words
    oa::ui::kit::Rect stop_on_errors{}; ///< the clock's Stop on errors box and its words
    /// The band of choices for a brain an error suspended, over the
    /// editor's status line; empty while no brain is suspended.
    oa::ui::kit::Rect editor_choices{};
    oa::ui::kit::Rect editor_choice_label{};    ///< which seat the choices act on
    oa::ui::kit::Rect editor_reload_continue{}; ///< save, reload the brain and play on
    oa::ui::kit::Rect editor_continue{};        ///< play on with the same code
    oa::ui::kit::Rect editor_engine{};          ///< hand the seat to the engine
    oa::ui::kit::DisplayList list{};            ///< the controls, for a press and for automation
};

/// Points between the panels and the battlefield's edges, and between panels.
inline constexpr int32_t margin = 4;
/// Points a seat bar row, a console line, an inspector row and an editor
/// line are high: a line of the kit's small text.
inline constexpr int32_t row_height = oa::ui::kit::compact_metrics.small_line;
/// The clock strip's height, in points: a mini window's title band, which
/// holds the kit's controls.
inline constexpr int32_t clock_height = oa::ui::kit::mini_title_height;
/// The marks' strip's height, in points.
inline constexpr int32_t marks_height = 10;
/// The dock's least height, in points.
inline constexpr int32_t least_dock = 96;
/// The console's lines the dock keeps room for at least, under the
/// console's filters, while the console shows.
inline constexpr int32_t least_console_lines = 3;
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
/// The console's share of the dock's width by default, in percent.
inline constexpr int32_t console_share = 58;
/// The least and greatest share a person may give the console, in percent.
inline constexpr int32_t least_console_share = 20;
inline constexpr int32_t most_console_share = 80;
/// The dock's greatest share of the battlefield's height a person may give
/// it, in percent.
inline constexpr int32_t most_dock_share = 75;
/// The floating inspector's least width and height, in points.
inline constexpr int32_t least_floating_width = 140;
inline constexpr int32_t least_floating_height = 60;
/// How near a dropped inspector's right edge and top must lie to its
/// docked column's to dock there again, in points.
inline constexpr int32_t dock_snap = 12;
/// The fold marks' width in the gutter, in points.
inline constexpr int32_t editor_fold_width = 10;
/// The editor's scroll bar's width, in points.
inline constexpr int32_t editor_scroll_width = 6;

/// Lays the panels out over a battlefield.
///
/// The seat bar takes the top, a heading row (a title band) and one row
/// per seat. The dock takes the bottom, half of what the seat bar leaves,
/// from least_dock to most_dock points, and at least what the console's
/// filters and least_console_lines lines need under the clock strip: the
/// clock strip, then the console on the left and the timeline on the
/// right. The columns take their headings' width, at least their own least
/// widths, and the names' column what is left, the columns giving way to it
/// down to their least widths. The clock strip's controls and the console's
/// filters flow on to a band under the first where they reach its collapse
/// button, and the clock's line takes a band of its own where it would keep
/// less than its least room. Titles stand at the kit's dialog title inset
/// (kit::mini_title_inset). The unit inspector, when asked for,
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
/// and the lines. While a brain waits suspended, a band of its choices lies
/// over the status line: Reload and continue, Continue and Let the engine
/// play at its right.
///
/// The memory changes that: a collapsed panel is its title band alone (the
/// seat bar its heading row, the dock its clock strip, the console and the
/// timeline a short strip each at the dock's top, the other taking the
/// width), the dock takes the height a person dragged it to, the console
/// the share of the dock's width, and an inspector with a place floats
/// there at its size, over the battlefield, and leaves the dock whole.
///
/// @param size the battlefield, in points
/// @param seats the match's seats, 2 to 10
/// @param words the words, for the controls' widths and names
/// @param fonts the fonts the words are measured in; null measures six
///     points a character
/// @param inspector a unit is inspected
/// @param editor the editor is open
/// @param memory how the person left the panels
/// @param choices a brain waits suspended: the editor has its choices
/// @return the layout, with its controls
[[nodiscard]] Layout lay_out(
    oa::ui::kit::Point size,
    std::size_t seats,
    const Words& words,
    const oa::ui::kit::Fonts* fonts,
    bool inspector = false,
    bool editor = false,
    const Memory& memory = {},
    bool choices = false
);

/// Returns the tip a point of the panels shows: a text drawn shortened
/// under it in full (a seat's name, the clock's line, an inspector row, the
/// editor's status line), the whole words of a row listed over the editor's
/// lines or of an error beside its line, what the instructions column
/// counts, or what a handle under it does.
///
/// @param layout where everything is
/// @param view what is shown
/// @param words the words
/// @param fonts the fonts the panels are measured in; null measures six
///     points a character
/// @param at the point, in the battlefield's points
/// @return the tip; empty for none
[[nodiscard]] std::string tip_text(
    const Layout& layout,
    const View& view,
    const Words& words,
    const oa::ui::kit::Fonts* fonts,
    oa::ui::kit::Point at
);

/// Returns the docked inspector's column, where it lies with no place:
/// what lay_out gives it, for a drop that docks it again.
///
/// @param layout where everything is
/// @return the column; empty where it has no room
[[nodiscard]] oa::ui::kit::Rect docked_inspector(const Layout& layout);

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

/// Returns the line and the column a point of the editor's lines falls on,
/// a folded block counting as its first line.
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

/// Draws the editor's contents under its title row: the folder's files,
/// the gutter (the brain.debug.pause and error marks where the debugger's
/// breakpoints will go, and the fold marks), the line numbers, the lines of
/// the file shown with their colours, the caret's line, the words the last
/// find found and the caret, each folded block as its first line and a `…`
/// marker, an error's line banded with its words beside it, the scroll
/// bar, the errors with their tracebacks and the calls that stopped the
/// match listed over the lines, a frame round the lines while they take
/// the keys, and the status line with a hint of who has the keys.
///
/// @param canvas the battlefield's picture, at its points
/// @param layout where everything is
/// @param view what is shown
/// @param words the words
void draw_editor_body(
    const oa::ui::kit::Canvas& canvas, const Layout& layout, const View& view, const Words& words
);

/// Returns the rows of the editor's text: under the rows listed over it.
///
/// @param layout where everything is
/// @param editor the editor, whose errors and pauses are read
/// @return the rows' rectangle, from the line numbers to the scroll bar
[[nodiscard]] oa::ui::kit::Rect editor_lines(const Layout& layout, const BrainLabEditor& editor);

/// Returns the line whose fold mark a point falls on.
///
/// @param layout where everything is
/// @param editor the editor, whose shown buffer's folds and scroll are read
/// @param at the point, in the battlefield's points
/// @return the first line of the block that folds there, from 0; none off a mark
[[nodiscard]] std::optional<std::size_t>
editor_fold_at(const Layout& layout, const BrainLabEditor& editor, oa::ui::kit::Point at);

/// Returns the row listed over the editor's lines a point falls on: an
/// error, a line of its traceback or a brain.debug.pause call.
///
/// @param layout where everything is
/// @param editor the editor, whose errors and pauses are read
/// @param at the point, in the battlefield's points
/// @return the row's index among brain_lab_listed; none off the rows, and
///     on the last row while it says how many more there are
[[nodiscard]] std::optional<std::size_t>
editor_listed_at(const Layout& layout, const BrainLabEditor& editor, oa::ui::kit::Point at);

/// Returns the line a press on the editor's scroll bar puts at the top: the
/// shown lines spread down the bar.
///
/// @param layout where everything is
/// @param editor the editor, whose shown buffer is read
/// @param at the point, in the battlefield's points
/// @return the line, from 0; none off the bar or with every line shown
[[nodiscard]] std::optional<std::size_t>
editor_scroll_at(const Layout& layout, const BrainLabEditor& editor, oa::ui::kit::Point at);

/// Returns the file of the editor's list a point falls on.
///
/// @param layout where everything is
/// @param editor the editor, whose files and scroll are read
/// @param at the point, in the battlefield's points
/// @return the file's index in `editor.files`, or none
[[nodiscard]] std::optional<std::size_t>
editor_file_at(const Layout& layout, const BrainLabEditor& editor, oa::ui::kit::Point at) noexcept;

/// One row of the console: a line, or a part of one too long for a row.
struct ConsoleRow {
    const BrainLabLine* line{}; ///< the line
    std::string text{};         ///< what the row shows of it
    bool first{};               ///< the line's first row, which shows its tick and seat
};

/// Returns the rows the console shows, top to bottom: the newest lines that
/// fit, each wrapped at spaces to the lines' width after the tick, the
/// seat and a traceback's indent. A line is shown whole, or left out, but
/// for one taller than the console, which shows its first rows.
///
/// @param layout where everything is
/// @param view what is shown: the streams, the filters and the scroll
/// @param fonts the fonts the lines are measured in; null measures six
///     points a character
/// @return the rows
[[nodiscard]] std::vector<ConsoleRow>
console_rows(const Layout& layout, const View& view, const oa::ui::kit::Fonts* fonts);

/// Returns the console line a point of the console's lines falls on.
///
/// @param layout where everything is
/// @param view what is shown: the streams, the filters and the scroll
/// @param at the point, in the battlefield's points
/// @param fonts the fonts the lines are measured in; null measures six
///     points a character
/// @return the line, or null off the lines
[[nodiscard]] const BrainLabLine* console_line_at(
    const Layout& layout,
    const View& view,
    oa::ui::kit::Point at,
    const oa::ui::kit::Fonts* fonts = nullptr
);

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

/// Returns the rows the inspector lists, the rows of its collapsed parts
/// left out but their headings kept.
///
/// @param view what is shown, with the collapsed parts
/// @param words the words
/// @return the rows, top to bottom
[[nodiscard]] std::vector<BrainLabRow> inspector_lines(const View& view, const Words& words);

/// Returns the inspector's row a point falls on, among the rows it lists
/// from the first not scrolled out.
///
/// @param layout where everything is
/// @param view what is shown, with the collapsed parts and the scroll
/// @param words the words
/// @param at the point, in the battlefield's points
/// @return the row's index among inspector_lines; none off the rows
[[nodiscard]] std::optional<std::size_t> inspector_line_at(
    const Layout& layout, const View& view, const Words& words, oa::ui::kit::Point at
);

/// Returns the controls of the inspector's part headings that show whole
/// among its rows: section_header and the part, a list row named
/// `inspector.section.<part>`, expanded while its rows show.
///
/// @param layout where everything is
/// @param view what is shown, with the collapsed parts and the scroll
/// @param words the words
/// @return the controls
[[nodiscard]] std::vector<oa::ui::kit::Control>
section_controls(const Layout& layout, const View& view, const Words& words);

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
