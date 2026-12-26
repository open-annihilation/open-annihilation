// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/language_packs.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/platform/text_font.hpp"

#include <algorithm>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <system_error>

namespace oa::app {

namespace {

namespace fs = std::filesystem;
namespace languages = oa::data::languages;
using oa::platform::path_from_utf8;
using oa::platform::path_to_utf8;

/// Lowers the ASCII letters of a text.
///
/// @param text the text
/// @return the text, A to Z lowered
std::string lowered(std::string_view text) {
    std::string folded(text);
    for (char& letter : folded)
        if (letter >= 'A' && letter <= 'Z')
            letter = static_cast<char>(letter - 'A' + 'a');
    return folded;
}

/// Reads a file of at most a number of bytes.
///
/// A file that leaves_pack places outside `root` is not read.
///
/// @param root the pack folder the file must stay inside
/// @param file the file
/// @param most_bytes the most bytes read
/// @param[out] failure why it was not read, when it is there
/// @return its bytes; nothing when it is not there, is larger, leaves the
///     pack or does not read
std::optional<std::string> read_bounded(
    const fs::path& root, const fs::path& file, std::size_t most_bytes, std::string& failure
) {
    if (languages::leaves_pack(file, root, failure))
        return std::nullopt;
    std::error_code error;
    if (!fs::is_regular_file(file, error))
        return std::nullopt;
    const auto size = fs::file_size(file, error);
    if (error || size > most_bytes) {
        failure = "it is larger than " + std::to_string(most_bytes) + " bytes";
        return std::nullopt;
    }
    std::ifstream input(file, std::ios::binary);
    std::string text{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    if (!input && !input.eof()) {
        failure = "it does not read";
        return std::nullopt;
    }
    return text;
}

/// Finishes a pack whose manifest and tables are already read: its
/// interface text, its font files and its warm-up text.
///
/// @param offered the pack and its folder
/// @param[out] interface_text its interface.tdf; empty without one
/// @param[out] failure why the pack was left out
/// @return the pack; null when it is left out
std::unique_ptr<LoadedLanguagePack> finish_pack(
    languages::OfferedLanguagePack offered, std::string& interface_text, std::string& failure
) {
    auto loaded = std::make_unique<LoadedLanguagePack>(
        LoadedLanguagePack{std::move(offered.pack), std::move(offered.folder)}
    );
    const fs::path& folder = loaded->folder;
    std::string interface_failure;
    if (const auto text = read_bounded(
            folder,
            folder / path_from_utf8(languages::pack_interface_file),
            languages::most_catalogue_bytes,
            interface_failure
        ))
        interface_text = *text;
    else if (!interface_failure.empty()) {
        failure = std::string(languages::pack_interface_file) + ": " + interface_failure;
        return nullptr;
    }
    for (const languages::PackFont& font : loaded->pack.manifest().fonts) {
        const fs::path file =
            folder / path_from_utf8(languages::pack_fonts_folder) / path_from_utf8(font.file);
        std::string link_failure;
        if (languages::leaves_pack(file, folder, link_failure)) {
            failure = "its font " + font.file + " " + link_failure;
            return nullptr;
        }
        std::error_code missing;
        if (!fs::is_regular_file(file, missing)) {
            failure = "its font " + font.file + " is not a file";
            return nullptr;
        }
    }
    if (!loaded->pack.manifest().warmup.empty()) {
        const fs::path file = folder / path_from_utf8(loaded->pack.manifest().warmup);
        std::string warmup_failure;
        const auto text = read_bounded(folder, file, languages::most_warmup_bytes, warmup_failure);
        if (!text) {
            failure = warmup_failure.empty() ? "its warm-up file is missing"
                                             : "its warm-up file " + warmup_failure;
            return nullptr;
        }
        if (!oa::platform::text_font::decode_utf8(*text)) {
            failure = "its warm-up file is not UTF-8";
            return nullptr;
        }
        loaded->warmup = *text;
    }
    return loaded;
}

/// Finds an entry of a folder by its name, the same name first, else one
/// that differs only in the case of its ASCII letters.
///
/// @param folder the folder
/// @param name the name
/// @return the entry; empty when there is none
fs::path entry_named(const fs::path& folder, std::string_view name) {
    std::error_code error;
    const fs::path same = folder / path_from_utf8(name);
    if (fs::exists(same, error))
        return same;
    const std::string wanted = lowered(name);
    for (fs::directory_iterator entry(folder, error), end; !error && entry != end;
         entry.increment(error))
        if (lowered(path_to_utf8(entry->path().filename())) == wanted)
            return entry->path();
    return {};
}

} // namespace

void read_language_packs(
    const fs::path& root,
    std::vector<std::unique_ptr<LoadedLanguagePack>>& packs,
    languages::InterfaceText* catalogue
) {
    read_language_packs_for(root, packs, catalogue, oa::platform::game_in_play().id);
}

void read_language_packs_for(
    const fs::path& root,
    std::vector<std::unique_ptr<LoadedLanguagePack>>& packs,
    languages::InterfaceText* catalogue,
    std::string_view game_id,
    const std::function<std::string(const languages::LanguagePack&)>& refuse
) {
    // Fonts, the warm-up text and the interface text are checked here: they
    // are what this game loads from a pack beyond the tables the shared
    // reader already accepted.
    const fs::path folders[]{root};
    languages::offer_language_packs(
        folders, game_id, [&](languages::OfferedLanguagePack offered, std::string& failure) {
            if (refuse)
                failure = refuse(offered.pack);
            if (!failure.empty())
                return false;
            std::string interface_text;
            auto pack = finish_pack(std::move(offered), interface_text, failure);
            if (pack == nullptr)
                return false;
            // A catalogue that is not there still has to refuse a file it
            // would not read, so a bad interface.tdf leaves the pack out
            // either way.
            languages::InterfaceText scratch;
            languages::InterfaceText* target = catalogue != nullptr ? catalogue : &scratch;
            if (!interface_text.empty() && !target->add(interface_text, &failure))
                return false;
            pack->has_interface = !interface_text.empty();
            packs.push_back(std::move(pack));
            return true;
        }
    );
}

std::vector<languages::LanguageEntry> installed_entries(
    std::initializer_list<const std::vector<std::unique_ptr<LoadedLanguagePack>>*> packs
) {
    std::vector<languages::LanguageEntry> entries;
    for (const auto* group : packs) {
        if (group == nullptr)
            continue;
        for (const auto& loaded : *group)
            if (loaded != nullptr)
                entries.push_back(languages::entry_of(loaded->pack.manifest()));
    }
    return entries;
}

void add_pack_interface_text(const fs::path& folder, languages::InterfaceText& catalogue) {
    std::string failure;
    const auto text = read_bounded(
        folder,
        folder / path_from_utf8(languages::pack_interface_file),
        languages::most_catalogue_bytes,
        failure
    );
    if (text && (text->empty() || catalogue.add(*text, &failure)))
        return;
    if (!failure.empty())
        std::cerr << "open-annihilation: the language pack " << path_to_utf8(folder)
                  << " interface was not read: " << failure << '\n';
}

void add_pack_interface_texts(
    const std::vector<std::unique_ptr<LoadedLanguagePack>>& packs,
    languages::InterfaceText& catalogue
) {
    for (const auto& loaded : packs)
        if (loaded != nullptr)
            add_pack_interface_text(loaded->folder, catalogue);
}

std::optional<std::string>
read_pack_file(const fs::path& pack_root, const fs::path& file, std::string& failure) {
    auto bytes = read_bounded(pack_root, file, oa::formats::tdf::max_input_bytes, failure);
    if (!bytes && failure.empty())
        failure = "it is not there";
    return bytes;
}

std::vector<PackFontFile> pack_fonts(const LoadedLanguagePack& pack) {
    std::vector<PackFontFile> fonts;
    const languages::PackManifest& manifest = pack.pack.manifest();
    fonts.reserve(manifest.fonts.size());
    for (const languages::PackFont& font : manifest.fonts) {
        PackFontFile listed;
        listed.file =
            pack.folder / path_from_utf8(languages::pack_fonts_folder) / path_from_utf8(font.file);
        listed.role = font.role == languages::PackFontRole::letters
                          ? oa::platform::text_font::FaceRole::letters
                          : oa::platform::text_font::FaceRole::ideographs;
        fonts.push_back(std::move(listed));
    }
    return fonts;
}

bool same_fonts(const LanguageFonts& left, const LanguageFonts& right) {
    return left.warmup == right.warmup &&
           std::equal(
               left.files.begin(),
               left.files.end(),
               right.files.begin(),
               right.files.end(),
               [](const PackFontFile& one, const PackFontFile& other) {
                   return one.file == other.file && one.role == other.role;
               }
           );
}

LanguageFonts gather_language_fonts(std::span<const LoadedLanguagePack* const> packs) {
    LanguageFonts gathered;
    std::vector<std::string> left_out;
    for (const LoadedLanguagePack* pack : packs) {
        if (pack == nullptr)
            continue;
        if (gathered.warmup.empty())
            gathered.warmup = pack->warmup;
        for (PackFontFile& font : pack_fonts(*pack)) {
            const bool held = std::any_of(
                gathered.files.begin(), gathered.files.end(), [&font](const PackFontFile& have) {
                    return have.file == font.file;
                }
            );
            if (held)
                continue;
            if (gathered.files.size() >= oa::platform::text_font::most_pack_faces)
                left_out.push_back(path_to_utf8(font.file));
            else
                gathered.files.push_back(std::move(font));
        }
    }
    if (!left_out.empty()) {
        std::cerr << "open-annihilation: language fonts left out:";
        for (const std::string& path : left_out)
            std::cerr << ' ' << path;
        std::cerr << '\n';
    }
    return gathered;
}

void put_language_fonts(oa::platform::text_font::FontStack& stack, const LanguageFonts& fonts) {
    stack.remove_pack_faces();
    for (const PackFontFile& font : fonts.files)
        if (!stack.add_face(font.file, font.role))
            std::cerr << "open-annihilation: the language font " << path_to_utf8(font.file)
                      << " did not open\n";
}

int32_t least_ideograph_size(const languages::Language& language) noexcept {
    const std::string_view tag = language.tag;
    for (const std::string_view primary : {"zh", "ja", "ko"})
        if (tag.substr(0, 2) == primary && (tag.size() == 2 || tag[2] == '-'))
            return oa::platform::text_font::least_cjk_language_pixel_size;
    return 0;
}

fs::path language_pack_file(const LoadedLanguagePack& pack, std::string_view path) {
    // Only files under a language folder of the pack's word, at any depth:
    // .../<folder>-<word>/..., as camps/briefs-Chinese/<briefing>.
    std::vector<std::string_view> names;
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t end = std::min(path.find_first_of("/\\", start), path.size());
        if (end > start)
            names.push_back(path.substr(start, end - start));
        start = end + 1;
    }
    if (names.size() < 2)
        return {};
    const std::string suffix = '-' + lowered(pack.pack.manifest().word);
    const auto language_folder = [&suffix](std::string_view name) {
        const std::string folder = lowered(name);
        return folder.size() > suffix.size() && folder.ends_with(suffix);
    };
    if (std::none_of(names.begin(), names.end() - 1, language_folder))
        return {};
    fs::path found = pack.folder / path_from_utf8(languages::pack_files_folder);
    for (const std::string_view name : names) {
        if (name == "." || name == "..")
            return {};
        found = entry_named(found, name);
        if (found.empty())
            return {};
    }
    std::error_code error;
    return fs::is_regular_file(found, error) ? found : fs::path{};
}

} // namespace oa::app
