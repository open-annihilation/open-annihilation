// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The language a Kingdoms game shows, and the speech folder that goes with it.
// One shared setting serves both games. Kingdoms shows its installed languages
// and those of the installed packs that this build can draw.
#pragma once

#include "oa/kingdoms/data/languages.hpp"

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::data::languages {
class LanguagePack;
}

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::ui::language {

/// Gives the byte the game's own fonts draw a character with.
///
/// Those fonts hold the 8-bit code page Windows-1252.
///
/// @param character the character
/// @return its byte, or none when the fonts lack the character
[[nodiscard]] std::optional<unsigned char> code_page_byte(char32_t character) noexcept;

/// Returns the interface word a bare command-line word names.
///
/// The match ignores ASCII case. A built-in game-font language is one of
/// these, and so is that of an installed pack this build can draw.
/// A tag, a switch, or any other word is not.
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
/// With none of those, the word is english. A tag Kingdoms does not show, such
/// as zh-Hans without its pack, uses that stored word rather than english.
///
/// @param command a bare command word, or null
/// @param shared the shared setting, or null when it has not been stored
/// @param stored InterfaceOptions\\Language, or null when it has not been stored
/// @return the interface word; never null
[[nodiscard]] const char*
resolve_run(const char* command, const char* shared, const char* stored) noexcept;

/// Returns the speech line for an interface word after scan_speech.
///
/// A pack bound for that word replaces this line with the speech line it
/// names. Otherwise: English when none of that language's files play. The
/// language's own name when every voice plays from sounds-<word>\\.
/// Otherwise the language's own name and that the rest is English. Before a
/// scan, only English has been found. English speech is the base sounds
/// folder. The returned text stays valid until the next bind_packs.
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
/// A pack bound for the word bind_word remembered replaces the wording of
/// an id it names. Otherwise a table with entries is used, then the table
/// bind_files loaded for this run. With neither, the id itself is returned.
/// A pack's wording stays valid until the next bind_packs.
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

/// Installs the language packs this run offers.
///
/// A pack's text replaces the shipped wording of the string ids it names,
/// for its own word. Text the game's own fonts draw is kept in their code
/// page, and a pack for them with a letter outside it is left out. Text of a
/// pack that needs the modern fonts stays UTF-8. A pack's speech
/// line replaces the Speech row for that word. An earlier pack wins when
/// two name the same id. An empty list clears them, so the installation's
/// own wording and speech line show. `folders` are the pack folders, in
/// the same order, so a briefing can be read from files/.
///
/// @param packs the packs, in the order a mod's come before the player's
/// @param folders each pack's folder; empty when there is none
void bind_packs(
    std::span<const oa::data::languages::LanguagePack*> packs,
    std::span<const std::string> folders = {}
);

/// Why Kingdoms will not show a pack.
///
/// Empty for a pack that needs the modern fonts and for one whose letters are
/// in the code page. Otherwise the reason: a letter has no code-page form, or
/// the text is not UTF-8.
///
/// @param pack the pack
/// @return the reason, or empty when the pack can be shown
[[nodiscard]] std::string pack_refusal(const oa::data::languages::LanguagePack& pack);

/// Returns a file the active pack replaces, in the form the pack's texts have.
///
/// The path is the one the installation uses, such as missions/hello.txt,
/// and the bytes come from that pack's files/ folder. In a pack for the game's
/// own fonts, a letter with no code-page form leaves the installation's own
/// file. The name is found whatever the case of its letters. The text stays
/// valid until the next bind_packs.
///
/// @param path the file's path in the game data
/// @return the bytes, or null when this run's pack has none
[[nodiscard]] const char* file_text(std::string_view path);

/// Returns the path that a map's description is read from by the map's name.
///
/// A map of the archives has it under maps/. A map from a package has it under
/// kmap/ in the package, and so in a pack's files/, whether or not the caller
/// knows the package.
///
/// @param name the map's name
/// @return kmap/<name>.txt when only that is in the active pack, else maps/<name>.txt
[[nodiscard]] std::string map_text_file(std::string_view name);

/// A file that a pack replaces.
struct ReplacedFile {
    std::string name{};           ///< its path below the folder asked for, with `/` between parts
    std::filesystem::path file{}; ///< where the pack keeps it
};

/// Lists the files the active packs have for one folder of the game.
///
/// For a folder that is copied whole, such as the Atlas. A link that leaves its
/// pack is left out, and an earlier pack's file wins over a later one's.
///
/// @param folder the folder's path in the game's folder, such as atlas
/// @return its files in the order of their names; empty when no pack has any
[[nodiscard]] std::vector<ReplacedFile> replaced_files(std::string_view folder);

/// Returns whether the game's texts are drawn in the modern fonts.
///
/// They are while the language shown has a pack that needs those fonts and
/// holds texts of Kingdoms. Without such a pack the game's own fonts draw them.
///
/// @return true for such a language
[[nodiscard]] bool modern_fonts_shown() noexcept;

/// Returns whether a pack is bound for the word this run shows.
///
/// @return true when bind_packs kept a pack for active_word()
[[nodiscard]] bool pack_active() noexcept;

} // namespace oa::kingdoms::ui::language
