// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The language a Kingdoms game shows, and the speech folder that goes with it.
// One shared setting serves both games. Kingdoms shows the registry languages
// whose letters its own fonts draw.
#pragma once

#include "oa/kingdoms/data/languages.hpp"

#include <string_view>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::ui::language {

/// Returns the interface word a bare command-line word names.
///
/// The match ignores ASCII case. A tag, a switch, or any other word is not
/// one of these.
///
/// @param word the command word, or empty
/// @return the word Kingdoms stores, or null when `word` is not one
[[nodiscard]] const char* command_word(std::string_view word) noexcept;

/// Returns whether the destination game shows `choice`.
///
/// An empty choice and "system" stay. Total Annihilation keeps every other
/// choice, including one Kingdoms does not show. Kingdoms keeps a choice only
/// when its data has that language, as a tag or as an interface word.
///
/// @param choice the shared setting, or null
/// @param kingdoms true when the game being entered is Kingdoms
/// @return true when that game shows `choice`
[[nodiscard]] bool destination_keeps(const char* choice, bool kingdoms) noexcept;

/// Returns the interface word this run of Kingdoms shows.
///
/// A bare command word wins. Otherwise a shared choice Kingdoms shows wins,
/// including the operating system's language when the choice is "system".
/// A shared choice Kingdoms does not show leaves the stored interface word.
/// With none of those, the word is english. A tag Kingdoms does not show,
/// such as zh-Hans, uses that stored word rather than english.
///
/// @param command a bare command word, or null
/// @param shared the shared setting, or null when it has not been stored
/// @param stored InterfaceOptions\\Language, or null when it has not been stored
/// @return the interface word; never null
[[nodiscard]] const char*
resolve_run(const char* command, const char* shared, const char* stored) noexcept;

/// Returns the speech line for an interface word after scan_speech.
///
/// English when none of that language's files play. The language's own name
/// when every voice plays from sounds-<word>\\. Otherwise the language's own
/// name and that the rest is English. Before a scan, only English has been
/// found. English speech is the base sounds folder.
///
/// @param interface_word the language the screens show
/// @return the line; never null
[[nodiscard]] const char* speech_line(const char* interface_word) noexcept;

/// Returns whether any voice plays from that language's speech folder.
///
/// Before scan_speech, none has been found. English is present: its speech
/// is the base folder. A language is present when sounds-<word>\\ holds at
/// least one file that sounds\\ also holds. The files it lacks play from sounds\\.
///
/// @param interface_word the language the screens show
/// @return true when the device plays at least one file from that folder
[[nodiscard]] bool speech_present(const char* interface_word) noexcept;

/// Notes which speech files the installation plays from each language folder.
///
/// English is the base sounds folder. Another language is tried as
/// sounds-<word>\\<name>.WAV, one file at a time, and a missing file plays
/// from sounds\\<name>.WAV. The speech line names that language when any of
/// its files play, and says the rest is English when some fall back.
///
/// @param store the installation's files
void scan_speech(const oa::AssetStore& store);

/// Returns the wording a screen shows for a string id.
///
/// A table with entries is used. Otherwise the table bind_files loaded for
/// this run is used. With neither, the id itself is returned.
///
/// @param table the screen's wording, or null
/// @param source the string id
/// @return the wording, or `source` when no table has it
[[nodiscard]] const char*
wording(const oa::kingdoms::data::languages::TranslationTable* table, const char* source) noexcept;

/// Loads the interface wording for this run from the installation.
///
/// The copy outlives the store. Null releases it. The word is active_word().
///
/// @param store the installation, or null to release the wording
void bind_files(const oa::AssetStore* store);

/// Remembers the interface word menus read. A word Kingdoms does not show
/// leaves english. It does not reload the wording; bind_files does that.
///
/// @param interface_word the word, or null for english
void bind_word(const char* interface_word) noexcept;

/// Returns the interface word bind_word remembered.
///
/// @return the word; never null
[[nodiscard]] const char* active_word() noexcept;

} // namespace oa::kingdoms::ui::language
