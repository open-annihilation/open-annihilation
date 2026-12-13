// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A campaign book, a definition file, and the string lists on the book screen.

#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/tdf.hpp"
#include "oa/kingdoms/data/tdf/reader.hpp"

#include <cstdint>
#include <cstdio>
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

// Each of the three paths is 256 bytes. That limit is the engine's: a path
// that does not fit ends the program and names the path.
constexpr int kPathChars = 256;

const char* text_or_empty(const char* text) {
    if (text == nullptr) {
        return "";
    }
    return text;
}

[[noreturn]] void end_path_full(const char* name) {
    std::fprintf(stderr, "path full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

void append_bounded(
    char* destination, int capacity, int& used, const char* text, const char* path_name
) {
    int index = 0;
    while (text[index] != '\0') {
        if (used + 1 >= capacity) {
            end_path_full(path_name);
        }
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

void checksum_body_and_dwords(BodyFolds& out, const uint8_t* bytes, int32_t length) noexcept {
    out = {};
    out.byte_length = static_cast<uint32_t>(length);
    if (length <= 0) {
        return;
    }
    out.byte_folds = oa::formats::tdf::buffer_hash(bytes, length);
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

void release_four_strings(lists::FourCountedStrings& texts) noexcept {
    lists::release_counted_string(texts.text[3]);
    lists::release_counted_string(texts.text[2]);
    lists::release_counted_string(texts.text[1]);
    lists::release_counted_string(texts.text[0]);
}

void clear_string_list(lists::WideList& list) noexcept {
    lists::WideNode* sentinel = list.head;
    lists::WideNode* node = sentinel->next;
    while (node != sentinel) {
        lists::WideNode* next = node->next;
        node->previous->next = node->next;
        node->next->previous = node->previous;
        release_four_strings(node->texts);
        ::operator delete(node);
        list.count -= 1;
        node = next;
    }
    ::operator delete(sentinel);
    list.head = nullptr;
    list.count = 0;
}

void clear_nested_lists(lists::NarrowList& list) noexcept {
    lists::NarrowNode* sentinel = list.head;
    lists::NarrowNode* node = sentinel->next;
    while (node != sentinel) {
        lists::NarrowNode* next = node->next;
        node->previous->next = node->next;
        node->next->previous = node->previous;
        clear_string_list(node->group.nodes);
        lists::release_counted_string(node->group.name);
        ::operator delete(node);
        list.count -= 1;
        node = next;
    }
    ::operator delete(sentinel);
    list.head = nullptr;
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
            std::fprintf(stderr, "the bytes of the definition file could not be allocated\n");
            std::fflush(stderr);
            std::abort();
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
    append_bounded(book_path, kPathChars, used, "SavedGames", "book path");
    append_bounded(book_path, kPathChars, used, "\\", "book path");
    append_bounded(book_path, kPathChars, used, book_file, "book path");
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
    if (oa::formats::tdf::compare_nocase(book_name, "book of darien.tdf") == 0) {
        used = 0;
        append_bounded(save_file, kPathChars, used, "highwater.tak", "save file");
    } else {
        book = need(hooks.current_book, "current_book")(hooks.context);
        book_name = text_or_empty(book->name);
        used = 0;
        append_bounded(save_file, kPathChars, used, "highwaterEXP", "save file");
        append_bounded(save_file, kPathChars, used, book_name, "save file");
        append_bounded(save_file, kPathChars, used, ".tak", "save file");
    }
    const char* account_text = text_or_empty(account);
    char save_path[kPathChars];
    used = 0;
    append_bounded(save_path, kPathChars, used, "SavedGames", "save path");
    append_bounded(save_path, kPathChars, used, "\\", "save path");
    append_bounded(save_path, kPathChars, used, account_text, "save path");
    append_bounded(save_path, kPathChars, used, "\\", "save path");
    append_bounded(save_path, kPathChars, used, save_file, "save path");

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
