// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a photo is saved as: its moment, its file name in the folder, the
// record of its look, and what the player is told once it is saved, refused
// or copied.
#pragma once

#include "oa/app/photo/photo_clipboard.hpp"
#include "oa/app/photo/photo_visit.hpp"
#include "oa/app/photo/photo_writer.hpp"
#include "oa/present/photo/photo_file_name.hpp"
#include "oa/present/photo/photo_texts.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace oa::app {

/// Absent, or any text other than 0, names the players in a photo. 0 leaves
/// the names out. Written only when the player changes it.
inline constexpr std::string_view kPhotoNamesPreference = "open-annihilation.photo.player-names";

/// Why a photo was not saved, in English.
inline constexpr std::string_view kPhotoNotInMode = "photo mode is not on";
inline constexpr std::string_view kPhotoQueueFull = "four photos are still being saved";
inline constexpr std::string_view kPhotoNotWritten = "the file could not be written";
inline constexpr std::string_view kPhotoNotDrawn = "the picture could not be drawn";

/// Puts a value in place of a placeholder.
///
/// @param pattern the sentence
/// @param token the placeholder, such as `{name}`
/// @param value the text that replaces its first place
/// @return the sentence
[[nodiscard]] std::string
fill_photo_words(std::string_view pattern, std::string_view token, std::string_view value);

/// @return the local date and time, which a photo is named with
[[nodiscard]] oa::present::photo::LocalMoment local_photo_moment();

/// @return the UTC date and time, which a photo's record holds
[[nodiscard]] oa::present::photo::UtcMoment utc_photo_moment();

/// The match's clock as hh:mm:ss, without a label.
///
/// @param tick the match's tick, 30 a second
[[nodiscard]] std::string photo_clock_text(uint32_t tick);

/// A photo's name and place.
struct PhotoFile {
    std::string name{};           ///< the file's name, without a folder
    std::filesystem::path path{}; ///< and with it
};

/// Finds the first name for a photo that no file and no photo still being
/// written has.
///
/// @param moment when it is taken
/// @param map the map it is named after
/// @param folder the folder it goes to; empty looks at no file
/// @param writer the photos still being written, or null
/// @return the file, or nothing when every name is taken
[[nodiscard]] std::optional<PhotoFile> next_photo_file(
    const oa::present::photo::LocalMoment& moment,
    std::string_view map,
    const std::filesystem::path& folder,
    const PhotoWriter* writer
);

/// Returns what a photo's record says of its look.
///
/// @param visit the visit, a look or a card's effect in it
/// @param grain_times the photo's pixels for each of the preview's, for the
///     grain and the sharp band
/// @param size_factor the same for a depth of field
/// @param classic_haze the haze was painted from the ground's height
[[nodiscard]] oa::present::photo::LookFact
photo_look_fact(const PhotoVisit& visit, int grain_times, int size_factor, bool classic_haze);

/// Returns a recording's digest, as hex, which a photo of it carries. It is
/// read once a visit.
///
/// @param[in,out] visit the visit, which keeps it
/// @param recording the recording's file
/// @return the digest, or empty when the file cannot be read
[[nodiscard]] std::string
photo_recording_digest(PhotoVisit& visit, const std::filesystem::path& recording);

/// The copy note in the player's language, or empty when the copy was skipped.
[[nodiscard]] std::string photo_copy_note(const PhotoCopyReport& report);

/// What the player is told of a saved photo, in their language.
///
/// @param file_name the file's name
/// @param copy_note photo_copy_note's words, or empty
[[nodiscard]] std::string photo_saved_words(std::string_view file_name, std::string_view copy_note);

/// What the player is told of a photo that was not saved, in their language.
///
/// @param reason why, in English
[[nodiscard]] std::string photo_refused_words(std::string_view reason);

/// Copies the last photo again, whatever the Copy to clipboard switch says.
///
/// @param game_mode the run is in Steam's Game Mode
/// @return its file's name and what the offer did; nothing when no photo is
///     remembered or nothing was offered
[[nodiscard]] std::optional<std::pair<std::string, PhotoCopyReport>>
copy_last_photo_again(bool game_mode);

} // namespace oa::app
