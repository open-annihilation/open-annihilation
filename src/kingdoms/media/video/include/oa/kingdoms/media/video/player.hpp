// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms movies: the paths they play, and the routines that have no body yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::media::video {

/// Path of the movie the story button plays.
inline constexpr std::string_view intro_movie = "Movies\\intro.bik";

/// Path of the credits movie.
inline constexpr std::string_view credits_movie = "Movies\\Credits.bik";

/// Path of the victory movie.
inline constexpr std::string_view victory_movie = "Movies\\Victory.bik";

/// Path of the movie that follows the credits.
inline constexpr std::string_view post_credits_movie = "Movies\\PostTakCredits.bik";

/// Path of a side's movie. The side name replaces `%s`.
inline constexpr std::string_view side_movie_pattern = "Movies\\%s.bik";

/// Path of the load-screen movie.
inline constexpr std::string_view load_screen_movie = "Movies\\Gui\\Loadscreen.bik";

/// How many pieces the interface movie is stored as.
inline constexpr int interface_movie_pieces = 5;

/// Names the movie routines that have no body yet.
///
/// @return the names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::media::video
