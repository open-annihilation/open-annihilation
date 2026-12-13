// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Counted strings, the wide-node list, the narrow-node list, and the four-string copy.

#include "oa/kingdoms/data/tdf/lists.hpp"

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

namespace lists = oa::kingdoms::data::tdf::lists;

constexpr int kLogCap = 32;

// The head blocks: the game's sizes where a pointer is four bytes, and four
// bytes more for each pointer where it is eight.
constexpr std::size_t kWideHeadBytes = sizeof(void*) == 4 ? 0x48 : 0x60;
constexpr std::size_t kNarrowHeadBytes = sizeof(void*) == 4 ? 0x2c : 0x40;

std::size_t g_sizes[kLogCap];
void* g_allocated[kLogCap];
int g_allocated_count = 0;
void* g_freed[kLogCap];
int g_freed_count = 0;
// The place of each allocation and free in one sequence, so their order can be checked.
int g_sequence = 0;
int g_allocated_at[kLogCap];
int g_freed_at[kLogCap];

void clear_log() {
    g_allocated_count = 0;
    g_freed_count = 0;
    g_sequence = 0;
}

bool allocated_size(std::size_t size) {
    for (int i = 0; i < g_allocated_count; ++i) {
        if (g_sizes[i] == size) {
            return true;
        }
    }
    return false;
}

bool freed_pointer(void* pointer) {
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

OwnedText make_text(const char* letters, uint32_t length, uint8_t share) {
    auto* block = static_cast<uint8_t*>(::operator new(static_cast<std::size_t>(length) + 2));
    block[0] = share;
    if (length != 0) {
        std::memcpy(block + 1, letters, length);
    }
    block[1 + length] = 0;
    OwnedText owned;
    owned.block = block;
    owned.text = reinterpret_cast<char*>(block + 1);
    return owned;
}

uint8_t share_of(const char* text) {
    return *(reinterpret_cast<const uint8_t*>(text) - 1);
}

void fill_gap(lists::CountedString& string) {
    string.gap[0] = 0x5a;
    string.gap[1] = 0x5a;
    string.gap[2] = 0x5a;
}

int g_wide_unlinks = 0;
int g_narrow_unlinks = 0;

void count_wide_unlink(void*, lists::WideList*, lists::WideNode**, lists::WideNode*) {
    g_wide_unlinks += 1;
}

void count_narrow_unlink(void*, lists::NarrowList*, lists::NarrowNode**, lists::NarrowNode*) {
    g_narrow_unlinks += 1;
}

void check_list_is_empty() {
    OA_CHECK(lists::not_implemented_routines().empty());
}

void check_wide_list_takes_a_sole_string() {
    OwnedText owned = make_text("Ab", 2, 0);
    lists::CountedString source{};
    source.lead = 0x3c;
    source.text = owned.text;
    source.length = 2;
    source.capacity = 0x1f;
    lists::WideNodeList dest{};
    fill_gap(dest.name);
    dest.nodes.gap[0] = 0x5a;
    dest.nodes.gap[1] = 0x5a;
    dest.nodes.gap[2] = 0x5a;
    dest.nodes.count = 7;
    g_wide_unlinks = 0;
    clear_log();
    lists::WideListHooks hooks;
    hooks.unlink_wide_node = count_wide_unlink;
    lists::WideNodeList* built = lists::make_wide_node_list(dest, source, 0, hooks);
    const bool saw_node = allocated_size(kWideHeadBytes);
    const bool source_freed = freed_pointer(owned.block);
    const int unlinks = g_wide_unlinks;
    OA_CHECK(built == &dest);
    OA_CHECK(dest.name.lead == 0x3c);
    OA_CHECK(dest.name.gap[0] == 0x5a);
    OA_CHECK(dest.name.gap[1] == 0x5a);
    OA_CHECK(dest.name.gap[2] == 0x5a);
    OA_CHECK(dest.name.text == owned.text);
    OA_CHECK(dest.name.length == 2);
    OA_CHECK(dest.name.capacity == 0x1f);
    OA_CHECK(std::strcmp(dest.name.text, "Ab") == 0);
    OA_CHECK(share_of(dest.name.text) == 0);
    OA_CHECK(dest.mark == 0);
    OA_CHECK(dest.nodes.tag == 0);
    OA_CHECK(dest.nodes.gap[0] == 0x5a);
    OA_CHECK(dest.nodes.gap[1] == 0x5a);
    OA_CHECK(dest.nodes.gap[2] == 0x5a);
    OA_CHECK(saw_node);
    OA_CHECK(!source_freed);
    OA_CHECK(dest.nodes.head != nullptr);
    OA_CHECK(dest.nodes.head->next == dest.nodes.head);
    OA_CHECK(dest.nodes.head->previous == dest.nodes.head);
    OA_CHECK(dest.nodes.count == 0);
    OA_CHECK(dest.current == dest.nodes.head);
    OA_CHECK(unlinks == 0);
    ::operator delete(dest.nodes.head);
    ::operator delete(owned.block);
}

void check_wide_list_keeps_the_mark_high_byte() {
    OwnedText owned = make_text("Z", 1, 0);
    lists::CountedString source{};
    source.lead = 1;
    source.text = owned.text;
    source.length = 1;
    source.capacity = 0x1f;
    lists::WideNodeList dest{};
    lists::WideListHooks hooks;
    hooks.unlink_wide_node = count_wide_unlink;
    lists::make_wide_node_list(dest, source, 0xab0000cd, hooks);
    OA_CHECK(dest.mark == 0xab0000cd);
    OA_CHECK(dest.nodes.tag == 0xab);
    ::operator delete(dest.nodes.head);
    ::operator delete(owned.block);
}

void check_wide_list_from_an_empty_string() {
    lists::CountedString source{};
    source.lead = 0x2;
    source.capacity = 0;
    lists::WideNodeList dest{};
    lists::WideListHooks hooks;
    lists::make_wide_node_list(dest, source, 0, hooks);
    OA_CHECK(dest.name.lead == 0x2);
    OA_CHECK(dest.name.text == nullptr);
    OA_CHECK(dest.name.length == 0);
    OA_CHECK(dest.name.capacity == 0);
    OA_CHECK(dest.mark == 0);
    OA_CHECK(dest.nodes.tag == 0);
    OA_CHECK(dest.nodes.count == 0);
    OA_CHECK(dest.current == dest.nodes.head);
    ::operator delete(dest.nodes.head);
}

void check_wide_list_shares_below_the_limit() {
    OwnedText owned = make_text("Ab", 2, 0xfd);
    lists::CountedString source{};
    source.text = owned.text;
    source.length = 2;
    source.capacity = 0x1f;
    lists::WideNodeList dest{};
    lists::WideListHooks hooks;
    lists::make_wide_node_list(dest, source, 0, hooks);
    OA_CHECK(dest.name.text == owned.text);
    OA_CHECK(share_of(dest.name.text) == 0xfd);
    OA_CHECK(std::strcmp(dest.name.text, "Ab") == 0);
    ::operator delete(dest.nodes.head);
    ::operator delete(owned.block);
}

void check_wide_list_copies_at_the_share_limit() {
    OwnedText owned = make_text("Ab", 2, 0xfe);
    lists::CountedString source{};
    source.text = owned.text;
    source.length = 2;
    source.capacity = 8;
    lists::WideNodeList dest{};
    clear_log();
    lists::WideListHooks hooks;
    lists::make_wide_node_list(dest, source, 0, hooks);
    const bool source_freed = freed_pointer(owned.block);
    const bool saw_copy = allocated_size(0x21);
    OA_CHECK(dest.name.text != owned.text);
    OA_CHECK(dest.name.text != nullptr);
    OA_CHECK(std::strcmp(dest.name.text, "Ab") == 0);
    OA_CHECK(dest.name.length == 2);
    OA_CHECK(dest.name.capacity == 0x1f);
    OA_CHECK(share_of(dest.name.text) == 0);
    OA_CHECK(share_of(owned.text) == 0xfd);
    OA_CHECK(!source_freed);
    OA_CHECK(saw_copy);
    ::operator delete(dest.nodes.head);
    ::operator delete(owned.block);
    uint8_t* copy = reinterpret_cast<uint8_t*>(dest.name.text) - 1;
    ::operator delete(copy);
}

void check_wide_list_frees_a_frozen_source() {
    OwnedText owned = make_text("Ab", 2, 0xff);
    lists::CountedString source{};
    source.text = owned.text;
    source.length = 2;
    source.capacity = 8;
    lists::WideNodeList dest{};
    clear_log();
    lists::WideListHooks hooks;
    lists::make_wide_node_list(dest, source, 0, hooks);
    const bool source_freed = freed_pointer(owned.block);
    OA_CHECK(source_freed);
    OA_CHECK(dest.name.text != nullptr);
    OA_CHECK(std::strcmp(dest.name.text, "Ab") == 0);
    OA_CHECK(dest.name.length == 2);
    OA_CHECK(dest.name.capacity == 0x1f);
    OA_CHECK(share_of(dest.name.text) == 0);
    ::operator delete(dest.nodes.head);
    uint8_t* copy = reinterpret_cast<uint8_t*>(dest.name.text) - 1;
    ::operator delete(copy);
}

#ifndef _WIN32
void check_a_too_long_string_ends_the_program() {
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
            auto* block = static_cast<uint8_t*>(::operator new(2));
            block[0] = 0xff;
            block[1] = 0;
            lists::CountedString source{};
            source.text = reinterpret_cast<char*>(block + 1);
            source.length = 0xfffffffe;
            source.capacity = 0xfffffffe;
            lists::WideNodeList dest{};
            lists::WideListHooks hooks;
            lists::make_wide_node_list(dest, source, 0, hooks);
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
    OA_CHECK(std::strstr(text, "counted string is too long") != nullptr);
}
#endif

void check_narrow_list() {
    OwnedText owned = make_text("No", 2, 0);
    lists::CountedString source{};
    source.lead = 0x11;
    source.text = owned.text;
    source.length = 2;
    source.capacity = 0x2200001f;
    lists::NarrowNodeList dest{};
    fill_gap(dest.name);
    dest.nodes.gap[0] = 0x5a;
    dest.nodes.gap[1] = 0x5a;
    dest.nodes.gap[2] = 0x5a;
    dest.spare = 0xffffffffu;
    dest.nodes.count = 7;
    g_narrow_unlinks = 0;
    clear_log();
    lists::NarrowListHooks hooks;
    hooks.unlink_narrow_node = count_narrow_unlink;
    lists::NarrowNodeList* built = lists::make_narrow_node_list(dest, source, hooks);
    const bool saw_node = allocated_size(kNarrowHeadBytes);
    const int unlinks = g_narrow_unlinks;
    OA_CHECK(built == &dest);
    OA_CHECK(dest.name.lead == 0x11);
    OA_CHECK(dest.name.gap[0] == 0x5a);
    OA_CHECK(dest.name.text == owned.text);
    OA_CHECK(dest.name.length == 2);
    OA_CHECK(dest.name.capacity == 0x2200001f);
    OA_CHECK(std::strcmp(dest.name.text, "No") == 0);
    OA_CHECK(share_of(dest.name.text) == 0);
    OA_CHECK(dest.nodes.tag == 0x22);
    OA_CHECK(dest.nodes.gap[0] == 0x5a);
    OA_CHECK(dest.nodes.gap[1] == 0x5a);
    OA_CHECK(dest.nodes.gap[2] == 0x5a);
    OA_CHECK(saw_node);
    OA_CHECK(dest.nodes.head != nullptr);
    OA_CHECK(dest.nodes.head->next == dest.nodes.head);
    OA_CHECK(dest.nodes.head->previous == dest.nodes.head);
    OA_CHECK(dest.nodes.count == 0);
    OA_CHECK(dest.current == dest.nodes.head);
    OA_CHECK(dest.spare == 0);
    OA_CHECK(unlinks == 0);
    ::operator delete(dest.nodes.head);
    ::operator delete(owned.block);
}

void check_narrow_list_from_an_empty_string() {
    lists::CountedString source{};
    source.lead = 0x2;
    source.capacity = 0;
    lists::NarrowNodeList dest{};
    lists::NarrowListHooks hooks;
    lists::make_narrow_node_list(dest, source, hooks);
    OA_CHECK(dest.name.lead == 0x2);
    OA_CHECK(dest.name.text == nullptr);
    OA_CHECK(dest.name.length == 0);
    OA_CHECK(dest.name.capacity == 0);
    OA_CHECK(dest.nodes.tag == 0);
    OA_CHECK(dest.nodes.count == 0);
    OA_CHECK(dest.current == dest.nodes.head);
    ::operator delete(dest.nodes.head);
}

void check_four_strings() {
    OwnedText first = make_text("one", 3, 0);
    OwnedText second = make_text("two", 3, 0xfd);
    OwnedText third = make_text("three", 5, 0xfe);
    lists::FourCountedStrings source{};
    source.text[0].lead = 1;
    source.text[0].text = first.text;
    source.text[0].length = 3;
    source.text[0].capacity = 0x1f;
    source.text[1].lead = 2;
    source.text[1].text = second.text;
    source.text[1].length = 3;
    source.text[1].capacity = 0x1f;
    source.text[2].lead = 3;
    source.text[2].text = third.text;
    source.text[2].length = 5;
    source.text[2].capacity = 8;
    source.text[3].lead = 4;
    lists::FourCountedStrings dest{};
    dest.text[3].lead = 0x11;
    dest.text[3].text = first.text;
    dest.text[3].length = 9;
    dest.text[3].capacity = 9;
    for (int index = 0; index < 4; ++index) {
        fill_gap(dest.text[index]);
    }
    lists::FourCountedStrings* copied = lists::tdf_copy_four_strings(dest, source);
    OA_CHECK(copied == &dest);
    OA_CHECK(dest.text[0].lead == 1);
    OA_CHECK(dest.text[0].gap[0] == 0x5a);
    OA_CHECK(dest.text[0].text == first.text);
    OA_CHECK(std::strcmp(dest.text[0].text, "one") == 0);
    OA_CHECK(dest.text[0].length == 3);
    OA_CHECK(share_of(first.text) == 1);
    OA_CHECK(dest.text[1].lead == 2);
    OA_CHECK(dest.text[1].text == second.text);
    OA_CHECK(share_of(second.text) == 0xfe);
    OA_CHECK(dest.text[2].lead == 3);
    OA_CHECK(dest.text[2].text != third.text);
    OA_CHECK(std::strcmp(dest.text[2].text, "three") == 0);
    OA_CHECK(dest.text[2].length == 5);
    OA_CHECK(dest.text[2].capacity == 0x1f);
    OA_CHECK(share_of(dest.text[2].text) == 0);
    OA_CHECK(share_of(third.text) == 0xfe);
    OA_CHECK(dest.text[3].lead == 4);
    OA_CHECK(dest.text[3].gap[1] == 0x5a);
    OA_CHECK(dest.text[3].text == nullptr);
    OA_CHECK(dest.text[3].length == 0);
    OA_CHECK(dest.text[3].capacity == 0);
    ::operator delete(first.block);
    ::operator delete(second.block);
    ::operator delete(third.block);
    uint8_t* copy = reinterpret_cast<uint8_t*>(dest.text[2].text) - 1;
    ::operator delete(copy);
}

// Cases whose expected values the game gave for the same inputs.

// The place in the run's sequence of allocations and frees at which a block of `size` bytes was
// allocated, or -1.
int allocated_at(std::size_t size) {
    for (int i = 0; i < g_allocated_count; ++i) {
        if (g_sizes[i] == size) {
            return g_allocated_at[i];
        }
    }
    return -1;
}

// The place at which `pointer` was freed, or -1.
int freed_at(void* pointer) {
    for (int i = 0; i < g_freed_count; ++i) {
        if (g_freed[i] == pointer) {
            return g_freed_at[i];
        }
    }
    return -1;
}

// A list that already holds values, as the bytes of an object being rebuilt do.
void fill_name(lists::CountedString& name, char* stale) {
    name.lead = 0x77;
    fill_gap(name);
    name.text = stale;
    name.length = 9;
    name.capacity = 9;
}

// A text whose length field is 0 is not shared, whatever its share count: the list's string is left
// empty, and the source is released after the head node is made.
void check_wide_list_from_a_text_of_no_length() {
    char stale[4] = "old";
    OwnedText owned = make_text("Ab", 2, 0);
    lists::CountedString source{};
    source.lead = 0x3c;
    source.text = owned.text;
    source.length = 0;
    source.capacity = 0x1f;
    lists::WideNodeList dest{};
    fill_name(dest.name, stale);
    clear_log();
    lists::WideListHooks hooks;
    lists::make_wide_node_list(dest, source, 0, hooks);
    const int node_at = allocated_at(kWideHeadBytes);
    const int free_at = freed_at(owned.block);
    const int allocations = g_allocated_count;
    OA_CHECK(dest.name.lead == 0x3c);
    OA_CHECK(dest.name.gap[0] == 0x5a);
    OA_CHECK(dest.name.text == nullptr);
    OA_CHECK(dest.name.length == 0);
    OA_CHECK(dest.name.capacity == 0);
    OA_CHECK(allocations == 1);
    OA_CHECK(node_at == 0);
    OA_CHECK(free_at == 1);
    ::operator delete(dest.nodes.head);
}

// The same with two other owners: the count drops from 3 to 2 and nothing is freed.
void check_wide_list_from_a_shared_text_of_no_length() {
    char stale[4] = "old";
    OwnedText owned = make_text("Ab", 2, 3);
    lists::CountedString source{};
    source.text = owned.text;
    source.length = 0;
    source.capacity = 0x1f;
    lists::WideNodeList dest{};
    fill_name(dest.name, stale);
    clear_log();
    lists::WideListHooks hooks;
    lists::make_wide_node_list(dest, source, 0, hooks);
    const int free_at = freed_at(owned.block);
    OA_CHECK(dest.name.text == nullptr);
    OA_CHECK(dest.name.length == 0);
    OA_CHECK(dest.name.capacity == 0);
    OA_CHECK(share_of(owned.text) == 2);
    OA_CHECK(free_at == -1);
    ::operator delete(dest.nodes.head);
    ::operator delete(owned.block);
}

void check_narrow_list_from_a_text_of_no_length() {
    char stale[4] = "old";
    OwnedText owned = make_text("Ab", 2, 0);
    lists::CountedString source{};
    source.lead = 0x3c;
    source.text = owned.text;
    source.length = 0;
    source.capacity = 0x1f;
    lists::NarrowNodeList dest{};
    fill_name(dest.name, stale);
    clear_log();
    lists::NarrowListHooks hooks;
    lists::make_narrow_node_list(dest, source, hooks);
    const int node_at = allocated_at(kNarrowHeadBytes);
    const int free_at = freed_at(owned.block);
    OA_CHECK(dest.name.lead == 0x3c);
    OA_CHECK(dest.name.text == nullptr);
    OA_CHECK(dest.name.length == 0);
    OA_CHECK(dest.name.capacity == 0);
    OA_CHECK(dest.nodes.tag == 0);
    OA_CHECK(node_at == 0);
    OA_CHECK(free_at == 1);
    ::operator delete(dest.nodes.head);
}

// An empty source clears a string that held values.
void check_lists_from_an_empty_string_clear_the_old_name() {
    char stale[4] = "old";
    lists::CountedString source{};
    source.lead = 0x02;
    lists::WideNodeList wide{};
    fill_name(wide.name, stale);
    lists::WideListHooks wide_hooks;
    lists::make_wide_node_list(wide, source, 0, wide_hooks);
    OA_CHECK(wide.name.lead == 0x02);
    OA_CHECK(wide.name.text == nullptr);
    OA_CHECK(wide.name.length == 0);
    OA_CHECK(wide.name.capacity == 0);
    ::operator delete(wide.nodes.head);
    lists::NarrowNodeList narrow{};
    fill_name(narrow.name, stale);
    lists::NarrowListHooks narrow_hooks;
    lists::make_narrow_node_list(narrow, source, narrow_hooks);
    OA_CHECK(narrow.name.lead == 0x02);
    OA_CHECK(narrow.name.text == nullptr);
    OA_CHECK(narrow.name.length == 0);
    OA_CHECK(narrow.name.capacity == 0);
    ::operator delete(narrow.nodes.head);
}

// The order: the copy's 33-byte block, then the head node, then the source is freed.
void check_the_source_is_freed_after_the_head_is_made() {
    {
        OwnedText owned = make_text("Ab", 2, 0xff);
        lists::CountedString source{};
        source.lead = 0x01;
        source.text = owned.text;
        source.length = 2;
        source.capacity = 8;
        lists::WideNodeList dest{};
        clear_log();
        lists::WideListHooks hooks;
        lists::make_wide_node_list(dest, source, 0, hooks);
        const int copy_at = allocated_at(0x21);
        const int node_at = allocated_at(kWideHeadBytes);
        const int free_at = freed_at(owned.block);
        OA_CHECK(copy_at == 0);
        OA_CHECK(node_at == 1);
        OA_CHECK(free_at == 2);
        ::operator delete(dest.nodes.head);
        ::operator delete(reinterpret_cast<uint8_t*>(dest.name.text) - 1);
    }
    {
        OwnedText owned = make_text("Ab", 2, 0xff);
        lists::CountedString source{};
        source.lead = 0x01;
        source.text = owned.text;
        source.length = 2;
        source.capacity = 0x22000008;
        lists::NarrowNodeList dest{};
        clear_log();
        lists::NarrowListHooks hooks;
        lists::make_narrow_node_list(dest, source, hooks);
        const int copy_at = allocated_at(0x21);
        const int node_at = allocated_at(kNarrowHeadBytes);
        const int free_at = freed_at(owned.block);
        OA_CHECK(copy_at == 0);
        OA_CHECK(node_at == 1);
        OA_CHECK(free_at == 2);
        OA_CHECK(dest.name.capacity == 0x1f);
        OA_CHECK(dest.nodes.tag == 0x22);
        ::operator delete(dest.nodes.head);
        ::operator delete(reinterpret_cast<uint8_t*>(dest.name.text) - 1);
    }
}

// A copied text has capacity 0x1f, but the byte beside the string is still the top byte of the
// source's capacity.
void check_narrow_list_keeps_the_source_capacity_byte_when_it_copies() {
    OwnedText owned = make_text("No", 2, 0xfe);
    lists::CountedString source{};
    source.lead = 0x11;
    source.text = owned.text;
    source.length = 2;
    source.capacity = 0x2200001f;
    lists::NarrowNodeList dest{};
    lists::NarrowListHooks hooks;
    lists::make_narrow_node_list(dest, source, hooks);
    OA_CHECK(dest.name.text != owned.text);
    OA_CHECK(dest.name.length == 2);
    OA_CHECK(dest.name.capacity == 0x1f);
    OA_CHECK(dest.nodes.tag == 0x22);
    OA_CHECK(share_of(owned.text) == 0xfd);
    ::operator delete(dest.nodes.head);
    ::operator delete(reinterpret_cast<uint8_t*>(dest.name.text) - 1);
    ::operator delete(owned.block);
}

// Two of the four strings are the same buffer at share 253: the first shares it (254), the second
// finds it at the limit and copies.
void check_four_strings_in_order() {
    OwnedText owned = make_text("two", 3, 0xfd);
    lists::FourCountedStrings source{};
    source.text[0].lead = 1;
    source.text[0].text = owned.text;
    source.text[0].length = 3;
    source.text[0].capacity = 0x1f;
    source.text[1].lead = 2;
    source.text[1].text = owned.text;
    source.text[1].length = 3;
    source.text[1].capacity = 0x1f;
    source.text[2].lead = 3;
    source.text[3].lead = 4;
    lists::FourCountedStrings dest{};
    clear_log();
    lists::tdf_copy_four_strings(dest, source);
    const int allocations = g_allocated_count;
    const bool saw_copy = allocated_size(0x21);
    OA_CHECK(dest.text[0].text == owned.text);
    OA_CHECK(dest.text[1].text != owned.text);
    OA_CHECK(dest.text[1].text != nullptr);
    OA_CHECK(std::strcmp(dest.text[1].text, "two") == 0);
    OA_CHECK(dest.text[1].length == 3);
    OA_CHECK(dest.text[1].capacity == 0x1f);
    OA_CHECK(share_of(dest.text[1].text) == 0);
    OA_CHECK(share_of(owned.text) == 0xfe);
    OA_CHECK(allocations == 1);
    OA_CHECK(saw_copy);
    ::operator delete(reinterpret_cast<uint8_t*>(dest.text[1].text) - 1);
    ::operator delete(owned.block);
}

uint32_t word_at(const uint8_t* bytes) {
    return static_cast<uint32_t>(bytes[0]) | (static_cast<uint32_t>(bytes[1]) << 8) |
           (static_cast<uint32_t>(bytes[2]) << 16) | (static_cast<uint32_t>(bytes[3]) << 24);
}

void put_word(uint8_t* bytes, uint32_t value) {
    for (int index = 0; index < 4; ++index) {
        bytes[index] = static_cast<uint8_t>(value >> (8 * index));
    }
}

// Reference cases, generated: set krrzzqvmwv, 5 cases. Do not edit by hand.
enum ReleaseStringBuffer : int8_t { release_string_string, release_string_texts };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseStringRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseStringCase {
    const char* name{};
    ReleaseStringRef receiver{};
    uint8_t release{};
    uint8_t string_lead{};
    uint8_t string_gap[3]{};
    ReleaseStringRef string_text{};
    uint32_t string_length{};
    uint32_t string_capacity{};
    uint8_t texts_share{};
    uint8_t texts_letters[3]{};
    /// Index into release_string_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_string_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseStringCase release_string_cases[] = {
    {"sole owner",
     {release_string_string, 0},
     1u,
     60u,
     {90u, 90u, 90u},
     {release_string_texts, 1},
     2u,
     31u,
     0u,
     {65u, 98u, 0u},
     0,
     5,
     0,
     1},
    {"share 255",
     {release_string_string, 0},
     1u,
     60u,
     {90u, 90u, 90u},
     {release_string_texts, 1},
     2u,
     31u,
     255u,
     {65u, 98u, 0u},
     5,
     5,
     1,
     1},
    {"share 253",
     {release_string_string, 0},
     1u,
     60u,
     {90u, 90u, 90u},
     {release_string_texts, 1},
     2u,
     31u,
     253u,
     {65u, 98u, 0u},
     10,
     6,
     2,
     0},
    {"share 1",
     {release_string_string, 0},
     1u,
     60u,
     {90u, 90u, 90u},
     {release_string_texts, 1},
     2u,
     31u,
     1u,
     {65u, 98u, 0u},
     16,
     6,
     2,
     0},
    {"null text",
     {release_string_string, 0},
     1u,
     60u,
     {90u, 90u, 90u},
     {-1, 0},
     5u,
     31u,
     0u,
     {65u, 98u, 0u},
     22,
     2,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseStringChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleaseStringChange release_string_changes[] = {
    {release_string_string, 4, 0x00},  {release_string_string, 5, 0x00},
    {release_string_string, 7, 0x00},  {release_string_string, 8, 0x00},
    {release_string_string, 12, 0x00}, {release_string_string, 4, 0x00},
    {release_string_string, 5, 0x00},  {release_string_string, 7, 0x00},
    {release_string_string, 8, 0x00},  {release_string_string, 12, 0x00},
    {release_string_string, 4, 0x00},  {release_string_string, 5, 0x00},
    {release_string_string, 7, 0x00},  {release_string_string, 8, 0x00},
    {release_string_string, 12, 0x00}, {release_string_texts, 0, 0xfc},
    {release_string_string, 4, 0x00},  {release_string_string, 5, 0x00},
    {release_string_string, 7, 0x00},  {release_string_string, 8, 0x00},
    {release_string_string, 12, 0x00}, {release_string_texts, 0, 0x00},
    {release_string_string, 8, 0x00},  {release_string_string, 12, 0x00},
};

enum ReleaseStringCalled : uint8_t { release_string_calls_free };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseStringCall {
    ReleaseStringCalled called{};
    uint8_t argument_count{};
    ReleaseStringRef arguments[1]{};
    ReleaseStringRef result{};
};

inline constexpr ReleaseStringCall release_string_calls[] = {
    {release_string_calls_free, 1, {{release_string_texts, 0}}, {-1, 0}},
    {release_string_calls_free, 1, {{release_string_texts, 0}}, {-1, 0}},
};
// End of reference cases krrzzqvmwv.

// Release, against the game's own runs: a sole owner and share 255 free the
// block, any other count goes down by one; text, length and capacity are
// cleared and the lead and gap are kept.
void check_release_counted_string() {
    for (const ReleaseStringCase& game : release_string_cases) {
        OwnedText owned =
            make_text(reinterpret_cast<const char*>(game.texts_letters), 2, game.texts_share);
        uint8_t* texts = owned.block;
        uint8_t image[16] = {};
        image[0] = game.string_lead;
        std::memcpy(image + 1, game.string_gap, 3);
        put_word(image + 8, game.string_length);
        put_word(image + 12, game.string_capacity);
        lists::CountedString string{};
        string.lead = game.string_lead;
        std::memcpy(string.gap, game.string_gap, 3);
        string.text = game.string_text.buffer == release_string_texts
                          ? reinterpret_cast<char*>(texts + game.string_text.offset)
                          : nullptr;
        string.length = game.string_length;
        string.capacity = game.string_capacity;
        uint8_t texts_after[4] = {};
        std::memcpy(texts_after, texts, 4);
        bool pointer_changed = false;
        for (uint32_t row = game.first_change; row < game.first_change + game.change_count; ++row) {
            const ReleaseStringChange& change = release_string_changes[row];
            if (change.buffer == release_string_string) {
                image[change.offset] = change.value;
                pointer_changed = pointer_changed || (change.offset >= 4 && change.offset < 8);
            } else {
                texts_after[change.offset] = change.value;
            }
        }
        const bool game_freed = game.call_count == 1;
        // The one free the game makes is of the block that starts at the share byte.
        for (uint32_t row = game.first_call; row < game.first_call + game.call_count; ++row) {
            const ReleaseStringCall& call = release_string_calls[row];
            OA_CHECK(call.called == release_string_calls_free);
            OA_CHECK(call.arguments[0].buffer == release_string_texts);
            OA_CHECK(call.arguments[0].offset == 0);
        }
        clear_log();
        lists::release_counted_string(string);
        const bool freed = freed_pointer(texts);
        OA_CHECK(freed == game_freed);
        OA_CHECK(g_freed_count == static_cast<int>(game.call_count));
        OA_CHECK(string.lead == image[0]);
        OA_CHECK(std::memcmp(string.gap, image + 1, 3) == 0);
        OA_CHECK(string.length == word_at(image + 8));
        OA_CHECK(string.capacity == word_at(image + 12));
        if (pointer_changed || game.string_text.buffer != release_string_texts) {
            OA_CHECK(string.text == nullptr);
        }
        if (!freed) {
            OA_CHECK(std::memcmp(texts, texts_after, 4) == 0);
            // Freed through the library, as a sole owner's block is.
            texts[0] = 0;
            lists::CountedString tidy{};
            tidy.text = owned.text;
            lists::release_counted_string(tidy);
        }
    }
}

// The copy of four strings, against the game's own runs of the same inputs.

// Reference cases, generated: set rmnssyzpgh, 7 cases. Do not edit by hand.
enum CopyFourStringsBuffer : int8_t {
    copy_four_strings_dest,
    copy_four_strings_source,
    copy_four_strings_texts,
    copy_four_strings_heap
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyFourStringsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CopyFourStringsCase {
    const char* name{};
    CopyFourStringsRef receiver{};
    CopyFourStringsRef from{};
    uint8_t dest_d0_lead{};
    uint8_t dest_d0_gap[3]{};
    CopyFourStringsRef dest_d0_text{};
    uint32_t dest_d0_length{};
    uint32_t dest_d0_capacity{};
    uint8_t dest_d1_lead{};
    uint8_t dest_d1_gap[3]{};
    CopyFourStringsRef dest_d1_text{};
    uint32_t dest_d1_length{};
    uint32_t dest_d1_capacity{};
    uint8_t dest_d2_lead{};
    uint8_t dest_d2_gap[3]{};
    CopyFourStringsRef dest_d2_text{};
    uint32_t dest_d2_length{};
    uint32_t dest_d2_capacity{};
    uint8_t dest_d3_lead{};
    uint8_t dest_d3_gap[3]{};
    CopyFourStringsRef dest_d3_text{};
    uint32_t dest_d3_length{};
    uint32_t dest_d3_capacity{};
    uint8_t source_s0_lead{};
    uint8_t source_s0_gap[3]{};
    CopyFourStringsRef source_s0_text{};
    uint32_t source_s0_length{};
    uint32_t source_s0_capacity{};
    uint8_t source_s1_lead{};
    uint8_t source_s1_gap[3]{};
    CopyFourStringsRef source_s1_text{};
    uint32_t source_s1_length{};
    uint32_t source_s1_capacity{};
    uint8_t source_s2_lead{};
    uint8_t source_s2_gap[3]{};
    CopyFourStringsRef source_s2_text{};
    uint32_t source_s2_length{};
    uint32_t source_s2_capacity{};
    uint8_t source_s3_lead{};
    uint8_t source_s3_gap[3]{};
    CopyFourStringsRef source_s3_text{};
    uint32_t source_s3_length{};
    uint32_t source_s3_capacity{};
    uint8_t texts_t0_share{};
    uint8_t texts_t0_text[7]{};
    uint8_t texts_t1_share{};
    uint8_t texts_t1_text[7]{};
    uint8_t texts_t2_share{};
    uint8_t texts_t2_text[7]{};
    uint8_t texts_t3_share{};
    uint8_t texts_t3_text[7]{};
    CopyFourStringsRef result{};
    /// Index into copy_four_strings_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_four_strings_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CopyFourStringsCase copy_four_strings_cases[] = {
    {"sole, shared, copied at 254 and empty",
     {copy_four_strings_dest, 0},
     {copy_four_strings_source, 0},
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 1},
     9u,
     9u,
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 17},
     9u,
     9u,
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 33},
     9u,
     9u,
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 1},
     9u,
     9u,
     1u,
     {0u, 0u, 0u},
     {copy_four_strings_texts, 1},
     3u,
     31u,
     2u,
     {0u, 0u, 0u},
     {copy_four_strings_texts, 17},
     3u,
     31u,
     3u,
     {0u, 0u, 0u},
     {copy_four_strings_texts, 33},
     5u,
     8u,
     4u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     0u,
     {111u, 110u, 101u, 0u, 0u, 0u, 0u},
     253u,
     {116u, 119u, 111u, 0u, 0u, 0u, 0u},
     254u,
     {116u, 104u, 114u, 101u, 101u, 0u, 0u},
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {copy_four_strings_dest, 0},
     0,
     26,
     0,
     1},
    {"one buffer twice at 253",
     {copy_four_strings_dest, 0},
     {copy_four_strings_source, 0},
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 17},
     9u,
     9u,
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 17},
     9u,
     9u,
     119u,
     {90u, 90u, 90u},
     {-1, 0},
     0u,
     0u,
     119u,
     {90u, 90u, 90u},
     {-1, 0},
     0u,
     0u,
     1u,
     {0u, 0u, 0u},
     {copy_four_strings_texts, 17},
     3u,
     31u,
     2u,
     {0u, 0u, 0u},
     {copy_four_strings_texts, 17},
     3u,
     31u,
     3u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     4u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     253u,
     {116u, 119u, 111u, 0u, 0u, 0u, 0u},
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {copy_four_strings_dest, 0},
     26,
     16,
     1,
     1},
    {"copied at 255",
     {copy_four_strings_dest, 0},
     {copy_four_strings_source, 0},
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 1},
     9u,
     9u,
     119u,
     {90u, 90u, 90u},
     {-1, 0},
     0u,
     0u,
     119u,
     {90u, 90u, 90u},
     {-1, 0},
     0u,
     0u,
     119u,
     {90u, 90u, 90u},
     {-1, 0},
     0u,
     0u,
     1u,
     {0u, 0u, 0u},
     {copy_four_strings_texts, 1},
     2u,
     8u,
     2u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     3u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     4u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     255u,
     {65u, 98u, 0u, 0u, 0u, 0u, 0u},
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {copy_four_strings_dest, 0},
     42,
     11,
     2,
     1},
    {"a text of no length is not shared",
     {copy_four_strings_dest, 0},
     {copy_four_strings_source, 0},
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 1},
     9u,
     9u,
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 17},
     9u,
     9u,
     119u,
     {90u, 90u, 90u},
     {-1, 0},
     0u,
     0u,
     119u,
     {90u, 90u, 90u},
     {-1, 0},
     0u,
     0u,
     1u,
     {0u, 0u, 0u},
     {copy_four_strings_texts, 1},
     0u,
     31u,
     2u,
     {0u, 0u, 0u},
     {copy_four_strings_texts, 17},
     0u,
     31u,
     3u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     4u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     0u,
     {65u, 98u, 0u, 0u, 0u, 0u, 0u},
     3u,
     {67u, 100u, 0u, 0u, 0u, 0u, 0u},
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {copy_four_strings_dest, 0},
     53,
     14,
     3,
     0},
    {"last copied at 254 keeps a wide capacity out",
     {copy_four_strings_dest, 0},
     {copy_four_strings_source, 0},
     119u,
     {90u, 90u, 90u},
     {-1, 0},
     0u,
     0u,
     119u,
     {90u, 90u, 90u},
     {-1, 0},
     0u,
     0u,
     119u,
     {90u, 90u, 90u},
     {-1, 0},
     0u,
     0u,
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 49},
     9u,
     9u,
     1u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     2u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     3u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     4u,
     {0u, 0u, 0u},
     {copy_four_strings_texts, 49},
     4u,
     570425375u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u},
     254u,
     {102u, 111u, 117u, 114u, 0u, 0u, 0u},
     {copy_four_strings_dest, 0},
     67,
     14,
     3,
     1},
    {"shares between 1 and 252",
     {copy_four_strings_dest, 0},
     {copy_four_strings_source, 0},
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 1},
     9u,
     9u,
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 17},
     9u,
     9u,
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 33},
     9u,
     9u,
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 49},
     9u,
     9u,
     1u,
     {0u, 0u, 0u},
     {copy_four_strings_texts, 1},
     1u,
     31u,
     2u,
     {0u, 0u, 0u},
     {copy_four_strings_texts, 17},
     2u,
     31u,
     3u,
     {0u, 0u, 0u},
     {copy_four_strings_texts, 33},
     3u,
     570425375u,
     4u,
     {0u, 0u, 0u},
     {copy_four_strings_texts, 49},
     6u,
     63u,
     1u,
     {97u, 0u, 0u, 0u, 0u, 0u, 0u},
     127u,
     {98u, 99u, 0u, 0u, 0u, 0u, 0u},
     128u,
     {100u, 101u, 102u, 0u, 0u, 0u, 0u},
     252u,
     {103u, 104u, 105u, 106u, 107u, 108u, 0u},
     {copy_four_strings_dest, 0},
     81,
     17,
     4,
     0},
    {"all empty onto held strings",
     {copy_four_strings_dest, 0},
     {copy_four_strings_source, 0},
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 1},
     9u,
     9u,
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 17},
     9u,
     9u,
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 33},
     9u,
     9u,
     119u,
     {90u, 90u, 90u},
     {copy_four_strings_texts, 49},
     9u,
     9u,
     1u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     2u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     3u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     4u,
     {0u, 0u, 0u},
     {-1, 0},
     0u,
     0u,
     0u,
     {122u, 122u, 0u, 0u, 0u, 0u, 0u},
     0u,
     {122u, 122u, 0u, 0u, 0u, 0u, 0u},
     0u,
     {122u, 122u, 0u, 0u, 0u, 0u, 0u},
     0u,
     {122u, 122u, 0u, 0u, 0u, 0u, 0u},
     {copy_four_strings_dest, 0},
     98,
     24,
     4,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyFourStringsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CopyFourStringsChange copy_four_strings_changes[] = {
    {copy_four_strings_dest, 0, 0x01},   {copy_four_strings_dest, 8, 0x03},
    {copy_four_strings_dest, 12, 0x1f},  {copy_four_strings_dest, 16, 0x02},
    {copy_four_strings_dest, 24, 0x03},  {copy_four_strings_dest, 28, 0x1f},
    {copy_four_strings_dest, 32, 0x03},  {copy_four_strings_dest, 36, 0x01},
    {copy_four_strings_dest, 37, 0x13},  {copy_four_strings_dest, 40, 0x05},
    {copy_four_strings_dest, 44, 0x1f},  {copy_four_strings_dest, 48, 0x04},
    {copy_four_strings_dest, 52, 0x00},  {copy_four_strings_dest, 53, 0x00},
    {copy_four_strings_dest, 55, 0x00},  {copy_four_strings_dest, 56, 0x00},
    {copy_four_strings_dest, 60, 0x00},  {copy_four_strings_texts, 0, 0x01},
    {copy_four_strings_texts, 16, 0xfe}, {copy_four_strings_heap, 0, 0x00},
    {copy_four_strings_heap, 1, 0x74},   {copy_four_strings_heap, 2, 0x68},
    {copy_four_strings_heap, 3, 0x72},   {copy_four_strings_heap, 4, 0x65},
    {copy_four_strings_heap, 5, 0x65},   {copy_four_strings_heap, 6, 0x00},
    {copy_four_strings_dest, 0, 0x01},   {copy_four_strings_dest, 8, 0x03},
    {copy_four_strings_dest, 12, 0x1f},  {copy_four_strings_dest, 16, 0x02},
    {copy_four_strings_dest, 20, 0x01},  {copy_four_strings_dest, 21, 0x13},
    {copy_four_strings_dest, 24, 0x03},  {copy_four_strings_dest, 28, 0x1f},
    {copy_four_strings_dest, 32, 0x03},  {copy_four_strings_dest, 48, 0x04},
    {copy_four_strings_texts, 16, 0xfe}, {copy_four_strings_heap, 0, 0x00},
    {copy_four_strings_heap, 1, 0x74},   {copy_four_strings_heap, 2, 0x77},
    {copy_four_strings_heap, 3, 0x6f},   {copy_four_strings_heap, 4, 0x00},
    {copy_four_strings_dest, 0, 0x01},   {copy_four_strings_dest, 5, 0x13},
    {copy_four_strings_dest, 8, 0x02},   {copy_four_strings_dest, 12, 0x1f},
    {copy_four_strings_dest, 16, 0x02},  {copy_four_strings_dest, 32, 0x03},
    {copy_four_strings_dest, 48, 0x04},  {copy_four_strings_heap, 0, 0x00},
    {copy_four_strings_heap, 1, 0x41},   {copy_four_strings_heap, 2, 0x62},
    {copy_four_strings_heap, 3, 0x00},   {copy_four_strings_dest, 0, 0x01},
    {copy_four_strings_dest, 4, 0x00},   {copy_four_strings_dest, 5, 0x00},
    {copy_four_strings_dest, 7, 0x00},   {copy_four_strings_dest, 8, 0x00},
    {copy_four_strings_dest, 12, 0x00},  {copy_four_strings_dest, 16, 0x02},
    {copy_four_strings_dest, 20, 0x00},  {copy_four_strings_dest, 21, 0x00},
    {copy_four_strings_dest, 23, 0x00},  {copy_four_strings_dest, 24, 0x00},
    {copy_four_strings_dest, 28, 0x00},  {copy_four_strings_dest, 32, 0x03},
    {copy_four_strings_dest, 48, 0x04},  {copy_four_strings_dest, 0, 0x01},
    {copy_four_strings_dest, 16, 0x02},  {copy_four_strings_dest, 32, 0x03},
    {copy_four_strings_dest, 48, 0x04},  {copy_four_strings_dest, 52, 0x01},
    {copy_four_strings_dest, 53, 0x13},  {copy_four_strings_dest, 56, 0x04},
    {copy_four_strings_dest, 60, 0x1f},  {copy_four_strings_heap, 0, 0x00},
    {copy_four_strings_heap, 1, 0x66},   {copy_four_strings_heap, 2, 0x6f},
    {copy_four_strings_heap, 3, 0x75},   {copy_four_strings_heap, 4, 0x72},
    {copy_four_strings_heap, 5, 0x00},   {copy_four_strings_dest, 0, 0x01},
    {copy_four_strings_dest, 8, 0x01},   {copy_four_strings_dest, 12, 0x1f},
    {copy_four_strings_dest, 16, 0x02},  {copy_four_strings_dest, 24, 0x02},
    {copy_four_strings_dest, 28, 0x1f},  {copy_four_strings_dest, 32, 0x03},
    {copy_four_strings_dest, 40, 0x03},  {copy_four_strings_dest, 44, 0x1f},
    {copy_four_strings_dest, 47, 0x22},  {copy_four_strings_dest, 48, 0x04},
    {copy_four_strings_dest, 56, 0x06},  {copy_four_strings_dest, 60, 0x3f},
    {copy_four_strings_texts, 0, 0x02},  {copy_four_strings_texts, 16, 0x80},
    {copy_four_strings_texts, 32, 0x81}, {copy_four_strings_texts, 48, 0xfd},
    {copy_four_strings_dest, 0, 0x01},   {copy_four_strings_dest, 4, 0x00},
    {copy_four_strings_dest, 5, 0x00},   {copy_four_strings_dest, 7, 0x00},
    {copy_four_strings_dest, 8, 0x00},   {copy_four_strings_dest, 12, 0x00},
    {copy_four_strings_dest, 16, 0x02},  {copy_four_strings_dest, 20, 0x00},
    {copy_four_strings_dest, 21, 0x00},  {copy_four_strings_dest, 23, 0x00},
    {copy_four_strings_dest, 24, 0x00},  {copy_four_strings_dest, 28, 0x00},
    {copy_four_strings_dest, 32, 0x03},  {copy_four_strings_dest, 36, 0x00},
    {copy_four_strings_dest, 37, 0x00},  {copy_four_strings_dest, 39, 0x00},
    {copy_four_strings_dest, 40, 0x00},  {copy_four_strings_dest, 44, 0x00},
    {copy_four_strings_dest, 48, 0x04},  {copy_four_strings_dest, 52, 0x00},
    {copy_four_strings_dest, 53, 0x00},  {copy_four_strings_dest, 55, 0x00},
    {copy_four_strings_dest, 56, 0x00},  {copy_four_strings_dest, 60, 0x00},
};

enum CopyFourStringsCalled : uint8_t {
    copy_four_strings_calls_allocate,
    copy_four_strings_calls_free,
    copy_four_strings_calls_too_long
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CopyFourStringsCall {
    CopyFourStringsCalled called{};
    uint8_t argument_count{};
    CopyFourStringsRef arguments[1]{};
    CopyFourStringsRef result{};
};

inline constexpr CopyFourStringsCall copy_four_strings_calls[] = {
    {copy_four_strings_calls_allocate, 1, {{-1, 33}}, {copy_four_strings_heap, 0}},
    {copy_four_strings_calls_allocate, 1, {{-1, 33}}, {copy_four_strings_heap, 0}},
    {copy_four_strings_calls_allocate, 1, {{-1, 33}}, {copy_four_strings_heap, 0}},
    {copy_four_strings_calls_allocate, 1, {{-1, 33}}, {copy_four_strings_heap, 0}},
};
// End of reference cases rmnssyzpgh.

// Where a reference of a case points in this test's own buffers.
uint8_t* place_of(const CopyFourStringsRef& ref, uint8_t* texts) {
    if (ref.buffer == copy_four_strings_texts) {
        return texts + ref.offset;
    }
    return nullptr;
}

struct StringFields {
    uint8_t lead{};
    const uint8_t* gap{};
    const CopyFourStringsRef* text{};
    uint32_t length{};
    uint32_t capacity{};
};

void fill_string(
    lists::CountedString& string, uint8_t* image, const StringFields& fields, uint8_t* texts
) {
    string.lead = fields.lead;
    string.gap[0] = fields.gap[0];
    string.gap[1] = fields.gap[1];
    string.gap[2] = fields.gap[2];
    string.text = reinterpret_cast<char*>(place_of(*fields.text, texts));
    string.length = fields.length;
    string.capacity = fields.capacity;
    image[0] = fields.lead;
    image[1] = fields.gap[0];
    image[2] = fields.gap[1];
    image[3] = fields.gap[2];
    put_word(image + 8, fields.length);
    put_word(image + 12, fields.capacity);
}

void check_four_strings_against_the_game() {
    // The game's heap block starts filled with this byte, so every byte the
    // copy writes shows.
    constexpr uint8_t heap_fill = 0xee;
    for (const CopyFourStringsCase& game : copy_four_strings_cases) {
        uint8_t texts[64] = {};
        const uint8_t* shares[4] = {
            &game.texts_t0_share, &game.texts_t1_share, &game.texts_t2_share, &game.texts_t3_share
        };
        const uint8_t* letters[4] = {
            game.texts_t0_text, game.texts_t1_text, game.texts_t2_text, game.texts_t3_text
        };
        for (int index = 0; index < 4; ++index) {
            texts[16 * index] = *shares[index];
            std::memcpy(texts + 16 * index + 1, letters[index], 7);
        }
        const StringFields dest_fields[4] = {
            {game.dest_d0_lead,
             game.dest_d0_gap,
             &game.dest_d0_text,
             game.dest_d0_length,
             game.dest_d0_capacity},
            {game.dest_d1_lead,
             game.dest_d1_gap,
             &game.dest_d1_text,
             game.dest_d1_length,
             game.dest_d1_capacity},
            {game.dest_d2_lead,
             game.dest_d2_gap,
             &game.dest_d2_text,
             game.dest_d2_length,
             game.dest_d2_capacity},
            {game.dest_d3_lead,
             game.dest_d3_gap,
             &game.dest_d3_text,
             game.dest_d3_length,
             game.dest_d3_capacity},
        };
        const StringFields source_fields[4] = {
            {game.source_s0_lead,
             game.source_s0_gap,
             &game.source_s0_text,
             game.source_s0_length,
             game.source_s0_capacity},
            {game.source_s1_lead,
             game.source_s1_gap,
             &game.source_s1_text,
             game.source_s1_length,
             game.source_s1_capacity},
            {game.source_s2_lead,
             game.source_s2_gap,
             &game.source_s2_text,
             game.source_s2_length,
             game.source_s2_capacity},
            {game.source_s3_lead,
             game.source_s3_gap,
             &game.source_s3_text,
             game.source_s3_length,
             game.source_s3_capacity},
        };
        lists::FourCountedStrings dest{};
        lists::FourCountedStrings source{};
        uint8_t dest_image[64] = {};
        uint8_t source_image[64] = {};
        for (int index = 0; index < 4; ++index) {
            fill_string(dest.text[index], dest_image + 16 * index, dest_fields[index], texts);
            fill_string(source.text[index], source_image + 16 * index, source_fields[index], texts);
        }
        const lists::FourCountedStrings dest_before = dest;
        const lists::FourCountedStrings source_before = source;
        uint8_t texts_after[64] = {};
        std::memcpy(texts_after, texts, sizeof texts);
        uint8_t heap_after[64] = {};
        std::memset(heap_after, heap_fill, sizeof heap_after);
        bool pointer_changed[4] = {};
        bool source_changed = false;
        for (uint32_t row = game.first_change; row < game.first_change + game.change_count; ++row) {
            const CopyFourStringsChange& change = copy_four_strings_changes[row];
            if (change.buffer == copy_four_strings_dest) {
                dest_image[change.offset] = change.value;
                const uint32_t within = change.offset % 16;
                if (within >= 4 && within < 8) {
                    pointer_changed[change.offset / 16] = true;
                }
            } else if (change.buffer == copy_four_strings_texts) {
                texts_after[change.offset] = change.value;
            } else if (change.buffer == copy_four_strings_heap) {
                heap_after[change.offset] = change.value;
            } else {
                source_changed = true;
            }
        }
        clear_log();
        lists::FourCountedStrings* copied = lists::tdf_copy_four_strings(dest, source);
        const int allocations = g_allocated_count;
        const int frees = g_freed_count;
        std::size_t sizes[kLogCap] = {};
        for (int index = 0; index < allocations && index < kLogCap; ++index) {
            sizes[index] = g_sizes[index];
        }
        OA_CHECK(game.result.buffer == copy_four_strings_dest);
        OA_CHECK(copied == &dest);
        OA_CHECK(!source_changed);
        for (int index = 0; index < 4; ++index) {
            const uint8_t* image = dest_image + 16 * index;
            const lists::CountedString& got = dest.text[index];
            OA_CHECK(got.lead == image[0]);
            OA_CHECK(got.gap[0] == image[1]);
            OA_CHECK(got.gap[1] == image[2]);
            OA_CHECK(got.gap[2] == image[3]);
            OA_CHECK(got.length == word_at(image + 8));
            OA_CHECK(got.capacity == word_at(image + 12));
            if (!pointer_changed[index]) {
                OA_CHECK(got.text == dest_before.text[index].text);
            } else if (word_at(image + 8) == 0) {
                OA_CHECK(got.text == nullptr);
            } else {
                OA_CHECK(got.text != nullptr);
                OA_CHECK(got.text != dest_before.text[index].text);
                const bool in_texts = got.text != nullptr &&
                                      reinterpret_cast<uint8_t*>(got.text) >= texts &&
                                      reinterpret_cast<uint8_t*>(got.text) < texts + sizeof texts;
                OA_CHECK(!in_texts);
                if (got.text != nullptr && !in_texts) {
                    const auto* block = reinterpret_cast<const uint8_t*>(got.text) - 1;
                    OA_CHECK(std::memcmp(block, heap_after, got.length + 2) == 0);
                }
            }
            const lists::CountedString& kept = source.text[index];
            const lists::CountedString& was = source_before.text[index];
            OA_CHECK(kept.lead == was.lead);
            OA_CHECK(kept.text == was.text);
            OA_CHECK(kept.length == was.length);
            OA_CHECK(kept.capacity == was.capacity);
        }
        OA_CHECK(std::memcmp(texts, texts_after, sizeof texts) == 0);
        int game_allocations = 0;
        int game_frees = 0;
        for (uint32_t row = game.first_call; row < game.first_call + game.call_count; ++row) {
            const CopyFourStringsCall& call = copy_four_strings_calls[row];
            if (call.called == copy_four_strings_calls_allocate) {
                OA_CHECK(game_allocations < allocations);
                if (game_allocations < allocations) {
                    OA_CHECK(
                        sizes[game_allocations] ==
                        static_cast<std::size_t>(call.arguments[0].offset)
                    );
                }
                game_allocations += 1;
            } else {
                game_frees += 1;
            }
        }
        OA_CHECK(allocations == game_allocations);
        OA_CHECK(frees == game_frees);
        for (int index = 0; index < 4; ++index) {
            const lists::CountedString& got = dest.text[index];
            const bool in_texts = got.text == nullptr ||
                                  (reinterpret_cast<uint8_t*>(got.text) >= texts &&
                                   reinterpret_cast<uint8_t*>(got.text) < texts + sizeof texts);
            if (!in_texts) {
                ::operator delete(reinterpret_cast<uint8_t*>(got.text) - 1);
            }
        }
    }
}

} // namespace

void* operator new(std::size_t size) {
    if (size == 0) {
        size = 1;
    }
    void* pointer = std::malloc(size);
    if (pointer == nullptr) {
        throw std::bad_alloc();
    }
    if (g_allocated_count < kLogCap) {
        g_sizes[g_allocated_count] = size;
        g_allocated[g_allocated_count] = pointer;
        g_allocated_at[g_allocated_count] = g_sequence++;
        g_allocated_count += 1;
    }
    return pointer;
}

void operator delete(void* pointer) noexcept {
    if (pointer != nullptr && g_freed_count < kLogCap) {
        g_freed[g_freed_count] = pointer;
        g_freed_at[g_freed_count] = g_sequence++;
        g_freed_count += 1;
    }
    std::free(pointer);
}

void operator delete(void* pointer, std::size_t) noexcept {
    ::operator delete(pointer);
}

int main() {
    check_list_is_empty();
    check_wide_list_takes_a_sole_string();
    check_wide_list_keeps_the_mark_high_byte();
    check_wide_list_from_an_empty_string();
    check_wide_list_shares_below_the_limit();
    check_wide_list_copies_at_the_share_limit();
    check_wide_list_frees_a_frozen_source();
    check_narrow_list();
    check_narrow_list_from_an_empty_string();
    check_four_strings();
    check_release_counted_string();
    check_wide_list_from_a_text_of_no_length();
    check_wide_list_from_a_shared_text_of_no_length();
    check_narrow_list_from_a_text_of_no_length();
    check_lists_from_an_empty_string_clear_the_old_name();
    check_the_source_is_freed_after_the_head_is_made();
    check_narrow_list_keeps_the_source_capacity_byte_when_it_copies();
    check_four_strings_in_order();
    check_four_strings_against_the_game();
#ifndef _WIN32
    check_a_too_long_string_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
