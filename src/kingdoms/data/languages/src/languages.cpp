// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/languages.hpp"

#include "oa/base/text.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace oa::kingdoms::data::languages {
namespace {

constexpr const char* translate_directory = "translate";

constexpr oa::data::defs_shared::TranslationRules kingdoms_translation_rules{
    .text_limit = translation_text_limit,
    .utf8_boundaries = false,
    .skip_empty_source = true,
};

PackText g_pack_text = nullptr;
FileWord g_file_word = nullptr;

bool include_text(TranslationTable* table, const char* text, uint32_t size) noexcept {
    if (text == nullptr || size == 0 || size > formats::tdf::max_input_bytes)
        return true;
    formats::tdf::OwnedDocument document;
    if (!document.parse({text, size}))
        return true;
    return oa::data::defs_shared::translation_table_include(
        table, document.get(), kingdoms_translation_rules
    );
}

bool ends_with_tdf(std::string_view name) noexcept {
    constexpr std::string_view suffix = ".tdf";
    return name.size() >= suffix.size() &&
           oa::base::text::iequals(name.substr(name.size() - suffix.size()), suffix);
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
    oa::data::defs_shared::translation_table_init(table);
}

void translation_table_free(TranslationTable* table) noexcept {
    oa::data::defs_shared::translation_table_free(table);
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
    if (oa::data::defs_shared::translation_table_has_language(table, language))
        return true;
    oa::data::defs_shared::translation_table_adopt_language(table, language);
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
    if (oa::data::defs_shared::translation_table_has_language(table, language))
        return true;
    oa::data::defs_shared::translation_table_adopt_language(table, language);
    return load_directory(table, store, translate_directory);
}

const char* translate(const TranslationTable* table, const char* source) noexcept {
    if (source == nullptr)
        return nullptr;
    if (g_pack_text != nullptr)
        if (const char* packed = g_pack_text(source))
            return packed;
    return installed_wording(table, source);
}

const char* installed_wording(const TranslationTable* table, const char* source) noexcept {
    if (source == nullptr)
        return nullptr;
    return oa::data::defs_shared::translation_table_translate(table, source);
}

const char* pack_wording(const char* text) noexcept {
    if (text != nullptr && g_pack_text != nullptr)
        if (const char* packed = g_pack_text(text))
            return packed;
    return text;
}

} // namespace oa::kingdoms::data::languages
