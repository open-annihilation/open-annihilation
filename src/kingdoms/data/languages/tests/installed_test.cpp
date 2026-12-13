// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every string id in the installed translate directory, in each language the
// files carry, and a missing wording shown as the id.
#include "oa/kingdoms/data/languages.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace {

using oa::kingdoms::data::languages::TranslationTable;
using oa::kingdoms::data::languages::load_translation_table;
using oa::kingdoms::data::languages::translate;
using oa::kingdoms::data::languages::translation_table_free;
using oa::kingdoms::data::languages::translation_table_init;
using oa::kingdoms::data::languages::translation_text_limit;

const char* languages[] = {"english", "french", "german", "italian", "spanish"};

bool tdf_name(std::string_view name) {
    if (name.size() < 4)
        return false;
    const char* tail = name.data() + name.size() - 4;
    return (tail[0] == '.') && (tail[1] == 't' || tail[1] == 'T') &&
           (tail[2] == 'd' || tail[2] == 'D') && (tail[3] == 'f' || tail[3] == 'F');
}

std::string cut(const char* text) {
    std::string kept;
    while (text[kept.size()] != '\0' && kept.size() < translation_text_limit)
        kept.push_back(text[kept.size()]);
    return kept;
}

struct Expected {
    std::map<std::string, std::string> wording;
    std::set<std::string> ids;
};

/// The wording each id keeps after the files are applied in list order.
Expected expect_language(
    const oa::AssetStore& store, const std::vector<oa::FoundEntry>& files, const char* language
) {
    Expected expected;
    for (const auto& file : files) {
        const auto data = store.read_if_present(std::string("translate\\") + file.name);
        if (!data)
            continue;
        oa::formats::tdf::Document document;
        oa::formats::tdf::document_init(&document);
        if (!oa::formats::tdf::parse_text(
                &document,
                reinterpret_cast<const char*>(data->bytes.data()),
                static_cast<uint32_t>(data->bytes.size()),
                true,
                nullptr
            )) {
            oa::formats::tdf::document_free(&document);
            continue;
        }
        const uint32_t sections = oa::formats::tdf::child_count(document.root);
        for (uint32_t index = 0; index < sections; ++index) {
            const oa::formats::tdf::Block* section =
                oa::formats::tdf::child_at(document.root, index);
            if (section == nullptr || section->name == nullptr)
                continue;
            const std::string id = cut(section->name);
            expected.ids.insert(id);
            const char* value = oa::formats::tdf::find_value(section, language);
            if (value == nullptr || value[0] == '\0')
                continue;
            expected.wording[id] = cut(value);
        }
        oa::formats::tdf::document_free(&document);
    }
    return expected;
}

void check_language(const TranslationTable& table, const Expected& expected) {
    OA_CHECK(table.count == expected.wording.size());
    for (const auto& id : expected.ids) {
        const char* shown = translate(&table, id.c_str());
        const auto wording = expected.wording.find(id);
        const char* want = wording == expected.wording.end() ? id.c_str() : wording->second.c_str();
        if (std::strcmp(shown, want) != 0) {
            std::fprintf(stderr, "wording of [%s] in %s\n", id.c_str(), table.language);
            OA_CHECK(std::strcmp(shown, want) == 0);
        }
    }
}

} // namespace

int main() {
    const auto folder =
        oa::test::require_kingdoms_game_directory("the Kingdoms translation tables");
    oa::AssetStore store(folder);
    (void)store.discover(oa::kingdoms_discovery_plan());

    const auto listed = store.find("translate\\*.*");
    std::vector<oa::FoundEntry> files;
    for (const auto& entry : listed) {
        OA_CHECK(!entry.directory);
        if (!entry.directory && tdf_name(entry.name))
            files.push_back(entry);
    }
    OA_CHECK(files.size() == 39);

    TranslationTable table;
    translation_table_init(&table);
    OA_CHECK(load_translation_table(&table, store, nullptr));
    OA_CHECK(std::strcmp(table.language, "english") == 0);
    OA_CHECK(std::strcmp(translate(&table, "EL_INSTALL_ERROR"), "Installation Error") == 0);
    OA_CHECK(load_translation_table(&table, store, ""));
    OA_CHECK(std::strcmp(translate(&table, "EL_INSTALL_ERROR"), "Installation Error") == 0);

    for (const char* language : languages) {
        OA_CHECK(load_translation_table(&table, store, language));
        check_language(table, expect_language(store, files, language));
        const char* absent = "NOT_A_STRING_IN_THE_TABLES";
        OA_CHECK(translate(&table, absent) == absent);
    }

    OA_CHECK(load_translation_table(&table, store, "french"));
    OA_CHECK(
        std::strcmp(translate(&table, "EL_INSTALL_ERROR"), "Erreur durant l'installation") == 0
    );
    const char* watch = "DO_YOU_WANT_TO_WATCH_GAME";
    OA_CHECK(
        std::strcmp(
            translate(&table, watch),
            "Vous \xeat"
            "es \xe9limin\xe9"
        ) == 0
    );
    OA_CHECK(load_translation_table(&table, store, "italian"));
    OA_CHECK(translate(&table, watch) == watch);
    const char* symbol = "SYMBOL_3B";
    OA_CHECK(load_translation_table(&table, store, "english"));
    OA_CHECK(translate(&table, symbol) == symbol);
    const char* symbol_c = "SYMBOL_3C";
    OA_CHECK(translate(&table, symbol_c) == symbol_c);

    translation_table_free(&table);
    return oa::test::check_exit_status();
}
