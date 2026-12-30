// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The sentences that tell a player why a brain no longer plays its seat, in
// either game.
#pragma once

#include <string>
#include <string_view>

namespace oa::app {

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

} // namespace oa::app
