// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How a Brain Lab match that cannot start tells the player why, and how a
// setup file named on the command line is read. Every sentence is in English
// and passes through brain_lab_word. A setup file's own mistakes are its
// format's sentences (oa/app/brain_lab.hpp), as every file format's are.
#pragma once

#include "oa/app/brain_lab.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace oa::app::brain_lab_start {

/// The message box's words, and the status line's.
inline constexpr std::string_view cannot_start = "Brain Lab could not start: {reason}";
/// A setup file that cannot be read.
inline constexpr std::string_view cannot_read = "{file} cannot be read";
/// A setup file longer than a setup may be.
inline constexpr std::string_view setup_too_long = "{file} is longer than {size} KiB";
/// A setup file's mistake, with the file named.
inline constexpr std::string_view setup_mistake = "{file}: {reason}";
/// A seat whose side this game does not have.
inline constexpr std::string_view seat_side =
    "seat {number}: side {side} is not one of this game's {count} sides";
/// A seat whose team this game does not have.
inline constexpr std::string_view seat_team =
    "seat {number}: team {team} is not one of this game's {count} teams";
/// A map that is not installed.
inline constexpr std::string_view map_not_installed = "the map {map} is not installed";
/// A map with fewer start positions than seats.
inline constexpr std::string_view map_too_small =
    "the map {map} holds {count} start positions, fewer than {seats} seats";
/// A match that could not be built, when nothing more is known.
inline constexpr std::string_view match_not_built = "the match could not be built";
/// A seat whose brain did not take its seat.
inline constexpr std::string_view seat_not_seated =
    "seat {number}: {brain} was not seated: {reason}";
/// A match whose view could not open.
inline constexpr std::string_view view_not_open = "the match view could not open";

/// Reads a Brain Lab setup file. A brain folder that is not absolute is read
/// from the file's own folder.
///
/// @param name the file, as UTF-8
/// @param[out] error the file's name and what is wrong with it
/// @return the setup, or empty when `error` is set
[[nodiscard]] std::optional<BrainLabSetup>
read_setup_file(const std::string& name, std::string& error);

} // namespace oa::app::brain_lab_start
