// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The files a language pack answers for the game data's language folders
// (language_packs.hpp): a briefing under camps/briefs-<word>, as a mission
// asks for it, is read from the pack's files folder whatever the case of its
// names; another word's folder, a path with no language folder, a folder
// itself and a path that climbs out of the files folder are answered by
// none, so the game data's own files in another language stay as they are.
//
// The command line names the folder that holds the pseudo-language's pack.

#include "oa/app/shell/language_packs.hpp"

#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/languages/language_pack.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/test/check.hpp"
#include "oa/test/make_link.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#if !defined(_WIN32)
#include <unistd.h>
#endif

namespace {

namespace fs = std::filesystem;
using oa::app::LoadedLanguagePack;

/// The folder that holds the pseudo-language's pack, from the command line.
fs::path packs_folder;

/// Reads the pseudo-language's pack.
///
/// @return the pack; the check fails without it
std::unique_ptr<LoadedLanguagePack> pseudo_pack() {
    std::vector<std::unique_ptr<LoadedLanguagePack>> packs;
    oa::app::read_language_packs(packs_folder, packs, nullptr);
    OA_CHECK(packs.size() == 1);
    if (packs.empty())
        return nullptr;
    OA_CHECK(packs.front()->pack.manifest().word == "Pseudo");
    return std::move(packs.front());
}

/// A briefing in the pack's own word is answered at any depth of its path.
void own_briefing_is_read() {
    const auto pack = pseudo_pack();
    if (pack == nullptr)
        return;
    const fs::path briefing = oa::app::language_pack_file(*pack, "camps/briefs-Pseudo/brief.TXT");
    OA_CHECK(!briefing.empty());
    std::string failure;
    const auto bytes = oa::app::read_pack_file(pack->folder, briefing, failure);
    OA_CHECK(bytes.has_value() && !bytes->empty() && failure.empty());
    OA_CHECK(!oa::app::language_pack_file(*pack, "CAMPS\\BRIEFS-PSEUDO\\BRIEF.TXT").empty());
}

/// Every other path is the game data's alone.
void other_paths_are_not_answered() {
    const auto pack = pseudo_pack();
    if (pack == nullptr)
        return;
    const auto answered = [&](std::string_view path) {
        return !oa::app::language_pack_file(*pack, path).empty();
    };
    OA_CHECK(!answered("camps/briefs-German/brief.txt"));
    OA_CHECK(!answered("camps/brief.txt"));
    OA_CHECK(!answered("brief.txt"));
    OA_CHECK(!answered("camps/briefs-Pseudo"));
    OA_CHECK(!answered("camps/briefs-Pseudo/missing.txt"));
    OA_CHECK(!answered("camps/briefs-Pseudo/../briefs-Pseudo/brief.txt"));
    OA_CHECK(!answered("camps/-Pseudo/brief.txt"));
}

/// The pseudo pack's warm-up text is the file the manifest names.
void the_pseudo_pack_reads_its_warmup() {
    const auto pack = pseudo_pack();
    if (pack == nullptr)
        return;
    OA_CHECK(pack->warmup == "测试［］\n");
    OA_CHECK(oa::app::pack_fonts(*pack).empty());
}

/// A folder of one pack, removed when this dies.
struct TemporaryPack {
    fs::path root;

    TemporaryPack() {
        static int made = 0;
        root = fs::temp_directory_path() /
               ("oa-lang-pack-" + std::to_string(++made) + "-" +
                std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directories(root / "en-XA");
    }

    ~TemporaryPack() {
        std::error_code error;
        fs::remove_all(root, error);
    }

    TemporaryPack(const TemporaryPack&) = delete;
    TemporaryPack& operator=(const TemporaryPack&) = delete;

    /// Writes the pack's manifest, with extra keys after the required ones.
    void write(std::string_view extra) const {
        std::ofstream manifest(root / "en-XA" / "language.yaml");
        manifest << "oalang: 1\ntag: en-XA\nword: Pseudo\n" << extra;
    }
};

/// A listed font that is not a file leaves the pack out; the file present, it is read.
void a_missing_font_leaves_the_pack_out() {
    TemporaryPack pack;
    pack.write("fonts:\n  - {file: Ridge.otf, role: letters}\n");
    std::vector<std::unique_ptr<LoadedLanguagePack>> missing;
    oa::app::read_language_packs(pack.root, missing, nullptr);
    OA_CHECK(missing.empty());
    fs::create_directories(pack.root / "en-XA" / "fonts");
    {
        std::ofstream font(pack.root / "en-XA" / "fonts" / "Ridge.otf", std::ios::binary);
        font << "not a font\n";
    }
    std::vector<std::unique_ptr<LoadedLanguagePack>> present;
    oa::app::read_language_packs(pack.root, present, nullptr);
    OA_CHECK(present.size() == 1);
    if (present.size() != 1)
        return;
    const auto fonts = oa::app::pack_fonts(*present.front());
    OA_CHECK(fonts.size() == 1);
    if (fonts.size() != 1)
        return;
    OA_CHECK(fonts.front().role == oa::platform::text_font::FaceRole::letters);
    OA_CHECK(fonts.front().file.filename() == "Ridge.otf");
}

/// A warm-up past 4,096 bytes is refused, and 4,096 bytes of text is read.
void a_long_warm_up_is_refused() {
    TemporaryPack pack;
    pack.write("warmup: warmup.txt\n");
    const fs::path file = pack.root / "en-XA" / "warmup.txt";
    {
        std::ofstream out(file, std::ios::binary);
        out << std::string(4097, 'A');
    }
    std::vector<std::unique_ptr<LoadedLanguagePack>> refused;
    oa::app::read_language_packs(pack.root, refused, nullptr);
    OA_CHECK(refused.empty());
    {
        std::ofstream out(file, std::ios::binary);
        out << std::string(4096, 'B');
    }
    std::vector<std::unique_ptr<LoadedLanguagePack>> read;
    oa::app::read_language_packs(pack.root, read, nullptr);
    OA_CHECK(read.size() == 1);
    if (read.size() == 1)
        OA_CHECK(read.front()->warmup.size() == 4096);
}

/// A warm-up that is not UTF-8 is refused.
void a_warm_up_that_is_not_utf8_is_refused() {
    TemporaryPack pack;
    pack.write("warmup: warmup.txt\n");
    {
        std::ofstream out(pack.root / "en-XA" / "warmup.txt", std::ios::binary);
        out << "ok\x80";
    }
    std::vector<std::unique_ptr<LoadedLanguagePack>> packs;
    oa::app::read_language_packs(pack.root, packs, nullptr);
    OA_CHECK(packs.empty());
}

/// A folder the installer is using, whose name starts with '.', is not a pack.
/// A pack beside it still is.
void a_staging_folder_is_not_read() {
    const fs::path source = packs_folder / "pseudo-pack";
    const fs::path root =
        fs::temp_directory_path() /
        ("oa-lang-staging-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    fs::create_directories(root, error);
    fs::copy(source, root / ".oalang-staging-1", fs::copy_options::recursive, error);
    fs::copy(source, root / "en-XA", fs::copy_options::recursive, error);
    std::vector<std::unique_ptr<LoadedLanguagePack>> packs;
    oa::app::read_language_packs(root, packs, nullptr);
    OA_CHECK(packs.size() == 1);
    if (packs.size() == 1)
        OA_CHECK(packs.front()->pack.manifest().tag == "en-XA");
    fs::remove_all(root, error);
}

/// Writes one file of a pack folder.
void write_file(const fs::path& file, std::string_view text) {
    std::ofstream output(file, std::ios::binary);
    output << text;
}

/// A pack that names only Total Annihilation is not in the list Kingdoms
/// offers, and a Kingdoms pack is not in the list Total Annihilation offers.
void a_pack_for_the_other_game_is_left_out() {
    const fs::path root =
        fs::temp_directory_path() /
        ("oa-tak-packs-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    const fs::path kingdoms = root / "fr-xa";
    const fs::path annihilation = root / "ta-only";
    fs::create_directories(kingdoms, error);
    fs::create_directories(annihilation, error);
    constexpr std::string_view replacement = "Question du paquet";
    constexpr std::string_view speech = "Voix du paquet";
    write_file(
        kingdoms / "language.yaml",
        "oalang: 1\ntag: fr-XA\nword: french\nsupportedGames: [\"kingdoms\"]\n"
    );
    write_file(
        kingdoms / "text.tdf",
        "[SURRENDER_BATTLE_TO_WINDOWS]\n{\nfrench=" + std::string(replacement) + ";\n}\n"
    );
    write_file(kingdoms / "speech.tdf", "[line]\n{\nfrench=" + std::string(speech) + ";\n}\n");
    write_file(
        annihilation / "language.yaml",
        "oalang: 1\ntag: en-XA\nword: Pseudo\nsupportedGames: [\"totala\"]\n"
    );
    write_file(
        annihilation / "text.tdf", "[SURRENDER_BATTLE_TO_WINDOWS]\n{\nPseudo=Should not show;\n}\n"
    );

    std::vector<std::unique_ptr<LoadedLanguagePack>> offered;
    oa::app::read_language_packs_for(root, offered, nullptr, "kingdoms");
    OA_CHECK(offered.size() == 1);
    if (offered.size() == 1) {
        OA_CHECK(offered.front()->pack.manifest().tag == "fr-XA");
        OA_CHECK(offered.front()->pack.manifest().word == "french");
    }
    bool saw_annihilation = false;
    for (const auto& pack : offered) {
        if (pack != nullptr && pack->pack.manifest().tag == "en-XA")
            saw_annihilation = true;
    }
    OA_CHECK(!saw_annihilation);

    std::vector<std::unique_ptr<LoadedLanguagePack>> for_annihilation;
    oa::app::read_language_packs_for(root, for_annihilation, nullptr, "totala");
    OA_CHECK(for_annihilation.size() == 1);
    if (for_annihilation.size() == 1)
        OA_CHECK(for_annihilation.front()->pack.manifest().tag == "en-XA");
    fs::remove_all(root, error);
}

/// The text a check reads from the error stream while `body` runs.
template <typename Body>
std::string logged_errors(Body body) {
    std::ostringstream caught;
    const auto previous = std::cerr.rdbuf(caught.rdbuf());
    body();
    std::cerr.rdbuf(previous);
    return caught.str();
}

/// Writes `bytes` bytes, `head` first and spaces after it.
void write_bytes(const fs::path& file, std::string_view head, std::size_t bytes) {
    std::ofstream output(file, std::ios::binary);
    const std::size_t head_bytes = head.size() < bytes ? head.size() : bytes;
    output.write(head.data(), static_cast<std::streamsize>(head_bytes));
    std::size_t left = bytes - head_bytes;
    const std::string spaces(4096, ' ');
    while (left != 0) {
        const std::size_t chunk = spaces.size() < left ? spaces.size() : left;
        output.write(spaces.data(), static_cast<std::streamsize>(chunk));
        left -= chunk;
    }
}

/// A Kingdoms pack folder with one manifest and, when `table` is set, that text.tdf.
void write_kingdoms_pack(const fs::path& folder, std::string_view table) {
    fs::create_directories(folder);
    write_file(
        folder / "language.yaml",
        "oalang: 1\ntag: fr-XA\nword: french\nsupportedGames: [\"kingdoms\"]\n"
    );
    if (!table.empty())
        write_file(folder / "text.tdf", table);
}

/// The tables a pack is read for: translate, units, missions, pictures, text, speech.
void the_pack_lists_six_tables() {
    OA_CHECK(oa::data::languages::pack_tables.size() == 6);
}

/// A text.tdf of the largest size still read keeps its string. One byte more is
/// left out, and the reason says the file is larger than that size.
void a_table_at_the_size_limit_is_read() {
    constexpr std::string_view replacement = "Question du paquet";
    const std::string head =
        "[SURRENDER_BATTLE_TO_WINDOWS]\n{\nfrench=" + std::string(replacement) + ";\n}\n";
    const std::size_t limit = oa::data::languages::most_pack_table_bytes;
    const fs::path root =
        fs::temp_directory_path() /
        ("oa-tak-limit-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    const fs::path folder = root / "fr-xa";
    write_kingdoms_pack(folder, "");
    write_bytes(folder / "text.tdf", head, limit);

    std::vector<std::unique_ptr<LoadedLanguagePack>> read;
    oa::app::read_language_packs_for(root, read, nullptr, "kingdoms");
    OA_CHECK(read.size() == 1);
    if (read.size() == 1) {
        const auto& texts = read.front()->pack.kingdoms_texts();
        const auto found = texts.find("SURRENDER_BATTLE_TO_WINDOWS");
        OA_CHECK(found != texts.end() && found->second == replacement);
    }

    write_bytes(folder / "text.tdf", "A", limit + 1);
    std::vector<std::unique_ptr<LoadedLanguagePack>> refused;
    const std::string reason = logged_errors([&] {
        oa::app::read_language_packs_for(root, refused, nullptr, "kingdoms");
    });
    OA_CHECK(refused.empty());
    OA_CHECK(reason.find("it is larger than") != std::string::npos);
    fs::remove_all(root, error);
}

/// A text.tdf that is there and cannot be opened is left out, and the reason
/// says it does not read.
void a_table_that_cannot_be_opened_is_left_out() {
#if !defined(_WIN32)
    // The administrator reads every file, so the refusal cannot be seen.
    if (::geteuid() == 0)
        return;
#endif
    const fs::path root =
        fs::temp_directory_path() /
        ("oa-tak-unreadable-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    const fs::path folder = root / "fr-xa";
    write_kingdoms_pack(
        folder, "[SURRENDER_BATTLE_TO_WINDOWS]\n{\nfrench=Question du paquet;\n}\n"
    );
    const fs::path table = folder / "text.tdf";
    fs::permissions(table, fs::perms::none, error);
    std::ifstream probe(table, std::ios::binary);
    const bool opened = static_cast<bool>(probe);
    probe.close();
#if !defined(_WIN32)
    // Windows has no permission that bars reading a file.
    OA_CHECK(!opened);
#endif
    if (!opened) {
        std::vector<std::unique_ptr<LoadedLanguagePack>> refused;
        const std::string reason = logged_errors([&] {
            oa::app::read_language_packs_for(root, refused, nullptr, "kingdoms");
        });
        OA_CHECK(refused.empty());
        OA_CHECK(reason.find("it does not read") != std::string::npos);
    }
    fs::permissions(table, fs::perms::owner_all, error);
    fs::remove_all(root, error);
}

/// A text.tdf that is there and does not parse is left out, and the reason
/// names that file.
void a_broken_table_names_its_file() {
    const fs::path root =
        fs::temp_directory_path() /
        ("oa-tak-broken-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    write_kingdoms_pack(root / "fr-xa", "[\n");
    std::vector<std::unique_ptr<LoadedLanguagePack>> refused;
    const std::string reason = logged_errors([&] {
        oa::app::read_language_packs_for(root, refused, nullptr, "kingdoms");
    });
    OA_CHECK(refused.empty());
    OA_CHECK(reason.find("text.tdf") != std::string::npos);
    fs::remove_all(root, error);
}

/// Folders are offered in name order. This disk lists m-pack before c-pack;
/// the reader still offers c-pack first.
void packs_are_offered_in_name_order() {
    const fs::path root =
        fs::temp_directory_path() /
        ("oa-tak-order-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    write_kingdoms_pack(root / "m-pack", "");
    write_kingdoms_pack(root / "c-pack", "");
    std::vector<std::unique_ptr<LoadedLanguagePack>> offered;
    oa::app::read_language_packs_for(root, offered, nullptr, "kingdoms");
    OA_CHECK(offered.size() == 2);
    if (offered.size() == 2) {
        OA_CHECK(offered[0]->folder.filename() == "c-pack");
        OA_CHECK(offered[1]->folder.filename() == "m-pack");
    }
    fs::remove_all(root, error);
}

/// interface.tdf is added to the catalogue the game shows.
void the_interface_catalogue_is_read() {
    constexpr std::string_view replacement = "Question du paquet";
    const fs::path root =
        fs::temp_directory_path() /
        ("oa-tak-interface-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    const fs::path folder = root / "fr-xa";
    fs::create_directories(folder, error);
    write_file(
        folder / "language.yaml",
        "oalang: 1\ntag: fr-XA\nword: french\nsupportedGames: [\"totala\"]\n"
    );
    write_file(
        folder / "interface.tdf", "[Play the Machine]\n{\nfr=" + std::string(replacement) + ";\n}\n"
    );
    oa::data::languages::InterfaceText catalogue;
    std::vector<std::unique_ptr<LoadedLanguagePack>> offered;
    oa::app::read_language_packs_for(root, offered, &catalogue, "totala");
    OA_CHECK(offered.size() == 1);
    const oa::data::languages::Language* french = oa::data::languages::find_by_tag("fr");
    OA_CHECK(french != nullptr);
    if (french != nullptr)
        OA_CHECK(catalogue.text("Play the Machine", *french) == replacement);
    fs::remove_all(root, error);
}

/// A font link that stays in the pack is followed. One that leaves is refused,
/// and the refusal names the font and the link.
void a_font_link_stays_inside_the_pack() {
    TemporaryPack pack;
    pack.write("fonts:\n  - {file: Ridge.otf, role: letters}\n");
    const fs::path fonts = pack.root / "en-XA" / "fonts";
    fs::create_directories(fonts);
    write_file(fonts / "body.otf", "not a font\n");
    if (!oa::test::make_link("body.otf", fonts / "Ridge.otf"))
        return;
    std::vector<std::unique_ptr<LoadedLanguagePack>> present;
    oa::app::read_language_packs(pack.root, present, nullptr);
    OA_CHECK(present.size() == 1);

    TemporaryPack leaving;
    leaving.write("fonts:\n  - {file: Ridge.otf, role: letters}\n");
    const fs::path leaving_fonts = leaving.root / "en-XA" / "fonts";
    fs::create_directories(leaving_fonts);
    const fs::path outside = leaving.root / "outside.otf";
    write_file(outside, "outside font\n");
    OA_CHECK(oa::test::make_link(outside, leaving_fonts / "Ridge.otf"));
    std::vector<std::unique_ptr<LoadedLanguagePack>> refused;
    const std::string reason =
        logged_errors([&] { oa::app::read_language_packs(leaving.root, refused, nullptr); });
    OA_CHECK(refused.empty());
    OA_CHECK(reason.find("its font") != std::string::npos);
    OA_CHECK(reason.find("it is a link that leaves the pack") != std::string::npos);
}

/// interface.tdf is read through the bounded reader. A link out of the pack
/// is refused, and the file it names is not the catalogue.
void an_interface_link_stays_inside_the_pack() {
    const fs::path root =
        fs::temp_directory_path() /
        ("oa-tak-interface-link-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    const fs::path folder = root / "fr-xa";
    fs::create_directories(folder, error);
    write_file(
        folder / "language.yaml",
        "oalang: 1\ntag: fr-XA\nword: french\nsupportedGames: [\"totala\"]\n"
    );
    const fs::path outside = root / "outside.tdf";
    write_file(outside, "[Play the Machine]\n{\nfr=Outside caption;\n}\n");
    if (!oa::test::make_link(outside, folder / "interface.tdf"))
        return;
    oa::data::languages::InterfaceText catalogue;
    std::vector<std::unique_ptr<LoadedLanguagePack>> offered;
    const std::string reason = logged_errors([&] {
        oa::app::read_language_packs_for(root, offered, &catalogue, "totala");
    });
    OA_CHECK(reason.find("it is a link that leaves the pack") != std::string::npos);
    const oa::data::languages::Language* french = oa::data::languages::find_by_tag("fr");
    OA_CHECK(french != nullptr);
    if (french != nullptr)
        OA_CHECK(catalogue.text("Play the Machine", *french) != "Outside caption");
    fs::remove_all(root, error);
}

/// The pseudo pack's manifest is the registry entry of an installed language.
void the_pseudo_pack_adds_its_language() {
    std::vector<std::unique_ptr<LoadedLanguagePack>> packs;
    oa::app::read_language_packs(packs_folder, packs, nullptr);
    const auto entries = oa::app::installed_entries({&packs});
    OA_CHECK(entries.size() == 1);
    if (entries.empty())
        return;
    OA_CHECK(entries.front().tag == "en-XA");
    OA_CHECK(entries.front().word == "Pseudo");
}

/// A language's own faces come first, each once and no more than a stack
/// holds; the warm-up is the first pack's that has one.
void the_shown_packs_fonts_are_gathered_in_order() {
    using oa::platform::text_font::FaceRole;
    TemporaryPack folder;
    const fs::path one = folder.root / "en-XA", two = folder.root / "fr-XA";
    fs::create_directories(one / "fonts");
    fs::create_directories(two / "fonts");
    for (const char* name : {"A.otf", "B.otf", "C.otf"}) {
        write_file(one / "fonts" / name, "not a font");
        write_file(two / "fonts" / name, "not a font");
    }
    folder.write(
        "fonts:\n  - {file: A.otf, role: letters}\n  - {file: B.otf, role: ideographs}\n"
        "  - {file: C.otf, role: letters}\n"
    );
    write_file(two / "warm.txt", "warm");
    write_file(
        two / "language.yaml",
        "oalang: 1\ntag: fr-XA\nword: french\nwarmup: warm.txt\nfonts:\n"
        "  - {file: B.otf, role: letters}\n  - {file: A.otf, role: letters}\n"
    );
    std::vector<std::unique_ptr<LoadedLanguagePack>> packs;
    oa::app::read_language_packs(folder.root, packs, nullptr);
    OA_CHECK(packs.size() == 2);
    if (packs.size() != 2)
        return;
    const LoadedLanguagePack* shown[]{packs[0].get(), nullptr, packs[1].get(), packs[0].get()};
    oa::app::LanguageFonts fonts;
    const auto said = logged_errors([&] { fonts = oa::app::gather_language_fonts(shown); });
    OA_CHECK(fonts.warmup == "warm");
    OA_CHECK(fonts.files.size() == oa::platform::text_font::most_pack_faces);
    if (fonts.files.size() == 4) {
        OA_CHECK(fonts.files[0].file == one / "fonts" / "A.otf");
        OA_CHECK(fonts.files[1].file == one / "fonts" / "B.otf");
        OA_CHECK(fonts.files[1].role == FaceRole::ideographs);
        OA_CHECK(fonts.files[2].file == one / "fonts" / "C.otf");
        OA_CHECK(fonts.files[3].file == two / "fonts" / "B.otf");
    }
    // The fifth is named and left out; none is named twice.
    OA_CHECK(said.find("left out") != std::string::npos);
    OA_CHECK(said.find("A.otf") != std::string::npos);
    OA_CHECK(said.find("B.otf") == std::string::npos);

    OA_CHECK(oa::app::same_fonts(fonts, fonts));
    auto other = fonts;
    other.warmup.clear();
    OA_CHECK(!oa::app::same_fonts(fonts, other));
    other = fonts;
    other.files.pop_back();
    OA_CHECK(!oa::app::same_fonts(fonts, other));
    other = fonts;
    other.files[0].role = FaceRole::ideographs;
    OA_CHECK(!oa::app::same_fonts(fonts, other));
}

/// Only Chinese, Japanese and Korean have a least size.
void ideographs_have_a_least_size() {
    using oa::platform::text_font::least_cjk_language_pixel_size;
    for (const auto* language : oa::data::languages::known_languages()) {
        const std::string_view tag = language->tag;
        const bool ideographs = tag.starts_with("zh") || tag == "ja" || tag == "ko";
        OA_CHECK(
            oa::app::least_ideograph_size(*language) ==
            (ideographs ? least_cjk_language_pixel_size : 0)
        );
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr
            << "usage: oa-app-language-packs-test <folder holding the pseudo-language's pack>\n";
        return 2;
    }
    packs_folder = argv[1];
    own_briefing_is_read();
    other_paths_are_not_answered();
    the_pseudo_pack_reads_its_warmup();
    a_missing_font_leaves_the_pack_out();
    a_font_link_stays_inside_the_pack();
    an_interface_link_stays_inside_the_pack();
    a_long_warm_up_is_refused();
    a_warm_up_that_is_not_utf8_is_refused();
    a_staging_folder_is_not_read();
    the_pseudo_pack_adds_its_language();
    a_pack_for_the_other_game_is_left_out();
    the_pack_lists_six_tables();
    a_table_at_the_size_limit_is_read();
    a_table_that_cannot_be_opened_is_left_out();
    a_broken_table_names_its_file();
    packs_are_offered_in_name_order();
    the_interface_catalogue_is_read();
    the_shown_packs_fonts_are_gathered_in_order();
    ideographs_have_a_least_size();
    return oa::test::check_exit_status();
}
