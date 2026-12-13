// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Starts Kingdoms: its name, its archives and the main menu, whose
// background picture and controls as they rest are drawn into the 16-bit
// frame and presented in a window through the shell's renderer host. The
// intro is not played, no movie plays, no pointer is shown, the buttons open
// nothing, and the start says what it cannot do. An option it cannot honour
// is refused before anything is read.
#pragma once

#include "oa/app/shell/game_starts.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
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
};

/// Starts Kingdoms, reaches the main menu, draws its background picture and
/// its controls as they rest, and presents them, then returns.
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
/// Without `headless` the start opens a window through the shell's renderer
/// host and presents the frame in it, frame after frame, until the window
/// is asked to close or `frame_limit` frames are drawn. With `headless` it
/// opens no window and draws one frame, or `frame_limit` frames.
///
/// At the first frame the report goes to standard output: the game's name,
/// how many archives were mounted, the line `main menu`, the menu's
/// controls, the picture drawn and the frame's size, a line for each
/// control saying what it is and what of it is drawn, whether the frame is
/// presented, and what this start cannot do. With `snapshot`, the picture
/// the run ends on is written there as a binary PPM: with a window, read
/// back from its renderer on the last of `frame_limit` frames; without one,
/// the frame in the window's colours. A start that cannot reach the menu,
/// draw its picture or write the snapshot writes the reason to standard
/// error.
///
/// @param launch the folder and what the run is asked to do
/// @return 0 when the main menu was drawn, 1 when it was not
[[nodiscard]] int run(const Launch& launch);

/// The options this start honours: `--game`, `--game-dir`, `--skip-intro`,
/// `--mute`, `--preferences-file`, `--headless-check`, `--frames` and
/// `--snapshot`. It plays no intro, opens no audio device and opens no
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
/// Otherwise the folder, `--headless-check`, `--frames` and `--snapshot` go
/// to run().
///
/// @param facts the folder, the command words and the run's options
/// @return 2 when an option was refused, else what run() returns
[[nodiscard]] int start_from_command_line(const oa::app::GameStartFacts& facts);

} // namespace oa::kingdoms::app
