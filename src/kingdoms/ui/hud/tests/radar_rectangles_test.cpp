// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/hud/radar_setup.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <cstring>
#include <span>
#include <vector>

namespace {
namespace hud = oa::kingdoms::ui::hud;
namespace core = oa::kingdoms::present::core;
using oa::kingdoms::KingdomsDrawHolder;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::oa_ref32;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/hud/tests/cases/radar_rectangles_test.txt"};

enum RadarModeBuffer : int8_t { radar_mode_game, radar_mode_radar };

struct RadarModeCase {
    const char* name{};
    oa::test::Ref radar_ref{};
    int32_t game_origin[2]{};
    int32_t game_divisor[2]{};
    int32_t game_size[2]{};
    int32_t radar_origin[2]{};
    int32_t radar_inset[2]{};
    int32_t radar_map[2]{};
    uint8_t radar_mode{};
    oa::test::Ref world{};
    /// Index into radar_mode_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_mode_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadarModeCalled : uint8_t { radar_mode_calls_cancel, radar_mode_calls_rectangles, radar_mode_calls_pictures, radar_mode_calls_mapped, radar_mode_calls_markers };

inline const auto& radar_mode_cases = reference_file.cases<RadarModeCase, 10>("radar_mode");
inline const auto& radar_mode_changes = reference_file.changes<31>("radar_mode");
inline const auto& radar_mode_calls = reference_file.calls<RadarModeCalled, 1, 34>("radar_mode");


enum RadarSwitchBuffer : int8_t { radar_switch_game, radar_switch_radar };

struct RadarSwitchCase {
    const char* name{};
    oa::test::Ref radar_ref{};
    uint8_t mode{};
    int32_t game_origin[2]{};
    int32_t game_divisor[2]{};
    int32_t game_size[2]{};
    int32_t radar_origin[2]{};
    int32_t radar_inset[2]{};
    int32_t radar_map[2]{};
    uint8_t radar_mode{};
    oa::test::Ref world{};
    /// Index into radar_switch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_switch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadarSwitchCalled : uint8_t { radar_switch_calls_cancel, radar_switch_calls_rectangles, radar_switch_calls_pictures, radar_switch_calls_mapped, radar_switch_calls_markers };

inline const auto& radar_switch_cases = reference_file.cases<RadarSwitchCase, 10>("radar_switch");
inline const auto& radar_switch_changes = reference_file.changes<42>("radar_switch");
inline const auto& radar_switch_calls = reference_file.calls<RadarSwitchCalled, 1, 35>("radar_switch");


enum RadarRectBuffer : int8_t { radar_rect_radar, radar_rect_match, radar_rect_display, radar_rect_window, radar_rect_holder, radar_rect_device };

struct RadarRectCase {
    oa::test::Ref self{};
    int32_t radar_inset_x{};
    int32_t radar_inset_y{};
    int32_t radar_map_width{};
    int32_t radar_map_height{};
    uint8_t radar_expanded{};
    int32_t match_origin_x{};
    int32_t match_origin_y{};
    int32_t match_limit_x{};
    int32_t match_limit_y{};
    int32_t match_columns{};
    int32_t match_rows{};
    int32_t window_width{};
    int32_t window_height{};
    oa::test::Ref game{};
    oa::test::Ref video{};
    /// Index into radar_rect_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_rect_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadarRectCalled : uint8_t { radar_rect_calls_holder, radar_rect_calls_acquire, radar_rect_calls_query, radar_rect_calls_leave };
using RadarRectCall = oa::test::Call<RadarRectCalled, 2>;

inline const auto& radar_rect_cases = reference_file.cases<RadarRectCase, 8>("radar_rect");
inline const auto& radar_rect_changes = reference_file.changes<448>("radar_rect");
inline const auto& radar_rect_calls = reference_file.calls<RadarRectCalled, 2, 104>("radar_rect");

// clang-format on

struct Renderer {
    std::span<const RadarRectCall> calls;
    KingdomsDrawHolder holder{};

    /// Take one expected device operation.
    RadarRectCall next(RadarRectCalled name) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == name);
        return call;
    }

    /// Bind the display to the recorded sequence of texture queries.
    core::HandlerDrawHooks bind() {
        core::HandlerDrawHooks draw{};
        draw.context = this;
        draw.holder = [](void* context) -> KingdomsDrawHolder& {
            auto& self = *static_cast<Renderer*>(context);
            const auto call = self.next(radar_rect_calls_holder);
            OA_CHECK(call.argument_count == 0 && call.result.buffer == radar_rect_holder);
            return self.holder;
        };
        draw.acquire = [](void* context, KingdomsDrawHolder& object) -> oa_ref32 {
            auto& self = *static_cast<Renderer*>(context);
            const auto call = self.next(radar_rect_calls_acquire);
            OA_CHECK(&object == &self.holder && call.arguments[0].buffer == radar_rect_holder);
            OA_CHECK(call.result.buffer == radar_rect_device);
            return radar_rect_device;
        };
        draw.query_value = [](void* context, oa_ref32 device, int32_t selector) {
            const auto call = static_cast<Renderer*>(context)->next(radar_rect_calls_query);
            OA_CHECK(device == radar_rect_device && call.arguments[0].buffer == radar_rect_device);
            OA_CHECK(call.arguments[1].offset == selector && call.result.buffer == -1);
            return static_cast<int32_t>(call.result.offset);
        };
        draw.leave = [](void* context, KingdomsDrawHolder& object) {
            auto& self = *static_cast<Renderer*>(context);
            const auto call = self.next(radar_rect_calls_leave);
            OA_CHECK(&object == &self.holder && call.arguments[0].buffer == radar_rect_holder);
        };
        return draw;
    }
};

/// Compare the entire widget, including the previous fit and blink state.
void run(const RadarRectCase& row) {
    Renderer renderer{std::span{radar_rect_calls}.subspan(row.first_call, row.call_count)};
    KingdomsGame game{};
    game.view_x = row.match_origin_x;
    game.view_y = row.match_origin_y;
    game.screen_div_x = row.match_limit_x;
    game.screen_div_y = row.match_limit_y;
    game.view_columns = row.match_columns;
    game.view_rows = row.match_rows;
    hud::Radar radar{};
    std::fill_n(reinterpret_cast<uint8_t*>(&radar), sizeof(radar), 0x5a);
    radar.expanded = row.radar_expanded;
    radar.blink.panel.map_width = row.radar_map_width;
    radar.blink.panel.map_height = row.radar_map_height;
    radar.blink.panel.inset_x = row.radar_inset_x;
    radar.blink.panel.inset_y = row.radar_inset_y;
    auto expected = radar;
    for (auto change : std::span{radar_rect_changes}.subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == radar_rect_radar && change.offset < sizeof(expected));
        reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }
    hud::render_radar_rectangles(game, radar, row.window_width, row.window_height, renderer.bind());
    OA_CHECK(renderer.calls.empty());
    OA_CHECK(std::memcmp(&radar, &expected, sizeof(radar)) == 0);
}

/// Captures the widget and callback order across a layout change.
struct LayoutLog {
    hud::Radar& radar;
    std::vector<RadarSwitchCalled> calls{};

    /// Verify every receiver as well as the operation.
    void add(RadarSwitchCalled name, hud::Radar& receiver) {
        OA_CHECK(&receiver == &radar);
        calls.push_back(name);
    }
};

/// Compare the complete widget after switching modes or resizing the display.
template <class Row, class Changes, class Calls>
void check_layout(const Row& row, const Changes& changes, const Calls& calls, int widget) {
    KingdomsGame game{};
    game.view_x = row.game_origin[0];
    game.view_y = row.game_origin[1];
    game.screen_div_x = row.game_divisor[0];
    game.screen_div_y = row.game_divisor[1];
    game.view_columns = row.game_size[0];
    game.view_rows = row.game_size[1];
    hud::Radar radar{};
    auto& panel = radar.blink.panel;
    panel.x = row.radar_origin[0];
    panel.y = row.radar_origin[1];
    panel.inset_x = row.radar_inset[0];
    panel.inset_y = row.radar_inset[1];
    panel.map_width = row.radar_map[0];
    panel.map_height = row.radar_map[1];
    radar.expanded = row.radar_mode;
    auto expected = radar;
    for (auto change : std::span{changes}.subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == widget && change.offset < sizeof(expected));
        reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }
    LayoutLog log{radar};
    hud::RadarLoad load{};
    load.context = &log;
    load.rectangles = [](void* p, hud::Radar& r) {
        static_cast<LayoutLog*>(p)->add(radar_switch_calls_rectangles, r);
    };
    load.pictures = [](void* p, hud::Radar& r) {
        static_cast<LayoutLog*>(p)->add(radar_switch_calls_pictures, r);
    };
    using Slot = oa::kingdoms::sim::core::tick::EffectSlot;
    const hud::RadarLayout layout{
        load,
        [](void* p) { static_cast<LayoutLog*>(p)->calls.push_back(radar_switch_calls_cancel); },
        [](void* p, Slot& blink) {
            auto& target = *static_cast<LayoutLog*>(p);
            OA_CHECK(&blink == &target.radar.blink);
            target.calls.push_back(radar_switch_calls_mapped);
        },
        [](void* p, Slot& blink) {
            auto& target = *static_cast<LayoutLog*>(p);
            OA_CHECK(&blink == &target.radar.blink);
            target.calls.push_back(radar_switch_calls_markers);
        }
    };
    if constexpr (requires { row.mode; })
        hud::set_radar_expanded(game, radar, row.mode, layout);
    else
        hud::render_set_radar_view_mode(game, radar, layout);
    OA_CHECK(std::memcmp(&radar, &expected, sizeof(radar)) == 0);
    OA_CHECK(log.calls.size() == row.call_count);
    for (size_t index = 0; index < std::min<size_t>(row.call_count, log.calls.size()); ++index) {
        const auto& call = calls[row.first_call + index];
        OA_CHECK(static_cast<int>(call.called) == log.calls[index]);
        if (log.calls[index] == radar_switch_calls_cancel)
            OA_CHECK(call.argument_count == 0);
        else
            OA_CHECK(
                call.argument_count == 1 && call.arguments[0].buffer == widget &&
                call.arguments[0].offset == 0
            );
    }
}
} // namespace

int main() {
    for (const auto& row : radar_switch_cases)
        check_layout(row, radar_switch_changes, radar_switch_calls, radar_switch_radar);
    for (const auto& row : radar_mode_cases)
        check_layout(row, radar_mode_changes, radar_mode_calls, radar_mode_radar);
    for (const auto& row : radar_rect_cases)
        run(row);
    return oa::test::check_exit_status();
}
