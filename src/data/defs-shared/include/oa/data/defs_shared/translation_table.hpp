// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sorted interface translation table shared by both games. Each top-level TDF
// section name maps to its value under the active language key, with per-game
// length-cap and empty-entry rules.
#pragma once

#include "oa/formats/tdf.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::data::defs_shared {

/// Bytes of a stored language name buffer, including its terminating zero.
inline constexpr std::size_t translation_text_capacity = 0x100;

/// Maximum number of entries a single TranslationTable holds.
inline constexpr uint32_t max_translation_entries = 65536;

/// One source string id and its translated wording. The table owns both texts.
struct TranslationEntry {
    char* source{};
    char* translation{};
};

/// Case-sensitive sorted catalogue of string ids for one language.
struct TranslationTable {
    char language[translation_text_capacity]{};
    TranslationEntry* entries{};
    uint32_t count{};
    uint32_t capacity{};
};

/// Per-game trimming and empty-entry rules for TranslationTable updates.
struct TranslationRules {
    /// Most bytes kept of a source id or wording, before the terminating zero.
    std::size_t text_limit = translation_text_capacity - 1;
    /// Cut over-long wordings between whole UTF-8 characters instead of at a raw byte.
    bool utf8_boundaries = false;
    /// Ignore entries whose source id is empty after trimming.
    bool skip_empty_source = false;
};

/// Empties a table and clears its language without freeing anything.
///
/// @param[out] table table to reset; its previous storage is not released
void translation_table_init(TranslationTable* table) noexcept;

/// Frees every entry while leaving `table->language` untouched.
///
/// @param[in,out] table table whose entries are released
void translation_table_clear(TranslationTable* table) noexcept;

/// Frees every entry and clears the language.
///
/// @param[in,out] table table to release; left empty and reusable
void translation_table_free(TranslationTable* table) noexcept;

/// Returns whether `table` already holds `language`, ignoring ASCII case.
///
/// @param table table to inspect
/// @param language language key to compare
/// @return true when `table->language` matches `language` ignoring ASCII case
[[nodiscard]] bool
translation_table_has_language(const TranslationTable* table, const char* language) noexcept;

/// Clears every entry and stores `language` in `table->language`.
///
/// @param[in,out] table table to reset for the new language
/// @param language language key; copied up to `translation_text_capacity - 1` bytes
void translation_table_adopt_language(TranslationTable* table, const char* language) noexcept;

/// Stores a translation for `source`, replacing an existing one.
///
/// A new entry is inserted in case-sensitive source order; the table grows
/// from 64 entries by doubling, up to `max_translation_entries`. An empty
/// wording is ignored, so an earlier wording for the same text is kept.
///
/// @param[in,out] table table to update
/// @param source source text; copied for a new entry
/// @param translation translated text; copied
/// @param rules length-cap and empty-entry rules
/// @return false when the table is full or an allocation fails
[[nodiscard]] bool translation_table_set(
    TranslationTable* table,
    const char* source,
    const char* translation,
    const TranslationRules& rules
) noexcept;

/// Adds every top-level section of `document` whose value under `table->language`
/// passes `rules`.
///
/// @param[in,out] table table to fill; `table->language` selects the key
/// @param document parsed translation document
/// @param rules length-cap and empty-entry rules
/// @return false when an entry cannot be stored
[[nodiscard]] bool translation_table_include(
    TranslationTable* table, const formats::tdf::Document* document, const TranslationRules& rules
) noexcept;

/// Translates `source` by exact (case-sensitive) match.
///
/// @param table loaded table
/// @param source text to look up; may be null
/// @return the wording, `source` itself when absent, or null for a null source
[[nodiscard]] const char*
translation_table_translate(const TranslationTable* table, const char* source) noexcept;

/// Finds the source text of a wording, ignoring ASCII case.
///
/// @param table loaded table
/// @param translation wording to find; may be null
/// @return the first matching entry's source in table order, or null
[[nodiscard]] const char*
translation_table_find_source(const TranslationTable* table, const char* translation) noexcept;

} // namespace oa::data::defs_shared
