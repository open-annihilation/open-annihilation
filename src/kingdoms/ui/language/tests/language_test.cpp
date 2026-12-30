// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One resolution rule for a Kingdoms run, and the same choice on both games.
#include "oa/kingdoms/ui/language.hpp"

#include "oa/data/languages.hpp"
#include "oa/data/languages/language_pack.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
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
    using Byte = std::optional<uint8_t>;
    OA_CHECK(language::code_page_byte(U'A') == Byte(uint8_t{0x41}));
    OA_CHECK(language::code_page_byte(U'\u20AC') == Byte(uint8_t{0x80}));
    OA_CHECK(language::code_page_byte(U'\u0178') == Byte(uint8_t{0x9F}));
    OA_CHECK(language::code_page_byte(U'\u00A0') == Byte(uint8_t{0xA0}));
    OA_CHECK(language::code_page_byte(U'\u00FF') == Byte(uint8_t{0xFF}));
    OA_CHECK(language::code_page_byte(U'\u0100') == std::nullopt);
    OA_CHECK(language::code_page_byte(U'\u0416') == std::nullopt);
}

void write(const std::filesystem::path& path, const char* text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

std::string text_of(std::string_view path) {
    const char* const text = language::file_text(path);
    return text != nullptr ? text : "";
}

/// A pack's files stand for the game's, whatever the case of either's names, and a map's
/// description is found where the pack has it.
void check_replaced_files() {
    namespace fs = std::filesystem;
    const fs::path home = oa::test::make_scratch_directory("oa-kingdoms-pack-files");
    const fs::path files = home / "files";
    write(files / "maps" / "castle.txt", "castle words");
    write(files / "maps" / "both.txt", "from maps");
    write(files / "kmap" / "both.txt", "from kmap");
    write(files / "kmap" / "Glen.txt", "glen words");
    write(files / "Atlas" / "Pages" / "Aramon.html", "aramon page");
    write(files / "Atlas" / "index.html", "first page");
    write(files / "Boneyards" / "Help" / "Help1.htm", "help page");

    shared::PackManifest manifest;
    manifest.tag = "ja";
    manifest.word = "Japanese";
    manifest.needs = shared::TextNeeds::modern_fonts;
    const shared::LanguagePack pack(manifest);
    const shared::LanguagePack* packs[] = {&pack};
    const std::string folders[] = {home.string()};
    shared::LanguageEntry japanese;
    japanese.tag = "ja";
    japanese.endonym = japanese.english_name = japanese.word = "Japanese";
    japanese.needs = shared::TextNeeds::modern_fonts;
    shared::set_pack_languages(std::array<shared::LanguageEntry, 1>{japanese}, {});
    language::bind_packs(packs, folders);
    language::bind_word("Japanese");

    OA_CHECK(text_of("boneyards/help/help1.HTM") == "help page");
    OA_CHECK(text_of("boneyards/help/help2.htm").empty());
    OA_CHECK(text_of("../files/maps/castle.txt").empty());

    OA_CHECK(language::map_text_file("castle") == "maps/castle.txt");
    OA_CHECK(language::map_text_file("glen") == "kmap/glen.txt");
    OA_CHECK(text_of(language::map_text_file("glen")) == "glen words");
    OA_CHECK(language::map_text_file("both") == "maps/both.txt");
    OA_CHECK(language::map_text_file("missing") == "maps/missing.txt");

    const auto atlas = language::replaced_files("atlas");
    OA_CHECK(atlas.size() == 2);
    if (atlas.size() == 2) {
        OA_CHECK(atlas[0].name == "Pages/Aramon.html");
        OA_CHECK(atlas[1].name == "index.html");
        OA_CHECK(fs::equivalent(atlas[1].file, files / "Atlas" / "index.html"));
    }
    OA_CHECK(language::replaced_files("docs").empty());

    // Another language does not use the pack's files.
    language::bind_word("english");
    OA_CHECK(text_of("maps/castle.txt").empty());
    OA_CHECK(language::replaced_files("atlas").empty());
    OA_CHECK(language::map_text_file("glen") == "maps/glen.txt");
    language::bind_packs({});
    shared::set_pack_languages({}, {});
    fs::remove_all(home);
}

} // namespace

int main() {
    check_choice();
    check_code_page();
    check_speech();
    check_replaced_files();
    OA_CHECK(language::wording(nullptr, "Play the Machine") != nullptr);
    OA_CHECK(std::strcmp(language::wording(nullptr, "Play the Machine"), "Play the Machine") == 0);
    language::bind_word("french");
    OA_CHECK(std::strcmp(language::active_word(), "french") == 0);
    language::bind_word("english");
    return oa::test::check_exit_status();
}
