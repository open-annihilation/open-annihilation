// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The sentences that tell a player why a brain no longer plays its seat, in
// either game, and what a brain that still does owes for its turns.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace oa::app {

/// The notice when a brain is refused or fails to start.
inline constexpr std::string_view brain_could_not_start_words =
    "{brain} could not start ({reason}); the engine plays this seat";
/// The notice when a seated brain's turn fails.
inline constexpr std::string_view brain_stopped_words =
    "{brain} stopped ({reason}); the engine plays this seat on";

/// Puts a value in every place a sentence names it.
///
/// @param text the sentence
/// @param token the name, with its braces
/// @param value what goes in its place
/// @return the filled sentence
[[nodiscard]] std::string
fill_notice_token(std::string_view text, std::string_view token, std::string_view value);

/// Fills `{brain}` and `{reason}` in one interface sentence.
///
/// `reason` is cut to 160 bytes on a character boundary. The sentence is
/// the player's language when a catalogue is loaded, and the English words
/// otherwise.
///
/// @param words the English interface words
/// @param brain the manifest's name
/// @param reason why the brain stopped or could not play
/// @return the sentence
[[nodiscard]] std::string
brain_notice(std::string_view words, std::string_view brain, std::string_view reason);

/// Brain Lab's notice of what a brain owes for turns past its budget, posted
/// every `brain_debt_notice_ticks` while it owes anything or had a turn cut
/// short or skipped.
inline constexpr std::string_view brain_debt_words =
    "{brain} is behind on its turns: it owes {seconds} s and {millions} million "
    "instructions, and {cut} were cut short and {skipped} skipped since the last notice";
/// Ticks between two of Brain Lab's debt notices: ten seconds of play.
inline constexpr uint32_t brain_debt_notice_ticks = 300;

/// Fills brain_debt_words.
///
/// The time is written in seconds and the instructions in millions, each to
/// one decimal place. The sentence is the player's language when a
/// catalogue is loaded, and the English words otherwise.
///
/// @param brain the manifest's name
/// @param time_micros real time owed, in microseconds
/// @param instructions instructions owed
/// @param cut turns cut short since the last notice
/// @param skipped turns skipped since the last notice
/// @return the sentence
[[nodiscard]] std::string brain_debt_notice(
    std::string_view brain,
    uint64_t time_micros,
    uint64_t instructions,
    uint32_t cut,
    uint32_t skipped
);

} // namespace oa::app
