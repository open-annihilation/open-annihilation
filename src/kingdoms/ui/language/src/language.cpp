// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The language a Kingdoms game shows. The shared registry says which
// languages exist. This game shows the ones this build can draw: in its own
// fonts, or in the modern fonts and a pack's.

#include "oa/kingdoms/ui/language.hpp"

#include "oa/base/text.hpp"
#include "oa/base/text/encoding.hpp"
#include "oa/data/languages.hpp"
#include "oa/data/languages/language_pack.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/locale.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace oa::kingdoms::ui::language {
namespace {

constexpr std::size_t kLimit = 8;

struct Row {
    char word[16]{};
    bool any{false};
    bool all{false};
    char line[96]{};
};

Row g_rows[kLimit]{};
std::size_t g_count = 0;
bool g_ready = false;
char g_word[64] = "english";
oa::kingdoms::data::languages::TranslationTable g_shared{};

/// One bound pack's Kingdoms texts and speech line, copied so the pack's
/// own storage can go away after bind_packs. Text is in the game's code page,
/// or in UTF-8 when the modern fonts draw it.
struct BoundPack {
    bool modern{};
    std::string word;
    std::string folder;
    std::map<std::string, std::string, std::less<>> texts;
    std::string speech;
    std::map<std::string, std::string, std::less<>> files;
};

std::vector<BoundPack> g_bound;
/// Lowered pack words. A deque keeps each c_str stable when another is added.
std::deque<std::string> g_pack_words;

/// The campaign reader keeps a briefing only up to this many bytes.
constexpr std::size_t most_file_bytes = 16u * 1024u * 1024u;

/// The pack's word. A different type from the asked word, so the two cannot
/// be exchanged.
struct PackWord {
    std::string_view text;
};

bool same_word(PackWord left, std::string_view right) noexcept {
    return base::text::iequals(left.text, right);
}

const char* pack_wording(std::string_view word, std::string_view id) noexcept {
    for (const BoundPack& pack : g_bound) {
        if (!same_word(PackWord{pack.word}, word))
            continue;
        const auto found = pack.texts.find(id);
        if (found != pack.texts.end())
            return found->second.c_str();
    }
    return nullptr;
}

const char* pack_speech(std::string_view word) noexcept {
    for (const BoundPack& pack : g_bound) {
        if (!same_word(PackWord{pack.word}, word) || pack.speech.empty())
            continue;
        return pack.speech.c_str();
    }
    return nullptr;
}

char folded(char letter) noexcept {
    if (letter >= 'A' && letter <= 'Z')
        return static_cast<char>(letter - 'A' + 'a');
    return letter;
}

void copy_text(char* dest, std::size_t size, std::string_view text) noexcept {
    const std::size_t count = text.size() < size - 1 ? text.size() : size - 1;
    if (count != 0)
        std::memcpy(dest, text.data(), count);
    dest[count] = '\0';
}

void set_line(Row& row, std::string_view text) noexcept {
    copy_text(row.line, sizeof row.line, text);
}

void ensure() noexcept;

const Row* row_for(const oa::data::languages::Language* language) noexcept {
    ensure();
    if (language == nullptr)
        return nullptr;
    for (std::size_t index = 0; index < g_count; ++index) {
        if (oa::data::languages::find_by_game_name(g_rows[index].word) == language)
            return &g_rows[index];
    }
    return nullptr;
}

void ensure() noexcept {
    if (g_ready)
        return;
    g_ready = true;
    g_count = 0;
    for (const oa::data::languages::Language* language : oa::data::languages::known_languages()) {
        if (language == nullptr || !oa::data::languages::game_font_language(*language) ||
            g_count >= kLimit)
            continue;
        Row& row = g_rows[g_count];
        copy_text(row.word, sizeof row.word, language->game_name);
        for (char* letter = row.word; *letter != '\0'; ++letter)
            *letter = folded(*letter);
        const bool english = language->tag == "en";
        row.any = english;
        row.all = english;
        set_line(row, oa::data::languages::english().endonym);
        ++g_count;
    }
}

bool can_show(const oa::data::languages::Language& language) noexcept;
const char* shown_word(const oa::data::languages::Language& language) noexcept;

const char* system_word() noexcept {
    const auto& system =
        oa::data::languages::preferred_language(oa::platform::locale::preferred_locales());
    if (can_show(system))
        if (const char* word = shown_word(system))
            return word;
    if (const oa::data::languages::Language* english =
            oa::data::languages::find_by_game_name("english")) {
        if (const Row* row = row_for(english))
            return row->word;
    }
    return "english";
}

bool wav_name(std::string_view name) noexcept {
    const auto slash = name.find_last_of("\\/");
    if (slash != std::string_view::npos)
        name.remove_prefix(slash + 1);
    const auto dot = name.rfind('.');
    if (dot == std::string_view::npos)
        return false;
    return base::text::iequals(name.substr(dot), ".wav");
}

std::string file_key(std::string_view name) {
    const auto slash = name.find_last_of("\\/");
    if (slash != std::string_view::npos)
        name.remove_prefix(slash + 1);
    std::string key(name);
    for (char& letter : key)
        letter = folded(letter);
    return key;
}

std::set<std::string> wavs(const oa::AssetStore& store, const std::string& pattern) {
    std::set<std::string> names;
    for (const oa::FoundEntry& entry : store.find(pattern)) {
        if (!entry.directory && wav_name(entry.name))
            names.insert(file_key(entry.name));
    }
    return names;
}

bool can_show(const oa::data::languages::Language& language) noexcept {
    return oa::data::languages::playable(language);
}

const char* remember_word(std::string_view word) noexcept {
    try {
        std::string lowered(word);
        for (char& letter : lowered)
            letter = folded(letter);
        for (const std::string& stored : g_pack_words)
            if (stored == lowered)
                return stored.c_str();
        g_pack_words.push_back(std::move(lowered));
        return g_pack_words.back().c_str();
    } catch (...) {
        return nullptr;
    }
}

const char* shown_word(const oa::data::languages::Language& language) noexcept {
    if (const Row* row = row_for(&language))
        return row->word;
    return remember_word(language.game_name);
}

std::string code_point_name(char32_t character) {
    const int digits = character > 0xFFFF ? 6 : 4;
    std::string name = "U+";
    for (int shift = (digits - 1) * 4; shift >= 0; shift -= 4) {
        const unsigned part = (static_cast<unsigned>(character) >> shift) & 0xFU;
        name.push_back(static_cast<char>(part < 10 ? '0' + part : 'A' + part - 10));
    }
    return name;
}

bool to_code_page(std::string_view text, std::string& bytes, std::string& failure) {
    bytes.clear();
    bytes.reserve(text.size());
    for (std::size_t at = 0; at < text.size();) {
        const auto lead = static_cast<unsigned char>(text[at]);
        if (lead < 0x80) {
            bytes.push_back(static_cast<char>(lead));
            ++at;
            continue;
        }
        char32_t character;
        const std::size_t length = base::text::utf8_sequence(text.substr(at), character);
        if (length == 0) {
            failure = "it is not UTF-8";
            return false;
        }
        const auto byte = code_page_byte(character);
        if (!byte) {
            failure = code_point_name(character) + " has no code-page form";
            return false;
        }
        bytes.push_back(static_cast<char>(*byte));
        at += length;
    }
    return true;
}

bool relative_path(std::string_view path, std::filesystem::path& relative) {
    if (path.empty() || path.front() == '/' || path.front() == '\\')
        return false;
    relative.clear();
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t end = std::min(path.find_first_of("/\\", start), path.size());
        const std::string_view part = path.substr(start, end - start);
        // "." and ".." stay out. An empty part is a doubled or trailing separator.
        if (part.empty() || part == "." || part == "..")
            return false;
        relative /= std::string(part);
        if (end == path.size())
            break;
        start = end + 1;
    }
    return !relative.empty();
}

/// Puts a pack's text in the form it is drawn from: the code page, or UTF-8 as
/// it is for a pack the modern fonts draw.
bool to_drawn_text(bool modern, std::string_view text, std::string& drawn, std::string& failure) {
    if (!modern)
        return to_code_page(text, drawn, failure);
    for (std::string_view rest = text; !rest.empty();) {
        char32_t character{};
        const std::size_t bytes = static_cast<unsigned char>(rest.front()) < 0x80
                                      ? 1
                                      : base::text::utf8_sequence(rest, character);
        if (bytes == 0) {
            failure = "it is not UTF-8";
            return false;
        }
        rest.remove_prefix(bytes);
    }
    drawn = text;
    return true;
}

/// Finds the part of a pack's path in a folder. The game's files are found whatever the case
/// of their letters, so a pack's are too; the exact name comes first.
std::filesystem::path
find_part(const std::filesystem::path& folder, const std::filesystem::path& part) {
    namespace fs = std::filesystem;
    std::error_code error;
    if (fs::exists(folder / part, error))
        return folder / part;
    const std::string wanted = oa::platform::path_to_utf8(part);
    for (fs::directory_iterator entry(folder, error), end; !error && entry != end;
         entry.increment(error))
        if (base::text::iequals(oa::platform::path_to_utf8(entry->path().filename()), wanted))
            return entry->path();
    return {};
}

/// Finds a file or folder under a pack's files/; empty when it has none, or when a link on
/// the way leaves the pack.
std::filesystem::path find_replaced(const BoundPack& pack, std::string_view path) {
    namespace fs = std::filesystem;
    fs::path relative;
    if (pack.folder.empty() || !relative_path(path, relative))
        return {};
    const fs::path root = oa::platform::path_from_utf8(pack.folder);
    fs::path found = root / std::string(oa::data::languages::pack_files_folder);
    for (const auto& part : relative) {
        found = find_part(found, part);
        if (found.empty())
            return {};
        std::string failure;
        if (oa::data::languages::leaves_pack(found, root, failure)) {
            std::cerr << "open-annihilation: the language pack " << pack.folder
                      << " was not read: " << failure << '\n';
            return {};
        }
    }
    return found;
}

std::string read_replaced_file(const BoundPack& pack, std::string_view path) {
    namespace fs = std::filesystem;
    const fs::path file = find_replaced(pack, path);
    std::string failure;
    std::error_code error;
    if (!fs::is_regular_file(file, error) || error)
        return {};
    const auto size = fs::file_size(file, error);
    if (error || size > most_file_bytes)
        return {};
    std::ifstream input(file, std::ios::binary);
    std::string bytes{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    if (!input && !input.eof())
        return {};
    std::string coded;
    if (!to_drawn_text(pack.modern, bytes, coded, failure))
        return {};
    return coded;
}

std::optional<BoundPack> make_bound(
    const oa::data::languages::LanguagePack& pack, const std::string& folder, std::string& failure
) {
    BoundPack bound;
    bound.modern = pack.manifest().needs != oa::data::languages::TextNeeds::game_fonts;
    bound.word = pack.manifest().word;
    bound.folder = folder;
    for (const auto& [id, text] : pack.kingdoms_texts()) {
        std::string coded;
        if (!to_drawn_text(bound.modern, text, coded, failure))
            return std::nullopt;
        bound.texts.emplace(id, std::move(coded));
    }
    if (const std::string* line = pack.speech_line()) {
        if (!to_drawn_text(bound.modern, *line, bound.speech, failure))
            return std::nullopt;
    }
    return bound;
}

const char* pack_text_hook(const char* id) noexcept {
    if (id == nullptr)
        return nullptr;
    return pack_wording(g_word, id);
}

const char* installation_file_word(const char* word) noexcept {
    if (word == nullptr || word[0] == '\0')
        return nullptr;
    const oa::data::languages::Language* language = oa::data::languages::find_by_game_name(word);
    if (language == nullptr || oa::data::languages::game_font_language(*language))
        return nullptr;
    const auto chain = oa::data::languages::fallback_chain(*language);
    for (const oa::data::languages::Language* fallback : chain.view()) {
        if (fallback != nullptr && fallback != language &&
            oa::data::languages::game_font_language(*fallback))
            return remember_word(fallback->game_name);
    }
    return nullptr;
}

void arm_catalogue() noexcept {
    oa::kingdoms::data::languages::set_catalogue_hooks(pack_text_hook, installation_file_word);
}

} // namespace

std::optional<unsigned char> code_page_byte(char32_t character) noexcept {
    return base::text::code_page_byte(character);
}

const char* command_word(std::string_view word) noexcept {
    if (word.empty())
        return nullptr;
    const oa::data::languages::Language* language = oa::data::languages::find_by_game_name(word);
    if (language == nullptr || !can_show(*language))
        return nullptr;
    return shown_word(*language);
}

bool destination_keeps(const char* choice, bool kingdoms) noexcept {
    if (choice == nullptr || choice[0] == '\0' || oa::data::languages::names_system(choice))
        return true;
    if (!kingdoms)
        return true;
    if (command_word(choice) != nullptr)
        return true;
    const oa::data::languages::Language* language = oa::data::languages::find_by_tag(choice);
    return language != nullptr && can_show(*language);
}

const char* resolve_run(const char* command, const char* shared, const char* stored) noexcept {
    if (const char* word = command_word(command == nullptr ? std::string_view{} : command))
        return word;
    if (shared != nullptr && shared[0] != '\0' && destination_keeps(shared, true)) {
        if (oa::data::languages::names_system(shared))
            return system_word();
        if (const char* word = command_word(shared))
            return word;
        if (const oa::data::languages::Language* language =
                oa::data::languages::find_by_tag(shared)) {
            if (can_show(*language))
                if (const char* word = shown_word(*language))
                    return word;
        }
    }
    if (const char* word = command_word(stored == nullptr ? std::string_view{} : stored))
        return word;
    if (const oa::data::languages::Language* english =
            oa::data::languages::find_by_game_name("english")) {
        if (const Row* row = row_for(english))
            return row->word;
    }
    return "english";
}

const char* speech_line(const char* interface_word) noexcept {
    const std::string_view asked = interface_word == nullptr ? std::string_view{} : interface_word;
    if (const char* packed = pack_speech(asked))
        return packed;
    const oa::data::languages::Language* language = oa::data::languages::find_by_game_name(asked);
    const Row* shown = row_for(language);
    if (shown == nullptr || shown->line[0] == '\0')
        return "English";
    return shown->line;
}

bool speech_present(const char* interface_word) noexcept {
    const oa::data::languages::Language* language = oa::data::languages::find_by_game_name(
        interface_word == nullptr ? std::string_view{} : interface_word
    );
    const Row* shown = row_for(language);
    if (shown == nullptr)
        return false;
    return shown->any;
}

void scan_speech(const oa::AssetStore& store) {
    ensure();
    const std::set<std::string> base = wavs(store, "sounds\\*.*");
    const std::string_view english_line = oa::data::languages::english().endonym;
    for (std::size_t index = 0; index < g_count; ++index) {
        Row& row = g_rows[index];
        const oa::data::languages::Language* language =
            oa::data::languages::find_by_game_name(row.word);
        if (language == nullptr)
            continue;
        if (language->tag == "en") {
            row.any = true;
            row.all = true;
            set_line(row, language->endonym);
            continue;
        }
        if (base.empty()) {
            row.any = false;
            row.all = false;
            set_line(row, english_line);
            continue;
        }
        const std::set<std::string> folder =
            wavs(store, std::string("sounds-") + row.word + "\\*.*");
        row.any = false;
        row.all = true;
        for (const std::string& name : base) {
            if (folder.contains(name))
                row.any = true;
            else
                row.all = false;
        }
        if (row.all)
            set_line(row, language->endonym);
        else if (row.any) {
            std::string phrase(language->endonym);
            phrase += "; the rest is English";
            set_line(row, phrase);
        } else
            set_line(row, english_line);
    }
}

const char*
wording(const oa::kingdoms::data::languages::TranslationTable* table, const char* source) noexcept {
    if (source == nullptr)
        return nullptr;
    if (const char* packed = pack_wording(g_word, source))
        return packed;
    const oa::kingdoms::data::languages::TranslationTable* used = nullptr;
    if (table != nullptr && table->count > 0)
        used = table;
    else if (g_shared.count > 0)
        used = &g_shared;
    if (used == nullptr)
        return source;
    return oa::kingdoms::data::languages::translate(used, source);
}

void bind_files(const oa::AssetStore* store) {
    oa::kingdoms::data::languages::translation_table_free(&g_shared);
    if (store == nullptr)
        return;
    if (!oa::kingdoms::data::languages::load_translation_table(&g_shared, *store, g_word))
        throw std::runtime_error("Could not read the interface language.");
}

void bind_word(const char* interface_word) noexcept {
    const char* word =
        command_word(interface_word == nullptr ? std::string_view{} : interface_word);
    if (word == nullptr) {
        if (const oa::data::languages::Language* english =
                oa::data::languages::find_by_game_name("english")) {
            if (const Row* row = row_for(english))
                word = row->word;
        }
        if (word == nullptr)
            word = "english";
    }
    std::size_t length = 0;
    while (word[length] != '\0' && length + 1 < sizeof g_word) {
        g_word[length] = word[length];
        ++length;
    }
    g_word[length] = '\0';
    arm_catalogue();
}

const char* active_word() noexcept {
    return g_word;
}

std::string pack_refusal(const oa::data::languages::LanguagePack& pack) {
    std::string failure;
    if (!make_bound(pack, {}, failure))
        return failure;
    return {};
}

void bind_packs(
    std::span<const oa::data::languages::LanguagePack*> packs, std::span<const std::string> folders
) {
    g_bound.clear();
    for (std::size_t index = 0; index < packs.size(); ++index) {
        const oa::data::languages::LanguagePack* pack = packs[index];
        if (pack == nullptr)
            continue;
        const std::string folder = index < folders.size() ? folders[index] : std::string{};
        std::string failure;
        if (std::optional<BoundPack> bound = make_bound(*pack, folder, failure))
            g_bound.push_back(std::move(*bound));
    }
    arm_catalogue();
}

const char* file_text(std::string_view path) {
    for (BoundPack& pack : g_bound) {
        if (!same_word(PackWord{pack.word}, g_word) || pack.folder.empty())
            continue;
        auto found = pack.files.find(path);
        if (found == pack.files.end())
            found = pack.files.emplace(std::string(path), read_replaced_file(pack, path)).first;
        if (!found->second.empty())
            return found->second.c_str();
    }
    return nullptr;
}

std::string map_text_file(std::string_view name) {
    std::string installed = "maps/" + std::string(name) + ".txt";
    std::string packaged = "kmap/" + std::string(name) + ".txt";
    return file_text(installed) == nullptr && file_text(packaged) != nullptr ? packaged : installed;
}

std::vector<ReplacedFile> replaced_files(std::string_view folder) {
    namespace fs = std::filesystem;
    std::vector<ReplacedFile> files;
    for (const BoundPack& pack : g_bound) {
        if (!same_word(PackWord{pack.word}, g_word))
            continue;
        const fs::path from = find_replaced(pack, folder);
        if (from.empty())
            continue;
        const fs::path root = oa::platform::path_from_utf8(pack.folder);
        std::error_code error;
        for (fs::recursive_directory_iterator entry(from, error), end; !error && entry != end;
             entry.increment(error)) {
            std::string failure;
            if (!entry->is_regular_file(error) ||
                oa::data::languages::leaves_pack(entry->path(), root, failure))
                continue;
            const auto name =
                oa::platform::path_to_generic_utf8(entry->path().lexically_relative(from));
            const bool earlier = std::ranges::any_of(files, [&](const ReplacedFile& file) {
                return base::text::iequals(file.name, name);
            });
            if (!earlier)
                files.push_back({name, entry->path()});
        }
    }
    std::ranges::sort(files, {}, &ReplacedFile::name);
    return files;
}

bool modern_fonts_shown() noexcept {
    return std::any_of(g_bound.begin(), g_bound.end(), [](const BoundPack& pack) {
        return pack.modern && !pack.texts.empty() && same_word(PackWord{pack.word}, g_word);
    });
}

bool pack_active() noexcept {
    for (const BoundPack& pack : g_bound)
        if (same_word(PackWord{pack.word}, g_word))
            return true;
    return false;
}

} // namespace oa::kingdoms::ui::language
