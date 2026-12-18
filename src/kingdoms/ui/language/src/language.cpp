// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The language a Kingdoms game shows. The shared registry says which
// languages exist. This game shows the ones its own fonts can draw.

#include "oa/kingdoms/ui/language.hpp"

#include "oa/data/languages.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/platform/locale.hpp"

#include <cstring>
#include <set>
#include <stdexcept>
#include <string>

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

char folded(char letter) noexcept {
    if (letter >= 'A' && letter <= 'Z')
        return static_cast<char>(letter - 'A' + 'a');
    return letter;
}

bool names_system(std::string_view choice) noexcept {
    constexpr std::string_view token = oa::data::languages::system_choice;
    if (choice.size() != token.size())
        return false;
    for (std::size_t index = 0; index < choice.size(); ++index) {
        if (folded(choice[index]) != token[index])
            return false;
    }
    return true;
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

const char* system_word() noexcept {
    const auto& system =
        oa::data::languages::preferred_language(oa::platform::locale::preferred_locales());
    if (const Row* row = row_for(&system))
        return row->word;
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
    const std::string_view tail = name.substr(dot);
    constexpr char wav[] = ".wav";
    if (tail.size() != sizeof wav - 1)
        return false;
    for (std::size_t index = 0; index < tail.size(); ++index) {
        if (folded(tail[index]) != wav[index])
            return false;
    }
    return true;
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

} // namespace

const char* command_word(std::string_view word) noexcept {
    if (word.empty())
        return nullptr;
    const oa::data::languages::Language* language = oa::data::languages::find_by_game_name(word);
    if (language == nullptr || !oa::data::languages::game_font_language(*language))
        return nullptr;
    if (const Row* row = row_for(language))
        return row->word;
    return nullptr;
}

bool destination_keeps(const char* choice, bool kingdoms) noexcept {
    if (choice == nullptr || choice[0] == '\0' || names_system(choice))
        return true;
    if (!kingdoms)
        return true;
    if (command_word(choice) != nullptr)
        return true;
    const oa::data::languages::Language* language = oa::data::languages::find_by_tag(choice);
    return language != nullptr && oa::data::languages::game_font_language(*language);
}

const char* resolve_run(const char* command, const char* shared, const char* stored) noexcept {
    if (const char* word = command_word(command == nullptr ? std::string_view{} : command))
        return word;
    if (shared != nullptr && shared[0] != '\0' && destination_keeps(shared, true)) {
        if (names_system(shared))
            return system_word();
        if (const char* word = command_word(shared))
            return word;
        if (const oa::data::languages::Language* language =
                oa::data::languages::find_by_tag(shared)) {
            if (const Row* row = row_for(language))
                return row->word;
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
    const oa::data::languages::Language* language = oa::data::languages::find_by_game_name(
        interface_word == nullptr ? std::string_view{} : interface_word
    );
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
}

const char* active_word() noexcept {
    return g_word;
}

} // namespace oa::kingdoms::ui::language
