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

std::size_t g_sizes[kLogCap];
void* g_allocated[kLogCap];
int g_allocated_count = 0;
void* g_freed[kLogCap];
int g_freed_count = 0;

void clear_log() {
    g_allocated_count = 0;
    g_freed_count = 0;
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

void count_wide_unlink(void*, lists::WideNodeList*, lists::WideNode**, lists::WideNode*) {
    g_wide_unlinks += 1;
}

void count_narrow_unlink(void*, lists::NarrowNodeList*, lists::NarrowNode**, lists::NarrowNode*) {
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
    dest.gap_after_mark[0] = 0x5a;
    dest.gap_after_mark[1] = 0x5a;
    dest.gap_after_mark[2] = 0x5a;
    g_wide_unlinks = 0;
    clear_log();
    lists::WideListHooks hooks;
    hooks.unlink_wide_node = count_wide_unlink;
    lists::WideNodeList* built = lists::make_wide_node_list(dest, source, 0, hooks);
    const bool saw_node = allocated_size(0x48);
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
    OA_CHECK(dest.mark_high == 0);
    OA_CHECK(dest.gap_after_mark[0] == 0x5a);
    OA_CHECK(dest.gap_after_mark[1] == 0x5a);
    OA_CHECK(dest.gap_after_mark[2] == 0x5a);
    OA_CHECK(saw_node);
    OA_CHECK(!source_freed);
    OA_CHECK(dest.head != nullptr);
    OA_CHECK(dest.head->next == dest.head);
    OA_CHECK(dest.head->previous == dest.head);
    OA_CHECK(dest.count == 0);
    OA_CHECK(dest.current == dest.head);
    OA_CHECK(unlinks == 0);
    ::operator delete(dest.head);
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
    OA_CHECK(dest.mark_high == 0xab);
    ::operator delete(dest.head);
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
    OA_CHECK(dest.mark_high == 0);
    OA_CHECK(dest.count == 0);
    OA_CHECK(dest.current == dest.head);
    ::operator delete(dest.head);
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
    ::operator delete(dest.head);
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
    ::operator delete(dest.head);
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
    ::operator delete(dest.head);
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
    dest.gap_after_capacity[0] = 0x5a;
    dest.gap_after_capacity[1] = 0x5a;
    dest.gap_after_capacity[2] = 0x5a;
    dest.spare = 0xffffffffu;
    g_narrow_unlinks = 0;
    clear_log();
    lists::NarrowListHooks hooks;
    hooks.unlink_narrow_node = count_narrow_unlink;
    lists::NarrowNodeList* built = lists::make_narrow_node_list(dest, source, hooks);
    const bool saw_node = allocated_size(0x2c);
    const int unlinks = g_narrow_unlinks;
    OA_CHECK(built == &dest);
    OA_CHECK(dest.name.lead == 0x11);
    OA_CHECK(dest.name.gap[0] == 0x5a);
    OA_CHECK(dest.name.text == owned.text);
    OA_CHECK(dest.name.length == 2);
    OA_CHECK(dest.name.capacity == 0x2200001f);
    OA_CHECK(std::strcmp(dest.name.text, "No") == 0);
    OA_CHECK(share_of(dest.name.text) == 0);
    OA_CHECK(dest.capacity_high == 0x22);
    OA_CHECK(dest.gap_after_capacity[0] == 0x5a);
    OA_CHECK(dest.gap_after_capacity[1] == 0x5a);
    OA_CHECK(dest.gap_after_capacity[2] == 0x5a);
    OA_CHECK(saw_node);
    OA_CHECK(dest.head != nullptr);
    OA_CHECK(dest.head->next == dest.head);
    OA_CHECK(dest.head->previous == dest.head);
    OA_CHECK(dest.count == 0);
    OA_CHECK(dest.current == dest.head);
    OA_CHECK(dest.spare == 0);
    OA_CHECK(unlinks == 0);
    ::operator delete(dest.head);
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
    OA_CHECK(dest.capacity_high == 0);
    OA_CHECK(dest.count == 0);
    OA_CHECK(dest.current == dest.head);
    ::operator delete(dest.head);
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
        g_allocated_count += 1;
    }
    return pointer;
}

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
    check_wide_list_takes_a_sole_string();
    check_wide_list_keeps_the_mark_high_byte();
    check_wide_list_from_an_empty_string();
    check_wide_list_shares_below_the_limit();
    check_wide_list_copies_at_the_share_limit();
    check_wide_list_frees_a_frozen_source();
    check_narrow_list();
    check_narrow_list_from_an_empty_string();
    check_four_strings();
#ifndef _WIN32
    check_a_too_long_string_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
