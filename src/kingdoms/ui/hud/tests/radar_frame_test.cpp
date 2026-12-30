// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Radar surfaces, player logo geometry and timing display calls.
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::hud;
using namespace oa::kingdoms::present::core;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/hud/tests/cases/radar_frame_test.txt"
};

enum LayerBuffer : int8_t {
    layer_panel,
    layer_game,
    layer_source,
    layer_image,
    layer_tile,
    layer_device,
    layer_methods
};

struct LayerCase {
    oa::test::Ref self{};
    oa::test::Ref picture{};
    int32_t surface{};
    int32_t panel_x{};
    int32_t panel_y{};
    int32_t panel_width{};
    int32_t panel_height{};
    int32_t panel_tw{};
    int32_t panel_th{};
    oa::test::Ref game_tile{};
    oa::test::Ref source_data{};
    uint8_t image_pixels[48]{};
    oa::test::Ref match_ref{};
    /// Index into layer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into layer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LayerCalled : uint8_t {
    layer_calls_holder,
    layer_calls_acquire,
    layer_calls_leave,
    layer_calls_quad,
    layer_calls_refresh
};

inline const auto& layer_cases = reference_file.cases<LayerCase, 12>("layer");
inline const auto& layer_changes = reference_file.changes<40>("layer");
inline const auto& layer_calls = reference_file.calls<LayerCalled, 3, 88>("layer");

enum FrameBuffer : int8_t { frame_panel, frame_game, frame_device, frame_methods };

struct FrameCase {
    oa::test::Ref self{};
    int32_t panel_bounds[18]{};
    uint8_t panel_expanded{};
    int32_t panel_back{};
    int32_t panel_front{};
    int32_t game_surface{};
    int32_t game_texture{};
    oa::test::Ref match_ref{};
    uint8_t small{};
    /// Index into frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FrameCalled : uint8_t {
    frame_calls_holder,
    frame_calls_acquire,
    frame_calls_leave,
    frame_calls_query,
    frame_calls_quad,
    frame_calls_state,
    frame_calls_primitive,
    frame_calls_stage,
    frame_calls_bind,
    frame_calls_release
};

inline const auto& frame_cases = reference_file.cases<FrameCase, 3>("frame");
inline const auto& frame_calls = reference_file.calls<FrameCalled, 6, 106>("frame");

enum LogoBuffer : int8_t {
    logo_seat,
    logo_info,
    logo_game,
    logo_picture,
    logo_handle,
    logo_device,
    logo_methods
};

struct LogoCase {
    oa::test::Ref player{};
    int32_t x{};
    int32_t y{};
    oa::test::Ref seat_info{};
    uint8_t info_side{};
    uint8_t info_colour{};
    int32_t game_sequence{};
    uint16_t picture_width{};
    uint16_t picture_height{};
    int16_t picture_ox{};
    int16_t picture_oy{};
    oa::test::Ref picture_data{};
    int32_t handle_texture{};
    oa::test::Ref match_ref{};
    /// Index into logo_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LogoCalled : uint8_t {
    logo_calls_holder,
    logo_calls_acquire,
    logo_calls_leave,
    logo_calls_quad,
    logo_calls_state,
    logo_calls_mode,
    logo_calls_select
};

inline const auto& logo_cases = reference_file.cases<LogoCase, 2>("logo");
inline const auto& logo_calls = reference_file.calls<LogoCalled, 3, 18>("logo");

enum RowBuffer : int8_t { row_game, row_labels };

struct RowCase {
    oa::test::Ref label{};
    oa::test::Ref alternate{};
    int32_t slot{};
    int32_t line{};
    int32_t game_cycles{};
    int32_t game_samples{};
    oa::test::Ref match_ref{};
    /// Index into row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RowCalled : uint8_t {
    row_calls_holder,
    row_calls_enter,
    row_calls_leave,
    row_calls_measure,
    row_calls_text,
    row_calls_outline,
    row_calls_bar
};

inline const auto& row_cases = reference_file.cases<RowCase, 15>("row");
inline const auto& row_calls = reference_file.calls<RowCalled, 6, 134>("row");

enum MeterBuffer : int8_t { meter_game };

struct MeterCase {
    const char* name{};
    int32_t game_marks{};
    int32_t game_alive{};
    int32_t game_hot{};
    oa::test::Ref match_ref{};
    /// Bit pattern.
    uint32_t target{};
    int32_t rendered{};
    /// Bit pattern.
    uint32_t odds{};
    uint8_t details{};
    /// Bit pattern.
    uint64_t rate{};
    /// Bit pattern.
    uint64_t seconds{};
    uint32_t cursor{};
    /// Bit pattern.
    uint64_t first{};
    /// Bit pattern.
    uint64_t second{};
    /// Bit pattern.
    uint64_t last{};
    bool cursor_written{};
    uint32_t cursor_after{};
    bool first_written{};
    uint64_t first_after{};
    bool second_written{};
    uint64_t second_after{};
    bool last_written{};
    uint64_t last_after{};
    /// Index into meter_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MeterCalled : uint8_t {
    meter_calls_holder,
    meter_calls_enter,
    meter_calls_leave,
    meter_calls_measure,
    meter_calls_text,
    meter_calls_mark,
    meter_calls_row
};

inline const auto& meter_cases = reference_file.cases<MeterCase, 28>("meter");
inline const auto& meter_calls = reference_file.calls<MeterCalled, 6, 231>("meter");

// The four corners share colour and depth. Only the right and bottom
// edges carry the far texture coordinates.
struct Bounds {
    float x{}, y{}, right{}, bottom{}, u{}, v{};
    uint32_t colour{};
};

constexpr Bounds layer_bounds[] = {
    {-9, 3, -6, 5, 0.75f, 0.6666666865348816f, 0xffffffff},
    {10, -3, 14, 0, 1, 1, 0xffffffff},
    {17, -5, 21, -2, 1, 1, 0xffffffff},
    {21, -5, 24, -2, 0.75f, 1, 0xffffffff},
    {17, -2, 21, 0, 1, 0.6666666865348816f, 0xffffffff},
    {21, -2, 24, 0, 0.75f, 0.6666666865348816f, 0xffffffff},
    {2, 5, 4, 8, 0.6666666865348816f, 1, 0xffffffff},
    {2, 8, 4, 9, 0.6666666865348816f, 0.3333333432674408f, 0xffffffff},
    {1, 2, 4, 4, 1, 1, 0xffffffff},
    {4, 2, 7, 4, 1, 1, 0xffffffff},
    {16777216.0f, 16777216.0f, 16777220.0f, 16777220.0f, 1, 1, 0xffffffff},
    {16777220.0f, 16777216.0f, 16777224.0f, 16777220.0f, 1, 1, 0xffffffff},
    {1, 1, 4, 4, 1, 1, 0xffffffff},
    {4, 1, 5, 4, 0.3333333432674408f, 1, 0xffffffff},
    {1, 4, 4, 5, 1, 0.3333333432674408f, 0xffffffff},
    {4, 4, 5, 5, 0.3333333432674408f, 0.3333333432674408f, 0xffffffff},
    {16777216.0f,
     16777216.0f,
     16777220.0f,
     16777220.0f,
     0.6666666865348816f,
     0.6666666865348816f,
     0xffffffff},
    {2147483648.0f, 2147483648.0f, -2147483648.0f, -2147483648.0f, 1, 1, 0xffffffff},
    {-9, 3, -8, 4, 1, 1, 0xffffffff},
    {-8, 3, -7, 4, 1, 1, 0xffffffff},
    {-9, 4, -8, 5, 1, 1, 0xffffffff},
    {-8, 4, -7, 5, 1, 1, 0xffffffff},
};
constexpr Bounds logo_bounds[] = {
    {27, 24, 36, 40, 1, 1, 0xffffffff},
    {-2147483648.0f, 2147483648.0f, -2147450624.0f, -2147433728.0f, 1, 1, 0xffffffff},
};
constexpr Bounds frame_bounds[] = {
    {10, 2, 64, 43, 1, 1, 0xff101010},
    {10, -5, 70, 37, 0.9375f, 0.65625f, 0xffffffff},
    {10, -5, 70, 37, 0.9375f, 0.65625f, 0xffffffff},
    {10, -5, 17, 37, 0, 0, 0xff101010},
    {62, -5, 70, 37, 0, 0, 0xff101010},
    {10, -5, 70, 3, 0, 0, 0xff101010},
    {10, 28, 70, 37, 0, 0, 0xff101010},
    {22, 9, 35, 26, 0, 0, 0xffffff00},
};

enum class Op {
    holder,
    acquire,
    leave,
    query,
    quad,
    state,
    primitive,
    stage,
    bind,
    release,
    refresh,
    mode,
    select,
    enter,
    measure,
    text,
    outline,
    bar,
    mark
};

struct Event {
    Op op{};
    std::vector<int64_t> args{};
    std::string text{};
    PictureRect rect{};
};

struct Renderer {
    KingdomsDrawHolder holder{0, 0, 17};
    std::vector<Event> events{};
    std::span<const Bounds> expected{};
    int32_t query{};
    PictureSurface picture{};
    std::span<const uint8_t> pixels{};
    KingdomsPlayerInfo info{};
    Picture logo{};
    oa_ref32 texture{};

    static Renderer& get(void* p) { return *static_cast<Renderer*>(p); }

    void check_vertices(std::span<const HandlerVertex> vertices) {
        OA_CHECK(!expected.empty());
        if (expected.empty())
            return;
        const auto b = expected.front();
        expected = expected.subspan(1);
        for (size_t i = 0; i < vertices.size(); ++i) {
            const bool right = i == 1 || i == 2;
            const bool bottom = i == 2 || i == 3;
            const auto v = vertices[i];
            OA_CHECK(v.x == (right ? b.right : b.x));
            OA_CHECK(v.y == (bottom ? b.bottom : b.y));
            OA_CHECK(v.z == 0 && v.rhw == 1);
            OA_CHECK(v.colour == b.colour);
            OA_CHECK(v.specular == 0);
            OA_CHECK(v.u == (right ? b.u : 0));
            OA_CHECK(v.v == (bottom ? b.v : 0));
        }
    }

    HandlerDrawHooks draw() {
        HandlerDrawHooks h{};
        h.context = this;
        h.holder = [](void* p) -> KingdomsDrawHolder& {
            get(p).events.push_back({Op::holder});
            return get(p).holder;
        };
        h.acquire = [](void* p, KingdomsDrawHolder& holder) {
            OA_CHECK(&holder == &get(p).holder);
            get(p).events.push_back({Op::acquire, {77}});
            holder.flag = 1;
            ++holder.use_count;
            return holder.backend;
        };
        h.leave = [](void* p, KingdomsDrawHolder& holder) {
            OA_CHECK(&holder == &get(p).holder);
            get(p).events.push_back({Op::leave, {77}});
            if (--holder.use_count == 0)
                holder.flag = 0;
        };
        h.query_value = [](void* p, oa_ref32 device, int32_t key) {
            get(p).events.push_back({Op::query, {device, key}});
            return get(p).query;
        };
        h.set_state = [](void* p, oa_ref32 device, int32_t value) {
            get(p).events.push_back({Op::state, {device, value}});
        };
        h.blit_sprite =
            [](void* p, oa_ref32 device, oa_ref32 surface, const HandlerQuad& vertices) {
                get(p).events.push_back({Op::quad, {device, surface, -2}});
                get(p).check_vertices(vertices);
            };
        h.bind_surface = [](void* p,
                            oa_ref32 device,
                            int32_t format,
                            int32_t width,
                            int32_t height,
                            std::span<const uint16_t> texels,
                            int32_t flags) -> oa_ref32 {
            get(p).events.push_back({Op::bind, {device, format, width, height, -2, flags}});
            OA_CHECK(texels.size() == 4);
            for (auto t : texels)
                OA_CHECK(t == 0x8842);
            return 101;
        };
        h.release_surface = [](void* p, oa_ref32 device, oa_ref32& handle) {
            get(p).events.push_back({Op::release, {device, -2}});
            OA_CHECK(handle == 101);
            handle = 0;
        };
        return h;
    }

    RadarDraw radar() {
        RadarDraw r{};
        r.draw = draw();
        r.hooks.context = this;
        r.hooks.picture = [](void* p, oa_ref32 slot) -> const PictureSurface& {
            OA_CHECK(slot == layer_source);
            return get(p).picture;
        };
        r.hooks.pixels = [](void* p, oa_ref32 slot) {
            OA_CHECK(slot == layer_image);
            return get(p).pixels;
        };
        r.hooks.refresh = [](void* p, oa_ref32 device, oa_ref32 surface) {
            get(p).events.push_back({Op::refresh, {device, surface}});
        };
        r.hooks.stage = [](void* p, oa_ref32 device, int32_t state, uint32_t value) {
            get(p).events.push_back({Op::stage, {device, state, value}});
        };
        r.hooks.primitive = [](void* p,
                               oa_ref32 device,
                               int32_t kind,
                               std::span<const HandlerVertex> vertices) {
            get(p).events.push_back({Op::primitive, {device, kind, -2, int64_t(vertices.size())}});
            get(p).check_vertices(vertices);
        };
        return r;
    }

    template <class Call>
    void check(std::span<const Call> calls, const std::vector<Op>& kinds, int device) {
        OA_CHECK(holder.use_count == 0 && holder.flag == 0);
        OA_CHECK(events.size() == calls.size());
        for (size_t i = 0; i < calls.size() && i < events.size(); ++i) {
            const auto& c = calls[i];
            OA_CHECK(events[i].op == kinds.at(c.called));
            std::vector<int64_t> args;
            for (auto a : std::span(c.arguments).first(c.argument_count))
                args.push_back(a.buffer == device ? 17 : a.buffer == -1 ? a.offset : a.buffer);
            OA_CHECK(events[i].args == args);
        }
    }
};

void check_layers() {
    std::span<const Bounds> bounds = layer_bounds;
    for (const auto& c : layer_cases) {
        RadarPanel panel{};
        panel.x = c.panel_x;
        panel.y = c.panel_y;
        panel.width = c.panel_width;
        panel.height = c.panel_height;
        panel.tile_width = c.panel_tw;
        panel.tile_height = c.panel_th;
        Renderer renderer{};
        renderer.expected = bounds;
        renderer.picture.pixels = c.source_data.buffer;
        renderer.pixels = c.image_pixels;
        std::array<uint8_t, 16> tile{};
        tile.fill(0xbb);
        auto expected = tile;
        for (const auto& change :
             std::span(layer_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == layer_tile);
            expected.at(change.offset) = change.value;
        }
        auto render = renderer.radar();
        render.tile = tile;
        ui_hud_draw_rect_edge(panel, c.picture.buffer, c.surface, render);
        OA_CHECK(tile == expected);
        renderer.check(
            std::span(layer_calls).subspan(c.first_call, c.call_count),
            {Op::holder, Op::acquire, Op::leave, Op::quad, Op::refresh},
            layer_device
        );
        bounds = renderer.expected;
    }
    OA_CHECK(bounds.empty());
}

void check_frames() {
    for (const auto& c : frame_cases) {
        RadarPanel panel{};
        const auto& b = c.panel_bounds;
        panel.x = b[0];
        panel.y = b[1];
        panel.width = b[2];
        panel.height = b[3];
        panel.frame_x = b[4];
        panel.frame_y = b[5];
        panel.frame_width = b[6];
        panel.frame_height = b[7];
        panel.tile_width = b[8];
        panel.tile_height = b[9];
        panel.inset_x = b[10];
        panel.inset_y = b[11];
        panel.map_width = b[12];
        panel.map_height = b[13];
        panel.camera_x = b[14];
        panel.camera_y = b[15];
        panel.camera_width = b[16];
        panel.camera_height = b[17];
        Radar radar{};
        radar.expanded = c.panel_expanded;
        radar.blink.panel = panel;
        radar.mapped_texture = c.panel_back;
        radar.final_texture = c.panel_front;
        Renderer renderer{};
        renderer.expected = frame_bounds;
        const auto calls = std::span(frame_calls).subspan(c.first_call, c.call_count);
        for (const auto& call : calls)
            if (call.called == frame_calls_query)
                renderer.query = static_cast<int32_t>(call.result.offset);
        auto render = renderer.radar();
        render.single_texel = c.small != 0;
        render.expanded_surface = c.game_surface;
        render.frame_texture = c.game_texture;
        ui_hud_draw_rect_frame(radar, render);
        renderer.check(
            calls,
            {Op::holder,
             Op::acquire,
             Op::leave,
             Op::query,
             Op::quad,
             Op::state,
             Op::primitive,
             Op::stage,
             Op::bind,
             Op::release},
            frame_device
        );
        OA_CHECK(renderer.expected.empty());
    }
}

void check_logos() {
    KingdomsGame game{};
    std::span<const Bounds> bounds = logo_bounds;
    for (const auto& c : logo_cases) {
        Renderer renderer{};
        renderer.expected = bounds;
        KingdomsPlayer player{};
        player.player_info = c.seat_info.buffer;
        renderer.info.side = c.info_side;
        renderer.info.colour = c.info_colour;
        game.sides[3].logo = c.game_sequence;
        renderer.logo.width = c.picture_width;
        renderer.logo.height = c.picture_height;
        renderer.logo.origin_x = c.picture_ox;
        renderer.logo.origin_y = c.picture_oy;
        renderer.logo.after_child_draw_mode = c.picture_data.buffer;
        LogoHooks hooks{};
        hooks.context = &renderer;
        hooks.info = [](void* p, oa_ref32 id) -> const KingdomsPlayerInfo& {
            OA_CHECK(id == logo_info);
            return Renderer::get(p).info;
        };
        hooks.frame = [](void* p, oa_ref32 sequence, int32_t index) -> const Picture* {
            auto& r = Renderer::get(p);
            r.events.push_back({Op::select, {sequence, index}});
            return sequence == 43 && index == r.info.colour ? &r.logo : nullptr;
        };
        hooks.mode = [](void* p, oa_ref32 device, int32_t mode) {
            Renderer::get(p).events.push_back({Op::mode, {device, mode}});
        };
        hooks.texture = [](void* p, oa_ref32 id) -> oa_ref32 {
            OA_CHECK(id == logo_handle);
            return Renderer::get(p).texture;
        };
        renderer.texture = c.handle_texture;
        hooks.draw = renderer.draw();
        ui_hud_draw_message_logo(game, player, c.x, c.y, hooks);
        renderer.check(
            std::span(logo_calls).subspan(c.first_call, c.call_count),
            {Op::holder, Op::acquire, Op::leave, Op::quad, Op::state, Op::mode, Op::select},
            logo_device
        );
        bounds = renderer.expected;
    }
    OA_CHECK(bounds.empty());
}

struct RowCheck {
    int32_t sample{};
    uint32_t peak{};
    uint32_t held{};
    const char* label{};
    const char* duration{};
    PictureRect current{};
    PictureRect marker{};
};

constexpr RowCheck row_checks[] = {
    {10999, 29876, 1, "(Held)", "10.9", {339, 505, 382, 516}, {263, 508, 273, 518}},
    {0, 100, 1, "(Held)", "", {382, 461, 382, 472}, {382, 464, 382, 474}},
    {101200, 120000, 1, "Normal", "101.2", {0, 472, 382, 483}, {0, 475, 10, 485}},
    {999, 2500, 0, "Normal", "0.9", {379, 175, 382, 186}, {372, 178, 382, 188}},
    {-900, 990, 0, "Normal", "", {385, 164, 382, 175}, {379, 167, 382, 177}},
    {1, 500, 0, "Normal", "0.0", {382, 373, 382, 384}, {380, 376, 382, 386}},
    {10500, 3000, 0, "Normal", "10.5", {340, 54, 382, 65}, {370, 57, 380, 67}},
    {4500, 250, 0, "Normal", "4.5", {364, 65, 382, 76}, {381, 68, 382, 78}},
    {500, 800, 0, "Normal", "0.5", {380, 98, 382, 109}, {379, 101, 382, 111}},
    {1000, 1250, 0, "Normal", "1.0", {378, 109, 382, 120}, {377, 112, 382, 122}},
    {5000, 2500, 0, "Normal", "5.0", {362, 120, 382, 131}, {372, 123, 382, 133}},
    {9800, 5000, 0, "Normal", "9.8", {343, 131, 382, 142}, {362, 134, 372, 144}},
    {120, 730, 0, "Normal", "0.1", {382, 142, 382, 153}, {380, 145, 382, 155}},
    {1200, 1100, 0, "Normal", "1.2", {378, 153, 382, 164}, {378, 156, 382, 166}},
    {2000,
     2000,
     0,
     "Normal",
     "2.0",
     {374, -2147483627, 382, -2147483616},
     {374, -2147483624, 382, -2147483614}},
};
constexpr const char* meter_text[] = {
    "32.13 (26.06) fps, 12.6 ms",
    "65.50 (24.17) fps, 32.4 ms",
    "Target: -4; Odds: 0.13; Rendered/OnScreen/Game: 03 / 04 / 075",
    "0.00 (-1.#J) fps, 0.0 ms",
    "Target: -4; Odds: 0.13; Rendered/OnScreen/Game: 03 / 04 / 075",
    "12.99 (7.00) fps, 17.3 ms",
    "1.00 (2.01) fps, 0.3 ms",
    "0.13 (12.88) fps, 0.3 ms",
    "125.65 (71.99) fps, 6.8 ms",
    "Target: -54; Odds: 0.13; Rendered/OnScreen/Game: 433 / 48 / 4488",
    "117.79 (55.48) fps, 13.9 ms",
    "Target: 194; Odds: 0.61; Rendered/OnScreen/Game: 364 / 215 / 3580",
    "121.51 (76.95) fps, 19.4 ms",
    "47.06 (46.02) fps, 28.2 ms",
    "121.49 (105.38) fps, 14.2 ms",
    "Target: -61; Odds: 0.91; Rendered/OnScreen/Game: 476 / 37 / 3607",
    "125.65 (125.65) fps, 12.6 ms",
    "12.99 (12.99) fps, 12.6 ms",
    "1.00 (1.00) fps, 12.6 ms",
    "32.13 (32.13) fps, 12.6 ms",
    "125.64 (125.64) fps, 1.5 ms",
    "Target: -4; Odds: -0.13; Rendered/OnScreen/Game: 03 / 04 / 075",
    "125.65 (125.65) fps, 1.1 ms",
    "Target: -4; Odds: 1.00; Rendered/OnScreen/Game: 03 / 04 / 075",
    "10.00 (10.00) fps, 10.0 ms",
    "Target: -4; Odds: 10.00; Rendered/OnScreen/Game: 03 / 04 / 075",
    "-125.65 (-125.65) fps, -1.5 ms",
    "Target: -4; Odds: -0.63; Rendered/OnScreen/Game: 03 / 04 / 075",
    "0.00 (0.00) fps, 0.0 ms",
    "Target: -4; Odds: 0.00; Rendered/OnScreen/Game: 03 / 04 / 075",
    "125.00 (125.65) fps, 0.1 ms",
    "Target: -4; Odds: 0.38; Rendered/OnScreen/Game: 03 / 04 / 075",
    "0.00 (-1.#J) fps, 0.0 ms",
    "Target: -4; Odds: 0.00; Rendered/OnScreen/Game: 03 / 04 / 075",
    "1.#R (-1.#J) fps, 1.$ ms",
    "Target: -4; Odds: 1.#R; Rendered/OnScreen/Game: 03 / 04 / 075",
    "-1.#J (-1.#J) fps, -1.$ ms",
    "Target: -4; Odds: -1.#J; Rendered/OnScreen/Game: 03 / 04 / 075",
    "1.#J (1.#J) fps, 1.$ ms",
    "Target: -4; Odds: 1.#J; Rendered/OnScreen/Game: 03 / 04 / 075",
    "1.#T (-1.#J) fps, 1.$ ms",
    "Target: -4; Odds: 1.#T; Rendered/OnScreen/Game: 03 / 04 / 075",
    "-0.00 (-0.00) fps, -0.0 ms",
    "Target: -4; Odds: -0.00; Rendered/OnScreen/Game: 03 / 04 / 075",
    "123456789012345.25 (123456789012345.25) fps, 12.6 ms",
};

struct Display {
    std::vector<Event> events{};
    KingdomsUi ui{};
    int depth{};
    uint64_t cycles{};
    static inline thread_local Display* active{};
    Display* previous{active};
    ProfileHooks hooks{};

    static Display& get(void* p) { return *static_cast<Display*>(p); }

    Display() {
        active = this;
        hooks.measure_string = [](int32_t font, const char* glyph, int32_t* w, int32_t* h) {
            OA_CHECK(active->depth > 0);
            active->events.push_back({Op::measure, {uint32_t(font)}, glyph});
            *w = 8;
            *h = 11;
        };
        ui.font_handler = 86;
        hooks.context = this;
        hooks.holder = [](void* p) -> oa_ref32 {
            get(p).events.push_back({Op::holder});
            return 51;
        };
        hooks.enter = [](void* p, oa_ref32 lock) -> const KingdomsUi& {
            get(p).events.push_back({Op::enter, {lock}});
            ++get(p).depth;
            return get(p).ui;
        };
        hooks.leave = [](void* p, oa_ref32 lock) {
            get(p).events.push_back({Op::leave, {lock}});
            --get(p).depth;
        };
        hooks.outline = [](void* p, const PictureRect& r, uint32_t colour) {
            get(p).events.push_back({Op::outline, {colour}, {}, r});
        };
        hooks.bar = [](void* p, const PictureRect& r, uint32_t colour) {
            get(p).events.push_back({Op::bar, {colour}, {}, r});
        };
        hooks.text.context = this;
        hooks.text.draw_glyphs = [](void* p,
                                    uint32_t font,
                                    int32_t x,
                                    int32_t y,
                                    int32_t slot,
                                    const char* line,
                                    int32_t limit) {
            OA_CHECK(font == 86);
            OA_CHECK(get(p).depth > 0);
            get(p).events.push_back(
                {Op::text, {uint32_t(x), uint32_t(y), uint32_t(slot), limit}, line}
            );
        };
        hooks.clock.context = this;
        hooks.clock.read_cycles = [](void* p) -> uint64_t {
            auto& d = get(p);
            d.events.push_back({Op::mark});
            d.cycles += 100;
            return d.cycles;
        };
    }

    ~Display() {
        OA_CHECK(depth == 0);
        active = previous;
    }

    size_t index{};

    const Event& next(Op op) {
        const auto& event = events.at(index++);
        OA_CHECK(event.op == op);
        return event;
    }
};

void check_rect(PictureRect r, PictureRect expected) {
    OA_CHECK(r.x1 == expected.x1);
    OA_CHECK(r.y1 == expected.y1);
    OA_CHECK(r.x2 == expected.x2);
    OA_CHECK(r.y2 == expected.y2);
}

template <class Call>
void check_text(const Event& event, const Call& call, const char* line) {
    const auto& args = call.arguments;
    OA_CHECK(event.args.at(0) == args[1].offset);
    OA_CHECK(event.args.at(1) == args[2].offset);
    OA_CHECK(event.args.at(2) == args[4].offset);
    OA_CHECK(event.args.at(3) == args[5].offset);
    if (event.text != line)
        std::fprintf(stderr, "Expected '%s', drew '%s'\n", line, event.text.c_str());
    OA_CHECK(event.text == line);
}

void check_rows() {
    size_t i = 0;
    for (const auto& c : row_cases) {
        const auto& ref = row_checks[i++];

        // The total has no held flag. A nonzero word just beyond the last
        // flag must leave the total's label alone.
        struct {
            KingdomsPhaseTimer timer{};
            uint32_t following{};
        } fixture;

        auto& timer = fixture.timer;
        timer.cycles_lo = c.game_cycles;
        timer.sample_count = c.game_samples;
        if (c.slot == 43) {
            timer.sum_lo = ref.sample;
            fixture.following = ref.held;
        } else {
            timer.published[c.slot].low = ref.sample;
            timer.published[c.slot].high = ref.sample < 0 ? 0xffffffff : 0;
            timer.held[c.slot] = ref.held;
        }
        timer.history[0][c.slot].low = ref.peak;
        Display d;
        ui_hud_format_tenths(timer, "Normal", "(Held)", c.slot, c.line, d.hooks);
        bool first = true;
        for (const auto& call : std::span(row_calls).subspan(c.first_call, c.call_count)) {
            const auto& a = call.arguments;
            switch (call.called) {
            case row_calls_holder:
                d.next(Op::holder);
                break;
            case row_calls_enter:
                OA_CHECK(d.next(Op::enter).args.at(0) == a[0].offset);
                break;
            case row_calls_leave:
                OA_CHECK(d.next(Op::leave).args.at(0) == a[0].offset);
                break;
            case row_calls_measure: {
                const auto& e = d.next(Op::measure);
                OA_CHECK(e.text == "A" && e.args.at(0) == a[0].offset);
                break;
            }
            case row_calls_outline: {
                const auto& e = d.next(Op::outline);
                OA_CHECK(e.args.at(0) == a[1].offset);
                check_rect(e.rect, {12, 30, 512, 517});
                break;
            }
            case row_calls_bar: {
                const auto& e = d.next(Op::bar);
                OA_CHECK(e.args.at(0) == a[1].offset);
                check_rect(e.rect, first ? ref.current : ref.marker);
                first = false;
                break;
            }
            case row_calls_text:
                check_text(
                    d.next(Op::text), call, a[3].buffer == row_labels ? ref.label : ref.duration
                );
                break;
            }
        }
        OA_CHECK(d.index == d.events.size());
    }
}

constexpr const char* labels[] = {
    "Render Terrain",
    "Render Fog",
    "Render Misc",
    "Render Blood",
    "Render ObjSort",
    "Render Wakes",
    "Render Low",
    "Render Units",
    "Render Unit Xfer",
    "Render Tall",
    "Render MissionQ",
    "Render Anims",
    "Render Weapons",
    "Render Explode",
    "Render Damage",
    "Frame",
    "Draw",
    "GUI",
    "Radar",
    "Unit Scripts",
    "Units",
    "Explode",
    "Mechanical",
    "Unit FX",
    "Unit Missions",
    "Mobile",
    "VTOL Control",
    "Crawler Control",
    "Nav",
    "Steering",
    "Logic",
    "Strategy",
    "Strategy Search",
    "Tactics",
    "Air Traffic",
    "Formations",
    "Visibility",
    "Weapon",
    "Search",
    "Profile",
    "Total",
    "SFX",
    "Misc",
    "Network"
};

void check_meter(const MeterCase& c, size_t& line, int held_slot) {
    KingdomsGame game{};
    game.phase_timer.phase_marks = c.game_marks;
    game.phase_timer.sampling = 1;
    if (held_slot >= 0)
        game.phase_timer.held[held_slot] = 1;
    game.hot_index = c.game_hot;
    game.alive_count = c.game_alive;
    ProfileMeters m{};
    m.fps = std::bit_cast<double>(c.rate);
    m.seconds = std::bit_cast<double>(c.seconds);
    m.target = std::bit_cast<float>(c.target);
    m.odds = std::bit_cast<float>(c.odds);
    m.rendered = c.rendered;
    m.details = c.details;
    m.cursor = c.cursor;
    m.history[0] = std::bit_cast<double>(c.first);
    m.history[1] = std::bit_cast<double>(c.second);
    m.history[9] = std::bit_cast<double>(c.last);
    Display d;
    ui_hud_draw_profile_meters(game, m, d.hooks);
    OA_CHECK(m.cursor == c.cursor_after);
    OA_CHECK(std::bit_cast<uint64_t>(m.history[0]) == (c.first_written ? c.first_after : c.first));
    OA_CHECK(
        std::bit_cast<uint64_t>(m.history[1]) == (c.second_written ? c.second_after : c.second)
    );
    OA_CHECK(std::bit_cast<uint64_t>(m.history[9]) == (c.last_written ? c.last_after : c.last));
    for (size_t i = 2; i < 9; ++i)
        OA_CHECK(m.history[i] == 0);
    for (const auto& call : std::span(meter_calls).subspan(c.first_call, c.call_count)) {
        const auto& a = call.arguments;
        switch (call.called) {
        case meter_calls_mark: {
            d.next(Op::mark);
            const auto slot = a[1].offset;
            OA_CHECK(game.phase_timer.accum[slot].low == (held_slot == slot ? 0u : 100u));
            break;
        }
        case meter_calls_holder:
            d.next(Op::holder);
            break;
        case meter_calls_enter:
            OA_CHECK(d.next(Op::enter).args.at(0) == a[0].offset);
            break;
        case meter_calls_leave:
            OA_CHECK(d.next(Op::leave).args.at(0) == a[0].offset);
            break;
        case meter_calls_measure: {
            const auto& e = d.next(Op::measure);
            OA_CHECK(e.text == "A" && e.args.at(0) == a[0].offset);
            break;
        }
        case meter_calls_text:
            check_text(d.next(Op::text), call, meter_text[line++]);
            break;
        case meter_calls_row: {
            const auto slot = a[2].offset;
            const auto row = a[3].offset;
            d.next(Op::holder);
            d.next(Op::enter);
            d.next(Op::measure);
            if (slot == 0)
                d.next(Op::outline);
            const auto& caption = d.next(Op::text);
            std::string label = labels[row];
            if (slot == held_slot)
                label = "(" + label + ")";
            OA_CHECK(caption.text == label);
            OA_CHECK(caption.args.at(1) == 32 + 11 * row);
            d.next(Op::bar);
            d.next(Op::bar);
            d.next(Op::holder);
            d.next(Op::leave);
            break;
        }
        }
    }
    OA_CHECK(d.index == d.events.size());
}

void check_meters() {
    size_t line = 0;
    for (const auto& c : meter_cases) {
        if (c.game_marks) {
            // Hold each phase alone to distinguish rows sharing a colour.
            for (int slot = 0; slot < 43; ++slot) {
                auto start = line;
                check_meter(c, start, slot);
            }
        }
        check_meter(c, line, -1);
    }
    OA_CHECK(line == std::size(meter_text));
}

} // namespace

int main() {
    check_layers();
    check_frames();
    check_logos();
    check_rows();
    check_meters();
    return oa::test::check_exit_status();
}
