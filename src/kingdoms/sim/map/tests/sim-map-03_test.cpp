// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Minimap texels, wave corners, the shifted view point, and a new match record.

#include "oa/kingdoms/sim/map.hpp"

#include "oa/test/check.hpp"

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

void check_blend() {
    OA_CHECK(map_blend_sight_nibbles(0x0f, 0xf0, 0x8f, 0x00) == 0x3bbb);
    OA_CHECK(map_blend_sight_nibbles(0, 0, 0, 0) == 0);
    OA_CHECK(map_blend_sight_nibbles(0xff, 0xff, 0xff, 0xff) == 0xffff);
    OA_CHECK(map_blend_sight_nibbles(0x10, 0x20, 0x30, 0x40) == 0x1000);
    OA_CHECK(map_blend_sight_nibbles(0x0a, 0x0b, 0x0c, 0x0d) == 0x0aaa);
    OA_CHECK(map_blend_sight_nibbles(0x100, 0, 0, 0) == 0);
}

void check_lerp() {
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
    set_whole(game->map_x, 100);
    set_whole(game->map_y, 50);
    game->view_x = 9;
    game->view_y = 9;
    map_shift_point_by_half_map(*game, 10, 10, 0, hooks);
    OA_CHECK(game->view_x == -40);
    OA_CHECK(game->view_y == -15);
    OA_CHECK(game->view_target_x == -40);
    OA_CHECK(game->view_target_y == -15);
    OA_CHECK(log.aim == 0);

    game->view_x = 9;
    game->view_y = 9;
    map_shift_point_by_half_map(*game, 10, 10, 1, hooks);
    OA_CHECK(game->view_x == 9);
    OA_CHECK(game->view_y == 9);
    OA_CHECK(game->view_target_x == -40);
    OA_CHECK(game->view_target_y == -15);
    OA_CHECK(log.aim == 1);

    set_whole(game->map_x, -3);
    set_whole(game->map_y, -3);
    map_shift_point_by_half_map(*game, 0, 0, 0, hooks);
    OA_CHECK(game->view_x == 1);
    OA_CHECK(game->view_y == 1);

    log.lines.clear();
    set_whole(game->map_x, 20);
    set_whole(game->map_y, -3);
    game->mouse_x = 100;
    game->mouse_y = 80;
    game->screen_div_x = 2;
    game->screen_div_y = 4;
    game->view_hold = 7;
    game->focus_unit = 9;
    game->focus_object = 9;
    game->view_x = 4;
    map_shift_saved_point_by_half_map(*game, hooks);
    OA_CHECK(log.lines.size() == 4);
    if (log.lines.size() == 4) {
        OA_CHECK(log.lines[0] == "effect");
        OA_CHECK(log.lines[1] == "project");
        OA_CHECK(log.lines[2] == "place_view");
        OA_CHECK(log.lines[3] == "clear_focus");
    }
    OA_CHECK(log.aim == 0);
    OA_CHECK(game->view_x == 77);
    OA_CHECK(game->view_y == 69);
    OA_CHECK(game->view_target_x == 77);
    OA_CHECK(game->view_target_y == 69);
    OA_CHECK(game->view_hold == 0);
    OA_CHECK(game->focus_unit == 0);
    OA_CHECK(game->focus_object == 0);
}

struct AllocLog {
    std::unique_ptr<KingdomsGame> made;
    bool give_null = false;
    std::vector<std::string> lines;
};

KingdomsGame* allocate_match(void* context) {
    auto* log = static_cast<AllocLog*>(context);
    log->lines.emplace_back("allocate");
    if (log->give_null) {
        return nullptr;
    }
    log->made = std::make_unique<KingdomsGame>();
    for (KingdomsPlayer& seat : log->made->players) {
        seat.occupied = 1;
        seat.squads = 1;
        seat.los_bytes = 1;
        seat.los_pitch = 1;
        seat.los_rows = 1;
        seat.los_size = 1;
        seat.status = 1;
        seat.index = 1;
    }
    log->made->phase_timer.sampling = 9;
    log->made->phase_timer.held[0] = 3;
    log->made->phase_timer.held[0x2a] = 4;
    log->made->unit_grid = 5;
    log->made->unit_grid_x = 5;
    log->made->unit_grid_y = 5;
    return log->made.get();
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
    seat.occupied = 0;
    seat.squads = 0;
    seat.los_bytes = 0;
    seat.los_pitch = 0;
    seat.los_rows = 0;
    seat.los_size = 0;
    seat.status = 0;
    seat.index = 10;
}

void touch_directory(void* context, char* base_dir) {
    auto* log = static_cast<AllocLog*>(context);
    log->lines.emplace_back("touch_base_dir");
    OA_CHECK(base_dir != nullptr);
    OA_CHECK(base_dir[0] == 0);
}

void reset_timer(void* context, KingdomsPhaseTimer& timer) {
    auto* log = static_cast<AllocLog*>(context);
    log->lines.emplace_back("reset_phase_timer");
    timer.sampling = 0;
    for (uint32_t& slot : timer.held) {
        slot = 0;
    }
}

[[nodiscard]] MatchAllocHooks alloc_hooks(AllocLog& log) {
    MatchAllocHooks hooks{};
    hooks.context = &log;
    hooks.allocate = allocate_match;
    hooks.build_labels = store_labels;
    hooks.prepare_seat = prepare_seat;
    hooks.touch_base_dir = touch_directory;
    hooks.reset_phase_timer = reset_timer;
    return hooks;
}

void check_alloc() {
    AllocLog missing;
    missing.give_null = true;
    OA_CHECK(sim_alloc_game_object(alloc_hooks(missing)) == nullptr);
    OA_CHECK(missing.lines.size() == 1);
    OA_CHECK(missing.lines[0] == "allocate");

    AllocLog log;
    KingdomsGame* game = sim_alloc_game_object(alloc_hooks(log));
    OA_CHECK(game != nullptr);
    OA_CHECK(game == log.made.get());
    OA_CHECK(log.lines.size() == 15);
    if (log.lines.size() == 15) {
        OA_CHECK(log.lines[0] == "allocate");
        OA_CHECK(log.lines[1] == "build_labels");
        for (int index = 0; index < 11; ++index) {
            OA_CHECK(log.lines[static_cast<std::size_t>(2 + index)] == "prepare_seat");
        }
        OA_CHECK(log.lines[13] == "touch_base_dir");
        OA_CHECK(log.lines[14] == "reset_phase_timer");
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
    expect_bits(drawn(log, 5, 0).x, 0x3f128db6u);
    expect_bits(drawn(log, 5, 1).x, 0);
    expect_bits(drawn(log, 30, 0).y, 0x3f128db6u);
    expect_bits(drawn(log, 30, 2).y, 0);
}

void check_not_implemented() {
    OA_CHECK(minimap_not_implemented().empty());
}

} // namespace

int main() {
    check_blend();
    check_lerp();
    check_pack();
    check_offsets();
    check_shift();
    check_alloc();
    check_sight_window();
    check_row_clamp();
    check_clamped_edges();
    check_quad_weight();
    check_wave_border();
    check_not_implemented();
    return oa::test::check_exit_status();
}
