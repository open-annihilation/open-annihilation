// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/languages.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

namespace oa::kingdoms::data::languages {
namespace {

constexpr uint32_t max_entries = 65536;
constexpr const char* translate_directory = "translate";

PackText g_pack_text = nullptr;
FileWord g_file_word = nullptr;

char* duplicate_limited(const char* text, std::size_t limit) noexcept {
    std::size_t length = 0;
    while (length < limit && text[length] != '\0')
        ++length;
    auto* copy = static_cast<char*>(std::malloc(length + 1));
    if (copy == nullptr)
        return nullptr;
    std::memcpy(copy, text, length);
    copy[length] = '\0';
    return copy;
}

void copy_language(char* out, const char* language) noexcept {
    std::size_t length = 0;
    while (length + 1 < translation_text_bytes && language[length] != '\0') {
        out[length] = language[length];
        ++length;
    }
    out[length] = '\0';
}

uint32_t lower_bound_source(const TranslationTable* table, const char* source) noexcept {
    uint32_t first = 0;
    uint32_t length = table->count;
    while (length > 0) {
        const uint32_t half = length / 2;
        if (std::strcmp(table->entries[first + half].source, source) < 0) {
            first += half + 1;
            length -= half + 1;
        } else {
            length = half;
        }
    }
    return first;
}

void clear_entries(TranslationTable* table) noexcept {
    for (uint32_t index = 0; index < table->count; ++index) {
        std::free(table->entries[index].source);
        std::free(table->entries[index].translation);
    }
    std::free(table->entries);
    table->entries = nullptr;
    table->count = 0;
    table->capacity = 0;
}

/// Stores a wording, replacing one the same string id already has.
bool set_wording(TranslationTable* table, const char* source, const char* wording) noexcept {
    const uint32_t position = lower_bound_source(table, source);
    char* copy = duplicate_limited(wording, translation_text_limit);
    if (copy == nullptr)
        return false;
    if (copy[0] == '\0') {
        std::free(copy);
        return true;
    }
    if (position != table->count && std::strcmp(table->entries[position].source, source) == 0) {
        std::free(table->entries[position].translation);
        table->entries[position].translation = copy;
        return true;
    }
    char* key = duplicate_limited(source, translation_text_limit);
    if (key == nullptr || table->count >= max_entries) {
        std::free(key);
        std::free(copy);
        return false;
    }
    if (key[0] == '\0') {
        std::free(key);
        std::free(copy);
        return true;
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

bool include_document(TranslationTable* table, formats::tdf::Document* document) noexcept {
    const uint32_t sections = formats::tdf::child_count(document->root);
    for (uint32_t index = 0; index < sections; ++index) {
        const formats::tdf::Block* section = formats::tdf::child_at(document->root, index);
        if (section == nullptr || section->name == nullptr)
            continue;
        const char* value = formats::tdf::find_value(section, table->language);
        if (value == nullptr || value[0] == '\0')
            continue;
        if (!set_wording(table, section->name, value))
            return false;
    }
    return true;
}

bool include_text(TranslationTable* table, const char* text, uint32_t size) noexcept {
    if (text == nullptr || size == 0 || size > formats::tdf::max_input_bytes)
        return true;
    formats::tdf::Document document;
    formats::tdf::document_init(&document);
    if (!formats::tdf::parse_text(&document, text, size, false, nullptr)) {
        formats::tdf::document_free(&document);
        return true;
    }
    const bool stored = include_document(table, &document);
    formats::tdf::document_free(&document);
    return stored;
}

/// True when the table already holds this language and must not be rebuilt.
bool already_loaded(const TranslationTable* table, const char* language) noexcept {
    return formats::tdf::compare_nocase(language, table->language) == 0;
}

void adopt_language(TranslationTable* table, const char* language) noexcept {
    clear_entries(table);
    copy_language(table->language, language);
}

bool ends_with_tdf(std::string_view name) noexcept {
    constexpr char suffix[] = ".tdf";
    if (name.size() < sizeof suffix - 1)
        return false;
    const char* tail = name.data() + name.size() - (sizeof suffix - 1);
    for (std::size_t index = 0; index < sizeof suffix - 1; ++index) {
        unsigned char got = static_cast<unsigned char>(tail[index]);
        unsigned char want = static_cast<unsigned char>(suffix[index]);
        if (got >= 'A' && got <= 'Z')
            got = static_cast<unsigned char>(got - 'A' + 'a');
        if (got != want)
            return false;
    }
    return true;
}

bool load_directory(
    TranslationTable* table, const AssetStore& store, const std::string& directory
) {
    const auto entries = store.find(directory + "\\*.*");
    for (const auto& entry : entries) {
        if (entry.name == "." || entry.name == "..")
            continue;
        const std::string path = directory + "\\" + entry.name;
        if (entry.directory) {
            if (!load_directory(table, store, path))
                return false;
            continue;
        }
        if (!ends_with_tdf(entry.name))
            continue;
        const auto data = store.read_if_present(path);
        if (!data || data->bytes.size() > formats::tdf::max_input_bytes)
            continue;
        if (!include_text(
                table,
                reinterpret_cast<const char*>(data->bytes.data()),
                static_cast<uint32_t>(data->bytes.size())
            ))
            return false;
    }
    return true;
}

} // namespace

void translation_table_init(TranslationTable* table) noexcept {
    table->language[0] = '\0';
    table->entries = nullptr;
    table->count = 0;
    table->capacity = 0;
}

void translation_table_free(TranslationTable* table) noexcept {
    clear_entries(table);
    table->language[0] = '\0';
}

const char* interface_language(const char* setting) noexcept {
    if (setting == nullptr || setting[0] == '\0')
        return default_language;
    return setting;
}

bool translation_table_load(
    TranslationTable* table, const TranslationText* files, uint32_t file_count, const char* language
) noexcept {
    if (language == nullptr) {
        translation_table_free(table);
        return true;
    }
    if (already_loaded(table, language))
        return true;
    adopt_language(table, language);
    for (uint32_t index = 0; index < file_count; ++index) {
        if (!include_text(table, files[index].text, files[index].size))
            return false;
    }
    return true;
}

void set_catalogue_hooks(PackText pack_text, FileWord file_word) noexcept {
    g_pack_text = pack_text;
    g_file_word = file_word;
}

bool load_translation_table(TranslationTable* table, const AssetStore& store, const char* setting) {
    const char* language = interface_language(setting);
    if (g_file_word != nullptr)
        if (const char* mapped = g_file_word(language))
            language = mapped;
    if (already_loaded(table, language))
        return true;
    adopt_language(table, language);
    return load_directory(table, store, translate_directory);
}

const char* translate(const TranslationTable* table, const char* source) noexcept {
    if (source == nullptr)
        return nullptr;
    if (g_pack_text != nullptr)
        if (const char* packed = g_pack_text(source))
            return packed;
    const uint32_t position = lower_bound_source(table, source);
    if (position != table->count && std::strcmp(table->entries[position].source, source) == 0)
        return table->entries[position].translation;
    return source;
}

const char* translation_source(const TranslationTable* table, const char* translation) noexcept {
    if (translation == nullptr)
        return nullptr;
    for (uint32_t index = 0; index < table->count; ++index) {
        if (formats::tdf::compare_nocase(table->entries[index].translation, translation) == 0)
            return table->entries[index].source;
    }
    return nullptr;
}

} // namespace oa::kingdoms::data::languages
