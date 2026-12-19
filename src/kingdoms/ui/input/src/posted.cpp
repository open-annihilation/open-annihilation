// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/input.hpp"

#include <cstring>

namespace oa::kingdoms::ui::input {
namespace {

int32_t load32(const uint8_t* service, uint32_t offset) noexcept {
    int32_t value;
    std::memcpy(&value, service + offset, sizeof value);
    return value;
}

void store32(uint8_t* service, uint32_t offset, int32_t value) noexcept {
    std::memcpy(service + offset, &value, sizeof value);
}

int32_t slot_at(const uint8_t* service, int32_t index) noexcept {
    return load32(service, posted_slots_at + static_cast<uint32_t>(index) * sizeof(int32_t));
}

bool rejects(PostedFilter filter, void* context, int32_t event) noexcept {
    if (filter == nullptr)
        return false;
    const int32_t answer = filter(event, context);
    return static_cast<uint8_t>(answer) != 0;
}

int32_t advance(uint8_t* service, int32_t read) noexcept {
    const int32_t capacity = load32(service, posted_capacity_at);
    int32_t next = read + 1;
    if (next == capacity)
        next = 0;
    store32(service, posted_read_at, next);
    return next;
}

} // namespace

void choose_cursor(KingdomsCursorHandler& handler, int32_t index) noexcept {
    // The fallback cursor is the int32 at byte 0x409, after the call table.
    static_assert(sizeof(KingdomsCursorHandler) == 0x415);
    static_assert(0x409 + sizeof(int32_t) <= sizeof(KingdomsCursorHandler));
    constexpr int32_t cursor_table = 32;
    if (index > -2 && index < cursor_table) {
        auto* bytes = reinterpret_cast<uint8_t*>(&handler);
        std::memcpy(bytes + 0x409, &index, sizeof index);
    }
}

int32_t peek_posted(uint8_t* service, PostedFilter filter, void* context) noexcept {
    int32_t read = load32(service, posted_read_at);
    int32_t write = load32(service, posted_write_at);
    while (write != read) {
        const int32_t event = slot_at(service, read);
        if (!rejects(filter, context, event)) {
            if (event != 0)
                return event;
        } else {
            advance(service, read);
        }
        read = load32(service, posted_read_at);
        write = load32(service, posted_write_at);
    }
    return 0;
}

int32_t read_posted(uint8_t* service, PostedFilter filter, void* context) noexcept {
    int32_t read = load32(service, posted_read_at);
    int32_t write = load32(service, posted_write_at);
    while (write != read) {
        const int32_t event = slot_at(service, read);
        read = advance(service, read);
        if (!rejects(filter, context, event) && event != 0)
            return event;
        write = load32(service, posted_write_at);
    }
    return 0;
}

void set_posted_limit(uint8_t* service, int32_t limit) noexcept {
    const int32_t stored = limit < posted_slot_limit + 1 ? limit : posted_slot_limit;
    store32(service, posted_capacity_at, stored);
    store32(service, posted_write_at, 0);
    store32(service, posted_read_at, 0);
}

} // namespace oa::kingdoms::ui::input
