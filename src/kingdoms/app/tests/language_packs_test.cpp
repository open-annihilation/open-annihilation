// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms language pack replaces one string and the speech line. A pack
// can add a language the installation did not ship. Its text is drawn in the
// game's code page, or the start says why the pack was left out. A pack that
// names only Total Annihilation is not offered. The start reads a mod's pack
// before the player's, a shared choice when the command line names none, and
// the installation's wording when a store is open.

#include "campaign.hpp"
#include "runtime.hpp"

#include "oa/data/languages.hpp"
#include "oa/data/languages/language_pack.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/ui/screens_campaign.hpp"
#include "oa/kingdoms/ui/text/captions.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/settings/settings.hpp"

#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <span>
#include <sstream>
#include <string>
#include <vector>
#include <string_view>
#include <system_error>

namespace {

namespace fs = std::filesystem;
namespace app = oa::kingdoms::app;
namespace shown = oa::kingdoms::ui::language;
namespace prefs = oa::platform::preferences;

constexpr std::string_view replacement = "Question du paquet";
constexpr std::string_view speech = "Voix du paquet";
constexpr std::string_view asked = "SURRENDER_BATTLE_TO_WINDOWS";

void write_file(const fs::path& file, std::string_view text) {
    std::ofstream output(file, std::ios::binary);
    output << text;
}

/// One copied home, so the player's Languages folder is this test's alone.
struct PlayerHome {
    fs::path root;

    PlayerHome() {
        root = fs::temp_directory_path() /
               ("oa-tak-home-" +
                std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directories(root / "config");
        fs::create_directories(root / "Documents");
        prefs::use_location_roots(
            prefs::LocationLayout::linux, {.config_home = root / "config", .home = root}
        );
    }

    ~PlayerHome() {
        prefs::use_location_roots(prefs::LocationLayout::host);
        std::error_code error;
        fs::remove_all(root, error);
    }

    PlayerHome(const PlayerHome&) = delete;
    PlayerHome& operator=(const PlayerHome&) = delete;

    /// The folder a player's pack is read from.
    fs::path languages() const {
        return root / "Documents" / std::string(prefs::user_folder_name) /
               std::string(oa::data::languages::player_languages_folder);
    }
};

void write_pack(const fs::path& folder, std::string_view word, bool with_speech) {
    std::error_code error;
    fs::create_directories(folder, error);
    write_file(
        folder / "language.yaml",
        "oalang: 1\ntag: fr-XA\nword: " + std::string(word) + "\nsupportedGames: [\"kingdoms\"]\n"
    );
    write_file(
        folder / "text.tdf",
        "[SURRENDER_BATTLE_TO_WINDOWS]\n{\n" + std::string(word) + "=" + std::string(replacement) +
            ";\n}\n"
    );
    if (with_speech) {
        write_file(
            folder / "speech.tdf",
            "[line]\n{\n" + std::string(word) + "=" + std::string(speech) + ";\n}\n"
        );
    }
}

void release_packs() {
    shown::bind_packs({});
    shown::bind_word("english");
    oa::data::languages::set_pack_languages({}, {});
}

/// A mod's Kingdoms pack replaces one string and the speech line. The command
/// line wins over a shared choice. An empty list of packs clears both.
void a_pack_replaces_the_string_and_the_speech_line() {
    const fs::path root =
        fs::temp_directory_path() /
        ("oa-tak-offer-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    const fs::path languages = root / std::string(oa::data::languages::mod_languages_folder);
    write_pack(languages / "fr-xa", "french", true);
    fs::create_directories(languages / "ta-only", error);
    write_file(
        languages / "ta-only" / "language.yaml",
        "oalang: 1\ntag: en-XA\nword: Pseudo\nsupportedGames: [\"totala\"]\n"
    );
    write_file(
        languages / "ta-only" / "text.tdf",
        "[SURRENDER_BATTLE_TO_WINDOWS]\n{\nPseudo=Should not show;\n}\n"
    );

    std::vector<oa::data::languages::OfferedLanguagePack> offered;
    oa::data::languages::read_offered_packs(languages, offered, "kingdoms");
    OA_CHECK(offered.size() == 1);
    if (offered.size() == 1)
        OA_CHECK(offered.front().pack.manifest().tag == "fr-XA");

    OA_CHECK(std::string_view(shown::speech_line("french")) == "English");
    app::Runtime runtime;
    runtime.mod_folder = root;
    runtime.interface_language = "french";
    runtime.options.restore({{"open-annihilation.language", "german"}});
    oa::ui::settings::set_kingdoms_language_hooks({});
    app::show_interface_language(runtime);
    OA_CHECK(std::string_view(shown::wording(nullptr, asked.data())) == replacement);
    OA_CHECK(std::string_view(shown::speech_line("french")) == speech);
    OA_CHECK(std::string_view(shown::speech_line("english")) == "English");
    OA_CHECK(std::string_view(shown::wording(nullptr, "Play the Machine")) == "Play the Machine");
    OA_CHECK(runtime.options.language() == "french");
    const auto hooks = oa::ui::settings::kingdoms_language_hooks();
    OA_CHECK(hooks.speech != nullptr);
    release_packs();
    OA_CHECK(std::string_view(shown::wording(nullptr, asked.data())) == asked);
    OA_CHECK(std::string_view(shown::speech_line("french")) == "English");
    fs::remove_all(root, error);
}

/// A pack that lives only in the player's Languages folder is still offered.
void a_players_pack_is_offered(const PlayerHome& home) {
    write_pack(home.languages() / "fr-xa", "french", true);
    app::Runtime runtime;
    runtime.interface_language = "french";
    app::show_interface_language(runtime);
    OA_CHECK(std::string_view(shown::wording(nullptr, asked.data())) == replacement);
    OA_CHECK(std::string_view(shown::speech_line("french")) == speech);
    release_packs();
    std::error_code error;
    fs::remove_all(home.languages(), error);
}

/// With no command-line word, the shared choice names the pack that shows.
void a_shared_choice_names_the_pack() {
    const fs::path root =
        fs::temp_directory_path() /
        ("oa-tak-shared-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    write_pack(
        root / std::string(oa::data::languages::mod_languages_folder) / "de-xa", "german", false
    );
    app::Runtime runtime;
    runtime.mod_folder = root;
    runtime.options.restore({{"open-annihilation.language", "german"}});
    runtime.options.set_text("InterfaceOptions", "Language", "french");
    app::show_interface_language(runtime);
    OA_CHECK(std::string_view(shown::wording(nullptr, asked.data())) == replacement);
    OA_CHECK(runtime.options.language() == "german");
    release_packs();
    fs::remove_all(root, error);
}

/// A pack whose word is not the language on screen does not replace its text.
void a_different_word_does_not_replace(std::string_view word) {
    const fs::path root =
        fs::temp_directory_path() /
        ("oa-tak-word-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    write_pack(root / std::string(oa::data::languages::mod_languages_folder) / "near", word, true);
    app::Runtime runtime;
    runtime.mod_folder = root;
    runtime.interface_language = "french";
    app::show_interface_language(runtime);
    OA_CHECK(std::string_view(shown::wording(nullptr, asked.data())) == asked);
    OA_CHECK(std::string_view(shown::speech_line("french")) == "English");
    release_packs();
    fs::remove_all(root, error);
}

/// An open installation is scanned, and its wording file replaces an id the
/// pack does not name.
void an_open_installation_is_read() {
    const fs::path root =
        fs::temp_directory_path() /
        ("oa-tak-store-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    write_pack(
        root / std::string(oa::data::languages::mod_languages_folder) / "fr-xa", "french", true
    );
    const fs::path files = root / "files";
    fs::create_directories(files / "translate", error);
    fs::create_directories(files / "sounds", error);
    fs::create_directories(files / "sounds-french", error);
    write_file(
        files / "translate" / "words.tdf", "[Play the Machine]\n{\nfrench=Question du paquet;\n}\n"
    );
    write_file(files / "sounds" / "line.wav", "RIFF");
    write_file(files / "sounds-french" / "line.wav", "RIFF");
    OA_CHECK(!shown::speech_present("french"));
    app::Runtime runtime;
    runtime.mod_folder = root;
    runtime.interface_language = "french";
    runtime.store = std::make_unique<oa::AssetStore>(files);
    app::show_interface_language(runtime);
    OA_CHECK(shown::speech_present("english"));
    OA_CHECK(shown::speech_present("french"));
    OA_CHECK(std::string_view(shown::wording(nullptr, "Play the Machine")) == replacement);
    OA_CHECK(std::string_view(shown::wording(nullptr, asked.data())) == replacement);
    OA_CHECK(std::string_view(shown::speech_line("french")) == speech);
    release_packs();
    fs::remove_all(root, error);
}

std::string capture_errors(const std::function<void()>& body) {
    std::ostringstream errors;
    std::streambuf* const previous = std::cerr.rdbuf(errors.rdbuf());
    body();
    std::cerr.rdbuf(previous);
    return errors.str();
}

fs::path fresh_root(const char* name) {
    const fs::path root =
        fs::temp_directory_path() /
        (std::string(name) +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(root);
    return root;
}

bool lists_language(std::string_view tag) {
    for (const auto& language : oa::ui::settings::kingdoms_interface_languages())
        if (language.tag == tag)
            return true;
    return false;
}

void the_drawn_menu_names_the_pack_caption(app::Runtime& runtime);

/// A pack for a language the installation did not ship can be chosen, and
/// its text reaches the catalogue, a briefing and the options list.
void a_new_language_is_chosen() {
    OA_CHECK(shown::command_word("Pseudo") == nullptr);
    const fs::path root = fresh_root("oa-tak-pseudo-");
    std::error_code error;
    const fs::path pack = root / std::string(oa::data::languages::mod_languages_folder) / "pseudo";
    fs::create_directories(pack / "files" / "missions", error);
    write_file(
        pack / "language.yaml",
        "oalang: 1\n"
        "tag: qps-ploc\n"
        "name: Pseudo\n"
        "english-name: Pseudo\n"
        "word: Pseudo\n"
        "fallbacks: [fr]\n"
        "supportedGames: [\"kingdoms\"]\n"
    );
    write_file(
        pack / "wording.tdf",
        "[Play the Machine]\n{\nPseudo=Pack caption;\n}\n"
        "[ARAKING]\n{\nPseudo=Packed king;\n}\n"
        "[CHAPTER]\n{\nPseudo=Packed chapter;\n}\n"
        "[Battle message]\n{\nPseudo=Packed battle;\n}\n"
        "[SURRENDER_BATTLE_TO_WINDOWS]\n{\nPseudo=Packed surrender;\n}\n"
    );
    fs::create_symlink("wording.tdf", pack / "text.tdf", error);
    OA_CHECK(!error);
    write_file(pack / "speech.tdf", "[line]\n{\nPseudo=Pseudo speech;\n}\n");
    write_file(pack / "files" / "missions" / "hello.txt", "Packed briefing");
    write_file(pack / "files" / "missions" / "cafe.txt", "Caf\xC3\xA9");

    app::Runtime runtime;
    runtime.mod_folder = root;
    runtime.interface_language = "Pseudo";
    runtime.options.restore({{"open-annihilation.language", "german"}});
    app::show_interface_language(runtime);
    const char* pseudo_word = shown::command_word("Pseudo");
    OA_CHECK(pseudo_word != nullptr && std::strcmp(pseudo_word, "pseudo") == 0);
    OA_CHECK(shown::command_word("de") == nullptr);
    const char* german_word = shown::command_word("GERMAN");
    OA_CHECK(german_word != nullptr && std::strcmp(german_word, "german") == 0);
    OA_CHECK(!shown::destination_keeps("zh-Hans", true));
    OA_CHECK(std::strcmp(shown::resolve_run(nullptr, "zh-Hans", "french"), "french") == 0);
    OA_CHECK(std::strcmp(shown::resolve_run(nullptr, "de", "french"), "german") == 0);
    OA_CHECK(runtime.options.language() == "pseudo");
    OA_CHECK(std::string_view(shown::wording(nullptr, "Play the Machine")) == "Pack caption");
    OA_CHECK(std::string_view(shown::wording(nullptr, asked.data())) == "Packed surrender");
    OA_CHECK(std::string_view(shown::speech_line("pseudo")) == "Pseudo speech");
    const auto hooks = oa::ui::settings::kingdoms_language_hooks();
    OA_CHECK(hooks.speech != nullptr);
    OA_CHECK(std::string_view(hooks.speech("qps-ploc")) == "Pseudo speech");
    OA_CHECK(lists_language("qps-ploc"));
    OA_CHECK(lists_language("en"));
    OA_CHECK(lists_language("de"));
    OA_CHECK(lists_language("es"));
    OA_CHECK(lists_language("fr"));
    OA_CHECK(lists_language("it"));
    OA_CHECK(!lists_language("zh-Hans"));
    const auto* added = oa::data::languages::find_by_tag("qps-ploc");
    OA_CHECK(added != nullptr && added->endonym == "Pseudo");
    const auto* french = oa::data::languages::find_by_game_name("french");
    OA_CHECK(french != nullptr && french->tag == "fr");

    namespace catalogue = oa::kingdoms::data::languages;
    catalogue::TranslationTable table{};
    catalogue::translation_table_init(&table);
    OA_CHECK(std::strcmp(catalogue::translate(&table, "ARAKING"), "Packed king") == 0);
    OA_CHECK(std::strcmp(catalogue::translate(&table, "CHAPTER"), "Packed chapter") == 0);
    OA_CHECK(std::strcmp(catalogue::translate(&table, "Battle message"), "Packed battle") == 0);
    catalogue::set_catalogue_hooks(nullptr, nullptr);
    OA_CHECK(std::strcmp(catalogue::translate(&table, "ARAKING"), "ARAKING") == 0);
    OA_CHECK(std::strcmp(catalogue::translate(&table, "CHAPTER"), "CHAPTER") == 0);
    OA_CHECK(std::strcmp(catalogue::translate(&table, "Battle message"), "Battle message") == 0);
    shown::bind_word("Pseudo");
    OA_CHECK(std::strcmp(catalogue::translate(&table, "ARAKING"), "Packed king") == 0);
    catalogue::translation_table_free(&table);

    const char* hello = shown::file_text("missions/hello.txt");
    OA_CHECK(hello != nullptr && std::string_view(hello) == "Packed briefing");
    const char* cafe_text = shown::file_text("missions/cafe.txt");
    OA_CHECK(cafe_text != nullptr);
    const std::string_view cafe = cafe_text == nullptr ? std::string_view{} : cafe_text;
    OA_CHECK(cafe.size() == 4);
    OA_CHECK(cafe[0] == 'C' && cafe[1] == 'a' && cafe[2] == 'f');
    OA_CHECK(static_cast<unsigned char>(cafe[3]) == 0xE9);
    OA_CHECK(shown::file_text("../secret") == nullptr);
    OA_CHECK(shown::file_text("/missions/hello.txt") == nullptr);
    OA_CHECK(shown::file_text("missions/../hello.txt") == nullptr);

    runtime.interface_language.clear();
    runtime.options.restore({{"open-annihilation.language", "qps-ploc"}});
    runtime.options.set_text("InterfaceOptions", "Language", "french");
    app::show_interface_language(runtime);
    OA_CHECK(runtime.options.language() == "pseudo");
    OA_CHECK(std::string_view(shown::wording(nullptr, "Play the Machine")) == "Pack caption");
    the_drawn_menu_names_the_pack_caption(runtime);
    release_packs();
    OA_CHECK(shown::command_word("Pseudo") == nullptr);
    OA_CHECK(!lists_language("qps-ploc"));
    fs::remove_all(root, error);
}

/// An id the pack does not name comes from the installation word its
/// fallbacks name. An id the pack names stays the pack's text.
void a_pack_falls_back_to_the_installation() {
    const fs::path root = fresh_root("oa-tak-fallback-");
    std::error_code error;
    const fs::path pack = root / std::string(oa::data::languages::mod_languages_folder) / "pseudo";
    fs::create_directories(pack, error);
    const fs::path files = root / "files";
    fs::create_directories(files / "translate", error);
    write_file(
        pack / "language.yaml",
        "oalang: 1\n"
        "tag: qps-ploc\n"
        "name: Pseudo\n"
        "word: Pseudo\n"
        "fallbacks: [fr]\n"
        "supportedGames: [\"kingdoms\"]\n"
    );
    write_file(pack / "text.tdf", "[Play the Machine]\n{\nPseudo=Pack caption;\n}\n");
    write_file(files / "translate" / "words.tdf", "[Credits]\n{\nfrench=Question du paquet;\n}\n");
    app::Runtime runtime;
    runtime.mod_folder = root;
    runtime.interface_language = "Pseudo";
    runtime.store = std::make_unique<oa::AssetStore>(files);
    app::show_interface_language(runtime);
    OA_CHECK(std::string_view(shown::wording(nullptr, "Play the Machine")) == "Pack caption");
    OA_CHECK(std::string_view(shown::wording(nullptr, "Credits")) == replacement);
    OA_CHECK(std::strcmp(shown::active_word(), "pseudo") == 0);
    release_packs();
    fs::remove_all(root, error);
}

/// A French letter the code page holds is one byte, the byte the menu draws.
void an_accented_letter_is_one_code_page_byte() {
    const fs::path root = fresh_root("oa-tak-accent-");
    std::error_code error;
    const fs::path pack = root / std::string(oa::data::languages::mod_languages_folder) / "fr-xa";
    fs::create_directories(pack, error);
    write_file(
        pack / "language.yaml",
        "oalang: 1\ntag: fr-XA\nword: french\nsupportedGames: [\"kingdoms\"]\n"
    );
    write_file(
        pack / "text.tdf",
        "[Cafe]\n{\nfrench=Caf\xC3\xA9;\n}\n"
        "[Mark]\n{\nfrench=A\xC2\xA0\xE2\x84\xA2;\n}\n"
        "[Florin]\n{\nfrench=\xC6\x92;\n}\n"
        "[Oe]\n{\nfrench=\xC5\x93;\n}\n"
        "[Dash]\n{\nfrench=\xE2\x80\x94;\n}\n"
    );
    const fs::path languages = root / std::string(oa::data::languages::mod_languages_folder);
    fs::create_directories(languages / "control", error);
    write_file(
        languages / "control" / "language.yaml",
        "oalang: 1\ntag: qps-ctrl\nword: Control\nsupportedGames: [\"kingdoms\"]\n"
    );
    write_file(languages / "control" / "text.tdf", "[No]\n{\nControl=\xC2\x80;\n}\n");
    fs::create_directories(languages / "macron", error);
    write_file(
        languages / "macron" / "language.yaml",
        "oalang: 1\ntag: qps-macron\nword: Macron\nsupportedGames: [\"kingdoms\"]\n"
    );
    write_file(languages / "macron" / "text.tdf", "[No]\n{\nMacron=\xC4\x8A;\n}\n");
    app::Runtime runtime;
    runtime.mod_folder = root;
    runtime.interface_language = "french";
    const std::string errors = capture_errors([&] { app::show_interface_language(runtime); });
    OA_CHECK(errors.find("U+0080 has no code-page form") != std::string::npos);
    OA_CHECK(errors.find("U+010A has no code-page form") != std::string::npos);
    const std::string_view drawn = shown::wording(nullptr, "Cafe");
    OA_CHECK(drawn.size() == 4);
    OA_CHECK(drawn[0] == 'C' && drawn[1] == 'a' && drawn[2] == 'f');
    OA_CHECK(static_cast<unsigned char>(drawn[3]) == 0xE9);
    const std::string caption = oa::kingdoms::ui::text::cross_platform_caption(drawn);
    OA_CHECK(caption.size() == 4);
    OA_CHECK(static_cast<unsigned char>(caption[3]) == 0xE9);
    const std::string_view mark = shown::wording(nullptr, "Mark");
    OA_CHECK(mark.size() == 3);
    OA_CHECK(mark[0] == 'A');
    OA_CHECK(static_cast<unsigned char>(mark[1]) == 0xA0);
    OA_CHECK(static_cast<unsigned char>(mark[2]) == 0x99);
    const std::string_view florin = shown::wording(nullptr, "Florin");
    OA_CHECK(florin.size() == 1 && static_cast<unsigned char>(florin[0]) == 0x83);
    const std::string_view oe = shown::wording(nullptr, "Oe");
    OA_CHECK(oe.size() == 1 && static_cast<unsigned char>(oe[0]) == 0x9C);
    const std::string_view dash = shown::wording(nullptr, "Dash");
    OA_CHECK(dash.size() == 1 && static_cast<unsigned char>(dash[0]) == 0x97);
    const auto* french = oa::data::languages::find_by_game_name("french");
    OA_CHECK(french != nullptr && french->tag == "fr");
    release_packs();
    fs::remove_all(root, error);
}

/// A pack the game cannot show is reported and skipped. A link that leaves
/// the pack is not read. A pack that can be shown still replaces its text.
void a_hostile_pack_is_reported_and_skipped() {
    const fs::path root = fresh_root("oa-tak-hostile-");
    std::error_code error;
    const fs::path languages = root / std::string(oa::data::languages::mod_languages_folder);
    const fs::path good = languages / "pseudo";
    fs::create_directories(good, error);
    write_file(
        good / "language.yaml",
        "oalang: 1\ntag: qps-ploc\nname: Pseudo\nword: Pseudo\nsupportedGames: [\"kingdoms\"]\n"
    );
    write_file(good / "text.tdf", "[Play the Machine]\n{\nPseudo=Pack caption;\n}\n");

    const fs::path broken = languages / "broken";
    fs::create_directories(broken, error);
    write_file(broken / "language.yaml", "this is not a manifest\n");

    const fs::path modern = languages / "modern";
    fs::create_directories(modern, error);
    write_file(
        modern / "language.yaml",
        "oalang: 1\ntag: ja\nname: Japanese\nword: Japanese\n"
        "supportedGames: [\"kingdoms\"]\ntext: {needs: modern-fonts}\n"
    );
    write_file(modern / "text.tdf", "[Play the Machine]\n{\nJapanese=\xE4\xB8\x80;\n}\n");

    const fs::path unmapped = languages / "unmapped";
    fs::create_directories(unmapped, error);
    write_file(
        unmapped / "language.yaml",
        "oalang: 1\ntag: qps-cjk\nname: Unmapped\nword: Unmapped\nsupportedGames: [\"kingdoms\"]\n"
    );
    write_file(unmapped / "text.tdf", "[Play the Machine]\n{\nUnmapped=\xE4\xB8\x80;\n}\n");

    const fs::path secret = root / "secret.txt";
    write_file(secret, "SECRET-OUTSIDE\n");
    const fs::path linked = languages / "linked";
    fs::create_directories(linked, error);
    write_file(
        linked / "language.yaml",
        "oalang: 1\ntag: qps-link\nname: Linked\nword: Linked\nsupportedGames: [\"kingdoms\"]\n"
    );
    fs::create_symlink(secret, linked / "text.tdf", error);
    OA_CHECK(!error);

    app::Runtime runtime;
    runtime.mod_folder = root;
    runtime.interface_language = "Pseudo";
    const std::string errors = capture_errors([&] { app::show_interface_language(runtime); });
    OA_CHECK(errors.find("was not read") != std::string::npos);
    OA_CHECK(errors.find("it is a link that leaves the pack") != std::string::npos);
    OA_CHECK(errors.find("hold only the code page") != std::string::npos);
    OA_CHECK(errors.find("U+4E00 has no code-page form") != std::string::npos);
    OA_CHECK(errors.find("SECRET-OUTSIDE") == std::string::npos);
    OA_CHECK(std::string_view(shown::wording(nullptr, "Play the Machine")) == "Pack caption");
    OA_CHECK(!lists_language("ja"));
    OA_CHECK(!lists_language("qps-cjk"));
    OA_CHECK(!lists_language("qps-link"));
    OA_CHECK(lists_language("qps-ploc"));
    OA_CHECK(!shown::destination_keeps("zh-Hans", true));
    release_packs();
    fs::remove_all(root, error);
}

namespace gui = oa::formats::gui;

gui::TextSpan span(std::string_view text) {
    gui::TextSpan made;
    made.length = static_cast<int32_t>(text.size());
    made.text = std::string(text);
    return made;
}

gui::Widget control(
    gui::Kind kind,
    std::string_view name,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    int32_t state,
    int32_t states,
    std::vector<std::string_view> sounds,
    std::string_view help
) {
    gui::Widget made;
    made.kind = kind;
    made.x = x;
    made.y = y;
    made.width = width;
    made.height = height;
    made.enabled = 1;
    made.name = span(name);
    made.state = state;
    made.state_count = states;
    for (const auto sound : sounds) {
        gui::Named named;
        named.kind = 1;
        named.name = span(sound);
        made.sounds.push_back(named);
    }
    made.help.kind = 2;
    made.help.text = span(help);
    return made;
}

/// The main menu's Play the Machine button, where the game's own menu puts it.
gui::Widget main_menu() {
    gui::Widget root = control(gui::Kind::window, "MainMenu", 0, 0, 640, 480, 1, 2, {}, "");
    root.hittable = 1;
    root.children = {
        control(
            gui::Kind::button,
            "PlayComputer",
            40,
            192,
            149,
            188,
            2,
            3,
            {"Default", "skirmish.wav", "Default"},
            "Play the Machine"
        ),
        control(gui::Kind::static_widget, "HelpText", 172, 441, 296, 31, 1, 2, {}, ""),
    };
    return root;
}

void the_drawn_menu_names_the_pack_caption(app::Runtime& runtime) {
    runtime.menu = std::make_shared<app::MenuInput>(main_menu());
    OA_CHECK(runtime.menu->handle(app::MenuEvent{app::MenuEvent::Kind::move, 121, 298, 0}));
    OA_CHECK(runtime.menu->help_text() == "Pack caption");
    runtime.reported = true;
    const auto hooks = runtime.game_hooks();
    std::ostringstream printed;
    std::streambuf* const previous = std::cout.rdbuf(printed.rdbuf());
    hooks.produce_frame(&runtime);
    std::cout.rdbuf(previous);
    OA_CHECK(printed.str().find("Help line: Pack caption\n") != std::string::npos);
    printed.str("");
    printed.clear();
    std::cout.rdbuf(printed.rdbuf());
    hooks.produce_frame(&runtime);
    std::cout.rdbuf(previous);
    OA_CHECK(printed.str().find("Help line:") == std::string::npos);
}

/// A playable language whose letters are not in the game fonts is not offered.
void a_modern_font_language_is_not_shown() {
    oa::data::languages::LanguageEntry entry;
    entry.tag = "qps-modern";
    entry.endonym = "Modernish";
    entry.english_name = "Modernish";
    entry.word = "Modernish";
    entry.needs = oa::data::languages::TextNeeds::modern_fonts;
    const oa::data::languages::LanguageEntry installed[] = {entry};
    oa::data::languages::set_pack_languages(installed, {});
    OA_CHECK(shown::command_word("Modernish") == nullptr);
    OA_CHECK(!lists_language("qps-modern"));
    OA_CHECK(!shown::destination_keeps("qps-modern", true));
    OA_CHECK(shown::command_word("french") != nullptr);
    release_packs();
}

/// The options screen lists a pack language and a disabled speech line.
void the_language_page_lists_system_and_speech() {
    oa::ui::settings::KingdomsLanguageHooks language_hooks;
    language_hooks.speech = [](const char*) { return "Packed speech"; };
    oa::ui::settings::set_kingdoms_language_hooks(language_hooks);

    oa::ui::settings::SwitchHooks hooks;
    hooks.request.playing = oa::ui::settings::GameShown::kingdoms;
    hooks.request.both_installed = true;
    oa::ui::settings::set_switch_hooks(hooks);
    oa::ui::settings::Overlay overlay;
    overlay.open_menu("mainmenu");

    // The dialog keeps its language lists and reads only as many tags as it
    // has captions. Open once on the installation's languages, then add a
    // pack language and open again. The new tag is listed once. Leaving the
    // old tags in place pairs the new caption with "system", and the pack's
    // tag never appears.
    oa::data::languages::set_pack_languages({}, {});
    OA_CHECK(overlay.open_settings());
    (void)overlay.key(oa::ui::settings::Key::escape);

    oa::data::languages::LanguageEntry pseudo;
    pseudo.tag = "qps-ploc";
    pseudo.endonym = "Pseudo";
    pseudo.english_name = "Pseudo";
    pseudo.word = "Pseudo";
    pseudo.needs = oa::data::languages::TextNeeds::game_fonts;
    oa::data::languages::LanguageEntry modern;
    modern.tag = "qps-modern";
    modern.endonym = "Modernish";
    modern.english_name = "Modernish";
    modern.word = "Modernish";
    modern.needs = oa::data::languages::TextNeeds::modern_fonts;
    const oa::data::languages::LanguageEntry installed[] = {pseudo, modern};
    oa::data::languages::set_pack_languages(installed, {});
    OA_CHECK(overlay.open_settings());
    const oa::ui::kit::Control* navigation = nullptr;
    for (const oa::ui::kit::Control& control : overlay.controls().controls) {
        if (control.name == "settings.nav.language")
            navigation = &control;
    }
    OA_CHECK(navigation != nullptr);
    if (navigation != nullptr) {
        const int x = 80 + navigation->rect.x + navigation->rect.width / 2;
        const int y = 78 + navigation->rect.y + navigation->rect.height / 2;
        (void)overlay.touch(x, y);
        (void)overlay.release(x, y);
    }
    int system_rows = 0;
    int pseudo_listed = 0;
    int language_parts = 0;
    bool blank_part = false;
    bool modern_listed = false;
    bool speech_disabled = false;
    bool speech_value = false;
    for (const oa::ui::kit::Control& control : overlay.controls().controls) {
        if (control.name == "settings.language.language") {
            for (const std::string& part : control.parts) {
                ++language_parts;
                if (part.empty())
                    blank_part = true;
                if (part == "system")
                    ++system_rows;
                if (part == "qps-ploc")
                    ++pseudo_listed;
                if (part == "qps-modern")
                    modern_listed = true;
            }
        }
        if (control.name == "settings.language.speech")
            speech_disabled = control.label == "Speech" && !control.enabled;
    }
    for (const oa::ui::kit::Item& item : overlay.controls().items)
        if (item.text == "Packed speech")
            speech_value = true;
    // One tag per offered language, plus System. A name list left from the
    // previous opening is longer than that, and the extra entries are blank.
    const int offered =
        static_cast<int>(oa::ui::settings::kingdoms_interface_languages().size()) + 1;
    OA_CHECK(language_parts == offered);
    OA_CHECK(!blank_part);
    OA_CHECK(system_rows == 1);
    OA_CHECK(pseudo_listed == 1);
    OA_CHECK(!modern_listed);
    OA_CHECK(speech_disabled);
    OA_CHECK(speech_value);

    // Opened again with the same languages, the choice is still one entry per
    // language. A press cycles one choice; walking the whole list returns to
    // System default.
    (void)overlay.key(oa::ui::settings::Key::escape);
    OA_CHECK(overlay.open_settings());
    const auto press = [&](const char* name) {
        int x = 0;
        int y = 0;
        bool found = false;
        for (const oa::ui::kit::Control& control : overlay.controls().controls) {
            if (control.name == name) {
                x = 80 + control.rect.x + control.rect.width / 2;
                y = 78 + control.rect.y + control.rect.height / 2;
                found = true;
                break;
            }
        }
        OA_CHECK(found);
        if (!found)
            return;
        (void)overlay.touch(x, y);
        (void)overlay.release(x, y);
    };
    press("settings.nav.language");
    int pseudo_rows = 0;
    int choices = 0;
    bool blank_again = false;
    for (const oa::ui::kit::Control& control : overlay.controls().controls) {
        if (control.name != "settings.language.language")
            continue;
        choices = static_cast<int>(control.parts.size());
        for (const std::string& part : control.parts) {
            if (part.empty())
                blank_again = true;
            if (part == "qps-ploc")
                ++pseudo_rows;
        }
    }
    OA_CHECK(choices == offered);
    OA_CHECK(!blank_again);
    OA_CHECK(pseudo_rows == 1);
    OA_CHECK(choices > 1);
    for (int step = 0; step < choices; ++step)
        press("settings.language.language");
    std::string shown;
    for (const oa::ui::kit::Control& control : overlay.controls().controls)
        if (control.name == "settings.language.language")
            shown = control.text;
    OA_CHECK(shown == "System default");
    oa::ui::settings::set_kingdoms_language_hooks({});
    oa::ui::settings::set_switch_hooks({});
    release_packs();
}

/// A letter the code page cannot hold is refused as text that is not UTF-8
/// when it is a surrogate, not as a missing code-page form.
void a_surrogate_is_not_utf8() {
    const fs::path root = fresh_root("oa-tak-surrogate-");
    std::error_code error;
    const fs::path pack = root / std::string(oa::data::languages::mod_languages_folder) / "fr-xa";
    fs::create_directories(pack, error);
    write_file(
        pack / "language.yaml",
        "oalang: 1\ntag: fr-XA\nword: french\nsupportedGames: [\"kingdoms\"]\n"
    );
    write_file(pack / "text.tdf", "[Cafe]\n{\nfrench=X\xED\xA0\x80;\n}\n");
    app::Runtime runtime;
    runtime.mod_folder = root;
    runtime.interface_language = "french";
    const std::string errors = capture_errors([&] { app::show_interface_language(runtime); });
    OA_CHECK(errors.find("it is not UTF-8") != std::string::npos);
    OA_CHECK(errors.find("U+D800 has no code-page form") == std::string::npos);
    OA_CHECK(std::string_view(shown::wording(nullptr, "Cafe")) == "Cafe");
    release_packs();
    fs::remove_all(root, error);
}

/// A byte that is not UTF-8 is refused, and the installation's word stays.
/// An overlong sequence, a value past U+10FFFF, and a lone 0x80 are each
/// "it is not UTF-8": none of them is a code-page letter.
void a_byte_outside_utf8_is_refused() {
    const auto refuse = [](const std::string& bytes, const char* absent) {
        const fs::path root = fresh_root("oa-tak-utf8-");
        std::error_code error;
        const fs::path pack =
            root / std::string(oa::data::languages::mod_languages_folder) / "fr-xa";
        fs::create_directories(pack, error);
        write_file(
            pack / "language.yaml",
            "oalang: 1\ntag: fr-XA\nword: french\nsupportedGames: [\"kingdoms\"]\n"
        );
        write_file(pack / "text.tdf", "[Cafe]\n{\nfrench=" + bytes + ";\n}\n");
        app::Runtime runtime;
        runtime.mod_folder = root;
        runtime.interface_language = "french";
        const std::string errors = capture_errors([&] { app::show_interface_language(runtime); });
        OA_CHECK(errors.find("it is not UTF-8") != std::string::npos);
        if (absent != nullptr)
            OA_CHECK(errors.find(absent) == std::string::npos);
        OA_CHECK(std::string_view(shown::wording(nullptr, "Cafe")) == "Cafe");
        release_packs();
        fs::remove_all(root, error);
    };
    // C1 81 is an overlong encoding of U+0041. F4 90 80 80 is U+110000.
    refuse("\xC1\x81", nullptr);
    refuse("\xF4\x90\x80\x80", "U+110000");
    refuse("\x80", "U+0080");
}

void bind_english_pack(const fs::path& folder) {
    oa::data::languages::PackManifest manifest;
    manifest.word = "english";
    oa::data::languages::LanguagePack pack(manifest);
    const oa::data::languages::LanguagePack* packs[] = {&pack};
    const std::string folders[] = {folder.string()};
    shown::bind_packs(packs, folders);
    shown::bind_word("english");
}

/// An empty folder is skipped, a link inside the pack is read, and a link
/// that leaves it is not. The briefing screen reads the same file.
void a_replaced_file_stays_inside_the_pack() {
    const fs::path root = fresh_root("oa-tak-files-");
    std::error_code error;
    const fs::path second = root / "second";
    fs::create_directories(second / "files" / "missions", error);
    write_file(second / "files" / "missions" / "hello.txt", "Second briefing");
    oa::data::languages::PackManifest manifest;
    manifest.word = "english";
    oa::data::languages::LanguagePack skipped(manifest);
    oa::data::languages::LanguagePack kept(manifest);
    const oa::data::languages::LanguagePack* packs[] = {&skipped, &kept};
    const std::string folders[] = {std::string{}, second.string()};
    shown::bind_packs(packs, folders);
    shown::bind_word("english");
    const char* second_text = shown::file_text("missions/hello.txt");
    OA_CHECK(second_text != nullptr && std::string_view(second_text) == "Second briefing");
    release_packs();

    const fs::path pack = root / "english";
    fs::create_directories(pack / "files" / "missions", error);
    write_file(pack / "files" / "missions" / "body.txt", "Linked body");
    fs::create_symlink("body.txt", pack / "files" / "missions" / "hello.txt", error);
    OA_CHECK(!error);
    write_file(pack / "files" / "missions" / "brief.txt", "PACK TEXT");
    write_file(pack / "files" / "missions" / "plain.txt", "Hello briefing");
    const fs::path secret = root / "secret.txt";
    write_file(secret, "SECRET-OUTSIDE");
    fs::create_symlink(secret, pack / "files" / "missions" / "out.txt", error);
    OA_CHECK(!error);
    const std::string exact(16777216, 'Q');
    const std::string over(16777217, 'R');
    write_file(pack / "files" / "missions" / "exact.txt", exact);
    write_file(pack / "files" / "missions" / "over.txt", over);
    // The briefing screen reads the installation folder, not the pack's files
    // folder. A file of the code page's exact limit is kept; one byte more is not.
    fs::create_directories(root / "missions", error);
    write_file(root / "missions" / "plain.txt", "Hello briefing");
    fs::create_hard_link(
        pack / "files" / "missions" / "exact.txt", root / "missions" / "exact.txt", error
    );
    OA_CHECK(!error);
    fs::create_hard_link(
        pack / "files" / "missions" / "over.txt", root / "missions" / "over.txt", error
    );
    OA_CHECK(!error);
    write_file(pack / "files" / "secret.txt", "CLIMBED OUT");
    oa::AssetStore loose(root);
    OA_CHECK(
        oa::kingdoms::ui::screens_campaign::read_briefing(loose, "missions/plain.txt") ==
        "Hello briefing"
    );
    OA_CHECK(
        oa::kingdoms::ui::screens_campaign::read_briefing(loose, "missions/exact.txt").size() ==
        16777216
    );
    OA_CHECK(oa::kingdoms::ui::screens_campaign::read_briefing(loose, "missions/over.txt").empty());
    bind_english_pack(pack);
    const char* linked = shown::file_text("missions/hello.txt");
    OA_CHECK(linked != nullptr && std::string_view(linked) == "Linked body");
    OA_CHECK(shown::file_text("missions/hello.txt/") == nullptr);
    OA_CHECK(shown::file_text("missions/./hello.txt") == nullptr);
    OA_CHECK(shown::file_text("missions//hello.txt") == nullptr);
    OA_CHECK(shown::file_text("missions/../secret.txt") == nullptr);
    const std::string link_errors =
        capture_errors([&] { OA_CHECK(shown::file_text("missions/out.txt") == nullptr); });
    OA_CHECK(link_errors.find("it is a link that leaves the pack") != std::string::npos);
    release_packs();
    // A folder on the path that links out of the pack is refused too.
    const fs::path outside = root / "outside";
    fs::create_directories(outside / "missions", error);
    write_file(outside / "missions" / "hello.txt", "SECRET-FOLDER");
    const fs::path folded_pack = root / "folded";
    fs::create_directories(folded_pack, error);
    fs::create_directory_symlink(outside, folded_pack / "files", error);
    OA_CHECK(!error);
    bind_english_pack(folded_pack);
    const std::string folder_errors =
        capture_errors([&] { OA_CHECK(shown::file_text("missions/hello.txt") == nullptr); });
    OA_CHECK(folder_errors.find("it is a link that leaves the pack") != std::string::npos);
    release_packs();
    bind_english_pack(pack);
    const char* sized = shown::file_text("missions/exact.txt");
    OA_CHECK(sized != nullptr && std::string_view(sized).size() == 16777216);
    OA_CHECK(shown::file_text("missions/over.txt") == nullptr);
    oa::AssetStore store(root);
    const std::string briefing =
        oa::kingdoms::ui::screens_campaign::read_briefing(store, "missions/brief.txt");
    OA_CHECK(briefing == "PACK TEXT");
    release_packs();
    fs::remove_all(root, error);
}

/// A one-letter pack word still falls back to the installation's French.
void a_one_letter_word_falls_back() {
    const fs::path root = fresh_root("oa-tak-letter-");
    std::error_code error;
    const fs::path pack = root / std::string(oa::data::languages::mod_languages_folder) / "p";
    fs::create_directories(pack, error);
    const fs::path files = root / "files";
    fs::create_directories(files / "translate", error);
    write_file(
        pack / "language.yaml",
        "oalang: 1\ntag: qps-p\nname: P\nword: P\nfallbacks: [fr]\n"
        "supportedGames: [\"kingdoms\"]\n"
    );
    write_file(pack / "text.tdf", "[Play the Machine]\n{\nP=Pack caption;\n}\n");
    write_file(files / "translate" / "words.tdf", "[Credits]\n{\nfrench=Question du paquet;\n}\n");
    app::Runtime runtime;
    runtime.mod_folder = root;
    runtime.interface_language = "P";
    runtime.store = std::make_unique<oa::AssetStore>(files);
    app::show_interface_language(runtime);
    OA_CHECK(std::string_view(shown::wording(nullptr, "Credits")) == replacement);
    release_packs();
    fs::remove_all(root, error);
}

/// A pack named as a fallback is not the installation's wording. French is.
void a_pack_fallback_skips_another_pack() {
    const fs::path root = fresh_root("oa-tak-chain-");
    std::error_code error;
    const fs::path languages = root / std::string(oa::data::languages::mod_languages_folder);
    fs::create_directories(languages / "other", error);
    fs::create_directories(languages / "pseudo", error);
    const fs::path files = root / "files";
    fs::create_directories(files / "translate", error);
    write_file(
        languages / "other" / "language.yaml",
        "oalang: 1\ntag: qps-other\nname: Other\nword: Other\nsupportedGames: [\"kingdoms\"]\n"
    );
    write_file(
        languages / "other" / "text.tdf", "[Play the Machine]\n{\nOther=Other caption;\n}\n"
    );
    write_file(
        languages / "pseudo" / "language.yaml",
        "oalang: 1\ntag: qps-ploc\nname: Pseudo\nword: Pseudo\nfallbacks: [qps-other, fr]\n"
        "supportedGames: [\"kingdoms\"]\n"
    );
    write_file(
        languages / "pseudo" / "text.tdf", "[Play the Machine]\n{\nPseudo=Pack caption;\n}\n"
    );
    write_file(files / "translate" / "words.tdf", "[Credits]\n{\nfrench=Question du paquet;\n}\n");
    app::Runtime runtime;
    runtime.mod_folder = root;
    runtime.interface_language = "Pseudo";
    runtime.store = std::make_unique<oa::AssetStore>(files);
    app::show_interface_language(runtime);
    OA_CHECK(std::string_view(shown::wording(nullptr, "Credits")) == replacement);
    release_packs();
    fs::remove_all(root, error);
}

/// A pack bound with no folder does not read a file. The folder list is shorter
/// than the pack list, so the last pack's folder is empty.
void a_pack_with_no_folder_reads_no_file() {
    oa::data::languages::PackManifest manifest;
    manifest.word = "english";
    manifest.tag = "en-XA";
    oa::data::languages::LanguagePack pack(manifest);
    const oa::data::languages::LanguagePack* packs[] = {&pack};
    shown::bind_packs(std::span<const oa::data::languages::LanguagePack*>{packs, 1}, {});
    shown::bind_word("english");
    OA_CHECK(shown::file_text("missions/hello.txt") == nullptr);
    release_packs();
}

/// The campaign briefing the book shows is the pack's file, not the installation's.
void a_mission_briefing_comes_from_the_pack() {
    // A missing installation leaves the other checks in this program to run.
    const fs::path game = oa::test::kingdoms_game_directory();
    if (game.empty())
        return;
    oa::AssetStore store(game);
    store.discover(oa::kingdoms_discovery_plan());
    auto match = std::make_unique<oa::kingdoms::KingdomsGame>();
    app::Campaign story(store, *match);
    oa::kingdoms::ui::screens_campaign::Progress progress;
    const auto home = oa::test::make_scratch_directory("language-pack-briefing");
    std::vector<std::string> reports;
    const std::string opened = story.open(store, reports, home, {.progress = &progress});
    OA_CHECK(opened.empty());
    if (!opened.empty())
        return;
    for (const char letter : std::string_view("Walk"))
        story.journal.key(letter);
    story.journal.click("OK");
    const std::string problem = story.read_orders(store);
    OA_CHECK(problem.empty());
    if (!problem.empty())
        return;
    const std::string original = story.orders;
    std::string portable(story.mission.strings[4]);
    OA_CHECK(!portable.empty());
    OA_CHECK(original != "Packed briefing");
    if (portable.empty() || original == "Packed briefing")
        return;
    for (char& letter : portable)
        if (letter == '\\')
            letter = '/';
    const fs::path root = fresh_root("oa-tak-orders-");
    std::error_code error;
    const fs::path pack = root / "english";
    const fs::path body = pack / "files" / portable;
    fs::create_directories(body.parent_path(), error);
    write_file(body, "Packed briefing");
    bind_english_pack(pack);
    const std::string again = story.read_orders(store);
    OA_CHECK(again.empty());
    OA_CHECK(story.orders == "Packed briefing");
    OA_CHECK(story.orders != original);
    release_packs();
    fs::remove_all(root, error);
}

} // namespace

int main() {
    const PlayerHome home;
    a_pack_replaces_the_string_and_the_speech_line();
    a_players_pack_is_offered(home);
    a_shared_choice_names_the_pack();
    a_different_word_does_not_replace("xrench");
    a_different_word_does_not_replace("frencx");
    an_open_installation_is_read();
    a_new_language_is_chosen();
    a_pack_falls_back_to_the_installation();
    an_accented_letter_is_one_code_page_byte();
    a_hostile_pack_is_reported_and_skipped();
    a_surrogate_is_not_utf8();
    a_byte_outside_utf8_is_refused();
    a_modern_font_language_is_not_shown();
    the_language_page_lists_system_and_speech();
    a_replaced_file_stays_inside_the_pack();
    a_one_letter_word_falls_back();
    a_pack_fallback_skips_another_pack();
    a_pack_with_no_folder_reads_no_file();
    a_mission_briefing_comes_from_the_pack();
    return oa::test::check_exit_status();
}
