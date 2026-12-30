// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The pixels a drawn cursor covers, kept from a frame of 16-bit samples.

#include "oa/present/drawing/cursor.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace {

namespace drawing = oa::present::drawing;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/core/tests/cases/cursor_pixels_test.txt"
};

enum SaveUnderBuffer : int8_t { save_under_backend, save_under_src, save_under_dst };

struct SaveUnderCase {
    oa::test::Ref self{};
    oa::test::Ref target{};
    oa::test::Ref source{};
    int32_t pitch{};
    int32_t backend_width{};
    int32_t backend_height{};
    int32_t backend_columns{};
    int32_t backend_rows{};
    int32_t backend_hot_x{};
    int32_t backend_hot_y{};
    int32_t backend_x{};
    int32_t backend_y{};
    uint8_t backend_saved{};
    uint16_t src_data[20]{};
    /// Index into save_under_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& save_under_cases = reference_file.cases<SaveUnderCase, 9>("save_under");
inline const auto& save_under_changes = reference_file.changes<54>("save_under");

/// The frame and the kept pixels; a case may lay both in one buffer.
using Samples = std::array<uint16_t, 24>;
using Buffers = std::array<Samples, 3>;

/// The frame column or row of a cursor's first pixel: its place less its hot spot.
int32_t cursor_edge(int32_t place, int32_t hot) {
    return static_cast<int32_t>(static_cast<uint32_t>(place) - static_cast<uint32_t>(hot));
}

/// Gives the samples a reference names to the shared drawing code.
drawing::Plane<uint16_t>
plane(Buffers& buffers, oa::test::Ref ref, int32_t stride, int32_t width, int32_t height) {
    constexpr auto sample = static_cast<int32_t>(sizeof(uint16_t));
    auto& buffer = buffers.at(static_cast<size_t>(ref.buffer));
    return {buffer.data() + ref.offset / sample, stride * sample, width, height};
}

/// Copies a row two samples at a time and reads each pair before it is written.
void copy_pairs(uint16_t* out, const uint16_t* in, int32_t width) {
    int32_t i = 0;
    for (; i + 1 < width; i += 2) {
        const uint16_t first = in[i];
        const uint16_t second = in[i + 1];
        out[i] = first;
        out[i + 1] = second;
    }
    if (i < width)
        out[i] = in[i];
}

/// Checks every sample of the frame and of the kept pixels after a save.
template <typename Save>
void check_save(const SaveUnderCase& c, Save save) {
    Buffers buffers{};
    buffers[save_under_dst].fill(0xa5a5);
    std::memcpy(
        buffers[static_cast<size_t>(c.source.buffer)].data(), c.src_data, sizeof c.src_data
    );
    Buffers expected = buffers;
    for (const auto& change :
         std::span(save_under_changes).subspan(c.first_change, c.change_count)) {
        // The display's own mark that it has saved pixels is not the copy's.
        if (change.buffer == save_under_backend)
            continue;
        auto bytes =
            std::as_writable_bytes(std::span(expected[static_cast<size_t>(change.buffer)]));
        OA_CHECK(change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = std::byte{change.value};
    }
    const auto frame = plane(buffers, c.source, c.pitch, c.backend_width, c.backend_height);
    auto under = plane(buffers, c.target, c.backend_columns, c.backend_columns, c.backend_rows);
    save(
        under,
        frame,
        cursor_edge(c.backend_x, c.backend_hot_x),
        cursor_edge(c.backend_y, c.backend_hot_y)
    );
    OA_CHECK(buffers == expected);
}

} // namespace

void check_cursor_pixels() {
    for (const auto& c : save_under_cases) {
        check_save(c, [](auto& under, const auto& frame, int32_t x, int32_t y) {
            drawing::save_under(under, frame, x, y, copy_pairs);
        });
        // Without a row of the caller's own, samples are copied one by one,
        // which gives the same pixels unless the two overlap.
        if (c.target.buffer != c.source.buffer)
            check_save(c, [](auto& under, const auto& frame, int32_t x, int32_t y) {
                drawing::save_under(under, frame, x, y);
            });
    }
}
