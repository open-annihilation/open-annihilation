// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the picture tests share: a case's buffers laid out as the game was
// given them, 32-bit references into them, the picture access over them, the
// part of the display a lock reads, and the check that the bytes the game
// changed, and only those, changed. A reference the game stored is its own
// address, so a stored reference is checked by what it names instead of by
// its bytes.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/present/drawing/access.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <string_view>
#include <vector>

namespace oa::kingdoms::present::core::picture_cases {

namespace core = oa::kingdoms::present::core;
namespace drawing = oa::present::drawing;

namespace core = oa::kingdoms::present::core;
namespace drawing = oa::present::drawing;

// A case's buffers, in the order the description listed them. A reference
// names a buffer and an offset: the buffer's index plus one in the low byte,
// so that no reference has a zero low byte, and the offset above it.
constexpr uint32_t reference_offset_shift = 8;
constexpr uint32_t reference_buffer_mask = 0xff;

struct Buffers {
    std::vector<std::vector<uint8_t>> bytes;

    /// Adds a buffer of `size` bytes, each `fill`.
    void add(size_t size, uint8_t fill) { bytes.emplace_back(size, fill); }

    /// Stores one byte.
    void put8(size_t buffer, size_t offset, uint32_t value) {
        bytes[buffer][offset] = static_cast<uint8_t>(value);
    }

    /// Stores a little-endian 16-bit value.
    void put16(size_t buffer, size_t offset, uint32_t value) {
        put8(buffer, offset, value);
        put8(buffer, offset + 1, value >> 8);
    }

    /// Stores a little-endian 32-bit value.
    void put32(size_t buffer, size_t offset, uint32_t value) {
        put16(buffer, offset, value);
        put16(buffer, offset + 2, value >> 16);
    }

    /// @return the little-endian 32-bit value at an offset of a buffer
    uint32_t get32(size_t buffer, size_t offset) const {
        const auto& b = bytes[buffer];
        return static_cast<uint32_t>(b[offset]) | (static_cast<uint32_t>(b[offset + 1]) << 8) |
               (static_cast<uint32_t>(b[offset + 2]) << 16) |
               (static_cast<uint32_t>(b[offset + 3]) << 24);
    }

    /// Stores bytes written as lower-case hexadecimal digits.
    void put_hex(size_t buffer, size_t offset, std::string_view hex) {
        auto nibble = [](char c) {
            return static_cast<uint32_t>(c <= '9' ? c - '0' : c - 'a' + 10);
        };
        for (size_t i = 0; i + 1 < hex.size(); i += 2) {
            put8(buffer, offset + i / 2, (nibble(hex[i]) << 4) | nibble(hex[i + 1]));
        }
    }

    /// @return the reference that names an offset of a buffer
    static uint32_t reference(size_t buffer, size_t offset) {
        return (static_cast<uint32_t>(offset) << reference_offset_shift) |
               static_cast<uint32_t>(buffer + 1);
    }

    /// Stores a case's reference: a buffer and offset, or a plain number.
    template <typename Ref>
    void put_ref(size_t buffer, size_t offset, const Ref& ref) {
        put32(
            buffer,
            offset,
            ref.buffer >= 0
                ? reference(static_cast<size_t>(ref.buffer), static_cast<size_t>(ref.offset))
                : static_cast<uint32_t>(ref.offset)
        );
    }

    /// @return the record laid out at the start of a buffer
    template <typename Record>
    Record& record(size_t buffer) {
        return *reinterpret_cast<Record*>(bytes[buffer].data());
    }
};

/// @return the address a reference names, or null for one that names no buffer
inline uint8_t* resolve_reference(void* context, core::PictureReference reference) {
    auto* buffers = static_cast<Buffers*>(context);
    const uint32_t index = reference & reference_buffer_mask;
    if (index == 0 || index > buffers->bytes.size()) {
        return nullptr;
    }
    return buffers->bytes[index - 1].data() + (reference >> reference_offset_shift);
}

/// @return the reference that names an address inside a buffer, or 0
inline core::PictureReference refer_to(void* context, const void* address) {
    auto* buffers = static_cast<Buffers*>(context);
    const auto* at = static_cast<const uint8_t*>(address);
    const std::less<const uint8_t*> less;
    for (size_t i = 0; i < buffers->bytes.size(); ++i) {
        const auto& b = buffers->bytes[i];
        // The address just past this buffer may be the start of the next one.
        if (!less(at, b.data()) && less(at, b.data() + b.size())) {
            return Buffers::reference(i, static_cast<size_t>(at - b.data()));
        }
    }
    return 0;
}

/// @return the picture access over a case's buffers
inline core::PictureAccess access_for(Buffers& buffers) {
    core::PictureAccess access{};
    access.context = &buffers;
    access.resolve = resolve_reference;
    access.refer = refer_to;
    return access;
}

// The part of the display record a lock and the active surface read, as the
// game lays it out. The display record's owner keeps the rest.
struct DrawTargetDisplay {
    uint8_t before_active_surface[0x20]{};
    core::PictureReference active_surface{};
    uint8_t before_use_active_surface[0x1c]{};
    int32_t use_active_surface{};
    uint8_t after_use_active_surface[0x1c]{};
};

OA_ASSERT_OFFSET(DrawTargetDisplay, active_surface, 0x20);
OA_ASSERT_OFFSET(DrawTargetDisplay, use_active_surface, 0x40);
OA_ASSERT_SIZE(DrawTargetDisplay, 0x60);

// The picture access with the display's draw target. When the display does
// not draw on its active surface a lock copies nothing.
struct DisplayAccess : core::PictureAccess {
    using Display = DrawTargetDisplay;

    /// @return use_active_surface
    static int32_t use_active_surface(const Display& display) noexcept {
        return display.use_active_surface;
    }

    /// Stores use_active_surface.
    static void set_use_active_surface(Display& display, int32_t use) noexcept {
        display.use_active_surface = use;
    }

    /// @return the active surface
    core::PictureSurface* active_surface(const Display& display) const noexcept {
        return reinterpret_cast<core::PictureSurface*>(resolve(context, display.active_surface));
    }

    /// Stores the active surface's reference.
    void set_active_surface(Display& display, core::PictureSurface* surface) const noexcept {
        display.active_surface = refer(context, surface);
    }

    /// @return null: a lock while the display is idle copies nothing
    static const core::PictureSurface* idle_surface(const Display&) noexcept { return nullptr; }
};

// A byte range of one buffer that holds a reference the game stores.
struct Skip {
    int32_t buffer{-1};
    size_t first{};
    size_t end{};
};

/// Applies a case's changes to the buffers as they were before it and checks
/// the buffers after it byte by byte, outside the skipped ranges.
template <typename Change>
bool matches(
    const Buffers& before,
    const Buffers& after,
    const Change* changes,
    uint32_t first,
    uint32_t count,
    std::initializer_list<Skip> skips = {}
) {
    Buffers expected = before;
    for (uint32_t i = first; i < first + count; ++i) {
        expected.bytes[static_cast<size_t>(changes[i].buffer)][changes[i].offset] =
            changes[i].value;
    }
    for (size_t b = 0; b < expected.bytes.size(); ++b) {
        for (size_t at = 0; at < expected.bytes[b].size(); ++at) {
            bool skipped = false;
            for (const Skip& skip : skips) {
                skipped = skipped || (skip.buffer == static_cast<int32_t>(b) && at >= skip.first &&
                                      at < skip.end);
            }
            if (!skipped && expected.bytes[b][at] != after.bytes[b][at]) {
                std::fprintf(
                    stderr,
                    "buffer %zu byte %zu: expected 0x%02x, got 0x%02x\n",
                    b,
                    at,
                    expected.bytes[b][at],
                    after.bytes[b][at]
                );
                return false;
            }
        }
    }
    return true;
}

// The tables the draw cases were given, made by the same formula as their
// descriptions: inputs, not results.
enum class Table : uint8_t { alpha, light, gray };

/// Fills a table buffer by its formula.
inline void fill_table(Buffers& b, size_t buffer, Table table) {
    auto& bytes = b.bytes[buffer];
    for (size_t i = 0; i < bytes.size(); ++i) {
        const uint32_t at = static_cast<uint32_t>(i);
        switch (table) {
        case Table::alpha:
            bytes[i] = static_cast<uint8_t>(at * 7 + (at >> 8) * 13 + 1);
            break;
        case Table::light:
            bytes[i] = static_cast<uint8_t>(at * 5 + (at >> 8) * 29 + 3);
            break;
        case Table::gray:
            bytes[i] = static_cast<uint8_t>(255 - at * 3);
            break;
        }
    }
}

/// Runs every case of a block whose results are bytes only.
template <typename Case, size_t Count, typename Change, typename Setup, typename Run>
void check_cases(
    const char* routine, const Case (&cases)[Count], const Change* changes, Setup setup, Run run
) {
    for (const Case& c : cases) {
        Buffers b = setup(c);
        const Buffers before = b;
        run(b, c);
        const bool same = matches(before, b, changes, c.first_change, c.change_count);
        if (!same) {
            std::fprintf(stderr, "%s, case: %s\n", routine, c.name);
        }
        OA_CHECK(same);
    }
}

/// @return a copy of the record at the start of a buffer
template <typename Record>
Record read_record(const Buffers& b, size_t buffer) {
    Record record{};
    std::memcpy(&record, b.bytes[buffer].data(), sizeof(record));
    return record;
}

/// Stores a record at the start of a buffer.
template <typename Record>
void write_record(Buffers& b, size_t buffer, const Record& record) {
    std::memcpy(b.bytes[buffer].data(), &record, sizeof(record));
}

} // namespace oa::kingdoms::present::core::picture_cases
