// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Brain Lab setup's window: the seat count and one row per seat at the
// left, the map at the right (its preview, with every start position marked
// faintly and the pointed seat's own in its colour, its name, players and
// size, a line about its start positions, and the button that opens the map
// browser), the line that says why START is off, and the footer. The layout
// is in the window's points; the words come in already in the language
// shown, and the app reads the map's picture and start positions. Nothing
// here reads a file or the game.
#pragma once

#include "oa/ui/frontend_renderer/artless.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/kit/theme.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::brain_lab_setup {

/// The setup's name on the OA layer, and the first word of its controls' names.
inline constexpr std::string_view screen_name = "brain-lab";

/// The preview's least side, in points.
inline constexpr int32_t least_preview = 96;
/// The preview's greatest side, in points.
inline constexpr int32_t most_preview = 288;
/// The preview's share of the window's width, in tenths.
inline constexpr int32_t preview_tenths = 3;
/// The small lines the start positions' line may take under the preview.
inline constexpr std::size_t start_lines = 3;

/// One start position of the map's schema.
struct Start {
    int32_t index{}; ///< the position's number from 0: StartPos1 is 0
    int32_t x{};     ///< how far east, in world pixels
    int32_t z{};     ///< how far south, in world pixels
};

/// The words the setup shows that are not a seat's or the map's, in the
/// language shown.
struct Words {
    std::string title{};      ///< the window's title
    std::string context{};    ///< the header's line beside the title
    std::string seats{};      ///< the seat count's label
    std::string fewer{};      ///< what automation reads for the button that takes a seat away
    std::string more{};       ///< what automation reads for the button that adds a seat
    std::string choose_map{}; ///< the button that opens the map browser
    std::string cancel{};     ///< Cancel
    std::string start{};      ///< Start
    std::string close{};      ///< what automation reads for the close mark
    std::string view_keys{};  ///< the line while START is on: the watcher's keys
    std::string least_team{}; ///< the widest team word, which sets the team column's least width
};

/// One seat as the setup shows it.
struct SeatView {
    std::string label{};          ///< the seat's number, such as "Seat 3"
    std::string player{};         ///< its player and level
    std::string side{};           ///< its side
    std::string team{};           ///< its team
    oa::ui::kit::Colour colour{}; ///< the seat's colour in the match
    /// The start positions' line while the seat is pointed at: where it starts.
    std::string start_line{};
    /// The seat can play on the map: it has a start position and is within
    /// the players the map takes. False draws its label in the lock colour
    /// and marks no position of its own.
    bool placed{true};
};

/// The map as the setup shows it.
struct MapView {
    std::string title{};      ///< the map's name
    std::string facts{};      ///< its players and size
    std::string start_line{}; ///< the start positions' line while no seat is pointed at
    /// The preview: the map's minimap fitted in a square at its own shape,
    /// as a base map's thumbnail is drawn. Empty draws the placeholder.
    oa::ui::frontend_renderer::RgbaPicture picture{};
    std::string placeholder{};   ///< the words in the preview's place while it has no picture
    int32_t squares_wide{};      ///< the map's width in map squares; 0 places no start position
    int32_t squares_high{};      ///< the map's height in map squares; 0 places no start position
    std::vector<Start> starts{}; ///< the schema's start positions, in its order
    bool random{};               ///< each seat starts at one of them, dealt at the match's start
};

/// What the setup shows.
struct View {
    MapView map{};                 ///< the map
    std::vector<SeatView> seats{}; ///< the seats, in player order
    std::string seat_count{};      ///< how many seats, as digits
    std::string problem{};         ///< why START is off; empty when it is on
    bool fewer{};                  ///< a seat can be taken away
    bool more{};                   ///< a seat can be added
};

/// The setup's controls. A seat's four come at seat_controls, four a seat:
/// its label, its player, its side and its team (SeatPart).
enum Control : oa::ui::kit::ControlId {
    close_mark = 1,
    choose_map,
    map_preview,
    start_text,
    seats_fewer,
    seats_more,
    seats_text,
    problem_text,
    cancel_button,
    start_button,
    seat_controls = 32,
};

/// A seat's controls, in the order of their numbers.
enum class SeatPart : uint8_t {
    label,  ///< the seat's number: pointing at it shows its start position
    player, ///< its player: a press opens the brain picker
    side,   ///< its side: a press steps it
    team,   ///< its team: a press steps it
};

/// How many controls a seat has.
inline constexpr int32_t seat_parts = 4;

/// Returns a seat's control.
///
/// @param seat the seat, from 0
/// @param part which of its controls
/// @return the control's number
[[nodiscard]] constexpr oa::ui::kit::ControlId
seat_control(std::size_t seat, SeatPart part) noexcept {
    return static_cast<oa::ui::kit::ControlId>(
        seat_controls + static_cast<int32_t>(seat) * seat_parts + static_cast<int32_t>(part)
    );
}

/// A seat's control, read back from its number.
struct SeatControl {
    std::size_t seat{}; ///< the seat, from 0
    SeatPart part{};    ///< which of its controls
};

/// Returns the seat and part a control belongs to.
///
/// @param control the control's number
/// @return the seat and part; none for a control that is not a seat's
[[nodiscard]] std::optional<SeatControl> seat_of(oa::ui::kit::ControlId control) noexcept;

/// Returns the seat the setup points at: the seat of the control under the
/// pointer, else, while the focus ring shows, of the focused control.
///
/// @param interaction the pointer and the focus
/// @param seats the seats shown
/// @return the seat, from 0; none when no seat's control is pointed at
[[nodiscard]] std::optional<std::size_t>
pointed_seat(const oa::ui::kit::Interaction& interaction, std::size_t seats) noexcept;

/// Returns the start position a seat plays when the starts are fixed: the
/// one whose number is the seat's, as player n starts at StartPos n.
///
/// @param starts the schema's start positions
/// @param seat the seat, from 0
/// @return the position's place in starts; none when the map has no such position
[[nodiscard]] std::optional<std::size_t>
seat_start(std::span<const Start> starts, std::size_t seat) noexcept;

/// Returns where a map is drawn in its preview square: at its own shape,
/// its width and height in squares, as large as fits, centred, as a base
/// map's thumbnail is drawn.
///
/// @param square the preview, in points
/// @param squares_wide the map's width in map squares
/// @param squares_high the map's height in map squares
/// @return the map's part of the square; the whole square for a map of no size
[[nodiscard]] oa::ui::kit::Rect
map_area(const oa::ui::kit::Rect& square, int32_t squares_wide, int32_t squares_high) noexcept;

/// Returns where a place on the map shows in its preview. The preview shows
/// the part of the map its minimap shows: its width in world pixels less
/// the minimap's right margin and its height less the bottom margin
/// (oa/ui/map_previews), stretched over the map's area. A place outside
/// that part is held to the area's edge.
///
/// @param area the map's area in the preview (map_area), in points
/// @param squares_wide the map's width in map squares
/// @param squares_high the map's height in map squares
/// @param x how far east, in world pixels
/// @param z how far south, in world pixels
/// @return the point, in points
[[nodiscard]] oa::ui::kit::Point start_point(
    const oa::ui::kit::Rect& area, int32_t squares_wide, int32_t squares_high, int32_t x, int32_t z
) noexcept;

/// How a start position is marked on the preview.
enum class MarkKind : uint8_t {
    faint, ///< every start position: a small faint square, in the seat's colour when a fixed seat plays it
    seat, ///< the pointed seat's own position, with fixed starts: a large square in its colour
    ring, ///< each position the pointed seat may take, with random starts: an outline in its colour
};

/// One mark on the preview.
struct StartMark {
    oa::ui::kit::Rect rect{};       ///< where it is drawn, in points
    oa::ui::kit::Colour colour{};   ///< its colour
    MarkKind kind{MarkKind::faint}; ///< how it is drawn
    std::size_t start{};            ///< its place in the map's starts
    bool seat_colour{};             ///< a faint mark in the colour of the seat that plays it
};

/// Returns the preview's marks: first a faint one for every start position,
/// in the colour of the seat that plays it when the starts are fixed and in
/// the text colour otherwise; then, for the pointed seat, its own position
/// with fixed starts, or a ring on every position with random ones. A seat
/// that cannot play on the map (SeatView::placed) colours no position and
/// has no mark of its own. Every mark lies inside the square. A map of no
/// size has none.
///
/// @param map the map
/// @param seats the seats
/// @param pointed the seat pointed at; none for none
/// @param square the preview, in points
/// @return the marks, in drawing order
[[nodiscard]] std::vector<StartMark> start_marks(
    const MapView& map,
    std::span<const SeatView> seats,
    std::optional<std::size_t> pointed,
    const oa::ui::kit::Rect& square
);

/// Returns the preview's side in a window of a width: preview_tenths of it,
/// from least_preview to most_preview points.
///
/// @param width the window's width, in points
/// @return the side, in points
[[nodiscard]] int32_t preview_side(int32_t width) noexcept;

/// Returns the size the setup takes in a frame: the class's dialog width,
/// and as tall as the taller of the seats and the map, both held to the frame.
///
/// @param frame the frame
/// @param seats the seats shown
/// @return the size, in points
[[nodiscard]] oa::ui::kit::Point
window_size(const oa::ui::kit::Frame& frame, std::size_t seats) noexcept;

/// Lays the setup out.
///
/// From the top: the header with its close mark; at the right the map's
/// column (the preview, which a press also opens the map browser from, with
/// its start marks; the map's name; its players and size; the start
/// positions' line, which names the pointed seat's position, up to
/// start_lines lines; and Choose map); at the left the seat count, fewer and
/// more round it, and one row a seat (its label, its player, its side and
/// its team); then the line that says why START is off, or the watcher's
/// keys; and the footer with Cancel and Start. Tab's order is Choose map,
/// fewer, more, each seat's player, side and team, Cancel, Start and the
/// close mark; a seat's label and the preview take a press but not the focus.
///
/// @param view what is shown
/// @param words the words
/// @param interaction the pointer and the focus, for each button's look and the pointed seat
/// @param frame the frame
/// @param fonts the fonts the texts are measured in
/// @return the display list
[[nodiscard]] oa::ui::kit::DisplayList lay_out(
    const View& view,
    const Words& words,
    const oa::ui::kit::Interaction& interaction,
    const oa::ui::kit::Frame& frame,
    const oa::ui::kit::Fonts& fonts
);

} // namespace oa::app::brain_lab_setup
