// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A campaign book, a definition file, and the string lists on the book screen.

#include "oa/kingdoms/data/tdf.hpp"
#include "oa/kingdoms/data/tdf/reader.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>

namespace oa::kingdoms::data::tdf::reader {
namespace {

template <typename Fn>
Fn need(Fn function, const char* name) {
    if (function == nullptr) {
        not_implemented(name);
    }
    return function;
}

uint32_t load_dword(const uint8_t* bytes) {
    uint32_t word = 0;
    std::memcpy(&word, bytes, sizeof word);
    return word;
}

void release_text(CountedText& text) {
    if (text.characters != nullptr) {
        uint8_t* share = reinterpret_cast<uint8_t*>(text.characters) - 1;
        if (*share == 0 || *share == 0xff) {
            ::operator delete(share);
        } else {
            *share = static_cast<uint8_t>(*share - 1);
        }
    }
    text.characters = nullptr;
    text.length = 0;
    text.capacity = 0;
}

bool names_match(const char* left, const char* right) {
    for (;;) {
        auto fold = [](unsigned char byte) {
            if (byte >= 'A' && byte <= 'Z') {
                return static_cast<unsigned char>(byte + 0x20);
            }
            return byte;
        };
        const unsigned char a = fold(static_cast<unsigned char>(*left++));
        const unsigned char b = fold(static_cast<unsigned char>(*right++));
        if (a != b) {
            return false;
        }
        if (a == 0) {
            return true;
        }
    }
}

constexpr int kPathChars = 256;

const char* text_or_empty(const char* text) {
    if (text == nullptr) {
        return "";
    }
    return text;
}

void append_bounded(char* destination, int capacity, int& used, const char* text) {
    int index = 0;
    while (used + 1 < capacity && text[index] != '\0') {
        destination[used] = text[index];
        used += 1;
        index += 1;
    }
    if (used < capacity) {
        destination[used] = '\0';
    }
}

void walk_every_mission(const BookLoadHooks& hooks) {
    const CampaignBook* book = need(hooks.current_book, "current_book")(hooks.context);
    const MissionPlace* mission = need(hooks.current_mission, "current_mission")(hooks.context);
    if (mission->index >= book->mission_count) {
        return;
    }
    do {
        book = need(hooks.current_book, "current_book")(hooks.context);
        need(hooks.advance_mission, "advance_mission")(hooks.context, book);
        book = need(hooks.current_book, "current_book")(hooks.context);
        mission = need(hooks.current_mission, "current_mission")(hooks.context);
    } while (mission->index < book->mission_count);
}

void walk_until_last_mission(const BookLoadHooks& hooks) {
    const CampaignBook* book = need(hooks.current_book, "current_book")(hooks.context);
    int32_t limit = book->mission_count - 1;
    const MissionPlace* mission = need(hooks.current_mission, "current_mission")(hooks.context);
    if (mission->index >= limit) {
        return;
    }
    do {
        book = need(hooks.current_book, "current_book")(hooks.context);
        need(hooks.advance_mission, "advance_mission")(hooks.context, book);
        book = need(hooks.current_book, "current_book")(hooks.context);
        limit = book->mission_count - 1;
        mission = need(hooks.current_mission, "current_mission")(hooks.context);
    } while (mission->index < limit);
}

} // namespace

uint32_t checksum_body(const uint8_t* bytes, int32_t length) noexcept {
    uint8_t sum = 0;
    uint8_t mixed = 0;
    uint8_t index_xor_sum = 0;
    uint8_t index_add_xor = 0;
    for (int32_t index = 0; index < length; ++index) {
        const uint8_t byte = bytes[index];
        const uint8_t place = static_cast<uint8_t>(index);
        sum = static_cast<uint8_t>(sum + byte);
        mixed = static_cast<uint8_t>(mixed ^ byte);
        index_xor_sum = static_cast<uint8_t>(index_xor_sum + static_cast<uint8_t>(place ^ byte));
        index_add_xor = static_cast<uint8_t>(index_add_xor ^ static_cast<uint8_t>(place + byte));
    }
    return static_cast<uint32_t>(sum) | (static_cast<uint32_t>(mixed) << 8) |
           (static_cast<uint32_t>(index_xor_sum) << 16) |
           (static_cast<uint32_t>(index_add_xor) << 24);
}

void checksum_body_and_dwords(BodyFolds& out, const uint8_t* bytes, int32_t length) noexcept {
    out = {};
    out.byte_length = static_cast<uint32_t>(length);
    if (length <= 0) {
        return;
    }
    out.byte_folds = checksum_body(bytes, length);
    const int32_t dwords = static_cast<int32_t>(static_cast<uint32_t>(length) >> 2);
    const uint8_t* cursor = bytes;
    for (int32_t index = dwords - 1; index >= 0; --index) {
        const uint32_t word = load_dword(cursor);
        cursor += 4;
        out.dword_sum += word;
        out.dword_xor ^= word;
        out.dword_index_xor_sum += word ^ static_cast<uint32_t>(index);
        out.dword_index_add_xor ^= word + static_cast<uint32_t>(index);
    }
}

void set_selected_block(SelectedBlock& block, uint32_t selected) noexcept {
    block.selected = selected;
}

uint32_t* index_cursor(const CursorRows& rows, int32_t index) noexcept {
    if (rows.rows == nullptr) {
        const auto scaled = static_cast<uintptr_t>(static_cast<uint32_t>(index) * 4u);
        return reinterpret_cast<uint32_t*>(scaled);
    }
    return rows.rows + index;
}

void release_four_strings(FourTexts& texts) noexcept {
    release_text(texts.fourth);
    release_text(texts.third);
    release_text(texts.second);
    release_text(texts.first);
}

void clear_string_list(TextList& list) noexcept {
    TextNode* sentinel = list.sentinel;
    TextNode* node = sentinel->next;
    while (node != sentinel) {
        TextNode* next = node->next;
        node->previous->next = node->next;
        node->next->previous = node->previous;
        release_four_strings(node->texts);
        ::operator delete(node);
        list.count -= 1;
        node = next;
    }
    ::operator delete(sentinel);
    list.sentinel = nullptr;
    list.count = 0;
}

void clear_nested_lists(NestedList& list) noexcept {
    NestedNode* sentinel = list.sentinel;
    NestedNode* node = sentinel->next;
    while (node != sentinel) {
        NestedNode* next = node->next;
        node->previous->next = node->next;
        node->next->previous = node->previous;
        clear_string_list(node->children);
        constexpr uint8_t release_label = 1;
        if (release_label != 0) {
            release_text(node->label);
        } else {
            node->label.characters = nullptr;
            node->label.length = 0;
            node->label.capacity = 0;
        }
        ::operator delete(node);
        list.count -= 1;
        node = next;
    }
    ::operator delete(sentinel);
    list.sentinel = nullptr;
    list.count = 0;
}

int32_t start_unit_catalogue(const CatalogueHooks& hooks) noexcept {
    need(hooks.set_loading, "set_loading")(hooks.context, 1);
    return need(hooks.start_catalogue, "start_catalogue")(hooks.context, 0, 0);
}

int32_t open_path(
    DefinitionDocument& document, const char* path, uint32_t loose, const OpenPathHooks& hooks
) noexcept {
    void* file = nullptr;
    if (static_cast<uint8_t>(loose) == 0) {
        file = need(hooks.open_archived, "open_archived")(hooks.context, path);
    } else {
        file = need(hooks.open_loose, "open_loose")(hooks.context, path);
    }
    if (file == nullptr) {
        return 0;
    }
    const int32_t size = need(hooks.file_size, "file_size")(hooks.context, file);
    int32_t described = 0;
    if (size > 0) {
        void* buffer = std::malloc(static_cast<std::size_t>(size));
        if (buffer == nullptr) {
            not_implemented("definition file bytes");
        }
        need(hooks.seek, "seek")(hooks.context, file, 0);
        const int32_t read = need(hooks.read, "read")(hooks.context, file, buffer, size);
        if (read >= 0) {
            const int32_t flag = need(hooks.file_flag, "file_flag")(hooks.context, file);
            need(hooks.describe, "describe")(hooks.context, document, buffer, size, flag, path);
            described = 1;
        }
        std::free(buffer);
    }
    need(hooks.close, "close")(hooks.context, file);
    return described;
}

void load_campaign_book(
    BookWindow& window,
    const char* book_file,
    const char* detail,
    const char* account,
    const BookLoadHooks& hooks
) noexcept {
    char book_path[kPathChars];
    int used = 0;
    append_bounded(book_path, kPathChars, used, "SavedGames");
    append_bounded(book_path, kPathChars, used, "\\");
    append_bounded(book_path, kPathChars, used, book_file);
    need(hooks.make_directories, "make_directories")(hooks.context, book_path);

    SessionMarker session{};
    need(hooks.prepare_session, "prepare_session")(hooks.context, &session);
    need(hooks.arm_session, "arm_session")(hooks.context, &session, 1);
    need(hooks.load_book_files, "load_book_files")(hooks.context, book_file, detail);
    need(hooks.refresh_window, "refresh_window")(hooks.context, &window);

    void* label =
        need(hooks.find_static, "find_static")(hooks.context, &window, "BookName", "Static");
    if (label != nullptr) {
        need(hooks.set_caption, "set_caption")(hooks.context, label, book_file, 1);
    }

    const CampaignBook* book = need(hooks.current_book, "current_book")(hooks.context);
    const char* book_name = text_or_empty(book->name);
    char save_file[kPathChars];
    if (names_match(book_name, "book of darien.tdf")) {
        used = 0;
        append_bounded(save_file, kPathChars, used, "highwater.tak");
    } else {
        book = need(hooks.current_book, "current_book")(hooks.context);
        book_name = text_or_empty(book->name);
        used = 0;
        append_bounded(save_file, kPathChars, used, "highwaterEXP");
        append_bounded(save_file, kPathChars, used, book_name);
        append_bounded(save_file, kPathChars, used, ".tak");
    }
    const char* account_text = text_or_empty(account);
    char save_path[kPathChars];
    used = 0;
    append_bounded(save_path, kPathChars, used, "SavedGames");
    append_bounded(save_path, kPathChars, used, "\\");
    append_bounded(save_path, kPathChars, used, account_text);
    append_bounded(save_path, kPathChars, used, "\\");
    append_bounded(save_path, kPathChars, used, save_file);

    const int32_t size = need(hooks.loose_file_size, "loose_file_size")(hooks.context, save_path);
    bool walk_all = true;
    if (size != 0) {
        SaveHeader* header =
            need(hooks.read_save_header, "read_save_header")(hooks.context, save_path);
        if (header == nullptr) {
            need(hooks.release_session, "release_session")(hooks.context, &session);
            return;
        }
        if (need(hooks.save_key_present, "save_key_present")(hooks.context, header, "Victory") !=
            0) {
            const int32_t value =
                need(hooks.save_key_value, "save_key_value")(hooks.context, header, "Victory", 0);
            walk_all = value != 0;
        }
        need(hooks.release_save_header, "release_save_header")(hooks.context, header);
        ::operator delete(header);
    }
    if (walk_all) {
        walk_every_mission(hooks);
    } else {
        walk_until_last_mission(hooks);
    }
    need(hooks.show_chapter, "show_chapter")(hooks.context, &window);
    need(hooks.release_session, "release_session")(hooks.context, &session);
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::data::tdf::reader
