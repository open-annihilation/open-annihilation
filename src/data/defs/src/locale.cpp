// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/defs/locale.hpp"
#include "oa/base/text.hpp"

#include <cstddef>

namespace oa::data::defs {
namespace {

constexpr defs_shared::TranslationRules ta_translation_rules{
    .text_limit = locale_text_capacity - 1,
    .utf8_boundaries = true,
    .skip_empty_source = false,
};

} // namespace

void locale_table_init(LocaleTable* table) noexcept {
    defs_shared::translation_table_init(table);
}

void locale_table_free(LocaleTable* table) noexcept {
    defs_shared::translation_table_free(table);
}

bool locale_table_load(
    LocaleTable* table, formats::tdf::Document* document, const char* language
) noexcept {
    if (defs_shared::translation_table_has_language(table, language))
        return true;
    defs_shared::translation_table_adopt_language(table, language);
    formats::tdf::reset_cursor(document);
    return defs_shared::translation_table_include(table, document, ta_translation_rules);
}

bool load_locale_table(
    const Files* files, LocaleTable* table, const char* path, const char* language
) noexcept {
    if (defs_shared::translation_table_has_language(table, language))
        return true;
    formats::tdf::Document document;
    formats::tdf::document_init(&document);
    const bool loaded = load_tdf_file(files, path, &document, nullptr);
    // A missing file still switches language, leaving the table empty.
    const bool ok = locale_table_load(table, &document, language);
    formats::tdf::document_free(&document);
    return loaded && ok;
}

const char* locale_translate(const LocaleTable* table, const char* source) noexcept {
    return defs_shared::translation_table_translate(table, source);
}

const char* locale_find_source(const LocaleTable* table, const char* translation) noexcept {
    return defs_shared::translation_table_find_source(table, translation);
}

bool get_localized_string(
    const formats::tdf::Block* block,
    const char* language,
    const char* key,
    char* out,
    std::size_t size,
    const char* fallback
) noexcept {
    char localized[locale_text_capacity];
    oa::base::text::copy_padded(localized, language, sizeof localized - 1);
    localized[sizeof localized - 1] = '\0';
    oa::base::text::append_terminated(localized, key);
    const char* first_fallback = fallback != nullptr ? fallback : "";
    if (formats::tdf::get_string(block, localized, out, size, first_fallback))
        return true;
    return formats::tdf::get_string(block, key, out, size, first_fallback);
}

} // namespace oa::data::defs
