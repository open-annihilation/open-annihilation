// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One resolution rule for a Kingdoms run, and the same choice on both games.
#include "oa/kingdoms/ui/language.hpp"

#include "oa/data/languages.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstring>
#include <optional>
#include <string>

namespace {
namespace language = oa::kingdoms::ui::language;
namespace shared = oa::data::languages;

void check_choice() {
    OA_CHECK(language::command_word("german") != nullptr);
    OA_CHECK(std::strcmp(language::command_word("GERMAN"), "german") == 0);
    OA_CHECK(language::command_word("de") == nullptr);
    OA_CHECK(language::command_word("--mute") == nullptr);

    OA_CHECK(std::strcmp(language::resolve_run("spanish", "de", "french"), "spanish") == 0);
    OA_CHECK(std::strcmp(language::resolve_run(nullptr, "de", "french"), "german") == 0);
    OA_CHECK(std::strcmp(language::resolve_run(nullptr, "de", "english"), "german") == 0);
    OA_CHECK(std::strcmp(language::resolve_run(nullptr, "zh-Hans", "french"), "french") == 0);
    OA_CHECK(std::strcmp(language::resolve_run(nullptr, nullptr, nullptr), "english") == 0);
    OA_CHECK(std::strcmp(language::resolve_run("", "", "italian"), "italian") == 0);

    OA_CHECK(language::destination_keeps("de", true));
    OA_CHECK(language::destination_keeps("german", true));
    OA_CHECK(language::destination_keeps("system", true));
    OA_CHECK(!language::destination_keeps("zh-Hans", true));
    OA_CHECK(language::destination_keeps("zh-Hans", false));
    OA_CHECK(language::destination_keeps("de", false));

    // A choice both games have is shown by both.
    OA_CHECK(std::string(shared::chosen_language("de", shared::english()).tag) == "de");
    // Simplified Chinese has no words of its own until its pack is installed. A
    // build with the modern fonts then shows it.
    const shared::Language* waiting = shared::find_by_tag("zh-Hans");
    OA_CHECK(waiting != nullptr && std::string(waiting->tag) == "zh-Hans");
    OA_CHECK(!shared::playable(*waiting));
    OA_CHECK(std::string(shared::chosen_language("zh-Hans", shared::english()).tag) == "en");
    shared::LanguageEntry chinese;
    chinese.tag = "zh-Hans";
    chinese.endonym = "\347\256\200\344\275\223\344\270\255\346\226\207";
    chinese.english_name = "Chinese (Simplified)";
    chinese.word = "Chinese";
    chinese.needs = shared::TextNeeds::modern_fonts;
    shared::set_pack_languages(std::array<shared::LanguageEntry, 1>{chinese}, {});
    OA_CHECK(std::string(shared::chosen_language("zh-Hans", shared::english()).tag) == "zh-Hans");
    OA_CHECK(language::destination_keeps("zh-Hans", true));
    OA_CHECK(std::strcmp(language::resolve_run(nullptr, "zh-Hans", "french"), "chinese") == 0);
    // A language that also needs shaping is shown only where the build can shape.
    shared::LanguageEntry shaped;
    shaped.tag = "qps-shaped";
    shaped.endonym = shaped.english_name = shaped.word = "Shaped";
    shaped.needs = shared::TextNeeds::text_shaping;
    shared::set_pack_languages(std::array<shared::LanguageEntry, 1>{shaped}, {});
    const bool shapes = shared::meets(shared::TextNeeds::text_shaping);
    OA_CHECK(language::destination_keeps("qps-shaped", true) == shapes);
    OA_CHECK((language::command_word("Shaped") != nullptr) == shapes);
    shared::set_pack_languages({}, {});
}

void check_speech() {
    // Before a scan, no language folder has been found. English is the base folder.
    OA_CHECK(std::strcmp(language::speech_line("french"), "English") == 0);
    OA_CHECK(std::strcmp(language::speech_line("english"), "English") == 0);
    OA_CHECK(!language::speech_present("french"));
    OA_CHECK(language::speech_present("english"));
}

void check_code_page() {
    using Byte = std::optional<unsigned char>;
    OA_CHECK(language::code_page_byte(U'A') == Byte(0x41));
    OA_CHECK(language::code_page_byte(U'\u20AC') == Byte(0x80));
    OA_CHECK(language::code_page_byte(U'\u0178') == Byte(0x9F));
    OA_CHECK(language::code_page_byte(U'\u00A0') == Byte(0xA0));
    OA_CHECK(language::code_page_byte(U'\u00FF') == Byte(0xFF));
    OA_CHECK(language::code_page_byte(U'\u0100') == std::nullopt);
    OA_CHECK(language::code_page_byte(U'\u0416') == std::nullopt);
}

} // namespace

int main() {
    check_choice();
    check_code_page();
    check_speech();
    OA_CHECK(language::wording(nullptr, "Play the Machine") != nullptr);
    OA_CHECK(std::strcmp(language::wording(nullptr, "Play the Machine"), "Play the Machine") == 0);
    language::bind_word("french");
    OA_CHECK(std::strcmp(language::active_word(), "french") == 0);
    language::bind_word("english");
    return oa::test::check_exit_status();
}
