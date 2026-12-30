// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Total Annihilation sends to the status stream (status_stream.hpp):
// the events its watch (events.hpp) learns, and how a match was left.
#pragma once

#include "events.hpp"
#include "status_stream.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::app::automation {

/// Tells whether the command line asked for status lines.
///
/// @return true for --status-stdout or --status-file
[[nodiscard]] bool status_lines_wanted() noexcept;

/// Tells whether the command line asked for lines on standard output.
///
/// @return true for --status-stdout
[[nodiscard]] bool status_stdout_wanted() noexcept;

/// Tells whether status lines or --quit-after-game are on.
///
/// @return true when the frame hook follows the match for them
[[nodiscard]] bool status_following() noexcept;

/// Opens the file, when one was asked for, and writes hello.
///
/// @param version the line --version prints
/// @throws std::runtime_error when the file cannot be opened
void begin_status_lines(std::string_view version);

/// Writes the exit line of a launch the game refused, when hello was written.
///
/// The line's reason is refused and its code is `code`, with or without
/// --quit-after-game.
///
/// @param code the code the process returns for the refusal
void finish_refused_status_lines(int code);

/// The code main returns when --quit-after-game is on.
///
/// @param played the code the run would return
/// @return 0 or 3 for that option, otherwise `played`
[[nodiscard]] int status_exit_code(int played) noexcept;

/// Sends one observed moment to the status stream.
///
/// @param now what the game holds
void status_on_observed(const Observed& now);

/// Sends a loading update to the status stream.
///
/// @param match the match being built; null before it exists
/// @param rows the loading screen's rows
void status_on_loading(const oa::World* match, std::span<const uint8_t> rows);

/// Sends the match's end to the status stream.
void status_on_match_gone();

/// Notes that the player left the running match.
///
/// @param connection_lost the player lost the connection
void status_note_departure(bool connection_lost);

/// Notes that the score screen was left.
void status_note_score_left();

/// Takes the request to leave, once.
///
/// @return true when --quit-after-game's moment has been reached
[[nodiscard]] bool status_take_quit() noexcept;

/// Tells whether the next status events name the screen, so its dialogs
/// are read only then.
///
/// @param screen the screen shown, by the endpoint's name for it
/// @return true when the screen is announced or differs from the last seen
[[nodiscard]] bool status_screen_due(std::string_view screen) noexcept;

} // namespace oa::app::automation
