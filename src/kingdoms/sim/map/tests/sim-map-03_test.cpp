// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Minimap texels, wave corners, the shifted view point, and a new match record.

#include "oa/kingdoms/sim/map.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <span>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsPhaseTimer;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::sim::map::MatchAllocHooks;
using oa::kingdoms::sim::map::TailClockHooks;
using oa::kingdoms::sim::map::TailStore;
using oa::kingdoms::sim::map::MinimapDevice;
using oa::kingdoms::sim::map::MinimapPicture;
using oa::kingdoms::sim::map::ViewShiftHooks;
using oa::kingdoms::sim::map::map_add_wave_offset_x;
using oa::kingdoms::sim::map::map_add_wave_offset_y;
using oa::kingdoms::sim::map::map_blend_sight_nibbles;
using oa::kingdoms::sim::map::map_draw_minimap;
using oa::kingdoms::sim::map::map_pack_wave_rgb;
using oa::kingdoms::sim::map::map_shift_point_by_half_map;
using oa::kingdoms::sim::map::map_shift_saved_point_by_half_map;
using oa::kingdoms::sim::map::minimap_not_implemented;
using oa::kingdoms::sim::map::sim_alloc_game_object;
using oa::kingdoms::sim::map::util_lerp_quad_corner;
using oa::kingdoms::sim::visibility::Shroud;
using oa::kingdoms::sim::visibility::ShroudCorner;

[[nodiscard]] uint32_t bits_of(float value) {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

[[nodiscard]] float float_bits(uint32_t bits) {
    float value = 0.f;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

void set_whole(float& slot, int32_t whole) {
    std::memcpy(&slot, &whole, sizeof whole);
}

void expect_bits(float value, uint32_t bits) {
    OA_CHECK(bits_of(value) == bits);
}

[[nodiscard]] uint16_t word_at(const MinimapPicture& picture, int offset) {
    uint16_t value = 0;
    std::memcpy(&value, picture.pixels + offset, sizeof value);
    return value;
}

[[nodiscard]] ShroudCorner corner_of(
    float x, float y, float z, float w, uint32_t color, uint32_t gap, uint32_t s, uint32_t t
) {
    ShroudCorner corner{};
    corner.x = x;
    corner.y = y;
    corner.z = z;
    corner.w = w;
    corner.color = color;
    corner.gap = gap;
    corner.s = float_bits(s);
    corner.t = float_bits(t);
    return corner;
}

void expect_corner(
    const ShroudCorner& corner,
    uint32_t x,
    uint32_t y,
    uint32_t z,
    uint32_t w,
    uint32_t color,
    uint32_t gap,
    uint32_t s,
    uint32_t t
) {
    expect_bits(corner.x, x);
    expect_bits(corner.y, y);
    expect_bits(corner.z, z);
    expect_bits(corner.w, w);
    OA_CHECK(corner.color == color);
    OA_CHECK(corner.gap == gap);
    expect_bits(corner.s, s);
    expect_bits(corner.t, t);
}

// Reference cases, generated: set vtkpqzkphn, 9 cases. Do not edit by hand.
struct BlendCase {
    uint32_t first{};
    uint32_t second{};
    uint32_t third{};
    uint32_t fourth{};
    uint16_t result{};
};

inline constexpr BlendCase blend_cases[] = {
    {15u, 240u, 143u, 0u, 15291u},
    {0u, 0u, 0u, 0u, 0u},
    {255u, 255u, 255u, 255u, 65535u},
    {16u, 32u, 48u, 64u, 4096u},
    {10u, 11u, 12u, 13u, 2730u},
    {256u, 0u, 0u, 0u, 0u},
    {4276156575u, 11281782u, 2049280707u, 858993459u, 35498u},
    {15u, 15u, 15u, 15u, 4095u},
    {255u, 0u, 0u, 0u, 34952u},
};
// End of reference cases vtkpqzkphn.

void check_blend() {
    for (const auto& c : blend_cases)
        OA_CHECK(map_blend_sight_nibbles(c.first, c.second, c.third, c.fourth) == c.result);
}

template <typename Record, typename Case, typename Changes>
void check_changes(
    const Record& before, const Record& after, const Case& c, const Changes& changes, int buffer
) {
    auto expected = std::bit_cast<std::array<uint8_t, sizeof(Record)>>(before);
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < expected.size());
        if (change.offset < expected.size())
            expected[change.offset] = change.value;
    }
    OA_CHECK(std::memcmp(&after, expected.data(), sizeof after) == 0);
}

// Reference cases, generated: set hsqnqqmypm, 2 cases. Do not edit by hand.
enum InterpolateBuffer : int8_t { interpolate_dest };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InterpolateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InterpolateCase {
    InterpolateRef dest_ref{};
    uint32_t start_x{};
    uint32_t start_y{};
    uint32_t start_z{};
    uint32_t start_w{};
    uint32_t start_color{};
    uint32_t start_gap{};
    uint32_t start_s{};
    uint32_t start_t{};
    uint32_t end_x{};
    uint32_t end_y{};
    uint32_t end_z{};
    uint32_t end_w{};
    uint32_t end_color{};
    uint32_t end_gap{};
    uint32_t end_s{};
    uint32_t end_t{};
    uint32_t across{};
    uint32_t down{};
    InterpolateRef result{};
    /// Index into interpolate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr InterpolateCase interpolate_cases[] = {
    {{interpolate_dest, 0},
     1080033280u,
     3229614080u,
     1073741824u,
     1065353216u,
     4294967295u,
     286331153u,
     1036831949u,
     1045220557u,
     1123024896u,
     1117782016u,
     1077936128u,
     0u,
     16909060u,
     572662306u,
     1063675494u,
     1061997773u,
     1042983595u,
     0u,
     {interpolate_dest, 0},
     0,
     25},
    {{interpolate_dest, 0},
     1080033280u,
     3229614080u,
     1073741824u,
     1065353216u,
     4294967295u,
     286331153u,
     1036831949u,
     1045220557u,
     1123024896u,
     1117782016u,
     1077936128u,
     0u,
     16909060u,
     572662306u,
     1063675494u,
     1061997773u,
     0u,
     1042983595u,
     {interpolate_dest, 0},
     25,
     23},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InterpolateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InterpolateChange interpolate_changes[] = {
    {interpolate_dest, 0, 0x56},  {interpolate_dest, 1, 0x55},  {interpolate_dest, 2, 0xb7},
    {interpolate_dest, 3, 0x41},  {interpolate_dest, 6, 0x80},  {interpolate_dest, 7, 0xc0},
    {interpolate_dest, 11, 0x40}, {interpolate_dest, 14, 0x80}, {interpolate_dest, 15, 0x3f},
    {interpolate_dest, 16, 0xff}, {interpolate_dest, 17, 0xff}, {interpolate_dest, 18, 0xff},
    {interpolate_dest, 19, 0xff}, {interpolate_dest, 20, 0x11}, {interpolate_dest, 21, 0x11},
    {interpolate_dest, 22, 0x11}, {interpolate_dest, 23, 0x11}, {interpolate_dest, 24, 0xef},
    {interpolate_dest, 25, 0xee}, {interpolate_dest, 26, 0x6e}, {interpolate_dest, 27, 0x3e},
    {interpolate_dest, 28, 0xcd}, {interpolate_dest, 29, 0xcc}, {interpolate_dest, 30, 0x4c},
    {interpolate_dest, 31, 0x3e}, {interpolate_dest, 2, 0x60},  {interpolate_dest, 3, 0x40},
    {interpolate_dest, 6, 0x20},  {interpolate_dest, 7, 0x41},  {interpolate_dest, 11, 0x40},
    {interpolate_dest, 14, 0x80}, {interpolate_dest, 15, 0x3f}, {interpolate_dest, 16, 0xff},
    {interpolate_dest, 17, 0xff}, {interpolate_dest, 18, 0xff}, {interpolate_dest, 19, 0xff},
    {interpolate_dest, 20, 0x11}, {interpolate_dest, 21, 0x11}, {interpolate_dest, 22, 0x11},
    {interpolate_dest, 23, 0x11}, {interpolate_dest, 24, 0xcd}, {interpolate_dest, 25, 0xcc},
    {interpolate_dest, 26, 0xcc}, {interpolate_dest, 27, 0x3d}, {interpolate_dest, 28, 0x9a},
    {interpolate_dest, 29, 0x99}, {interpolate_dest, 30, 0x99}, {interpolate_dest, 31, 0x3e},
};
// End of reference cases hsqnqqmypm.

void check_lerp() {
    for (const auto& c : interpolate_cases) {
        const auto start = corner_of(
            float_bits(c.start_x),
            float_bits(c.start_y),
            float_bits(c.start_z),
            float_bits(c.start_w),
            c.start_color,
            c.start_gap,
            c.start_s,
            c.start_t
        );
        const auto end = corner_of(
            float_bits(c.end_x),
            float_bits(c.end_y),
            float_bits(c.end_z),
            float_bits(c.end_w),
            c.end_color,
            c.end_gap,
            c.end_s,
            c.end_t
        );
        ShroudCorner dest{};
        OA_CHECK(
            &util_lerp_quad_corner(dest, start, end, float_bits(c.across), float_bits(c.down)) ==
            &dest
        );
        OA_CHECK(c.result.buffer == c.dest_ref.buffer && c.result.offset == 0);
        check_changes(ShroudCorner{}, dest, c, interpolate_changes, interpolate_dest);
    }

    const uint32_t sixth = 0x3e2aaaabu;
    const ShroudCorner start =
        corner_of(0.f, 0.f, 0.f, 1.f, 0xffffffffu, 0x11111111u, 0x3dcccccdu, 0x3e4ccccdu);
    const ShroudCorner end =
        corner_of(120.f, 80.f, 3.f, 1.f, 0x01020304u, 0x22222222u, 0x3f666666u, 0x3f4ccccdu);
    ShroudCorner dest{};

    util_lerp_quad_corner(dest, start, end, 0.f, 0.f);
    expect_corner(dest, 0, 0, 0, 0x3f800000u, 0xffffffffu, 0x11111111u, 0x3dcccccdu, 0x3e4ccccdu);

    util_lerp_quad_corner(dest, start, end, 1.f, 1.f);
    expect_corner(
        dest,
        0x42f00000u,
        0x42a00000u,
        0,
        0x3f800000u,
        0xffffffffu,
        0x11111111u,
        0x3f666666u,
        0x3f4ccccdu
    );

    util_lerp_quad_corner(dest, start, end, float_bits(sixth), 0.f);
    expect_corner(
        dest, 0x41a00000u, 0, 0, 0x3f800000u, 0xffffffffu, 0x11111111u, 0x3e6eeeefu, 0x3e4ccccdu
    );

    util_lerp_quad_corner(dest, start, end, 0.f, float_bits(sixth));
    expect_corner(
        dest, 0, 0x41555556u, 0, 0x3f800000u, 0xffffffffu, 0x11111111u, 0x3dcccccdu, 0x3e99999au
    );

    util_lerp_quad_corner(dest, start, end, float_bits(sixth), float_bits(sixth));
    expect_corner(
        dest,
        0x41a00000u,
        0x41555556u,
        0,
        0x3f800000u,
        0xffffffffu,
        0x11111111u,
        0x3e6eeeefu,
        0x3e99999au
    );

    ShroudCorner aliased = end;
    util_lerp_quad_corner(aliased, start, aliased, 1.f, 1.f);
    expect_bits(aliased.x, 0x42f00000u);
    expect_bits(aliased.y, 0x42a00000u);
    OA_CHECK(aliased.color == 0xffffffffu);
}

void fill_wave(Shroud& wave, uint8_t red, uint8_t green, uint8_t blue) {
    wave.spread = 1.f;
    wave.half = 1.f;
    wave.lift = 1.f;
    wave.across = 1.f;
    wave.down = 1.f;
    wave.rise = 1.f;
    wave.red = red;
    wave.green = green;
    wave.blue = blue;
}

void check_pack() {
    Shroud wave{};
    fill_wave(wave, 255, 128, 64);
    ShroudCorner corner{};
    corner.x = 4.f;
    corner.y = 8.f;
    map_pack_wave_rgb(wave, corner, 0, 0, 0.0);
    OA_CHECK(corner.color == 0xff7f4020u);
    expect_bits(corner.x, 0x40800000u);
    expect_bits(corner.y, 0x41000000u);

    corner.x = 0.f;
    corner.y = 0.f;
    map_pack_wave_rgb(wave, corner, 0, 0, 1.0);
    OA_CHECK(corner.color == 0xffcb6633u);
    map_pack_wave_rgb(wave, corner, 0, 0, 0.5);
    OA_CHECK(corner.color == 0xff8d4723u);
    map_pack_wave_rgb(wave, corner, 0, 0, -0.3);
    OA_CHECK(corner.color == 0xff7c3e1fu);

    corner.x = 10.f;
    corner.y = -4.f;
    map_pack_wave_rgb(wave, corner, 32, -16, 1.25);
    OA_CHECK(corner.color == 0xffa65329u);
    expect_bits(corner.x, 0x41200000u);
    expect_bits(corner.y, 0xc0800000u);
}

void check_offsets() {
    Shroud wave{};
    fill_wave(wave, 0, 0, 0);
    ShroudCorner corner{};
    corner.x = 4.f;
    corner.y = 8.f;
    map_add_wave_offset_x(wave, corner, 0, 0, 0.0);
    expect_bits(corner.x, 0x4080eb83u);
    expect_bits(corner.y, 0x41000000u);
    corner.x = 4.f;
    map_add_wave_offset_y(wave, corner, 0, 0, 0.0);
    expect_bits(corner.y, 0x410075c1u);
    expect_bits(corner.x, 0x40800000u);

    corner.x = 4.f;
    corner.y = 8.f;
    map_add_wave_offset_x(wave, corner, 0, 0, 1.0);
    expect_bits(corner.x, 0x4096270au);
    corner.x = 4.f;
    map_add_wave_offset_y(wave, corner, 0, 0, 1.0);
    expect_bits(corner.y, 0x410b1385u);

    corner.x = 4.f;
    corner.y = 8.f;
    map_add_wave_offset_x(wave, corner, 0, 0, 0.5);
    expect_bits(corner.x, 0x408ca7f1u);
    corner.x = 4.f;
    map_add_wave_offset_y(wave, corner, 0, 0, 0.5);
    expect_bits(corner.y, 0x410653f9u);

    corner.x = -2.5f;
    corner.y = 3.5f;
    const uint32_t y_bits = bits_of(corner.y);
    map_add_wave_offset_x(wave, corner, 16, 16, 1.2);
    expect_bits(corner.x, 0xbfec1969u);
    expect_bits(corner.y, y_bits);
    corner.x = -2.5f;
    const uint32_t x_bits = bits_of(corner.x);
    map_add_wave_offset_y(wave, corner, 16, 16, 1.2);
    expect_bits(corner.y, 0x4084f9a6u);
    expect_bits(corner.x, x_bits);
}

// Reference cases, generated: set hhhxzxwrqm, 2 cases. Do not edit by hand.
enum TintBuffer : int8_t { tint_wave, tint_corner };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TintRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TintCase {
    TintRef wave_ref{};
    TintRef corner_ref{};
    int32_t view_x{};
    int32_t view_y{};
    uint32_t time_lo{};
    uint32_t time_hi{};
    /// Bit pattern.
    uint32_t wave_spread{};
    /// Bit pattern.
    uint32_t wave_half{};
    /// Bit pattern.
    uint32_t wave_lift{};
    /// Bit pattern.
    uint32_t wave_across{};
    /// Bit pattern.
    uint32_t wave_down{};
    /// Bit pattern.
    uint32_t wave_rise{};
    uint8_t wave_first{};
    uint8_t wave_second{};
    uint8_t wave_third{};
    uint8_t wave_red{};
    uint8_t wave_green{};
    uint8_t wave_blue{};
    /// Bit pattern.
    uint32_t corner_x{};
    /// Bit pattern.
    uint32_t corner_y{};
    /// Index into tint_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr TintCase tint_cases[] = {
    {{tint_wave, 0},
     {tint_corner, 0},
     640,
     480,
     0u,
     1074135040u,
     0x41200000u,
     0x3f000000u,
     0xbecccccdu,
     0x3e2e147bu,
     0x3de147aeu,
     0x3e9eb852u,
     0u,
     0u,
     0u,
     255u,
     128u,
     64u,
     0x42c80000u,
     0x42140000u,
     0,
     4},
    {{tint_wave, 0},
     {tint_corner, 0},
     96,
     2048,
     0u,
     1076985856u,
     0x41200000u,
     0x3f000000u,
     0xbecccccdu,
     0x3e2e147bu,
     0x3de147aeu,
     0x3e9eb852u,
     0u,
     0u,
     0u,
     255u,
     128u,
     64u,
     0xc1480000u,
     0x43962000u,
     4,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TintChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TintChange tint_changes[] = {
    {tint_corner, 16, 0x09},
    {tint_corner, 17, 0x13},
    {tint_corner, 18, 0x25},
    {tint_corner, 19, 0xff},
    {tint_corner, 16, 0x1b},
    {tint_corner, 17, 0x36},
    {tint_corner, 18, 0x6d},
    {tint_corner, 19, 0xff},
};
// End of reference cases hhhxzxwrqm.

// Reference cases, generated: set vhyqxxkzzr, 3 cases. Do not edit by hand.
enum RippleXBuffer : int8_t { ripple_x_wave, ripple_x_corner };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RippleXRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RippleXCase {
    RippleXRef wave_ref{};
    RippleXRef corner_ref{};
    int32_t view_x{};
    int32_t view_y{};
    uint32_t time_lo{};
    uint32_t time_hi{};
    /// Bit pattern.
    uint32_t wave_spread{};
    /// Bit pattern.
    uint32_t wave_half{};
    /// Bit pattern.
    uint32_t wave_lift{};
    /// Bit pattern.
    uint32_t wave_across{};
    /// Bit pattern.
    uint32_t wave_down{};
    /// Bit pattern.
    uint32_t wave_rise{};
    uint8_t wave_first{};
    uint8_t wave_second{};
    uint8_t wave_third{};
    uint8_t wave_red{};
    uint8_t wave_green{};
    uint8_t wave_blue{};
    /// Bit pattern.
    uint32_t corner_x{};
    /// Bit pattern.
    uint32_t corner_y{};
    /// Index into ripple_x_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RippleXCase ripple_x_cases[] = {
    {{ripple_x_wave, 0},
     {ripple_x_corner, 0},
     640,
     480,
     0u,
     1074135040u,
     0x41200000u,
     0x3f000000u,
     0xbecccccdu,
     0x3e2e147bu,
     0x3de147aeu,
     0x3e9eb852u,
     0u,
     0u,
     0u,
     255u,
     128u,
     64u,
     0x42c80000u,
     0x42140000u,
     0,
     3},
    {{ripple_x_wave, 0},
     {ripple_x_corner, 0},
     96,
     2048,
     0u,
     1076985856u,
     0x41200000u,
     0x3f000000u,
     0xbecccccdu,
     0x3e2e147bu,
     0x3de147aeu,
     0x3e9eb852u,
     0u,
     0u,
     0u,
     255u,
     128u,
     64u,
     0xc1480000u,
     0x43962000u,
     3,
     3},
    {{ripple_x_wave, 0},
     {ripple_x_corner, 0},
     640,
     480,
     858993459u,
     3220386611u,
     0x41200000u,
     0x3f000000u,
     0xbecccccdu,
     0x3e2e147bu,
     0x3de147aeu,
     0x3e9eb852u,
     0u,
     0u,
     0u,
     255u,
     128u,
     64u,
     0x00000000u,
     0x00000000u,
     6,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RippleXChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RippleXChange ripple_x_changes[] = {
    {ripple_x_corner, 0, 0xd6},
    {ripple_x_corner, 1, 0xd2},
    {ripple_x_corner, 2, 0xba},
    {ripple_x_corner, 0, 0x5f},
    {ripple_x_corner, 1, 0xc6},
    {ripple_x_corner, 2, 0x4a},
};
// End of reference cases vhyqxxkzzr.

// Reference cases, generated: set zrkksqtnwn, 3 cases. Do not edit by hand.
enum RippleYBuffer : int8_t { ripple_y_wave, ripple_y_corner };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RippleYRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RippleYCase {
    RippleYRef wave_ref{};
    RippleYRef corner_ref{};
    int32_t view_x{};
    int32_t view_y{};
    uint32_t time_lo{};
    uint32_t time_hi{};
    /// Bit pattern.
    uint32_t wave_spread{};
    /// Bit pattern.
    uint32_t wave_half{};
    /// Bit pattern.
    uint32_t wave_lift{};
    /// Bit pattern.
    uint32_t wave_across{};
    /// Bit pattern.
    uint32_t wave_down{};
    /// Bit pattern.
    uint32_t wave_rise{};
    uint8_t wave_first{};
    uint8_t wave_second{};
    uint8_t wave_third{};
    uint8_t wave_red{};
    uint8_t wave_green{};
    uint8_t wave_blue{};
    /// Bit pattern.
    uint32_t corner_x{};
    /// Bit pattern.
    uint32_t corner_y{};
    /// Index into ripple_y_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RippleYCase ripple_y_cases[] = {
    {{ripple_y_wave, 0},
     {ripple_y_corner, 0},
     640,
     480,
     0u,
     1074135040u,
     0x41200000u,
     0x3f000000u,
     0xbecccccdu,
     0x3e2e147bu,
     0x3de147aeu,
     0x3e9eb852u,
     0u,
     0u,
     0u,
     255u,
     128u,
     64u,
     0x42c80000u,
     0x42140000u,
     0,
     4},
    {{ripple_y_wave, 0},
     {ripple_y_corner, 0},
     96,
     2048,
     0u,
     1076985856u,
     0x41200000u,
     0x3f000000u,
     0xbecccccdu,
     0x3e2e147bu,
     0x3de147aeu,
     0x3e9eb852u,
     0u,
     0u,
     0u,
     255u,
     128u,
     64u,
     0xc1480000u,
     0x43962000u,
     4,
     2},
    {{ripple_y_wave, 0},
     {ripple_y_corner, 0},
     640,
     480,
     858993459u,
     3220386611u,
     0x41200000u,
     0x3f000000u,
     0xbecccccdu,
     0x3e2e147bu,
     0x3de147aeu,
     0x3e9eb852u,
     0u,
     0u,
     0u,
     255u,
     128u,
     64u,
     0x00000000u,
     0x00000000u,
     6,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RippleYChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RippleYChange ripple_y_changes[] = {
    {ripple_y_corner, 4, 0x59},
    {ripple_y_corner, 5, 0x4b},
    {ripple_y_corner, 6, 0xf3},
    {ripple_y_corner, 7, 0x41},
    {ripple_y_corner, 4, 0xcd},
    {ripple_y_corner, 5, 0x09},
};
// End of reference cases zrkksqtnwn.

template <typename Cases, typename Changes, typename Sample>
void check_wave(const Cases& cases, const Changes& changes, int buffer, Sample sample) {
    for (const auto& c : cases) {
        const Shroud wave{
            0,
            float_bits(c.wave_spread),
            float_bits(c.wave_half),
            float_bits(c.wave_lift),
            float_bits(c.wave_across),
            float_bits(c.wave_down),
            float_bits(c.wave_rise),
            c.wave_first,
            c.wave_second,
            c.wave_third,
            c.wave_red,
            c.wave_green,
            c.wave_blue
        };
        const ShroudCorner start{float_bits(c.corner_x), float_bits(c.corner_y)};
        auto corner = start;
        const double time = std::bit_cast<double>((uint64_t{c.time_hi} << 32) | c.time_lo);
        sample(wave, corner, c.view_x, c.view_y, time);
        check_changes(start, corner, c, changes, buffer);
    }
}

void check_wave_cases() {
    check_wave(tint_cases, tint_changes, tint_corner, map_pack_wave_rgb);
    check_wave(ripple_x_cases, ripple_x_changes, ripple_x_corner, map_add_wave_offset_x);
    check_wave(ripple_y_cases, ripple_y_changes, ripple_y_corner, map_add_wave_offset_y);
}

// Reference cases, generated: set znzjwhzgpy, 3 cases. Do not edit by hand.
enum ShiftBuffer : int8_t { shift_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShiftRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShiftCase {
    int32_t x{};
    int32_t y{};
    int32_t aim{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    ShiftRef match_ref{};
    /// Index into shift_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShiftCase shift_cases[] = {
    {10, 10, 0, 100, 50, {shift_game, 0}, 0, 1},
    {2147483647, (-2147483647 - 1), 19, -3, 7, {shift_game, 0}, 1, 1},
    {0, 0, 0, -3, -3, {shift_game, 0}, 2, 1},
};

enum ShiftCalled : uint8_t { shift_calls_place };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShiftCall {
    ShiftCalled called{};
    uint8_t argument_count{};
    ShiftRef arguments[3]{};
    ShiftRef result{};
};

inline constexpr ShiftCall shift_calls[] = {
    {shift_calls_place, 3, {{-1, 4294967256}, {-1, 4294967281}, {-1, 0}}, {-1, 0}},
    {shift_calls_place, 3, {{-1, 2147483648}, {-1, 2147483645}, {-1, 19}}, {-1, 0}},
    {shift_calls_place, 3, {{-1, 1}, {-1, 1}, {-1, 0}}, {-1, 0}},
};
// End of reference cases znzjwhzgpy.

// Reference cases, generated: set pvrzpqjpvm, 2 cases. Do not edit by hand.
enum SavedBuffer : int8_t { saved_game, saved_effect };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SavedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SavedCase {
    int32_t game_map_x{};
    int32_t game_map_y{};
    SavedRef match_ref{};
    /// Index into saved_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SavedCase saved_cases[] = {
    {20, -3, {saved_game, 0}, 0, 4},
    {5, -7, {saved_game, 0}, 4, 4},
};

enum SavedCalled : uint8_t {
    saved_calls_effect,
    saved_calls_project,
    saved_calls_place,
    saved_calls_clear
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SavedCall {
    SavedCalled called{};
    uint8_t argument_count{};
    SavedRef arguments[4]{};
    SavedRef result{};
};

inline constexpr SavedCall saved_calls[] = {
    {saved_calls_effect, 0, {}, {saved_effect, 0}},
    {saved_calls_project, 4, {{saved_effect, 0}, {saved_game, 95712}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {saved_calls_place, 3, {{-1, 77}, {-1, 69}, {-1, 0}}, {-1, 0}},
    {saved_calls_clear, 0, {}, {-1, 0}},
    {saved_calls_effect, 0, {}, {saved_effect, 0}},
    {saved_calls_project, 4, {{saved_effect, 0}, {saved_game, 95712}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {saved_calls_place, 3, {{-1, 2147483646}, {-1, 2147483650}, {-1, 0}}, {-1, 0}},
    {saved_calls_clear, 0, {}, {-1, 0}},
};
// End of reference cases pvrzpqjpvm.

struct ShiftLog {
    std::vector<std::string> lines;
    void* effect = nullptr;
    int32_t origin_x = 10;
    int32_t origin_y = 5;
    int32_t margin_x = 3;
    int32_t margin_y = 7;
    int32_t divisor_x = 2;
    int32_t divisor_y = 4;
    int32_t aim = -1;
    bool extreme{};
};

void* take_effect(void* context) {
    auto* log = static_cast<ShiftLog*>(context);
    log->lines.emplace_back("effect");
    log->effect = log;
    return log->effect;
}

void project_point(
    void* context, void* effect, const KingdomsGame& game, int32_t& out_x, int32_t& out_y
) {
    auto* log = static_cast<ShiftLog*>(context);
    log->lines.emplace_back(effect == log->effect ? "project" : "project-mismatch");
    if (log->extreme) {
        out_x = INT32_MIN;
        out_y = INT32_MAX;
        return;
    }
    out_x = ((game.mouse_x - log->margin_x - log->origin_x) * game.screen_div_x) / log->divisor_x;
    out_y = ((game.mouse_y - log->margin_y - log->origin_y) * game.screen_div_y) / log->divisor_y;
}

void place_point(void* context, KingdomsGame& game, int32_t x, int32_t y, int32_t aim) {
    auto* log = static_cast<ShiftLog*>(context);
    log->lines.emplace_back("place_view");
    log->aim = aim;
    if (aim != 0) {
        game.view_target_x = x;
        game.view_target_y = y;
        return;
    }
    game.view_x = x;
    game.view_y = y;
    game.view_target_x = x;
    game.view_target_y = y;
}

void clear_focus(void* context, KingdomsGame& game) {
    auto* log = static_cast<ShiftLog*>(context);
    log->lines.emplace_back("clear_focus");
    game.view_hold = 0;
    game.focus_unit = 0;
    game.focus_object = 0;
}

[[nodiscard]] ViewShiftHooks shift_hooks(ShiftLog& log) {
    ViewShiftHooks hooks{};
    hooks.context = &log;
    hooks.effect = take_effect;
    hooks.project = project_point;
    hooks.place_view = place_point;
    hooks.clear_focus = clear_focus;
    return hooks;
}

void check_shift() {
    auto game = std::make_unique<KingdomsGame>();
    ShiftLog log;
    const ViewShiftHooks hooks = shift_hooks(log);
    for (const auto& c : shift_cases) {
        set_whole(game->map_x, c.game_map_x);
        set_whole(game->map_y, c.game_map_y);
        log.lines.clear();
        map_shift_point_by_half_map(*game, c.x, c.y, c.aim, hooks);
        const auto& call = shift_calls[c.first_call];
        OA_CHECK(log.lines.size() == c.call_count && log.lines.front() == "place_view");
        OA_CHECK(static_cast<uint32_t>(game->view_target_x) == call.arguments[0].offset);
        OA_CHECK(static_cast<uint32_t>(game->view_target_y) == call.arguments[1].offset);
        OA_CHECK(log.aim == call.arguments[2].offset);
    }
    set_whole(game->map_x, 100);
    set_whole(game->map_y, 50);
    game->view_x = 9;
    game->view_y = 9;
    map_shift_point_by_half_map(*game, 10, 10, 1, hooks);
    OA_CHECK(game->view_x == 9);
    OA_CHECK(game->view_y == 9);
    OA_CHECK(game->view_target_x == -40);
    OA_CHECK(game->view_target_y == -15);
    OA_CHECK(log.aim == 1);

    game->mouse_x = 100;
    game->mouse_y = 80;
    game->screen_div_x = 2;
    game->screen_div_y = 4;
    for (const auto& c : saved_cases) {
        set_whole(game->map_x, c.game_map_x);
        set_whole(game->map_y, c.game_map_y);
        game->view_hold = 7;
        game->focus_unit = 9;
        game->focus_object = 9;
        log.lines.clear();
        log.extreme = c.first_call != 0;
        map_shift_saved_point_by_half_map(*game, hooks);
        const auto calls = std::span(saved_calls).subspan(c.first_call, c.call_count);
        constexpr const char* names[]{"effect", "project", "place_view", "clear_focus"};
        OA_CHECK(log.lines.size() == calls.size());
        for (size_t i = 0; i < calls.size() && i < log.lines.size(); ++i)
            OA_CHECK(log.lines[i] == names[calls[i].called]);
        OA_CHECK(calls[1].arguments[1].offset == offsetof(KingdomsGame, mouse_x));
        OA_CHECK(static_cast<uint32_t>(game->view_x) == calls[2].arguments[0].offset);
        OA_CHECK(static_cast<uint32_t>(game->view_y) == calls[2].arguments[1].offset);
        OA_CHECK(log.aim == calls[2].arguments[2].offset);
        OA_CHECK(game->view_target_x == game->view_x && game->view_target_y == game->view_y);
        OA_CHECK(game->view_hold == 0 && game->focus_unit == 0 && game->focus_object == 0);
    }
}

// Reference cases, generated: set sgyttwkvyq, 1 case. Do not edit by hand.
enum AllocateMatchBuffer : int8_t { allocate_match_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AllocateMatchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AllocateMatchCase {
    AllocateMatchRef match_ref{};
    AllocateMatchRef result{};
    /// Index into allocate_match_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AllocateMatchCase allocate_match_cases[] = {
    {{-1, 0}, {allocate_match_game, 97824}, 0, 14},
};

enum AllocateMatchCalled : uint8_t {
    allocate_match_calls_allocate,
    allocate_match_calls_seat,
    allocate_match_calls_keep,
    allocate_match_calls_reset
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AllocateMatchCall {
    AllocateMatchCalled called{};
    uint8_t argument_count{};
    AllocateMatchRef arguments[1]{};
    AllocateMatchRef result{};
};

inline constexpr AllocateMatchCall allocate_match_calls[] = {
    {allocate_match_calls_allocate, 1, {{-1, 106392}}, {allocate_match_game, 0}},
    {allocate_match_calls_seat, 1, {{allocate_match_game, 9220}}, {-1, 0}},
    {allocate_match_calls_seat, 1, {{allocate_match_game, 9492}}, {-1, 0}},
    {allocate_match_calls_seat, 1, {{allocate_match_game, 9764}}, {-1, 0}},
    {allocate_match_calls_seat, 1, {{allocate_match_game, 10036}}, {-1, 0}},
    {allocate_match_calls_seat, 1, {{allocate_match_game, 10308}}, {-1, 0}},
    {allocate_match_calls_seat, 1, {{allocate_match_game, 10580}}, {-1, 0}},
    {allocate_match_calls_seat, 1, {{allocate_match_game, 10852}}, {-1, 0}},
    {allocate_match_calls_seat, 1, {{allocate_match_game, 11124}}, {-1, 0}},
    {allocate_match_calls_seat, 1, {{allocate_match_game, 11396}}, {-1, 0}},
    {allocate_match_calls_seat, 1, {{allocate_match_game, 11668}}, {-1, 0}},
    {allocate_match_calls_seat, 1, {{allocate_match_game, 11940}}, {-1, 0}},
    {allocate_match_calls_keep, 1, {{allocate_match_game, 97288}}, {allocate_match_game, 97288}},
    {allocate_match_calls_reset, 1, {{allocate_match_game, 97824}}, {allocate_match_game, 97824}},
};
// End of reference cases sgyttwkvyq.

namespace phases = oa::kingdoms::sim::core::phases;

struct AllocLog {
    KingdomsGame* game{};
    oa::kingdoms::KingdomsPlayerInfo info[11]{};
    size_t seats{};
    std::vector<std::string> lines;
};

double zero_seconds(void*) {
    return 0.0;
}

void store_labels(void* context, oa_ref32& date, oa_ref32& time) {
    auto* log = static_cast<AllocLog*>(context);
    log->lines.emplace_back("build_labels");
    date = 0x1111;
    time = 0x2222;
}

void prepare_seat(void* context, KingdomsPlayer& seat) {
    auto* log = static_cast<AllocLog*>(context);
    log->lines.emplace_back("prepare_seat");
    if (log->seats >= 11) {
        OA_CHECK(false);
        return;
    }
    const auto& call = allocate_match_calls[1 + log->seats];
    OA_CHECK(call.called == allocate_match_calls_seat);
    OA_CHECK(&seat == &log->game->players[log->seats]);
    OA_CHECK(
        call.arguments[0].offset ==
        static_cast<int64_t>(offsetof(KingdomsGame, players) + log->seats * sizeof(KingdomsPlayer))
    );
    auto& info = log->info[log->seats++];
    seat.player_info = static_cast<oa_ref32>(log->seats);
    info.version = 17;
    info.stored_mark = 1;
    seat.occupied = 0;
    seat.squads = 0;
    seat.los_bytes = 0;
    seat.los_pitch = 0;
    seat.los_rows = 0;
    seat.los_size = 0;
    seat.status = 0;
    seat.index = 10;
    // Dirty both grids before the final clears, independently of the tail fill.
    log->game->height_bytes = 7;
    log->game->height_columns = 8;
    log->game->height_rows = 9;
    log->game->unit_grid = 10;
    log->game->unit_grid_x = 11;
    log->game->unit_grid_y = 12;
}

[[nodiscard]] MatchAllocHooks alloc_hooks(AllocLog& log) {
    MatchAllocHooks hooks{};
    hooks.context = &log;
    hooks.build_labels = store_labels;
    hooks.prepare_seat = prepare_seat;
    return hooks;
}

struct MatchStorage {
    static constexpr uint32_t match_bytes = 0x19f98;
    alignas(KingdomsGame) uint8_t bytes[match_bytes + 8]{};
};

void check_alloc() {
    static_assert(sizeof(KingdomsGame) == MatchStorage::match_bytes);
    auto holder = std::make_unique<MatchStorage>();
    std::memset(holder->bytes, 0xA5, sizeof holder->bytes);
    TailStore store{};
    store.bytes = holder->bytes;
    store.capacity = static_cast<uint32_t>(sizeof holder->bytes);
    TailClockHooks clock{};
    clock.seconds = zero_seconds;
    AllocLog log;
    log.game = reinterpret_cast<KingdomsGame*>(holder->bytes);
    phases::CycleSnapshots snapshots{{1, 2, 3}, {4, 5, 6}};
    const auto& c = allocate_match_cases[0];
    const auto calls = std::span(allocate_match_calls).subspan(c.first_call, c.call_count);
    OA_CHECK(calls[0].arguments[0].offset == 0x19f98);
    OA_CHECK(calls[12].arguments[0].offset == offsetof(KingdomsGame, base_dir));
    OA_CHECK(calls[13].arguments[0].offset == offsetof(KingdomsGame, phase_timer));
    OA_CHECK(c.result.offset == calls[13].result.offset);
    KingdomsGame* game = sim_alloc_game_object(store, clock, snapshots, alloc_hooks(log));
    OA_CHECK(game == reinterpret_cast<KingdomsGame*>(holder->bytes));
    OA_CHECK(holder->bytes[MatchStorage::match_bytes] == 0xA5);
    OA_CHECK(holder->bytes[MatchStorage::match_bytes - 1] == 0);
    OA_CHECK(log.lines.size() == 12);
    if (log.lines.size() == 12) {
        OA_CHECK(log.lines[0] == "build_labels");
        for (int index = 0; index < 11; ++index) {
            OA_CHECK(log.lines[static_cast<std::size_t>(1 + index)] == "prepare_seat");
        }
    }
    OA_CHECK(game->build_date == 0x1111);
    OA_CHECK(game->build_time == 0x2222);
    for (const KingdomsPlayer& seat : game->players) {
        OA_CHECK(seat.occupied == 0);
        OA_CHECK(seat.squads == 0);
        OA_CHECK(seat.los_bytes == 0);
        OA_CHECK(seat.los_pitch == 0);
        OA_CHECK(seat.los_rows == 0);
        OA_CHECK(seat.los_size == 0);
        OA_CHECK(seat.status == 0);
        OA_CHECK(seat.index == 10);
    }
    const KingdomsPhaseTimer stored = game->phase_timer;
    const auto timer = std::bit_cast<phases::PhaseClock>(stored);
    OA_CHECK(timer.cycles_lo == 1 && timer.sample_count == 1 && timer.sample_index == -1);
    for (auto n : snapshots.kept)
        OA_CHECK(n == 0);
    for (auto n : snapshots.live)
        OA_CHECK(n == 0);
    OA_CHECK(game->height_bytes == 0 && game->height_columns == 0 && game->height_rows == 0);
    OA_CHECK(game->phase_timer.sampling == 0);
    OA_CHECK(game->phase_timer.held[0] == 0);
    OA_CHECK(game->phase_timer.held[0x2a] == 0);
    OA_CHECK(game->unit_grid == 0);
    OA_CHECK(game->unit_grid_x == 0);
    OA_CHECK(game->unit_grid_y == 0);
    OA_CHECK(game->base_dir[0] == 0);
}

struct DeviceLog {
    std::vector<std::string> lines;
    std::vector<ShroudCorner> corners;
    int enters = 0;
    void* tokens[2]{};
    char token_mark[2]{};
    char device_mark = 0;
    void* opened = nullptr;
    void* left = nullptr;
    double now = 0.0;
};

void note_device(DeviceLog* log, void* device) {
    if (device != &log->device_mark) {
        log->lines.emplace_back("bad-device");
    }
}

void* enter_lock(void* context) {
    auto* log = static_cast<DeviceLog*>(context);
    log->lines.emplace_back("enter");
    void* token = nullptr;
    if (log->enters < 2) {
        token = &log->token_mark[log->enters];
        log->tokens[log->enters] = token;
    }
    log->enters += 1;
    return token;
}

void* open_lock(void* context, void* token) {
    auto* log = static_cast<DeviceLog*>(context);
    log->lines.emplace_back("open");
    log->opened = token;
    return &log->device_mark;
}

void leave_lock(void* context, void* token) {
    auto* log = static_cast<DeviceLog*>(context);
    log->lines.emplace_back("leave");
    log->left = token;
}

void set_pass(void* context, void* device, int32_t pass) {
    auto* log = static_cast<DeviceLog*>(context);
    note_device(log, device);
    char line[64];
    std::snprintf(line, sizeof line, "pass %d", pass);
    log->lines.emplace_back(line);
}

void set_state(void* context, void* device, int32_t state, int32_t value) {
    auto* log = static_cast<DeviceLog*>(context);
    note_device(log, device);
    char line[64];
    std::snprintf(line, sizeof line, "state %d %d", state, value);
    log->lines.emplace_back(line);
}

void bind_texture(void* context, void* device, uint32_t handle) {
    auto* log = static_cast<DeviceLog*>(context);
    note_device(log, device);
    char line[64];
    std::snprintf(line, sizeof line, "bind %u", handle);
    log->lines.emplace_back(line);
}

void draw_quad(
    void* context, void* device, int32_t kind, const ShroudCorner* corners, int32_t count
) {
    auto* log = static_cast<DeviceLog*>(context);
    note_device(log, device);
    char line[64];
    std::snprintf(line, sizeof line, "draw %d %d", kind, count);
    log->lines.emplace_back(line);
    if (corners == nullptr) {
        return;
    }
    for (int32_t index = 0; index < count && index < 4; ++index) {
        log->corners.push_back(corners[index]);
    }
}

double sample_time(void* context) {
    auto* log = static_cast<DeviceLog*>(context);
    log->lines.emplace_back("time");
    return log->now;
}

[[nodiscard]] MinimapDevice device_of(DeviceLog& log) {
    MinimapDevice device{};
    device.context = &log;
    device.enter = enter_lock;
    device.open = open_lock;
    device.leave = leave_lock;
    device.set_pass = set_pass;
    device.set_state = set_state;
    device.bind_texture = bind_texture;
    device.draw = draw_quad;
    device.time = sample_time;
    return device;
}

void reset_log(DeviceLog& log) {
    log.lines.clear();
    log.corners.clear();
    log.enters = 0;
    log.tokens[0] = nullptr;
    log.tokens[1] = nullptr;
    log.opened = nullptr;
    log.left = nullptr;
}

[[nodiscard]] std::vector<std::string> expected_device(int blend_value, unsigned handle) {
    std::vector<std::string> lines;
    lines.emplace_back("enter");
    lines.emplace_back("open");
    lines.emplace_back("pass 7");
    char line[64];
    const int states[][2] = {
        {0x11, blend_value},
        {0x15, 2},
        {0x1b, 1},
        {0x13, 5},
        {0x14, 6},
        {0x2c, 3},
        {0x2d, 3},
    };
    for (const auto& state : states) {
        std::snprintf(line, sizeof line, "state %d %d", state[0], state[1]);
        lines.emplace_back(line);
    }
    std::snprintf(line, sizeof line, "bind %u", handle);
    lines.emplace_back(line);
    std::snprintf(line, sizeof line, "state %d %u", 1, handle);
    lines.emplace_back(line);
    lines.emplace_back("time");
    for (int quad = 0; quad < 36; ++quad) {
        lines.emplace_back("draw 6 4");
    }
    lines.emplace_back("pass 4");
    std::snprintf(line, sizeof line, "state %d %d", 0x2c, 1);
    lines.emplace_back(line);
    std::snprintf(line, sizeof line, "state %d %d", 0x2d, 1);
    lines.emplace_back(line);
    std::snprintf(line, sizeof line, "state %d %d", 0x11, 1);
    lines.emplace_back(line);
    lines.emplace_back("enter");
    lines.emplace_back("leave");
    return lines;
}

void expect_log(const DeviceLog& log, int blend_value, unsigned handle) {
    const std::vector<std::string> want = expected_device(blend_value, handle);
    OA_CHECK(log.lines.size() == want.size());
    if (log.lines.size() != want.size()) {
        return;
    }
    for (std::size_t index = 0; index < want.size(); ++index) {
        OA_CHECK(log.lines[index] == want[index]);
    }
    OA_CHECK(log.enters == 2);
    OA_CHECK(log.opened == log.tokens[0]);
    OA_CHECK(log.left == log.tokens[1]);
    OA_CHECK(log.opened != log.left);
}

[[nodiscard]] const ShroudCorner& drawn(const DeviceLog& log, int quad, int corner) {
    return log.corners[static_cast<std::size_t>(quad * 4 + corner)];
}

void prepare_map(KingdomsGame& game, int32_t tiles) {
    game.map_tiles_x = tiles;
    game.map_tiles_y = tiles;
    game.periodic_seat = 0;
    game.players[0].los_pitch = 8;
}

void check_sight_window() {
    auto game = std::make_unique<KingdomsGame>();
    prepare_map(*game, 16);
    game->view_x = 32;
    game->view_y = 0;
    const int half = 8;
    std::vector<uint16_t> grid(64, 1);
    grid[static_cast<std::size_t>(1 * half + 0)] = 0;
    std::vector<uint8_t> los(64, 1);
    los[static_cast<std::size_t>(2 * 8 + 1)] = 0;
    KingdomsMatchSettings settings{};
    settings.los_on = 1;
    MinimapPicture picture{};
    picture.shroud.texture = 99;
    picture.shroud.red = 1;
    picture.shroud.green = 2;
    picture.shroud.blue = 3;
    DeviceLog log;
    map_draw_minimap(picture, *game, settings, grid.data(), los.data(), device_of(log));
    OA_CHECK(word_at(picture, 0x204) == 0x6ddd);
    OA_CHECK(word_at(picture, 0x100) == 0x6ddd);
    OA_CHECK(word_at(picture, 0x30e) == 0);
    OA_CHECK(log.corners.size() == 36u * 4u);
    if (log.corners.size() == 36u * 4u) {
        expect_bits(drawn(log, 0, 0).s, 0x3c800000u);
        expect_bits(drawn(log, 0, 0).t, 0x3c800000u);
        OA_CHECK(drawn(log, 0, 0).color == 0xff010203u);
        OA_CHECK(drawn(log, 0, 0).gap == 0);
        expect_bits(drawn(log, 0, 0).w, 0x3f800000u);
    }
    expect_log(log, 2, 99);

    picture = MinimapPicture{};
    settings.los_on = 0;
    reset_log(log);
    map_draw_minimap(picture, *game, settings, grid.data(), nullptr, device_of(log));
    OA_CHECK(word_at(picture, 0x204) == 0x1ddd);
}

/// The same window on a 1,020-tile map, 2,040 attribute cells. The sight
/// word sits at row 1 of that map's stride, and the draw is still 36 quads.
void check_largest_map_window() {
    auto game = std::make_unique<KingdomsGame>();
    prepare_map(*game, 1020);
    game->view_x = 32;
    game->view_y = 0;
    const int half = 510;
    std::vector<uint16_t> grid(static_cast<std::size_t>(5 * half), 1);
    grid[static_cast<std::size_t>(1 * half)] = 0;
    std::vector<uint8_t> los(64, 1);
    los[static_cast<std::size_t>(2 * 8 + 1)] = 0;
    KingdomsMatchSettings settings{};
    settings.los_on = 1;
    MinimapPicture picture{};
    picture.shroud.texture = 99;
    picture.shroud.red = 1;
    picture.shroud.green = 2;
    picture.shroud.blue = 3;
    DeviceLog log;
    map_draw_minimap(picture, *game, settings, grid.data(), los.data(), device_of(log));
    OA_CHECK(word_at(picture, 0x204) == 0x6ddd);
    OA_CHECK(word_at(picture, 0x100) == 0x6ddd);
    OA_CHECK(word_at(picture, 0x30e) == 0);
    OA_CHECK(log.corners.size() == 36u * 4u);
}

void check_row_clamp() {
    auto game = std::make_unique<KingdomsGame>();
    prepare_map(*game, 16);
    game->view_x = 0;
    game->view_y = -64;
    std::vector<uint16_t> grid(64, 0);
    MinimapPicture picture{};
    DeviceLog log;
    map_draw_minimap(picture, *game, KingdomsMatchSettings{}, grid.data(), nullptr, device_of(log));
    OA_CHECK(log.corners.size() == 36u * 4u);
    if (log.corners.size() == 36u * 4u) {
        expect_bits(drawn(log, 0, 0).s, 0);
        expect_bits(drawn(log, 0, 0).t, 0x3c800000u);
    }
}

void check_clamped_edges() {
    auto game = std::make_unique<KingdomsGame>();
    prepare_map(*game, 8);
    game->view_x = 0;
    game->view_y = -32;
    set_whole(game->map_x, 64);
    set_whole(game->map_y, 64);
    std::vector<uint16_t> grid(64, 1);
    MinimapPicture picture{};
    DeviceLog log;
    map_draw_minimap(picture, *game, KingdomsMatchSettings{}, grid.data(), nullptr, device_of(log));
    OA_CHECK(word_at(picture, 0x208) == 0x0fff);
    OA_CHECK(word_at(picture, 0x20c) == 0x0fff);
    OA_CHECK(word_at(picture, 0x308) == 0x0fff);
    OA_CHECK(word_at(picture, 0x30a) == 0x0fff);
    OA_CHECK(word_at(picture, 0x30c) == 0x0fff);
    OA_CHECK(word_at(picture, 0x400) == 0x0fff);
}

void check_quad_weight() {
    auto game = std::make_unique<KingdomsGame>();
    prepare_map(*game, 16);
    set_whole(game->map_x, 120);
    set_whole(game->map_y, 80);
    std::vector<uint16_t> grid(64, 0);
    MinimapPicture picture{};
    DeviceLog log;
    map_draw_minimap(picture, *game, KingdomsMatchSettings{}, grid.data(), nullptr, device_of(log));
    OA_CHECK(log.corners.size() == 36u * 4u);
    if (log.corners.size() == 36u * 4u) {
        expect_bits(drawn(log, 0, 1).x, 0x41a00000u);
        expect_bits(drawn(log, 0, 1).y, 0);
        expect_bits(drawn(log, 0, 3).y, 0x41555556u);
        expect_bits(drawn(log, 0, 3).x, 0);
    }
}

void check_wave_border() {
    auto game = std::make_unique<KingdomsGame>();
    prepare_map(*game, 16);
    std::vector<uint16_t> grid(64, 0);
    MinimapPicture picture{};
    fill_wave(picture.shroud, 255, 128, 64);
    picture.shroud.flag_first = 1;
    picture.shroud.flag_second = 1;
    picture.shroud.flag_third = 1;
    picture.shroud.texture = 99;
    DeviceLog log;
    log.now = 1.0;
    map_draw_minimap(picture, *game, KingdomsMatchSettings{}, grid.data(), nullptr, device_of(log));
    expect_log(log, 1, 99);
    OA_CHECK(log.corners.size() == 36u * 4u);
    if (log.corners.size() != 36u * 4u) {
        return;
    }
    OA_CHECK(drawn(log, 0, 0).color == 0xffcb6633u);
    expect_bits(drawn(log, 0, 0).x, 0);
    expect_bits(drawn(log, 0, 0).y, 0);
    expect_bits(drawn(log, 0, 1).x, 0x3f128db6u);
    expect_bits(drawn(log, 0, 2).y, 0x3f1436a5u);
    expect_bits(drawn(log, 1, 0).x, 0x3f128db6u);
    expect_bits(drawn(log, 1, 3).x, 0x3f128db6u);
    expect_bits(drawn(log, 4, 1).x, 0x3f128db6u);
    expect_bits(drawn(log, 5, 0).x, 0x3f128db6u);
    expect_bits(drawn(log, 5, 1).x, 0);
    expect_bits(drawn(log, 6, 0).y, 0x3f128db6u);
    expect_bits(drawn(log, 6, 1).y, 0x3f1436a5u);
    expect_bits(drawn(log, 30, 0).y, 0x3f128db6u);
    expect_bits(drawn(log, 30, 2).y, 0);
}

// Reference cases, generated: set pjyvnsxyxs, 1 case. Do not edit by hand.
enum MinimapBuffer : int8_t {
    minimap_picture,
    minimap_game,
    minimap_root,
    minimap_settings,
    minimap_token,
    minimap_device,
    minimap_methods,
    minimap_grid,
    minimap_los
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MinimapRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MinimapCase {
    MinimapRef picture_ref{};
    uint32_t picture_texture{};
    /// Bit pattern.
    uint32_t picture_spread{};
    /// Bit pattern.
    uint32_t picture_half{};
    /// Bit pattern.
    uint32_t picture_lift{};
    /// Bit pattern.
    uint32_t picture_across{};
    /// Bit pattern.
    uint32_t picture_down{};
    /// Bit pattern.
    uint32_t picture_rise{};
    uint8_t picture_first{};
    uint8_t picture_second{};
    uint8_t picture_third{};
    uint8_t picture_red{};
    uint8_t picture_green{};
    uint8_t picture_blue{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    uint32_t game_map_x{};
    uint32_t game_map_y{};
    uint32_t game_tiles_x{};
    uint32_t game_tiles_y{};
    uint8_t game_seat{};
    MinimapRef game_grid{};
    MinimapRef game_los{};
    uint32_t game_pitch{};
    MinimapRef root_settings{};
    uint8_t settings_los_on{};
    MinimapRef device_methods{};
    MinimapRef match_ref{};
    MinimapRef root_ref{};
    /// Index into minimap_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into minimap_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MinimapCase minimap_cases[] = {
    {{minimap_picture, 0},
     99u,
     0x41200000u,
     0x3f000000u,
     0xbecccccdu,
     0x3e2e147bu,
     0x3de147aeu,
     0x3e9eb852u,
     1u,
     1u,
     1u,
     255u,
     128u,
     64u,
     13,
     -16,
     160u,
     80u,
     8u,
     8u,
     3u,
     {minimap_grid, 0},
     {minimap_los, 0},
     11u,
     {minimap_settings, 0},
     2u,
     {minimap_methods, 0},
     {minimap_game, 0},
     {minimap_root, 0},
     0,
     44,
     0,
     56},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MinimapChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MinimapChange minimap_changes[] = {
    {minimap_picture, 256, 0xcc},  {minimap_picture, 257, 0x3c},  {minimap_picture, 258, 0xcc},
    {minimap_picture, 259, 0x3c},  {minimap_picture, 260, 0xcc},  {minimap_picture, 261, 0x3c},
    {minimap_picture, 262, 0xaa},  {minimap_picture, 263, 0x4a},  {minimap_picture, 512, 0xcc},
    {minimap_picture, 513, 0x3c},  {minimap_picture, 514, 0xcc},  {minimap_picture, 515, 0x3c},
    {minimap_picture, 516, 0xcc},  {minimap_picture, 517, 0x3c},  {minimap_picture, 518, 0xaa},
    {minimap_picture, 519, 0x4a},  {minimap_picture, 520, 0xaa},  {minimap_picture, 521, 0x4a},
    {minimap_picture, 522, 0xaa},  {minimap_picture, 523, 0x4a},  {minimap_picture, 524, 0xaa},
    {minimap_picture, 525, 0x4a},  {minimap_picture, 768, 0xdd},  {minimap_picture, 769, 0x2d},
    {minimap_picture, 770, 0xdd},  {minimap_picture, 771, 0x2d},  {minimap_picture, 772, 0xdd},
    {minimap_picture, 773, 0x2d},  {minimap_picture, 774, 0xcc},  {minimap_picture, 775, 0x3c},
    {minimap_picture, 776, 0xcc},  {minimap_picture, 777, 0x3c},  {minimap_picture, 778, 0xcc},
    {minimap_picture, 779, 0x3c},  {minimap_picture, 780, 0xcc},  {minimap_picture, 781, 0x3c},
    {minimap_picture, 1024, 0xdd}, {minimap_picture, 1025, 0x2d}, {minimap_picture, 1026, 0xdd},
    {minimap_picture, 1027, 0x2d}, {minimap_picture, 1028, 0xdd}, {minimap_picture, 1029, 0x2d},
    {minimap_picture, 1030, 0xcc}, {minimap_picture, 1031, 0x3c},
};

enum MinimapCalled : uint8_t {
    minimap_calls_enter,
    minimap_calls_open,
    minimap_calls_leave,
    minimap_calls_pass,
    minimap_calls_state,
    minimap_calls_bind,
    minimap_calls_draw,
    minimap_calls_frequency,
    minimap_calls_counter
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MinimapCall {
    MinimapCalled called{};
    uint8_t argument_count{};
    MinimapRef arguments[4]{};
    MinimapRef result{};
};

inline constexpr MinimapCall minimap_calls[] = {
    {minimap_calls_enter, 0, {}, {minimap_token, 0}},
    {minimap_calls_open, 1, {{minimap_token, 0}}, {minimap_device, 0}},
    {minimap_calls_pass, 2, {{minimap_device, 0}, {-1, 7}}, {-1, 0}},
    {minimap_calls_state, 3, {{minimap_device, 0}, {-1, 17}, {-1, 1}}, {-1, 0}},
    {minimap_calls_state, 3, {{minimap_device, 0}, {-1, 21}, {-1, 2}}, {-1, 0}},
    {minimap_calls_state, 3, {{minimap_device, 0}, {-1, 27}, {-1, 1}}, {-1, 0}},
    {minimap_calls_state, 3, {{minimap_device, 0}, {-1, 19}, {-1, 5}}, {-1, 0}},
    {minimap_calls_state, 3, {{minimap_device, 0}, {-1, 20}, {-1, 6}}, {-1, 0}},
    {minimap_calls_state, 3, {{minimap_device, 0}, {-1, 44}, {-1, 3}}, {-1, 0}},
    {minimap_calls_state, 3, {{minimap_device, 0}, {-1, 45}, {-1, 3}}, {-1, 0}},
    {minimap_calls_bind, 2, {{minimap_device, 0}, {-1, 99}}, {-1, 0}},
    {minimap_calls_state, 3, {{minimap_device, 0}, {-1, 1}, {-1, 99}}, {-1, 0}},
    {minimap_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {minimap_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_draw, 4, {{minimap_device, 0}, {-1, 6}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_pass, 2, {{minimap_device, 0}, {-1, 4}}, {-1, 0}},
    {minimap_calls_state, 3, {{minimap_device, 0}, {-1, 44}, {-1, 1}}, {-1, 0}},
    {minimap_calls_state, 3, {{minimap_device, 0}, {-1, 45}, {-1, 1}}, {-1, 0}},
    {minimap_calls_state, 3, {{minimap_device, 0}, {-1, 17}, {-1, 1}}, {-1, 0}},
    {minimap_calls_enter, 0, {}, {minimap_token, 0}},
    {minimap_calls_leave, 1, {{minimap_token, 0}}, {-1, 0}},
};
// End of reference cases pjyvnsxyxs.

// FNV-1a over all texels or all 144 packed corners, including untouched bytes.
uint64_t digest(std::span<const std::byte> bytes) {
    uint64_t hash = 14695981039346656037ull;
    for (auto byte : bytes)
        hash = (hash ^ static_cast<uint8_t>(byte)) * 1099511628211ull;
    return hash;
}

void check_draw_calls(const DeviceLog& log, const MinimapCase& c) {
    std::vector<std::string> expected;
    for (const auto& call : std::span(minimap_calls).subspan(c.first_call, c.call_count)) {
        const auto* a = call.arguments;
        switch (call.called) {
        case minimap_calls_enter:
            expected.emplace_back("enter");
            break;
        case minimap_calls_open:
            expected.emplace_back("open");
            break;
        case minimap_calls_leave:
            expected.emplace_back("leave");
            break;
        case minimap_calls_pass:
            expected.emplace_back("pass " + std::to_string(a[1].offset));
            break;
        case minimap_calls_state:
            expected.emplace_back(
                "state " + std::to_string(a[1].offset) + " " + std::to_string(a[2].offset)
            );
            break;
        case minimap_calls_bind:
            expected.emplace_back("bind " + std::to_string(a[1].offset));
            break;
        case minimap_calls_draw:
            expected.emplace_back(
                "draw " + std::to_string(a[1].offset) + " " + std::to_string(a[3].offset)
            );
            break;
        case minimap_calls_frequency:
            break;
        case minimap_calls_counter:
            expected.emplace_back("time");
            break;
        }
    }
    OA_CHECK(log.lines == expected);
    OA_CHECK(log.opened == log.tokens[0] && log.left == log.tokens[1]);
}

void check_window(const MinimapCase& c, bool check_bytes, uint64_t pixels, uint64_t corners) {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = static_cast<int32_t>(c.game_tiles_x);
    game->map_tiles_y = static_cast<int32_t>(c.game_tiles_y);
    game->view_x = c.game_view_x;
    game->view_y = c.game_view_y;
    game->periodic_seat = c.game_seat;
    game->players[0].los_pitch = 7;
    game->players[c.game_seat].los_pitch = c.game_pitch;
    set_whole(game->map_x, static_cast<int32_t>(c.game_map_x));
    set_whole(game->map_y, static_cast<int32_t>(c.game_map_y));
    std::array<uint16_t, 4500> grid{};
    std::array<uint8_t, 1024> los{};
    for (uint32_t row = 0; row < 40; ++row) {
        const uint32_t pitch = c.game_tiles_x / 2;
        for (uint32_t col = 0; col < pitch; ++col)
            grid[row * pitch + col] = (row * 7 + col * 3) % 5 < 3 ? 8 : 1;
        for (uint32_t col = 0; col < 11; ++col)
            los[row * 11 + col] = (row + col * 7) % 3 == 0 ? 0 : 2;
    }
    KingdomsMatchSettings settings{};
    settings.los_on = c.settings_los_on;
    MinimapPicture picture{};
    picture.shroud = {
        c.picture_texture,
        float_bits(c.picture_spread),
        float_bits(c.picture_half),
        float_bits(c.picture_lift),
        float_bits(c.picture_across),
        float_bits(c.picture_down),
        float_bits(c.picture_rise),
        c.picture_first,
        c.picture_second,
        c.picture_third,
        c.picture_red,
        c.picture_green,
        c.picture_blue
    };
    const auto before = picture;
    DeviceLog log;
    log.now = 2.75;
    map_draw_minimap(picture, *game, settings, grid.data(), los.data(), device_of(log));
    if (check_bytes) {
        check_changes(before, picture, c, minimap_changes, minimap_picture);
        check_draw_calls(log, c);
    }
    OA_CHECK(digest(std::as_bytes(std::span(picture.pixels))) == pixels);
    OA_CHECK(digest(std::as_bytes(std::span(log.corners))) == corners);
}

void check_windows() {
    for (const auto& c : minimap_cases)
        check_window(c, true, 0xc6c1de17823a5149ull, 0x8652ca4c13f55145ull);

    // Equal limits, a clamped bottom, a short last row, the full sight
    // stride, moving borders, and a span beyond single-precision integers.
    struct WindowCase {
        uint32_t tiles_x{}, tiles_y{};
        int32_t view_x{}, view_y{};
        uint32_t width{}, height{};
        uint8_t wave{}, los{};
        uint64_t pixels{}, corners{};
    };

    constexpr WindowCase windows[]{
        {132, 14, 0, -64, 1984, 64, 0, 0, 0x1c87e4cab3280a71ull, 0x3e51450b934d17b9ull},
        {130, 130, 0, -64, 1952, 1952, 0, 0, 0x3c526984f6c10ebull, 0xed12b1345f84e4a5ull},
        {20, 16, 32, -16, 160, 80, 0, 2, 0x86d954d8578a2b31ull, 0xe3665f66fcfca681ull},
        {20, 12, 32, -16, 160, 80, 0, 2, 0xb68c7ad96d6cf223ull, 0xe3665f66fcfca681ull},
        {20, 12, 32, -16, 160, 0, 0, 2, 0x503e28170b038681ull, 0xd9060c4fd17f5dfdull},
        {8, 130, 0, -64, 0, 2000, 0, 0, 0xd5ca8c47dd98d3edull, 0xd3bb85d9fa17a5ddull},
        {20, 16, 32, -16, 160, 80, 1, 2, 0x86d954d8578a2b31ull, 0x69c915917c9e0440ull},
        {16, 16, 0, 0, 64, 64, 0, 0, 0x933f7d2c8e624543ull, 0xe7be5a720356e6a1ull},
        {8, 8, 13, -15, 16777217, 16777217, 0, 2, 0xc6c1de17823a5149ull, 0x9d8a221080c91e1dull},
        {20, 16, 63, -34, 120, 110, 0, 2, 0x916551502294a3d5ull, 0xdc93cb26a2e17d51ull},
    };
    for (const auto& w : windows) {
        auto c = minimap_cases[0];
        c.game_tiles_x = w.tiles_x;
        c.game_tiles_y = w.tiles_y;
        c.game_view_x = w.view_x;
        c.game_view_y = w.view_y;
        c.game_map_x = w.width;
        c.game_map_y = w.height;
        c.picture_first = c.picture_second = c.picture_third = w.wave;
        c.settings_los_on = w.los;
        check_window(c, false, w.pixels, w.corners);
    }
}

void check_not_implemented() {
    OA_CHECK(minimap_not_implemented().empty());
}

} // namespace

int main() {
    check_blend();
    check_lerp();
    check_pack();
    check_wave_cases();
    check_offsets();
    check_shift();
    check_alloc();
    check_sight_window();
    check_largest_map_window();
    check_row_clamp();
    check_clamped_edges();
    check_quad_weight();
    check_wave_border();
    check_windows();
    check_not_implemented();
    return oa::test::check_exit_status();
}
