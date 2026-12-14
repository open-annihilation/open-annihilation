// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Starts Kingdoms: its name, its archives and the main menu, whose
// background picture, controls and pointer are drawn into the 16-bit frame
// and presented in a window through the shell's renderer host. The pointer
// hovers and presses the controls, the help line names the one under it,
// and Exit ends the game. The intro is not played, no movie plays, the other
// buttons open nothing, and the start says what it cannot do. An option it
// cannot honour is refused before anything is read.
#pragma once

#include "oa/app/shell/game_starts.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa::kingdoms::app {

/// What one start of Kingdoms is asked to do. The start plays no intro and
/// opens no audio device, so `--skip-intro` and `--mute` change nothing.
struct Launch {
    /// The installation folder. Empty reads OA_KINGDOMS_GAME_DIR.
    std::filesystem::path folder{};
    /// True for a run with no window (`--headless-check`).
    bool headless{false};
    /// Where the picture the run ends on is written (`--snapshot`); empty
    /// writes none.
    std::filesystem::path snapshot{};
    /// The frames the run draws (`--frames`); none draws until the window
    /// closes, or one frame in a run with no window.
    std::optional<std::size_t> frame_limit{};
    /// The file of device events the run plays (`--input-events`); empty
    /// for none.
    std::filesystem::path input_events{};
    /// Built-in map for a headless terrain or skirmish check, empty for the menu.
    std::string terrain_map{};
    /// Ticks requested for a headless match, including zero for the start alone.
    std::optional<std::size_t> match_ticks{};
};

/// Starts Kingdoms, reaches the main menu, draws its background picture and
/// its controls as they rest, and presents them, then returns.
///
/// With `terrain_map`, checks one headless view without input events.
/// A snapshot draws the ground around the first marker. With `match_ticks`,
/// the snapshot is optional and the report covers skirmish setup through
/// the empty unit pool. Match start and ticks are not implemented.
///
/// The background is the picture the menu's first control names for the
/// state it opens in: a frame of a sequence in a picture list under
/// `anims/`, whose JPEG layers are read, stored as 16-bit samples and drawn
/// into a frame of the menu's size. A picture of another kind, or one placed
/// by an anchor, is not drawn and ends the start with its reason. Then each
/// control is drawn over it: its picture for the state it opens in, and a
/// static control's text in its font, the Version control showing the
/// game's version. The main menu's four movie buttons draw nothing at rest.
/// A picture or font that cannot be drawn ends the start with its reason.
///
/// The pointer's cursor is drawn over the menu at the pointer, which rests
/// at 0,0 until it moves. The pointer and keys reach the menu from the
/// window, or from `input_events` (menu_input.hpp says what they do): Exit
/// clicked ends the run, and a click on another control is reported as not
/// available yet on standard output.
///
/// Without `headless` the start opens a window through the shell's renderer
/// host and presents the frame in it, frame after frame, until the window
/// is asked to close, Exit is clicked or `frame_limit` frames are drawn. With `headless` it
/// opens no window and draws one frame, or `frame_limit` frames.
///
/// At the first frame the report goes to standard output: the game's name,
/// how many archives were mounted, the line `main menu`, the menu's
/// controls, the picture drawn and the frame's size, a line for each
/// control saying what it is and what of it is drawn, whether the frame is
/// presented, and what this start cannot do. With `snapshot`, the picture
/// the run ends on is written there as a binary PPM: with a window, read
/// back from its renderer on the last of `frame_limit` frames (a run that
/// ends sooner says so and writes none); without one,
/// the frame in the window's colours. A start that cannot reach the menu,
/// draw its picture or write the snapshot writes the reason to standard
/// error.
///
/// @param launch the folder and what the run is asked to do
/// @return 0 for a successful run, 1 for a load, drawing or file error,
///     2 for invalid view options or a match that cannot start
[[nodiscard]] int run(const Launch& launch);

/// The options this start honours: `--game`, `--game-dir`, `--skip-intro`,
/// `--mute`, `--preferences-file`, `--headless-check`, `--frames`,
/// `--snapshot`, `--input-events`, `--terrain` and `--match-ticks`. It plays
/// no intro, opens no audio device and opens no
/// preferences, so `--skip-intro`, `--mute` and `--preferences-file` change
/// nothing.
///
/// @return the options, valid for the process
[[nodiscard]] std::span<const std::string_view> honoured_options() noexcept;

/// Starts Kingdoms from what the command line gave.
///
/// The first command word that is not one of honoured_options() ends the
/// start: standard error names it, nothing is read and the status is 2. So
/// does `--frames 0`, and `--snapshot` with a window but without `--frames`.
/// Otherwise the folder, `--headless-check`, `--frames`, `--snapshot`,
/// `--input-events`, `--terrain` and `--match-ticks` go to run().
///
/// @param facts the folder, the command words and the run's options
/// @return 2 when an option was refused, else what run() returns
[[nodiscard]] int start_from_command_line(const oa::app::GameStartFacts& facts);

} // namespace oa::kingdoms::app
