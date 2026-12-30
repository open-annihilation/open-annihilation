// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms interface languages. One catalogue holds every string id from the
// translate directory, and a lookup shows the wording of the language in use.
#pragma once

#include "oa/data/defs_shared/translation_table.hpp"

#include <cstddef>
#include <cstdint>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::data::languages {

/// Most bytes kept of a section name or a translation, before the terminating zero.
inline constexpr std::size_t translation_text_limit = 0xfe;

/// The language used when the interface setting names none.
inline constexpr const char* default_language = "english";

/// One string id and the wording shown for it. The table owns both texts.
using TranslationEntry = oa::data::defs_shared::TranslationEntry;

/// String ids in case-sensitive order, for one language.
struct TranslationTable : oa::data::defs_shared::TranslationTable {};

/// The text of one translation file, in the order the directory lists the files.
struct TranslationText {
    const char* text{};
    uint32_t size{};
};

/// Empties a table without freeing anything.
///
/// @param[out] table table to reset; its previous storage is not released
void translation_table_init(TranslationTable* table) noexcept;

/// Frees every entry and clears the language.
///
/// @param[in,out] table table to release; left empty and reusable
void translation_table_free(TranslationTable* table) noexcept;

/// Returns the language an interface setting names.
///
/// A null or empty setting names english, which is the language the game
/// uses when the setting has not been stored.
///
/// @param setting the stored language, or null
/// @return `setting` when it names a language, otherwise default_language
[[nodiscard]] const char* interface_language(const char* setting) noexcept;

/// Rebuilds the table from translation files for one language.
///
/// A null language clears the table. Asking again for the language already
/// loaded, ignoring ASCII case, leaves the table as it is and does not read
/// the files. Files are applied in the order given: each top-level section
/// whose value under the language key is non-empty becomes the wording of
/// that section name, and a later non-empty value replaces the earlier one.
/// A file that does not parse adds nothing. A section name and a wording are
/// each kept up to translation_text_limit bytes.
///
/// @param[in,out] table table to fill
/// @param files translation files in directory order; ignored when null and
///     the count is 0
/// @param file_count number of files
/// @param language language key, or null to clear the table
/// @return false when an entry cannot be stored
/// @quirk A blank wording does not remove a wording an earlier file gave
///     that string, so the earlier text stays on screen. A string with no
///     wording is shown as its own id.
[[nodiscard]] bool translation_table_load(
    TranslationTable* table, const TranslationText* files, uint32_t file_count, const char* language
) noexcept;

/// Loads the translate directory for the interface language.
///
/// The directory is listed in case-insensitive name order. A subdirectory is
/// read at the place its name falls, and a file whose name ends in ".tdf",
/// ignoring ASCII case, is a translation file. A null or empty setting loads
/// english. A file-word hook can name a different installation word, so a
/// language the installation does not ship still shows that word's text.
/// Asking again for the language already loaded leaves the table.
///
/// @param[in,out] table table to fill
/// @param store archives and loose files the directory is read from
/// @param setting the stored language, or null
/// @return false when an entry cannot be stored
[[nodiscard]] bool
load_translation_table(TranslationTable* table, const oa::AssetStore& store, const char* setting);

/// A pack's wording for one string id.
///
/// @param id the string id
/// @return the pack's wording, or null when the table is used
using PackText = const char* (*)(const char* id) noexcept;

/// The installation word whose files fill a table.
///
/// @param word the word that was asked
/// @return the installation's word, or null to use `word`
using FileWord = const char* (*)(const char* word) noexcept;

/// Remembers how a pack joins the catalogue.
///
/// `pack_text` is asked before the table. `file_word` chooses which
/// installation files `load_translation_table` reads. A null hook leaves
/// the table on its own.
///
/// @param pack_text pack wording, or null
/// @param file_word installation word, or null
void set_catalogue_hooks(PackText pack_text, FileWord file_word) noexcept;

/// Returns the wording a language pack gives a text the game shows as it is.
///
/// The names of weapons and sides and those of packaged maps are drawn as the
/// game's files hold them, also where the installed table names one. Only a
/// pack replaces them, so each installed language shows what it always did.
///
/// @param text the text, which is also its string id; may be null
/// @return the pack's wording, or `text` itself when no pack has one
[[nodiscard]] const char* pack_wording(const char* text) noexcept;

/// Returns the installed wording of a string id, whatever a language pack says.
///
/// For text a battle keeps, which no pack may change.
///
/// @param table loaded table
/// @param source string id; may be null
/// @return the wording, `source` itself when the table has none, or null for a null id
[[nodiscard]] const char*
installed_wording(const TranslationTable* table, const char* source) noexcept;

/// Returns the wording shown for a string id.
///
/// A pack hook is asked first. Otherwise the match is case-sensitive. The
/// returned text stays valid until the table is loaded again or freed, or
/// until the pack hook's storage changes.
///
/// @param table loaded table
/// @param source string id; may be null
/// @return the wording, `source` itself when the table has none, or null for a null id
[[nodiscard]] const char* translate(const TranslationTable* table, const char* source) noexcept;

} // namespace oa::kingdoms::data::languages
