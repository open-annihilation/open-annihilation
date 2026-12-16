// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The 16-bit picture a Kingdoms frame is drawn into.

#include "oa/kingdoms/present/surface.hpp"

#include "oa/test/check.hpp"

#include "oa/kingdoms/core/ui.h"

#include <array>
#include <cstddef>
#include <span>

namespace {
// clang-format off
// Reference cases, generated: set xxxyjjgsxx, 7 cases. Do not edit by hand.
enum SurfaceExtentBuffer : int8_t { surface_extent_display };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SurfaceExtentRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SurfaceExtentCase {
    const char* name{};
    SurfaceExtentRef screen{};
    int32_t display_width{};
    int32_t display_height{};
    int32_t display_clip[4]{};
    /// Index into surface_extent_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SurfaceExtentCase surface_extent_cases[] = {
    {"frame 0", {surface_extent_display, 0}, 0, 0, {-5, 2, 7, -11}, 0, 10},
    {"frame 1", {surface_extent_display, 0}, 1, 1, {-5, 2, 7, -11}, 10, 10},
    {"frame 2", {surface_extent_display, 0}, 4, 3, {-5, 2, 7, -11}, 20, 10},
    {"frame 3", {surface_extent_display, 0}, 640, 480, {-5, 2, 7, -11}, 30, 11},
    {"frame 4", {surface_extent_display, 0}, 1280, 960, {-5, 2, 7, -11}, 41, 11},
    {"frame 5", {surface_extent_display, 0}, 1024, 768, {-5, 2, 7, -11}, 52, 11},
    {"frame 6", {surface_extent_display, 0}, 1280, 720, {-5, 2, 7, -11}, 63, 11},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SurfaceExtentChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SurfaceExtentChange surface_extent_changes[] = {
    {surface_extent_display, 304, 0x00},
    {surface_extent_display, 305, 0x00},
    {surface_extent_display, 306, 0x00},
    {surface_extent_display, 307, 0x00},
    {surface_extent_display, 308, 0x00},
    {surface_extent_display, 312, 0x00},
    {surface_extent_display, 316, 0x00},
    {surface_extent_display, 317, 0x00},
    {surface_extent_display, 318, 0x00},
    {surface_extent_display, 319, 0x00},
    {surface_extent_display, 304, 0x00},
    {surface_extent_display, 305, 0x00},
    {surface_extent_display, 306, 0x00},
    {surface_extent_display, 307, 0x00},
    {surface_extent_display, 308, 0x00},
    {surface_extent_display, 312, 0x01},
    {surface_extent_display, 316, 0x01},
    {surface_extent_display, 317, 0x00},
    {surface_extent_display, 318, 0x00},
    {surface_extent_display, 319, 0x00},
    {surface_extent_display, 304, 0x00},
    {surface_extent_display, 305, 0x00},
    {surface_extent_display, 306, 0x00},
    {surface_extent_display, 307, 0x00},
    {surface_extent_display, 308, 0x00},
    {surface_extent_display, 312, 0x04},
    {surface_extent_display, 316, 0x03},
    {surface_extent_display, 317, 0x00},
    {surface_extent_display, 318, 0x00},
    {surface_extent_display, 319, 0x00},
    {surface_extent_display, 304, 0x00},
    {surface_extent_display, 305, 0x00},
    {surface_extent_display, 306, 0x00},
    {surface_extent_display, 307, 0x00},
    {surface_extent_display, 308, 0x00},
    {surface_extent_display, 312, 0x80},
    {surface_extent_display, 313, 0x02},
    {surface_extent_display, 316, 0xe0},
    {surface_extent_display, 317, 0x01},
    {surface_extent_display, 318, 0x00},
    {surface_extent_display, 319, 0x00},
    {surface_extent_display, 304, 0x00},
    {surface_extent_display, 305, 0x00},
    {surface_extent_display, 306, 0x00},
    {surface_extent_display, 307, 0x00},
    {surface_extent_display, 308, 0x00},
    {surface_extent_display, 312, 0x00},
    {surface_extent_display, 313, 0x05},
    {surface_extent_display, 316, 0xc0},
    {surface_extent_display, 317, 0x03},
    {surface_extent_display, 318, 0x00},
    {surface_extent_display, 319, 0x00},
    {surface_extent_display, 304, 0x00},
    {surface_extent_display, 305, 0x00},
    {surface_extent_display, 306, 0x00},
    {surface_extent_display, 307, 0x00},
    {surface_extent_display, 308, 0x00},
    {surface_extent_display, 312, 0x00},
    {surface_extent_display, 313, 0x04},
    {surface_extent_display, 316, 0x00},
    {surface_extent_display, 317, 0x03},
    {surface_extent_display, 318, 0x00},
    {surface_extent_display, 319, 0x00},
    {surface_extent_display, 304, 0x00},
    {surface_extent_display, 305, 0x00},
    {surface_extent_display, 306, 0x00},
    {surface_extent_display, 307, 0x00},
    {surface_extent_display, 308, 0x00},
    {surface_extent_display, 312, 0x00},
    {surface_extent_display, 313, 0x05},
    {surface_extent_display, 316, 0xd0},
    {surface_extent_display, 317, 0x02},
    {surface_extent_display, 318, 0x00},
    {surface_extent_display, 319, 0x00},
};
// End of reference cases xxxyjjgsxx.
// clang-format on

void check_extent() {
    for (const auto& c : surface_extent_cases) {
        oa::kingdoms::present::surface::Frame frame(
            c.display_width, c.display_height, c.display_width + 3
        );
        auto expected = std::to_array(c.display_clip);
        frame.set_clip(expected[0], expected[1], expected[2], expected[3]);
        frame.render_apply_surface_extent();
        auto edges = std::as_writable_bytes(std::span{expected});
        // The software display stores its clip immediately after the two sample keys.
        constexpr auto origin =
            offsetof(oa::kingdoms::KingdomsSoftwareBackend, block_after_sample_key);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = surface_extent_changes[c.first_change + i];
            OA_CHECK(change.buffer == surface_extent_display);
            OA_CHECK(change.offset >= origin && change.offset - origin < edges.size());
            if (change.offset >= origin && change.offset - origin < edges.size())
                edges[change.offset - origin] = std::byte{change.value};
        }
        OA_CHECK(frame.clip_left() == expected[0]);
        OA_CHECK(frame.clip_top() == expected[1]);
        OA_CHECK(frame.clip_right() == expected[2]);
        OA_CHECK(frame.clip_bottom() == expected[3]);
    }
}
} // namespace

int main() {
    check_extent();
    oa::kingdoms::present::surface::Frame frame(4, 2);
    OA_CHECK(frame.width() == 4);
    OA_CHECK(frame.height() == 2);
    OA_CHECK(frame.stride() == 4);
    OA_CHECK(frame.pixel_count() == 8);
    OA_CHECK(frame.clip_left() == 0);
    OA_CHECK(frame.clip_top() == 0);
    OA_CHECK(frame.clip_right() == 4);
    OA_CHECK(frame.clip_bottom() == 2);
    OA_CHECK(frame.pixels()[0] == 0);
    OA_CHECK(frame.pixels()[7] == 0);

    frame.set_clip(2, 3, 9, 8);
    OA_CHECK(frame.clip_left() == 2);
    OA_CHECK(frame.clip_top() == 3);
    OA_CHECK(frame.clip_right() == 9);
    OA_CHECK(frame.clip_bottom() == 8);

    frame.fill(0x00ffffff);
    for (int i = 0; i < frame.pixel_count(); ++i) {
        OA_CHECK(frame.pixels()[i] == 0xffff);
    }

    oa::kingdoms::present::surface::Frame channels(1, 4, 1);
    channels.pixels()[0] = 1;
    channels.pixels()[1] = 1;
    channels.pixels()[2] = 1;
    channels.pixels()[3] = 1;
    channels.fill(0x00ff0000);
    OA_CHECK(channels.pixels()[0] == 0xf800);
    OA_CHECK(channels.pixels()[3] == 0xf800);
    channels.fill(0x0000ff00);
    OA_CHECK(channels.pixels()[0] == 0x07e0);
    channels.fill(0x000000ff);
    OA_CHECK(channels.pixels()[0] == 0x001f);
    channels.fill(0x00ff0080);
    OA_CHECK(channels.pixels()[0] == 0xf810);

    oa::kingdoms::present::surface::Frame tail(5, 1, 5);
    for (int i = 0; i < tail.pixel_count(); ++i) {
        tail.pixels()[i] = uint16_t((i * 3 + 1) & 0xffff);
    }
    tail.fill(0x00ff0000);
    OA_CHECK(tail.pixels()[0] == 0xf800);
    OA_CHECK(tail.pixels()[1] == 0xf800);
    OA_CHECK(tail.pixels()[2] == 0xf800);
    OA_CHECK(tail.pixels()[3] == 0xf800);
    OA_CHECK(tail.pixels()[4] == 0x000d);

    oa::kingdoms::present::surface::Frame odd(3, 3, 3);
    for (int i = 0; i < odd.pixel_count(); ++i) {
        odd.pixels()[i] = uint16_t((i * 3 + 1) & 0xffff);
    }
    odd.fill(0x0000ff80);
    for (int i = 0; i < 8; ++i) {
        OA_CHECK(odd.pixels()[i] == 0x07f0);
    }
    OA_CHECK(odd.pixels()[8] == 0x0019);

    oa::kingdoms::present::surface::Frame pitched(2, 2, 4);
    OA_CHECK(pitched.stride() == 4);
    OA_CHECK(pitched.pixel_count() == 8);
    pitched.fill(0x00000000);
    for (int i = 0; i < pitched.pixel_count(); ++i) {
        OA_CHECK(pitched.pixels()[i] == 0);
    }

    oa::kingdoms::present::surface::Frame blank(0, 0);
    OA_CHECK(blank.pixel_count() == 0);
    blank.fill(0x00ffffff);

    return oa::test::check_exit_status();
}
