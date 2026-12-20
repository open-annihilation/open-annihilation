// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/defs_shared/translation_table.hpp"

#include "oa/base/text.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string_view>

namespace oa::data::defs_shared {
namespace {

char* duplicate_view(std::string_view text) noexcept {
    auto* copy = static_cast<char*>(std::malloc(text.size() + 1));
    if (copy == nullptr)
        return nullptr;
    if (!text.empty())
        std::memcpy(copy, text.data(), text.size());
    copy[text.size()] = '\0';
    return copy;
}

std::size_t kept_source_length(std::string_view text, const TranslationRules& rules) noexcept {
    if (text.size() <= rules.text_limit)
        return text.size();
    return rules.text_limit;
}

std::size_t kept_translation_length(std::string_view text, const TranslationRules& rules) noexcept {
    if (text.size() <= rules.text_limit)
        return text.size();
    if (rules.utf8_boundaries)
        return oa::base::text::whole_characters(text, rules.text_limit);
    return rules.text_limit;
}

uint32_t lower_bound_source(const TranslationTable* table, std::string_view source) noexcept {
    uint32_t first = 0;
    uint32_t length = table->count;
    while (length > 0) {
        const uint32_t half = length / 2;
        if (std::string_view(table->entries[first + half].source) < source) {
            first += half + 1;
            length -= half + 1;
        } else {
            length = half;
        }
    }
    return first;
}

} // namespace

void translation_table_init(TranslationTable* table) noexcept {
    table->language[0] = '\0';
    table->entries = nullptr;
    table->count = 0;
    table->capacity = 0;
}

void translation_table_clear(TranslationTable* table) noexcept {
    for (uint32_t index = 0; index < table->count; ++index) {
        std::free(table->entries[index].source);
        std::free(table->entries[index].translation);
    }
    std::free(table->entries);
    table->entries = nullptr;
    table->count = 0;
    table->capacity = 0;
}

void translation_table_free(TranslationTable* table) noexcept {
    translation_table_clear(table);
    table->language[0] = '\0';
}

bool translation_table_has_language(const TranslationTable* table, const char* language) noexcept {
    return oa::base::text::iequals(language, table->language);
}

void translation_table_adopt_language(TranslationTable* table, const char* language) noexcept {
    translation_table_clear(table);
    oa::base::text::copy_padded(table->language, language, sizeof table->language - 1);
    table->language[sizeof table->language - 1] = '\0';
}

bool translation_table_set(
    TranslationTable* table,
    const char* source,
    const char* translation,
    const TranslationRules& rules
) noexcept {
    if (source == nullptr || translation == nullptr)
        return true;
    const std::string_view full_source(source);
    const std::string_view trimmed_source =
        full_source.substr(0, kept_source_length(full_source, rules));
    const std::string_view full_translation(translation);
    const std::string_view trimmed_translation =
        full_translation.substr(0, kept_translation_length(full_translation, rules));

    if (trimmed_translation.empty())
        return true;
    if (trimmed_source.empty() && rules.skip_empty_source)
        return true;

    const uint32_t position = lower_bound_source(table, trimmed_source);
    char* copy = duplicate_view(trimmed_translation);
    if (copy == nullptr)
        return false;
    if (position != table->count &&
        std::string_view(table->entries[position].source) == trimmed_source) {
        std::free(table->entries[position].translation);
        table->entries[position].translation = copy;
        return true;
    }
    if (table->count >= max_translation_entries) {
        std::free(copy);
        return false;
    }
    char* key = duplicate_view(trimmed_source);
    if (key == nullptr) {
        std::free(copy);
        return false;
    }
    if (table->count == table->capacity) {
        const uint32_t grown = table->capacity == 0 ? 64u : table->capacity * 2u;
        auto* entries = static_cast<TranslationEntry*>(
            std::realloc(table->entries, sizeof(TranslationEntry) * grown)
        );
        if (entries == nullptr) {
            std::free(key);
            std::free(copy);
            return false;
        }
        table->entries = entries;
        table->capacity = grown;
    }
    TranslationEntry* slot = &table->entries[position];
    std::memmove(slot + 1, slot, sizeof(TranslationEntry) * (table->count - position));
    slot->source = key;
    slot->translation = copy;
    ++table->count;
    return true;
}

bool translation_table_include(
    TranslationTable* table, const formats::tdf::Document* document, const TranslationRules& rules
) noexcept {
    if (document == nullptr || document->root == nullptr)
        return true;
    const uint32_t sections = formats::tdf::child_count(document->root);
    for (uint32_t index = 0; index < sections; ++index) {
        const formats::tdf::Block* section = formats::tdf::child_at(document->root, index);
        if (section == nullptr || section->name == nullptr)
            continue;
        const char* value = formats::tdf::find_value(section, table->language);
        if (value == nullptr)
            continue;
        if (!translation_table_set(table, section->name, value, rules))
            return false;
    }
    return true;
}

const char*
translation_table_translate(const TranslationTable* table, const char* source) noexcept {
    if (source == nullptr)
        return nullptr;
    const std::string_view key(source);
    const uint32_t position = lower_bound_source(table, key);
    if (position != table->count && std::string_view(table->entries[position].source) == key)
        return table->entries[position].translation;
    return source;
}

const char*
translation_table_find_source(const TranslationTable* table, const char* translation) noexcept {
    if (translation == nullptr)
        return nullptr;
    const std::string_view target(translation);
    for (uint32_t index = 0; index < table->count; ++index) {
        if (oa::base::text::iequals(table->entries[index].translation, target))
            return table->entries[index].source;
    }
    return nullptr;
}

} // namespace oa::data::defs_shared
