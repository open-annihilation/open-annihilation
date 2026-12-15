// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Radar pictures and camera outline, player logos and phase timing display.
#include "oa/kingdoms/ui/hud.hpp"

#include "oa/base/game_math.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <type_traits>

namespace oa::kingdoms::ui::hud {
namespace {
using namespace present::core;
namespace phases = sim::core::phases;

constexpr uint32_t white = 0xffffffff;
constexpr uint32_t surround = 0xff101010;
constexpr uint32_t yellow = 0xffffff00;
constexpr int32_t copy_state = 4;
constexpr int32_t opaque_state = 7;
constexpr int32_t overlay_state = 8;
constexpr int32_t logo_mode = 9;
constexpr int32_t texture_query = 4;
constexpr int32_t direct_colour = 2;
constexpr uint16_t frame_texel = 0x8842;
constexpr int32_t texture_filter = 21;
constexpr int32_t linear_filter = 2;
constexpr int32_t texture_handle = 1;
constexpr int32_t triangle_fan = 6;
constexpr int32_t line_strip = 3;
constexpr int32_t fractional_bits = 16;

/// Requires a service only on paths that use it.
template <class F>
F require(F call, const char* name) {
    if (!call)
        not_implemented(name);
    return call;
}

/// Locks the current drawing backend, including nested picture draws.
oa_ref32 acquire(const HandlerDrawHooks& draw) {
    auto& holder = require(draw.holder, "holder")(draw.context);
    return require(draw.acquire, "acquire")(draw.context, holder);
}

/// Balances one drawing acquisition.
void leave(const HandlerDrawHooks& draw) {
    auto& holder = require(draw.holder, "holder")(draw.context);
    require(draw.leave, "leave")(draw.context, holder);
}

/// Rounds a wrapped pixel coordinate to single precision.
float pixel(uint32_t coordinate) {
    return static_cast<float>(static_cast<int32_t>(coordinate));
}

/// Orders textured corners clockwise from the upper left.
HandlerQuad
quad(float left, float top, float right, float bottom, uint32_t colour, float u, float v) {
    return {
        {{left, top, 0, 1, colour, 0, 0, 0},
         {right, top, 0, 1, colour, 0, u, 0},
         {right, bottom, 0, 1, colour, 0, u, v},
         {left, bottom, 0, 1, colour, 0, 0, v}}
    };
}

/// Divides the wrapped 32-bit product toward zero before adding the origin.
int32_t project(int32_t value, int32_t scale, int32_t divisor, int32_t inset, int32_t origin) {
    const int32_t product = static_cast<int32_t>(static_cast<uint32_t>(scale) * value);
    return static_cast<int32_t>(static_cast<uint32_t>(product / divisor) + inset + origin);
}

} // namespace

PicturePoint ui_hud_project_radar_point(
    const RadarPanel& panel, const KingdomsGame& game, const sim::map::CellPoint& point
) {
    const int32_t x = point.x >> fractional_bits;
    const int32_t y = (point.z >> fractional_bits) - ((point.y >> fractional_bits) >> 1);
    return {
        project(x, panel.map_width, game.screen_div_x, panel.inset_x, panel.x),
        project(y, panel.map_height, game.screen_div_y, panel.inset_y, panel.y)
    };
}

void ui_hud_draw_rect_edge(
    const RadarPanel& panel, oa_ref32 picture, oa_ref32 surface, const RadarDraw& render
) {
    const auto& draw = render.draw;
    const auto backend = acquire(draw);
    const int32_t tw = panel.tile_width;
    const int32_t th = panel.tile_height;
    const int32_t width = panel.width;
    const int32_t height = panel.height;
    const uint32_t x = panel.x;
    const uint32_t y = panel.y;
    if (tw <= 0 || th <= 0)
        not_implemented("radar tile dimensions");
    if (width <= tw && height <= th) {
        const auto vertices = quad(
            pixel(x),
            pixel(y),
            pixel(x + width),
            pixel(y + height),
            white,
            static_cast<float>(double(width) / tw),
            static_cast<float>(double(height) / th)
        );
        require(draw.blit_sprite, "blit_sprite")(draw.context, backend, surface, vertices);
    } else {
        const int32_t columns = static_cast<int32_t>(uint32_t(tw) - 1 + width) / tw;
        const int32_t rows = static_cast<int32_t>(uint32_t(th) - 1 + height) / th;
        const auto& hooks = render.hooks;
        if (rows > 0 && columns > 0) {
            const auto& source = require(hooks.picture, "picture")(hooks.context, picture);
            const auto pixels = require(hooks.pixels, "pixels")(hooks.context, source.pixels);
            if (uint64_t(width) * height > pixels.size() || uint64_t(tw) * th > render.tile.size())
                not_implemented("radar picture storage");
            for (int32_t row = 0; row < rows; ++row) {
                for (int32_t column = 0; column < columns; ++column) {
                    const int32_t left = column * tw;
                    const int32_t top = row * th;
                    const int32_t w = std::min(width - left, tw);
                    const int32_t h = std::min(height - top, th);
                    for (int32_t line = 0; line < h; ++line) {
                        std::memcpy(
                            render.tile.data() + std::size_t(line) * tw,
                            pixels.data() + std::size_t(top + line) * width + left,
                            w
                        );
                    }
                    require(hooks.refresh, "refresh")(hooks.context, backend, surface);
                    const float x0 = pixel(x + left);
                    const int32_t y0 = static_cast<int32_t>(y + top);
                    // The horizontal origin rounds before adding the tile width.
                    const auto vertices = quad(
                        x0,
                        static_cast<float>(y0),
                        x0 + static_cast<float>(w),
                        static_cast<float>(double(y0) + h),
                        white,
                        static_cast<float>(double(w) / tw),
                        static_cast<float>(double(h) / th)
                    );
                    require(draw.blit_sprite, "blit_sprite")(
                        draw.context, backend, surface, vertices
                    );
                }
            }
        }
    }
    leave(draw);
}

void ui_hud_draw_rect_frame(const Radar& radar, const RadarDraw& render) {
    RadarPanel panel{};
    std::memcpy(static_cast<void*>(&panel), radar.view_and_blink, sizeof panel);
    const auto& draw = render.draw;
    const auto& hooks = render.hooks;
    const auto backend = acquire(draw);
    const auto state = require(draw.set_state, "set_state");
    state(draw.context, backend, copy_state);
    state(draw.context, backend, opaque_state);
    const auto uses_surface = [&] {
        return require(draw.query_value, "query_value")(draw.context, backend, texture_query) == 0;
    };
    oa_ref32 surface{};
    const std::array<uint16_t, 4> texels = {frame_texel, frame_texel, frame_texel, frame_texel};
    if (uses_surface()) {
        constexpr int32_t single_side = 1;
        constexpr int32_t double_side = 2;
        const int32_t side = render.single_texel ? single_side : double_side;
        surface = require(draw.bind_surface, "bind_surface")(
            draw.context, backend, direct_colour, side, side, texels, 0
        );
    }
    const auto stage = [&](int32_t key, uint32_t value) {
        require(hooks.stage, "stage")(hooks.context, backend, key, value);
    };
    const auto fill = [&](const HandlerQuad& vertices) {
        if (uses_surface()) {
            require(draw.blit_sprite, "blit_sprite")(draw.context, backend, surface, vertices);
        } else {
            stage(texture_filter, linear_filter);
            stage(texture_handle, render.frame_texture);
            require(hooks.primitive, "primitive")(hooks.context, backend, triangle_fan, vertices);
        }
    };
    const uint32_t fx = panel.frame_x;
    const uint32_t fy = panel.frame_y;
    constexpr uint32_t border = 1;
    const auto frame = quad(
        pixel(fx - border),
        pixel(fy - border),
        pixel(fx + panel.frame_width + border),
        pixel(fy + panel.frame_height + border),
        surround,
        1,
        1
    );
    if (panel.expanded)
        require(draw.blit_sprite, "blit_sprite")(
            draw.context, backend, render.expanded_surface, frame
        );
    else
        fill(frame);
    ui_hud_draw_rect_edge(panel, radar.mapped_surface, radar.mapped_texture, render);
    state(draw.context, backend, overlay_state);
    ui_hud_draw_rect_edge(panel, radar.final_surface, radar.final_texture, render);

    const uint32_t x = panel.x;
    const uint32_t y = panel.y;
    const float right = pixel(x + panel.width);
    const float bottom = pixel(y + panel.height);
    fill(quad(pixel(x), pixel(y), pixel(x + panel.inset_x), bottom, surround, 0, 0));
    fill(quad(pixel(x + panel.inset_x + panel.map_width), pixel(y), right, bottom, surround, 0, 0));
    fill(quad(pixel(x), pixel(y), right, pixel(y + panel.inset_y), surround, 0, 0));
    fill(
        quad(pixel(x), pixel(y + panel.inset_y + panel.map_height), right, bottom, surround, 0, 0)
    );

    stage(texture_handle, 0);
    const uint32_t cx = panel.camera_x;
    const uint32_t cy = panel.camera_y;
    const auto box = quad(
        pixel(cx),
        pixel(cy),
        pixel(cx + panel.camera_width),
        pixel(cy + panel.camera_height),
        yellow,
        0,
        0
    );
    const std::array<HandlerVertex, 5> strip = {box[0], box[1], box[2], box[3], box[0]};
    require(hooks.primitive, "primitive")(hooks.context, backend, line_strip, strip);
    if (uses_surface())
        require(draw.release_surface, "release_surface")(draw.context, backend, surface);
    leave(draw);
}

void ui_hud_draw_message_logo(
    const KingdomsGame& game,
    const KingdomsPlayer& seat,
    int32_t x,
    int32_t y,
    const LogoHooks& hooks
) {
    const auto& info = require(hooks.info, "info")(hooks.context, seat.player_info);
    if (info.side >= OA_KINGDOMS_SIDE_SLOT_COUNT)
        not_implemented("message logo side");
    const auto* picture =
        require(hooks.frame, "frame")(hooks.context, game.sides[info.side].logo, info.colour);
    if (!picture)
        not_implemented("message logo frame");
    const auto& draw = hooks.draw;
    const auto backend = acquire(draw);
    const auto state = require(draw.set_state, "set_state");
    state(draw.context, backend, overlay_state);
    require(hooks.mode, "mode")(hooks.context, backend, logo_mode);
    state(draw.context, backend, copy_state);
    const uint32_t left = uint32_t(x) - picture->origin_x;
    const uint32_t top = uint32_t(y) - picture->origin_y;
    const auto vertices = quad(
        pixel(left),
        pixel(top),
        pixel(left + picture->width),
        pixel(top + picture->height),
        white,
        1,
        1
    );
    const auto texture =
        require(hooks.texture, "texture")(hooks.context, picture->after_child_draw_mode);
    require(draw.blit_sprite, "blit_sprite")(draw.context, backend, texture, vertices);
    leave(draw);
}

namespace {
constexpr int32_t selected_font = -1;
constexpr int32_t glyph_limit = 512;
constexpr int32_t label_x = 422;
constexpr int32_t duration_x = 384;
constexpr int32_t bar_right = 382;
constexpr int32_t peak_width = 10;
constexpr int32_t peak_top = 3;
constexpr int32_t peak_bottom = 2;
constexpr uint32_t rows_top = 32;
constexpr int32_t outline_left = 12;
constexpr int32_t outline_top = 30;
constexpr int32_t outline_right = 512;
constexpr uint32_t outline_bottom = 33;
constexpr int32_t microseconds_per_ms = 1000;
constexpr int32_t microseconds_per_tenth = 100;
constexpr uint32_t colours[] = {
    0xff000080,
    0xff008000,
    0xff008080,
    0xff800000,
    0xff800080,
    0xff808000,
    0xff0000ff,
    0xff00ff00,
    0xff00ffff,
    0xffff0000,
    0xffff00ff,
    0xffffff00,
    white
};

struct PhaseRow {
    int32_t slot{};
    uint32_t row{};
    const char* label{};
    const char* held{};
};

constexpr PhaseRow rows[] = {
    {3, 0, "Render Terrain", "(Render Terrain)"},
    {4, 1, "Render Fog", "(Render Fog)"},
    {5, 2, "Render Misc", "(Render Misc)"},
    {6, 3, "Render Blood", "(Render Blood)"},
    {7, 4, "Render ObjSort", "(Render ObjSort)"},
    {8, 5, "Render Wakes", "(Render Wakes)"},
    {9, 6, "Render Low", "(Render Low)"},
    {10, 7, "Render Units", "(Render Units)"},
    {11, 8, "Render Unit Xfer", "(Render Unit Xfer)"},
    {12, 9, "Render Tall", "(Render Tall)"},
    {13, 10, "Render MissionQ", "(Render MissionQ)"},
    {14, 11, "Render Anims", "(Render Anims)"},
    {15, 12, "Render Weapons", "(Render Weapons)"},
    {16, 13, "Render Explode", "(Render Explode)"},
    {17, 14, "Render Damage", "(Render Damage)"},
    {22, 15, "Frame", "(Frame)"},
    {30, 16, "Draw", "(Draw)"},
    {29, 17, "GUI", "(GUI)"},
    {24, 18, "Radar", "(Radar)"},
    {26, 19, "Unit Scripts", "(Unit Scripts)"},
    {1, 20, "Units", "(Units)"},
    {20, 21, "Explode", "(Explode)"},
    {36, 22, "Mechanical", "(Mechanical)"},
    {37, 23, "Unit FX", "(Unit FX)"},
    {32, 24, "Unit Missions", "(Unit Missions)"},
    {38, 25, "Mobile", "(Mobile)"},
    {39, 26, "VTOL Control", "(VTOL Control)"},
    {40, 27, "Crawler Control", "(Crawler Control)"},
    {41, 28, "Nav", "(Nav)"},
    {25, 29, "Steering", "(Steering)"},
    {2, 30, "Logic", "(Logic)"},
    {33, 31, "Strategy", "(Strategy)"},
    {34, 32, "Strategy Search", "(Strategy Search)"},
    {35, 33, "Tactics", "(Tactics)"},
    {28, 34, "Air Traffic", "(Air Traffic)"},
    {31, 35, "Formations", "(Formations)"},
    {27, 36, "Visibility", "(Visibility)"},
    {19, 37, "Weapon", "(Weapon)"},
    {23, 38, "Search", "(Search)"},
    {43, 40, "Total", "(Total)"},
    {18, 41, "SFX", "(SFX)"},
    {21, 42, "Misc", "(Misc)"},
    {0, 43, "Network", "(Network)"}
};

/// Measures the current font while holding the text service for a line or group.
struct ProfileText {
    const ProfileHooks& hooks;
    const KingdomsUi& ui;
    int32_t width{};
    int32_t height{};

    /// Acquires the text service and measures one capital A.
    explicit ProfileText(const ProfileHooks& calls)
        : hooks(calls), ui(require(hooks.enter, "enter")(
                            hooks.context, require(hooks.holder, "text holder")(hooks.context)
                        )) {
        require(hooks.measure_string, "measure_string")(selected_font, "A", &width, &height);
    }

    /// Releases one level of the text lock.
    ~ProfileText() {
        require(hooks.leave, "text leave")(hooks.context, hooks.holder(hooks.context));
    }

    /// Draws one line using the current font.
    void draw(int32_t x, int32_t y, const char* line) const {
        text::startup::text_draw_glyphs(ui, x, y, line, selected_font, glyph_limit, hooks.text);
    }
};

/// Formats the magnitude to 17 significant decimal digits before rounding
/// to the displayed places. A five in the next place rounds away from zero.
/// @param value meter reading, independent of the stored history
/// @param places number of digits after the point
/// @return fixed-point text for the timing display
template <class Float>
std::string meter_decimal(Float value, size_t places) {
    constexpr int significant_digits = 17;
    std::string digits;
    int point = 1;
    if (std::isfinite(value)) {
        char scientific[32];
        std::snprintf(
            scientific, sizeof scientific, "%.*e", significant_digits - 1, std::abs(value)
        );
        const char* exponent = std::strchr(scientific, 'e');
        point += std::atoi(exponent + 1);
        digits = scientific[0];
        digits.append(exponent - (significant_digits - 1), significant_digits - 1);
    } else {
        // The short fields round the exceptional spellings just like digits.
        // Preserve the odds' quiet bit before widening a float changes it.
        using Bits = std::conditional_t<std::is_same_v<Float, float>, uint32_t, uint64_t>;
        using Limits = std::numeric_limits<Float>;
        constexpr Bits indefinite = std::bit_cast<Bits>(-Limits::quiet_NaN());
        constexpr Bits quiet_bit = Bits{1} << (Limits::digits - 2);
        const auto bits = std::bit_cast<Bits>(value);
        if (std::isinf(value))
            digits = "1#INF";
        else if (bits == indefinite)
            digits = "1#IND";
        else
            digits = (bits & quiet_bit) ? "1#QNAN" : "1#SNAN";
    }
    if (point < 1) {
        digits.insert(0, 1 - point, '0');
        point = 1;
    }
    const size_t kept = static_cast<size_t>(point) + places;
    digits.resize(kept + 1, '0');
    const bool up = digits.back() >= '5';
    digits.pop_back();
    if (up) {
        size_t i = kept;
        while (i && digits[i - 1] == '9')
            digits[--i] = '0';
        if (i)
            ++digits[i - 1];
        else
            digits.insert(0, 1, '1');
    }
    digits.insert(digits.size() - places, 1, '.');
    if (std::signbit(value) && value != 0)
        digits.insert(0, 1, '-');
    return digits;
}
} // namespace

void ui_hud_format_tenths(
    const KingdomsPhaseTimer& timer,
    const char* label,
    const char* held,
    int32_t slot,
    uint32_t row,
    const ProfileHooks& hooks
) {
    const ProfileText font(hooks);
    const uint32_t height = font.height;
    if (slot == 0) {
        const PictureRect outline{
            outline_left,
            outline_top,
            outline_right,
            static_cast<int32_t>(height * OA_KINGDOMS_PHASE_ROW_SAMPLES + outline_bottom)
        };
        require(hooks.outline, "outline")(hooks.context, outline, white);
    }
    if (slot >= 0 && slot < OA_KINGDOMS_PHASE_SLOT_COUNT && timer.held[slot] != 0)
        label = held;
    const uint32_t y = height * row + rows_top;
    font.draw(label_x, static_cast<int32_t>(y), label);
    const int32_t micros = phases::sim_phase_sample_by_count(timer, slot);
    if (micros > 0) {
        char value[32];
        std::snprintf(
            value,
            sizeof value,
            "%d.%01d",
            micros / microseconds_per_ms,
            micros % microseconds_per_ms / microseconds_per_tenth
        );
        font.draw(duration_x, static_cast<int32_t>(y), value);
    }
    const auto left = std::max(0, bar_right - phases::sim_phase_cycles_div_250(timer, slot));
    const uint32_t colour = colours[row % std::size(colours)];
    const auto draw = require(hooks.bar, "bar");
    draw(
        hooks.context,
        {left, static_cast<int32_t>(y), bar_right, static_cast<int32_t>(y + height)},
        colour
    );
    const auto peak = std::max(0, bar_right - phases::sim_peak_phase_cycles_div_250(timer, slot));
    draw(
        hooks.context,
        {peak,
         static_cast<int32_t>(y + peak_top),
         std::min(peak + peak_width, bar_right),
         static_cast<int32_t>(y + height + peak_bottom)},
        colour
    );
}

void ui_hud_draw_profile_meters(
    KingdomsGame& game, ProfileMeters& meters, const ProfileHooks& hooks
) {
    constexpr int32_t misc_slot = 21;
    constexpr int32_t profile_slot = 42;
    constexpr uint32_t profile_row = 39;
    constexpr uint32_t screen_width = 640;
    constexpr uint32_t line_columns = 60;
    constexpr double milliseconds_per_second = 1000;
    constexpr size_t tenths = 1;
    constexpr size_t hundredths = 2;
    auto& timer = game.phase_timer;
    if (timer.phase_marks)
        phases::sim_accumulate_phase_cycles(timer, misc_slot, hooks.clock);
    const ProfileText font(hooks);
    meters.history[meters.cursor] = meters.fps;
    meters.cursor = (meters.cursor + 1) % meters.history.size();
    double sum = 0;
    int32_t count = 0;
    for (double rate : meters.history) {
        if (rate != 0 && !std::isnan(rate)) {
            sum += rate;
            ++count;
        }
    }
    const double ms = meters.seconds * milliseconds_per_second;
    char line[100];
    const auto mean = count ? meter_decimal(sum / count, hundredths) : "-1.#J";
    std::snprintf(
        line,
        sizeof line,
        "%s (%s) fps, %s ms",
        meter_decimal(meters.fps, hundredths).c_str(),
        mean.c_str(),
        meter_decimal(ms, tenths).c_str()
    );
    const auto x = static_cast<int32_t>(screen_width - line_columns * font.width);
    font.draw(x, 0, line);
    if (meters.details) {
        char details[256];
        std::snprintf(
            details,
            sizeof details,
            "Target: %d; Odds: %s; Rendered/OnScreen/Game: %02d / %02d / %03d",
            oa::base::game_math::truncate_low32(meters.target),
            meter_decimal(meters.odds, hundredths).c_str(),
            meters.rendered,
            game.hot_index,
            static_cast<int32_t>(game.alive_count)
        );
        font.draw(x, font.height, details);
    }
    if (timer.phase_marks) {
        for (const auto& row : rows)
            ui_hud_format_tenths(timer, row.label, row.held, row.slot, row.row, hooks);
        if (timer.phase_marks)
            phases::sim_accumulate_phase_cycles(timer, profile_slot, hooks.clock);
        ui_hud_format_tenths(timer, "Profile", "(Profile)", profile_slot, profile_row, hooks);
    }
}

} // namespace oa::kingdoms::ui::hud
