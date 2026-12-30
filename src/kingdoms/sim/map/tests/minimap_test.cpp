// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Minimap texels, wave corners, the shifted view point, and a new match record.

#include "oa/kingdoms/sim/map.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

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

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/map/tests/cases/minimap_test.txt"
};

struct BlendCase {
    uint32_t first{};
    uint32_t second{};
    uint32_t third{};
    uint32_t fourth{};
    uint16_t result{};
};

inline const auto& blend_cases = reference_file.cases<BlendCase, 9>("blend");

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

enum InterpolateBuffer : int8_t { interpolate_dest };

struct InterpolateCase {
    oa::test::Ref dest_ref{};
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
    oa::test::Ref result{};
    /// Index into interpolate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& interpolate_cases = reference_file.cases<InterpolateCase, 2>("interpolate");
inline const auto& interpolate_changes = reference_file.changes<48>("interpolate");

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

enum TintBuffer : int8_t { tint_wave, tint_corner };

struct TintCase {
    oa::test::Ref wave_ref{};
    oa::test::Ref corner_ref{};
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

inline const auto& tint_cases = reference_file.cases<TintCase, 2>("tint");
inline const auto& tint_changes = reference_file.changes<8>("tint");

enum RippleXBuffer : int8_t { ripple_x_wave, ripple_x_corner };

struct RippleXCase {
    oa::test::Ref wave_ref{};
    oa::test::Ref corner_ref{};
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

inline const auto& ripple_x_cases = reference_file.cases<RippleXCase, 3>("ripple_x");
inline const auto& ripple_x_changes = reference_file.changes<6>("ripple_x");

enum RippleYBuffer : int8_t { ripple_y_wave, ripple_y_corner };

struct RippleYCase {
    oa::test::Ref wave_ref{};
    oa::test::Ref corner_ref{};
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

inline const auto& ripple_y_cases = reference_file.cases<RippleYCase, 3>("ripple_y");
inline const auto& ripple_y_changes = reference_file.changes<6>("ripple_y");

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

enum ShiftBuffer : int8_t { shift_game };

struct ShiftCase {
    int32_t x{};
    int32_t y{};
    int32_t aim{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    oa::test::Ref match_ref{};
    /// Index into shift_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShiftCalled : uint8_t { shift_calls_place };

inline const auto& shift_cases = reference_file.cases<ShiftCase, 3>("shift");
inline const auto& shift_calls = reference_file.calls<ShiftCalled, 3, 3>("shift");

enum SavedBuffer : int8_t { saved_game, saved_effect };

struct SavedCase {
    int32_t game_map_x{};
    int32_t game_map_y{};
    oa::test::Ref match_ref{};
    /// Index into saved_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SavedCalled : uint8_t {
    saved_calls_effect,
    saved_calls_project,
    saved_calls_place,
    saved_calls_clear
};

inline const auto& saved_cases = reference_file.cases<SavedCase, 2>("saved");
inline const auto& saved_calls = reference_file.calls<SavedCalled, 4, 8>("saved");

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

enum AllocateMatchBuffer : int8_t { allocate_match_game };

struct AllocateMatchCase {
    oa::test::Ref match_ref{};
    oa::test::Ref result{};
    /// Index into allocate_match_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AllocateMatchCalled : uint8_t {
    allocate_match_calls_allocate,
    allocate_match_calls_seat,
    allocate_match_calls_keep,
    allocate_match_calls_reset
};

inline const auto& allocate_match_cases =
    reference_file.cases<AllocateMatchCase, 1>("allocate_match");
inline const auto& allocate_match_calls =
    reference_file.calls<AllocateMatchCalled, 1, 14>("allocate_match");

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

struct MinimapCase {
    oa::test::Ref picture_ref{};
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
    oa::test::Ref game_grid{};
    oa::test::Ref game_los{};
    uint32_t game_pitch{};
    oa::test::Ref root_settings{};
    uint8_t settings_los_on{};
    oa::test::Ref device_methods{};
    oa::test::Ref match_ref{};
    oa::test::Ref root_ref{};
    /// Index into minimap_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into minimap_calls.
    uint32_t first_call{};
    uint32_t call_count{};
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

inline const auto& minimap_cases = reference_file.cases<MinimapCase, 1>("minimap");
inline const auto& minimap_changes = reference_file.changes<44>("minimap");
inline const auto& minimap_calls = reference_file.calls<MinimapCalled, 4, 56>("minimap");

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
    return oa::test::check_exit_status();
}
