// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/data/brain_library/library.hpp"
#include "oa/data/brain_library/seats.hpp"
#include "oa/ui/kit/components_more.hpp"

#include <filesystem>
#include <optional>
#include <span>
#include <string>

namespace oa::app::content {

/// Reads a note file, leaving older saves without a note unchanged.
///
/// @param path the note
/// @return its text, or empty when it cannot be read
[[nodiscard]] std::string read_note(const std::filesystem::path& path);

/// Locates the note beside a save or a recording.
///
/// @param path the save or recording
/// @return the note's path
[[nodiscard]] std::filesystem::path beside(const std::filesystem::path& path);

/// Writes the note beside a save, recording or film.
///
/// @param path the note
/// @param text its contents
void write_note(const std::filesystem::path& path, const std::string& text);

/// Offers the built-in computer player for seats whose packages are gone.
///
/// @param seats the computer seats from the save
/// @param listing the installed brains
/// @return the question, or none if every brain is installed
[[nodiscard]] std::optional<ui::kit::Question> missing_brain_question(
    std::span<const data::brain_library::Seat> seats, const data::brain_library::Listing& listing
);

} // namespace oa::app::content
