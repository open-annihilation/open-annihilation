// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The translation catalogue: which wording a string id shows, including a missing wording shown
// as the id itself.
#include "oa/kingdoms/data/languages.hpp"

#include "oa/test/check.hpp"

#include <cstring>
#include <string>

namespace {

using oa::kingdoms::data::languages::TranslationTable;
using oa::kingdoms::data::languages::TranslationText;
using oa::kingdoms::data::languages::interface_language;
using oa::kingdoms::data::languages::translate;
using oa::kingdoms::data::languages::translation_table_free;
using oa::kingdoms::data::languages::translation_table_init;
using oa::kingdoms::data::languages::translation_table_load;
using oa::kingdoms::data::languages::translation_text_limit;

TranslationText text_of(const std::string& text) {
    return TranslationText{text.c_str(), static_cast<uint32_t>(text.size())};
}

void wording_follows_the_language_and_a_missing_one_is_the_id() {
    const std::string files[] = {
        "[Hello]{english=Hi; french=Salut; german=;}[Goodbye]{french=Adieu;}",
        "[Hello]{english=; french=Bonjour;}[Goodbye]{english=Bye;}",
    };
    const TranslationText texts[] = {text_of(files[0]), text_of(files[1])};
    TranslationTable table;
    translation_table_init(&table);

    OA_CHECK(translation_table_load(&table, texts, 2, "english"));
    OA_CHECK(std::strcmp(table.language, "english") == 0);
    OA_CHECK(table.count == 2);
    OA_CHECK(std::strcmp(translate(&table, "Hello"), "Hi") == 0);
    OA_CHECK(std::strcmp(translate(&table, "Goodbye"), "Bye") == 0);
    const char* missing = "Not There";
    OA_CHECK(translate(&table, missing) == missing);
    OA_CHECK(translate(&table, nullptr) == nullptr);
    OA_CHECK(std::strcmp(translate(&table, "hello"), "hello") == 0);

    // The same language, in any case, is not read again.
    const std::string replaced = "[Hello]{english=Yo;}";
    const TranslationText again = text_of(replaced);
    OA_CHECK(translation_table_load(&table, &again, 1, "ENGLISH"));
    OA_CHECK(std::strcmp(translate(&table, "Hello"), "Hi") == 0);

    OA_CHECK(translation_table_load(&table, texts, 2, "French"));
    OA_CHECK(std::strcmp(translate(&table, "Hello"), "Bonjour") == 0);
    OA_CHECK(std::strcmp(translate(&table, "Goodbye"), "Adieu") == 0);

    const std::string shared = "[Bravo]{english=Same;}[Alpha]{english=Same;}";
    const TranslationText shared_text = text_of(shared);
    OA_CHECK(translation_table_load(&table, &shared_text, 1, "english"));

    OA_CHECK(translation_table_load(&table, texts, 2, nullptr));
    OA_CHECK(table.count == 0 && table.language[0] == '\0');
    OA_CHECK(std::strcmp(interface_language(nullptr), "english") == 0);
    OA_CHECK(std::strcmp(interface_language(""), "english") == 0);
    OA_CHECK(std::strcmp(interface_language("german"), "german") == 0);
    translation_table_free(&table);
}

void a_later_section_replaces_and_a_blank_does_not() {
    const std::string broken = "[Broken";
    const std::string file = "[Same]{english=One;}[Same]{english=Two;}[Kept]{english=Yes;}"
                             "[Kept]{english=;}";
    const std::string after = "[After]{english=Still;}";
    const TranslationText texts[] = {text_of(broken), text_of(file), text_of(after)};
    TranslationTable table;
    translation_table_init(&table);
    OA_CHECK(translation_table_load(&table, texts, 3, "english"));
    OA_CHECK(std::strcmp(translate(&table, "Same"), "Two") == 0);
    OA_CHECK(std::strcmp(translate(&table, "Kept"), "Yes") == 0);
    OA_CHECK(std::strcmp(translate(&table, "After"), "Still") == 0);
    translation_table_free(&table);
}

void a_long_wording_is_cut_at_the_buffer() {
    const std::string long_text(300, 'A');
    const std::string file = "[Long]{english=" + long_text + ";}";
    const TranslationText text = text_of(file);
    TranslationTable table;
    translation_table_init(&table);
    OA_CHECK(translation_table_load(&table, &text, 1, "english"));
    const char* wording = translate(&table, "Long");
    OA_CHECK(std::strlen(wording) == translation_text_limit);
    OA_CHECK(std::strncmp(wording, long_text.c_str(), translation_text_limit) == 0);
    translation_table_free(&table);
}

/// Only a pack words a text the game shows as its files hold it, and no pack changes what a
/// battle keeps.
void a_pack_words_what_the_table_does_not() {
    using oa::kingdoms::data::languages::installed_wording;
    using oa::kingdoms::data::languages::pack_wording;
    using oa::kingdoms::data::languages::set_catalogue_hooks;
    const std::string file = "[Fireball]{french=Boule;}[Hello]{french=Bonjour;}";
    const TranslationText text = text_of(file);
    TranslationTable table;
    translation_table_init(&table);
    OA_CHECK(translation_table_load(&table, &text, 1, "french"));

    const char* fireball = "Fireball";
    OA_CHECK(pack_wording(fireball) == fireball);
    OA_CHECK(pack_wording(nullptr) == nullptr);
    set_catalogue_hooks(
        [](const char* id) noexcept -> const char* {
            return std::strcmp(id, "Fireball") == 0 ? "\u706b\u306e\u7389" : nullptr;
        },
        nullptr
    );
    OA_CHECK(std::strcmp(pack_wording(fireball), "\u706b\u306e\u7389") == 0);
    OA_CHECK(std::strcmp(translate(&table, fireball), "\u706b\u306e\u7389") == 0);
    OA_CHECK(std::strcmp(installed_wording(&table, fireball), "Boule") == 0);
    // The table's own words are not a pack's.
    OA_CHECK(std::strcmp(pack_wording("Hello"), "Hello") == 0);
    OA_CHECK(std::strcmp(translate(&table, "Hello"), "Bonjour") == 0);
    OA_CHECK(installed_wording(&table, nullptr) == nullptr);
    set_catalogue_hooks(nullptr, nullptr);
    OA_CHECK(pack_wording(fireball) == fireball);
    translation_table_free(&table);
}

} // namespace

int main() {
    wording_follows_the_language_and_a_missing_one_is_the_id();
    a_later_section_replaces_and_a_blank_does_not();
    a_long_wording_is_cut_at_the_buffer();
    a_pack_words_what_the_table_does_not();
    return oa::test::check_exit_status();
}
