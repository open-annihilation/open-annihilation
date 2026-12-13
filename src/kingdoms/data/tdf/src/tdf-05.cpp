// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Counted strings and the two empty node lists built beside them.

#include "oa/kingdoms/data/tdf.hpp"
#include "oa/kingdoms/data/tdf/lists.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace oa::kingdoms::data::tdf::lists {
namespace {

template <typename Fn>
Fn need(Fn function, const char* name) {
    if (function == nullptr) {
        not_implemented(name);
    }
    return function;
}

uint8_t& share_byte(char* text) {
    return *(reinterpret_cast<uint8_t*>(text) - 1);
}

void end_too_long() {
    std::fprintf(stderr, "counted string is too long\n");
    std::fflush(stderr);
    std::abort();
}

/// Takes the whole source into dest, which already holds no buffer.
///
/// The start is the first byte and the requested count is the full 32-bit
/// range. A stored length cannot be longer than that, so the available count
/// is the stored length and the whole text is taken.
void take_whole_string(CountedString& dest, const CountedString& source) {
    const uint32_t available = source.length;
    if (available != 0 && source.text != nullptr && share_byte(source.text) < 0xfe) {
        dest.text = source.text;
        dest.length = source.length;
        dest.capacity = source.capacity;
        share_byte(dest.text) = static_cast<uint8_t>(share_byte(dest.text) + 1);
        return;
    }
    if (available > 0xfffffffd) {
        end_too_long();
    }
    if (available == 0 || source.text == nullptr) {
        return;
    }
    uint32_t capacity = available | 0x1f;
    if (capacity > 0xfffffffd) {
        capacity = available;
    }
    auto* block = static_cast<uint8_t*>(::operator new(static_cast<std::size_t>(capacity) + 2));
    block[0] = 0;
    char* text = reinterpret_cast<char*>(block + 1);
    std::memcpy(text, source.text, available);
    text[available] = '\0';
    dest.text = text;
    dest.length = available;
    dest.capacity = capacity;
}

} // namespace

void release_counted_string(CountedString& string) {
    if (string.text != nullptr) {
        uint8_t& share = share_byte(string.text);
        if (share == 0 || share == 0xff) {
            ::operator delete(&share);
        } else {
            share = static_cast<uint8_t>(share - 1);
        }
    }
    string.text = nullptr;
    string.length = 0;
    string.capacity = 0;
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

WideNodeList* make_wide_node_list(
    WideNodeList& dest, CountedString& source, uint32_t mark, const WideListHooks& hooks
) {
    dest.name.lead = source.lead;
    dest.name.text = nullptr;
    dest.name.length = 0;
    dest.name.capacity = 0;
    take_whole_string(dest.name, source);
    dest.mark = mark;
    dest.nodes.tag = static_cast<uint8_t>(mark >> 24);
    auto* head = static_cast<WideNode*>(::operator new(sizeof(WideNode)));
    head->next = head;
    head->previous = head;
    dest.nodes.head = head;
    dest.nodes.count = 0;
    WideNode* node = head->next;
    if (node != head) {
        do {
            WideNode* next = node->next;
            WideNode* out = nullptr;
            need(hooks.unlink_wide_node, "unlink_wide_node")(
                hooks.context, &dest.nodes, &out, node
            );
            node = next;
        } while (node != head);
    }
    dest.current = dest.nodes.head->next;
    CountedString held = source;
    release_counted_string(held);
    return &dest;
}

NarrowNodeList*
make_narrow_node_list(NarrowNodeList& dest, CountedString& source, const NarrowListHooks& hooks) {
    dest.name.lead = source.lead;
    dest.name.text = nullptr;
    dest.name.length = 0;
    dest.name.capacity = 0;
    take_whole_string(dest.name, source);
    dest.nodes.tag = static_cast<uint8_t>(source.capacity >> 24);
    auto* head = static_cast<NarrowNode*>(::operator new(sizeof(NarrowNode)));
    head->next = head;
    head->previous = head;
    dest.nodes.head = head;
    dest.nodes.count = 0;
    dest.spare = 0;
    NarrowNode* node = head->next;
    if (node != head) {
        do {
            NarrowNode* next = node->next;
            NarrowNode* out = nullptr;
            need(hooks.unlink_narrow_node, "unlink_narrow_node")(
                hooks.context, &dest.nodes, &out, node
            );
            node = next;
        } while (node != head);
    }
    dest.current = dest.nodes.head->next;
    CountedString held = source;
    release_counted_string(held);
    return &dest;
}

FourCountedStrings*
tdf_copy_four_strings(FourCountedStrings& dest, const FourCountedStrings& source) {
    for (int index = 0; index < 4; ++index) {
        dest.text[index].lead = source.text[index].lead;
        dest.text[index].text = nullptr;
        dest.text[index].length = 0;
        dest.text[index].capacity = 0;
        take_whole_string(dest.text[index], source.text[index]);
    }
    return &dest;
}

} // namespace oa::kingdoms::data::tdf::lists
