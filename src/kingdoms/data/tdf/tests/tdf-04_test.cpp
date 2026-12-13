// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A campaign book, a definition file, and the string lists on the book screen.

#include "oa/kingdoms/data/tdf.hpp"
#include "oa/kingdoms/data/tdf/reader.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace reader = oa::kingdoms::data::tdf::reader;

constexpr int kLogCap = 32;

void* g_freed[kLogCap];
int g_freed_count = 0;

void clear_freed() {
    g_freed_count = 0;
}

bool freed_at(int index, void* pointer) {
    return index < g_freed_count && g_freed[index] == pointer;
}

bool was_freed(void* pointer) {
    for (int i = 0; i < g_freed_count; ++i) {
        if (g_freed[i] == pointer) {
            return true;
        }
    }
    return false;
}

struct OwnedText {
    uint8_t* block = nullptr;
    char* text = nullptr;
};

OwnedText make_text(const char* letters, uint8_t share) {
    const std::size_t length = std::strlen(letters);
    auto* block = static_cast<uint8_t*>(::operator new(length + 2));
    block[0] = share;
    std::memcpy(block + 1, letters, length + 1);
    OwnedText owned;
    owned.block = block;
    owned.text = reinterpret_cast<char*>(block + 1);
    return owned;
}

uint8_t share_of(const char* text) {
    return *(reinterpret_cast<const uint8_t*>(text) - 1);
}

void set_text(reader::CountedText& text, OwnedText owned, uint32_t length) {
    text.unused = 0x5a5a5a5au;
    text.characters = owned.text;
    text.length = length;
    text.capacity = 8;
}

void check_list_is_empty() {
    OA_CHECK(reader::not_implemented_routines().empty());
}

void check_checksum_body() {
    const uint8_t one[] = {0x41, 0xff};
    OA_CHECK(reader::checksum_body(one, 1) == 0x41414141u);
    OA_CHECK(reader::checksum_body(one, 0) == 0u);
    OA_CHECK(reader::checksum_body(nullptr, -1) == 0u);

    const uint8_t pair[] = {0x01, 0x02};
    OA_CHECK(reader::checksum_body(pair, 2) == 0x02040303u);

    uint8_t ones[300];
    std::memset(ones, 0x01, sizeof ones);
    OA_CHECK(reader::checksum_body(ones, 300) == 0x2c32002cu);

    const uint8_t five[] = {0x01, 0x00, 0x00, 0x00, 0xff};
    OA_CHECK(reader::checksum_body(five, 5) == 0x0202fe00u);
}

void check_checksum_dwords() {
    reader::BodyFolds folds{};
    const uint8_t kept[] = {0x41, 0xff};
    reader::checksum_body_and_dwords(folds, kept, 0);
    OA_CHECK(folds.byte_length == 0u);
    OA_CHECK(folds.byte_folds == 0u);
    OA_CHECK(folds.dword_sum == 0u);
    OA_CHECK(folds.dword_xor == 0u);
    OA_CHECK(folds.dword_index_xor_sum == 0u);
    OA_CHECK(folds.dword_index_add_xor == 0u);

    reader::checksum_body_and_dwords(folds, nullptr, -1);
    OA_CHECK(folds.byte_length == 0xffffffffu);
    OA_CHECK(folds.byte_folds == 0u);
    OA_CHECK(folds.dword_sum == 0u);
    OA_CHECK(folds.dword_xor == 0u);
    OA_CHECK(folds.dword_index_xor_sum == 0u);
    OA_CHECK(folds.dword_index_add_xor == 0u);

    reader::checksum_body_and_dwords(folds, kept, 1);
    OA_CHECK(folds.byte_length == 1u);
    OA_CHECK(folds.byte_folds == 0x41414141u);
    OA_CHECK(folds.dword_sum == 0u);
    OA_CHECK(folds.dword_xor == 0u);
    OA_CHECK(folds.dword_index_xor_sum == 0u);
    OA_CHECK(folds.dword_index_add_xor == 0u);

    const uint8_t word[] = {0x01, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff};
    reader::checksum_body_and_dwords(folds, word, 4);
    OA_CHECK(folds.byte_length == 4u);
    OA_CHECK(folds.byte_folds == 0x01070101u);
    OA_CHECK(folds.dword_sum == 1u);
    OA_CHECK(folds.dword_xor == 1u);
    OA_CHECK(folds.dword_index_xor_sum == 1u);
    OA_CHECK(folds.dword_index_add_xor == 1u);

    reader::checksum_body_and_dwords(folds, word, 5);
    OA_CHECK(folds.byte_length == 5u);
    OA_CHECK(folds.byte_folds == 0x0202fe00u);
    OA_CHECK(folds.dword_sum == 1u);
    OA_CHECK(folds.dword_xor == 1u);
    OA_CHECK(folds.dword_index_xor_sum == 1u);
    OA_CHECK(folds.dword_index_add_xor == 1u);

    const uint8_t two[] = {0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00};
    reader::checksum_body_and_dwords(folds, two, 8);
    OA_CHECK(folds.byte_length == 8u);
    OA_CHECK(folds.byte_folds == 0x001e0002u);
    OA_CHECK(folds.dword_sum == 2u);
    OA_CHECK(folds.dword_xor == 0u);
    OA_CHECK(folds.dword_index_xor_sum == 1u);
    OA_CHECK(folds.dword_index_add_xor == 3u);

    uint8_t many[257 * 4] = {};
    many[0] = 1;
    reader::checksum_body_and_dwords(folds, many, 257 * 4);
    OA_CHECK(folds.byte_length == 1028u);
    OA_CHECK(folds.byte_folds == 0x01070101u);
    OA_CHECK(folds.dword_sum == 1u);
    OA_CHECK(folds.dword_xor == 1u);
    OA_CHECK(folds.dword_index_xor_sum == 0x8081u);
    OA_CHECK(folds.dword_index_add_xor == 0x101u);
}

void check_selected_block() {
    reader::SelectedBlock block{0x11223344u, 0x55667788u};
    reader::set_selected_block(block, 0xabcdefffu);
    OA_CHECK(block.unused == 0x11223344u);
    OA_CHECK(block.selected == 0xabcdefffu);
}

void check_index_cursor() {
    uint32_t pad[6] = {10, 11, 12, 13, 14, 15};
    reader::CursorRows rows{0x11111111u, pad + 2};
    OA_CHECK(reader::index_cursor(rows, 3) == pad + 5);
    OA_CHECK(*reader::index_cursor(rows, 3) == 15u);
    OA_CHECK(reader::index_cursor(rows, -1) == pad + 1);
    OA_CHECK(rows.unused == 0x11111111u);

    reader::CursorRows empty{0, nullptr};
    OA_CHECK(reader::index_cursor(empty, 0) == nullptr);
    OA_CHECK(reinterpret_cast<uintptr_t>(reader::index_cursor(empty, 3)) == 12u);
    OA_CHECK(reinterpret_cast<uintptr_t>(reader::index_cursor(empty, -1)) == 0xfffffffcU);
}

void check_four_strings() {
    OwnedText first = make_text("A", 2);
    OwnedText second = make_text("B", 0);
    OwnedText third = make_text("C", 0xff);
    OwnedText fourth = make_text("D", 1);
    reader::FourTexts texts{};
    set_text(texts.first, first, 1);
    set_text(texts.second, second, 1);
    set_text(texts.third, third, 1);
    set_text(texts.fourth, fourth, 1);
    clear_freed();
    reader::release_four_strings(texts);
    OA_CHECK(share_of(first.text) == 1);
    OA_CHECK(std::strcmp(first.text, "A") == 0);
    OA_CHECK(share_of(fourth.text) == 0);
    OA_CHECK(std::strcmp(fourth.text, "D") == 0);
    OA_CHECK(!was_freed(first.block));
    OA_CHECK(!was_freed(fourth.block));
    OA_CHECK(freed_at(0, third.block));
    OA_CHECK(freed_at(1, second.block));
    OA_CHECK(texts.first.characters == nullptr);
    OA_CHECK(texts.first.length == 0u);
    OA_CHECK(texts.first.capacity == 0u);
    OA_CHECK(texts.first.unused == 0x5a5a5a5au);
    OA_CHECK(texts.fourth.characters == nullptr);
    OA_CHECK(texts.second.characters == nullptr);
    OA_CHECK(texts.third.characters == nullptr);
    ::operator delete(first.block);
    ::operator delete(fourth.block);
}

void check_clear_string_list() {
    OwnedText kept = make_text("K", 2);
    auto* sentinel = new reader::TextNode{};
    sentinel->next = sentinel;
    sentinel->previous = sentinel;
    auto* node = new reader::TextNode{};
    node->next = sentinel;
    node->previous = sentinel;
    sentinel->next = node;
    sentinel->previous = node;
    set_text(node->texts.first, kept, 1);
    reader::TextList list{};
    list.unused = 0x3c3c3c3cu;
    list.sentinel = sentinel;
    list.count = 9;
    clear_freed();
    reader::clear_string_list(list);
    OA_CHECK(share_of(kept.text) == 1);
    OA_CHECK(freed_at(0, node));
    OA_CHECK(freed_at(1, sentinel));
    OA_CHECK(list.sentinel == nullptr);
    OA_CHECK(list.count == 0);
    OA_CHECK(list.unused == 0x3c3c3c3cu);
    ::operator delete(kept.block);

    auto* only = new reader::TextNode{};
    only->next = only;
    only->previous = only;
    reader::TextList empty{};
    empty.sentinel = only;
    empty.count = 4;
    clear_freed();
    reader::clear_string_list(empty);
    OA_CHECK(freed_at(0, only));
    OA_CHECK(g_freed_count == 1);
    OA_CHECK(empty.sentinel == nullptr);
    OA_CHECK(empty.count == 0);
}

void check_clear_nested_lists() {
    OwnedText label = make_text("L", 2);
    OwnedText child = make_text("C", 0);
    auto* outer = new reader::NestedNode{};
    outer->next = outer;
    outer->previous = outer;
    auto* node = new reader::NestedNode{};
    node->next = outer;
    node->previous = outer;
    outer->next = node;
    outer->previous = node;
    node->gap = 0x11111111u;
    set_text(node->label, label, 1);
    auto* child_sentinel = new reader::TextNode{};
    child_sentinel->next = child_sentinel;
    child_sentinel->previous = child_sentinel;
    auto* child_node = new reader::TextNode{};
    child_node->next = child_sentinel;
    child_node->previous = child_sentinel;
    child_sentinel->next = child_node;
    child_sentinel->previous = child_node;
    set_text(child_node->texts.first, child, 1);
    node->children.sentinel = child_sentinel;
    node->children.count = 1;
    reader::NestedList list{};
    list.unused = 0x22222222u;
    list.sentinel = outer;
    list.count = 3;
    clear_freed();
    reader::clear_nested_lists(list);
    OA_CHECK(share_of(label.text) == 1);
    OA_CHECK(std::strcmp(label.text, "L") == 0);
    OA_CHECK(freed_at(0, child.block));
    OA_CHECK(freed_at(1, child_node));
    OA_CHECK(freed_at(2, child_sentinel));
    OA_CHECK(freed_at(3, node));
    OA_CHECK(freed_at(4, outer));
    OA_CHECK(!was_freed(label.block));
    OA_CHECK(list.sentinel == nullptr);
    OA_CHECK(list.count == 0);
    OA_CHECK(list.unused == 0x22222222u);
    ::operator delete(label.block);
}

struct OpenLog {
    int archived = 0;
    int loose = 0;
    int size_calls = 0;
    int seek_at = -1;
    int read_size = -1;
    int read_result = 0;
    int flag_result = 0;
    int described = 0;
    int describe_flag = -1;
    int describe_size = -1;
    void* describe_buffer = nullptr;
    void* read_buffer = nullptr;
    const char* describe_path = nullptr;
    int closed = 0;
    int size_result = 0;
    void* opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
};

OpenLog g_open;

void* open_archived(void*, const char* path) {
    g_open.archived += 1;
    OA_CHECK(std::strcmp(path, "units.tdf") == 0);
    return g_open.opened;
}

void* open_loose(void*, const char* path) {
    g_open.loose += 1;
    OA_CHECK(std::strcmp(path, "units.tdf") == 0);
    return g_open.opened;
}

int32_t file_size(void*, void* file) {
    g_open.size_calls += 1;
    OA_CHECK(file == g_open.opened);
    return g_open.size_result;
}

void seek_file(void*, void* file, int32_t position) {
    OA_CHECK(file == g_open.opened);
    g_open.seek_at = position;
}

int32_t read_file(void*, void* file, void* buffer, int32_t size) {
    OA_CHECK(file == g_open.opened);
    g_open.read_buffer = buffer;
    g_open.read_size = size;
    return g_open.read_result;
}

int32_t file_flag(void*, void* file) {
    OA_CHECK(file == g_open.opened);
    return g_open.flag_result;
}

void describe_file(
    void*, reader::DefinitionDocument&, void* buffer, int32_t size, int32_t flag, const char* path
) {
    g_open.described += 1;
    g_open.describe_buffer = buffer;
    g_open.describe_size = size;
    g_open.describe_flag = flag;
    g_open.describe_path = path;
}

void close_file(void*, void* file) {
    OA_CHECK(file == g_open.opened);
    g_open.closed += 1;
}

reader::OpenPathHooks open_hooks() {
    reader::OpenPathHooks hooks{};
    hooks.open_archived = open_archived;
    hooks.open_loose = open_loose;
    hooks.file_size = file_size;
    hooks.seek = seek_file;
    hooks.read = read_file;
    hooks.file_flag = file_flag;
    hooks.describe = describe_file;
    hooks.close = close_file;
    return hooks;
}

void check_open_path() {
    reader::DefinitionDocument document{};
    g_open = {};
    g_open.size_result = 4;
    g_open.read_result = 0;
    g_open.flag_result = 1;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    OA_CHECK(reader::open_path(document, "units.tdf", 0, open_hooks()) == 1);
    OA_CHECK(g_open.archived == 1);
    OA_CHECK(g_open.loose == 0);
    OA_CHECK(g_open.seek_at == 0);
    OA_CHECK(g_open.read_size == 4);
    OA_CHECK(g_open.described == 1);
    OA_CHECK(g_open.describe_flag == 1);
    OA_CHECK(g_open.describe_size == 4);
    OA_CHECK(g_open.describe_buffer == g_open.read_buffer);
    OA_CHECK(g_open.describe_buffer != nullptr);
    OA_CHECK(std::strcmp(g_open.describe_path, "units.tdf") == 0);
    OA_CHECK(g_open.closed == 1);

    g_open = {};
    g_open.size_result = 4;
    g_open.read_result = 0;
    g_open.flag_result = 7;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    OA_CHECK(reader::open_path(document, "units.tdf", 1, open_hooks()) == 1);
    OA_CHECK(g_open.archived == 0);
    OA_CHECK(g_open.loose == 1);
    OA_CHECK(g_open.describe_flag == 7);

    g_open = {};
    g_open.size_result = 4;
    g_open.read_result = 0;
    g_open.flag_result = 1;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    OA_CHECK(reader::open_path(document, "units.tdf", 0x100u, open_hooks()) == 1);
    OA_CHECK(g_open.archived == 1);
    OA_CHECK(g_open.loose == 0);

    g_open = {};
    g_open.size_result = 0;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    reader::OpenPathHooks no_read = open_hooks();
    no_read.seek = nullptr;
    no_read.read = nullptr;
    no_read.file_flag = nullptr;
    no_read.describe = nullptr;
    OA_CHECK(reader::open_path(document, "units.tdf", 1, no_read) == 0);
    OA_CHECK(g_open.closed == 1);
    OA_CHECK(g_open.described == 0);

    g_open = {};
    g_open.size_result = -1;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    OA_CHECK(reader::open_path(document, "units.tdf", 1, no_read) == 0);
    OA_CHECK(g_open.closed == 1);

    g_open = {};
    g_open.size_result = 4;
    g_open.read_result = -1;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    reader::OpenPathHooks failed_read = open_hooks();
    failed_read.file_flag = nullptr;
    failed_read.describe = nullptr;
    OA_CHECK(reader::open_path(document, "units.tdf", 0, failed_read) == 0);
    OA_CHECK(g_open.seek_at == 0);
    OA_CHECK(g_open.read_size == 4);
    OA_CHECK(g_open.closed == 1);
    OA_CHECK(g_open.described == 0);

    g_open = {};
    g_open.opened = nullptr;
    reader::OpenPathHooks failed_open = open_hooks();
    failed_open.file_size = nullptr;
    failed_open.close = nullptr;
    OA_CHECK(reader::open_path(document, "units.tdf", 0, failed_open) == 0);
    OA_CHECK(g_open.archived == 1);
    OA_CHECK(g_open.closed == 0);
}

struct BookLog {
    const char* steps[48]{};
    int count = 0;
    char directory[300]{};
    char save[300]{};
    int mode = -1;
    int shown = -1;
    const char* caption = nullptr;
    const char* label_name = nullptr;
    const char* label_kind = nullptr;
    reader::SessionMarker* prepared = nullptr;
    reader::SessionMarker* armed = nullptr;
    reader::SessionMarker* released = nullptr;
    reader::BookWindow* refreshed = nullptr;
    reader::BookWindow* chapter = nullptr;
    int key_fallback = -1;
    const char* key_name = nullptr;
    int present = 0;
    int value = 0;
    bool header_null = false;
    reader::SaveHeader* header = nullptr;
    bool header_released = false;
    reader::CampaignBook books[4]{};
    int book_count = 1;
    int book_index = 0;
    reader::MissionPlace mission{};
    void* label = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
    int size = 0;
};

BookLog g_book;

void note(const char* step) {
    if (g_book.count < 48) {
        g_book.steps[g_book.count] = step;
        g_book.count += 1;
    }
}

void make_directories(void*, const char* path) {
    note("directories");
    std::snprintf(g_book.directory, sizeof g_book.directory, "%s", path);
}

void prepare_session(void*, reader::SessionMarker* session) {
    note("prepare");
    g_book.prepared = session;
}

void arm_session(void*, reader::SessionMarker* session, int32_t mode) {
    note("arm");
    g_book.armed = session;
    g_book.mode = mode;
}

void load_book_files(void*, const char* book_file, const char* detail) {
    note("load");
    OA_CHECK(std::strcmp(detail, "detail") == 0);
    OA_CHECK(book_file != nullptr);
}

void refresh_window(void*, reader::BookWindow* window) {
    note("refresh");
    g_book.refreshed = window;
}

void* find_static(void*, reader::BookWindow*, const char* name, const char* kind) {
    note("find");
    g_book.label_name = name;
    g_book.label_kind = kind;
    return g_book.label;
}

void set_caption(void*, void*, const char* text, int32_t shown) {
    note("caption");
    g_book.caption = text;
    g_book.shown = shown;
}

const reader::CampaignBook* current_book(void*) {
    note("book");
    const int index = g_book.book_index;
    if (g_book.book_index + 1 < g_book.book_count) {
        g_book.book_index += 1;
    }
    return &g_book.books[index];
}

const reader::MissionPlace* current_mission(void*) {
    note("mission");
    return &g_book.mission;
}

void advance_mission(void*, const reader::CampaignBook*) {
    note("advance");
    g_book.mission.index += 1;
}

int32_t loose_file_size(void*, const char* path) {
    note("size");
    std::snprintf(g_book.save, sizeof g_book.save, "%s", path);
    return g_book.size;
}

reader::SaveHeader* read_save_header(void*, const char*) {
    note("header");
    if (g_book.header_null) {
        return nullptr;
    }
    return g_book.header;
}

int32_t save_key_present(void*, reader::SaveHeader*, const char* key) {
    note("present");
    g_book.key_name = key;
    return g_book.present;
}

int32_t save_key_value(void*, reader::SaveHeader*, const char* key, int32_t fallback) {
    note("value");
    OA_CHECK(std::strcmp(key, "Victory") == 0);
    g_book.key_fallback = fallback;
    return g_book.value;
}

void release_save_header(void*, reader::SaveHeader* header) {
    note("release-save");
    OA_CHECK(header == g_book.header);
    g_book.header_released = true;
}

void show_chapter(void*, reader::BookWindow* window) {
    note("chapter");
    g_book.chapter = window;
}

void release_session(void*, reader::SessionMarker* session) {
    note("session");
    g_book.released = session;
}

reader::BookLoadHooks book_hooks() {
    reader::BookLoadHooks hooks{};
    hooks.make_directories = make_directories;
    hooks.prepare_session = prepare_session;
    hooks.arm_session = arm_session;
    hooks.load_book_files = load_book_files;
    hooks.refresh_window = refresh_window;
    hooks.find_static = find_static;
    hooks.set_caption = set_caption;
    hooks.current_book = current_book;
    hooks.current_mission = current_mission;
    hooks.advance_mission = advance_mission;
    hooks.loose_file_size = loose_file_size;
    hooks.read_save_header = read_save_header;
    hooks.save_key_present = save_key_present;
    hooks.save_key_value = save_key_value;
    hooks.release_save_header = release_save_header;
    hooks.show_chapter = show_chapter;
    hooks.release_session = release_session;
    return hooks;
}

void reset_book() {
    g_book = {};
    g_book.label = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
    g_book.book_count = 1;
    g_book.header = new reader::SaveHeader{};
}

bool step_is(int index, const char* name) {
    return index < g_book.count && std::strcmp(g_book.steps[index], name) == 0;
}

int count_step(const char* name) {
    int count = 0;
    for (int i = 0; i < g_book.count; ++i) {
        if (std::strcmp(g_book.steps[i], name) == 0) {
            count += 1;
        }
    }
    return count;
}

void check_campaign_book() {
    reader::BookWindow window{};
    reset_book();
    g_book.books[0].name = "book of darien.tdf";
    g_book.books[0].mission_count = 0;
    g_book.mission.index = 5;
    g_book.size = 0;
    reader::load_campaign_book(window, "Book of Darien.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(std::strcmp(g_book.directory, "SavedGames\\Book of Darien.tdf") == 0);
    OA_CHECK(g_book.mode == 1);
    OA_CHECK(std::strcmp(g_book.label_name, "BookName") == 0);
    OA_CHECK(std::strcmp(g_book.label_kind, "Static") == 0);
    OA_CHECK(std::strcmp(g_book.caption, "Book of Darien.tdf") == 0);
    OA_CHECK(g_book.shown == 1);
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwater.tak") == 0);
    OA_CHECK(g_book.prepared == g_book.armed);
    OA_CHECK(g_book.prepared == g_book.released);
    OA_CHECK(g_book.refreshed == &window);
    OA_CHECK(g_book.chapter == &window);
    OA_CHECK(step_is(0, "directories"));
    OA_CHECK(step_is(1, "prepare"));
    OA_CHECK(step_is(2, "arm"));
    OA_CHECK(step_is(3, "load"));
    OA_CHECK(step_is(4, "refresh"));
    OA_CHECK(step_is(5, "find"));
    OA_CHECK(count_step("advance") == 0);
    OA_CHECK(count_step("header") == 0);
    OA_CHECK(count_step("chapter") == 1);
    OA_CHECK(count_step("session") == 1);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "Book of Darien.tdf";
    g_book.books[0].mission_count = 0;
    g_book.mission.index = 9;
    g_book.size = 0;
    reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(std::strcmp(g_book.directory, "SavedGames\\arg.tdf") == 0);
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwater.tak") == 0);
    OA_CHECK(std::strcmp(g_book.caption, "arg.tdf") == 0);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "BOOK OF DARIEN.TDF";
    g_book.books[0].mission_count = 0;
    g_book.mission.index = 9;
    g_book.size = 0;
    reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwater.tak") == 0);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "other.tdf";
    g_book.books[1].name = "iron.tdf";
    g_book.books[0].mission_count = 0;
    g_book.books[1].mission_count = 0;
    g_book.book_count = 2;
    g_book.size = 8;
    g_book.header_null = true;
    reader::load_campaign_book(window, "other.tdf", "detail", nullptr, book_hooks());
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\\\highwaterEXPiron.tdf.tak") == 0);
    OA_CHECK(count_step("book") == 2);
    OA_CHECK(count_step("header") == 1);
    OA_CHECK(count_step("chapter") == 0);
    OA_CHECK(count_step("advance") == 0);
    OA_CHECK(count_step("mission") == 0);
    OA_CHECK(count_step("session") == 1);
    OA_CHECK(g_book.released != nullptr);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 2;
    g_book.mission.index = 0;
    g_book.size = 4;
    g_book.present = 1;
    g_book.value = 0;
    clear_freed();
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwaterEXPiron.tdf.tak") == 0);
    OA_CHECK(std::strcmp(g_book.key_name, "Victory") == 0);
    OA_CHECK(g_book.key_fallback == 0);
    OA_CHECK(g_book.header_released);
    OA_CHECK(was_freed(g_book.header));
    OA_CHECK(count_step("advance") == 1);
    OA_CHECK(count_step("chapter") == 1);
    OA_CHECK(g_book.mission.index == 1);

    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 2;
    g_book.mission.index = 0;
    g_book.size = 4;
    g_book.present = 0;
    g_book.value = 5;
    reader::BookLoadHooks absent = book_hooks();
    absent.save_key_value = nullptr;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", absent);
    OA_CHECK(count_step("value") == 0);
    OA_CHECK(count_step("advance") == 2);
    OA_CHECK(g_book.mission.index == 2);
    OA_CHECK(was_freed(g_book.header));

    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 1;
    g_book.mission.index = 0;
    g_book.size = 4;
    g_book.present = 1;
    g_book.value = 7;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(count_step("advance") == 1);
    OA_CHECK(g_book.key_fallback == 0);
    OA_CHECK(was_freed(g_book.header));

    reset_book();
    g_book.books[0].name = "book of darien.tdf";
    g_book.books[0].mission_count = 3;
    g_book.mission.index = 0;
    g_book.size = 0;
    g_book.label = nullptr;
    reader::BookLoadHooks unlabeled = book_hooks();
    unlabeled.set_caption = nullptr;
    reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", unlabeled);
    OA_CHECK(count_step("caption") == 0);
    OA_CHECK(count_step("advance") == 3);
    OA_CHECK(g_book.mission.index == 3);
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwater.tak") == 0);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "[ook of darien.tdf";
    g_book.books[0].mission_count = 0;
    g_book.size = 0;
    g_book.label = nullptr;
    reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", unlabeled);
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwaterEXP[ook of darien.tdf.tak") == 0);
    ::operator delete(g_book.header);

    char long_name[245];
    std::memset(long_name, 'n', 244);
    long_name[244] = '\0';
    reset_book();
    g_book.books[0].name = "book of darien.tdf";
    g_book.books[0].mission_count = 0;
    g_book.mission.index = 1;
    g_book.size = 0;
    reader::load_campaign_book(window, long_name, "detail", "Ada", book_hooks());
    char expected[256];
    std::memcpy(expected, "SavedGames\\", 11);
    std::memcpy(expected + 11, long_name, 244);
    expected[255] = '\0';
    OA_CHECK(std::memcmp(g_book.directory, expected, 256) == 0);
    ::operator delete(g_book.header);
}

uint8_t g_loading = 0;
int32_t g_stack = -2;
int32_t g_argument = -2;
int32_t g_started = 0;

void set_loading(void*, uint8_t loading) {
    g_loading = loading;
}

int32_t start_catalogue(void*, int32_t stack, int32_t argument) {
    g_stack = stack;
    g_argument = argument;
    return g_started;
}

void check_unit_catalogue() {
    reader::CatalogueHooks hooks{};
    hooks.set_loading = set_loading;
    hooks.start_catalogue = start_catalogue;
    const int32_t results[] = {0, 1, -1};
    for (int32_t result : results) {
        g_loading = 0;
        g_stack = -2;
        g_argument = -2;
        g_started = result;
        OA_CHECK(reader::start_unit_catalogue(hooks) == result);
        OA_CHECK(g_loading == 1);
        OA_CHECK(g_stack == 0);
        OA_CHECK(g_argument == 0);
    }
}

#ifndef _WIN32
void check_unset_hook_ends_the_program() {
    std::fflush(stdout);
    int pipe_ends[2] = {-1, -1};
    if (pipe(pipe_ends) != 0) {
        OA_CHECK(false);
        return;
    }
    const pid_t child = fork();
    if (child < 0) {
        close(pipe_ends[0]);
        close(pipe_ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1) {
            reader::BookWindow window{};
            reader::BookLoadHooks hooks{};
            reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", hooks);
        }
        _exit(1);
    }
    close(pipe_ends[1]);
    char text[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof text) {
        const ssize_t got = read(pipe_ends[0], text + filled, sizeof text - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_ends[0]);
    text[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status));
    OA_CHECK(WTERMSIG(status) == SIGABRT);
    OA_CHECK(std::strstr(text, "not implemented: make_directories") != nullptr);
}
#endif

} // namespace

void operator delete(void* pointer) noexcept {
    if (pointer != nullptr && g_freed_count < kLogCap) {
        g_freed[g_freed_count] = pointer;
        g_freed_count += 1;
    }
    std::free(pointer);
}

void operator delete(void* pointer, std::size_t) noexcept {
    ::operator delete(pointer);
}

int main() {
    check_list_is_empty();
    check_checksum_body();
    check_checksum_dwords();
    check_selected_block();
    check_index_cursor();
    check_four_strings();
    check_clear_string_list();
    check_clear_nested_lists();
    check_open_path();
    check_unit_catalogue();
    check_campaign_book();
#ifndef _WIN32
    check_unset_hook_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
