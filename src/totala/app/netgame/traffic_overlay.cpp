// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Network play's traffic readouts over the battlefield (traffic_overlay.hpp).
#include "traffic_overlay.hpp"

#include "oa/core/game_state.h"
#include "oa/netgame/match/net_match.hpp"
#include "oa/present/world_renderer/world_overlays.hpp"
#include "oa/ui/console/game_fields.hpp"
#include "oa/ui/traffic_readout.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace oa::app {
namespace {

namespace outcome_flag = oa::ui::console::outcome_flag;
namespace tr = oa::ui::traffic_readout;

// Where Total Annihilation draws the readout, in the game's 640x480 pixels.
// The first label is 63 pixels above the bottom bar and one pixel in from
// the battlefield's left edge.
constexpr int kLabelInset = 1;
constexpr int kLabelRise = 63;
constexpr int kBattlefieldTop = 32;
// The debug line sits 60 pixels in from the battlefield's left edge. Its
// first line starts 10 pixels above three font heights from the screen's
// top, so the line itself is four font heights less 10, then less the
// battlefield's top.
constexpr int kDebugLineInset = 60;
constexpr int kDebugLineHeights = 4;
constexpr int kDebugLineRise = 10;
// Label text is the palette's white. The bars and the debug line use the
// traffic bar's UI colour.
constexpr uint8_t kLabelColor = 0xff;

struct DrawUser {
    const MatchOverlay* overlay{};
    OverlayFont font{};
};

/// Returns the counter offsets in this game's traffic record.
tr::Counters traffic_counters() {
    using oa::netgame::TrafficStats;
    tr::Counters counters{};
    counters.sent_bytes = {static_cast<uint16_t>(offsetof(TrafficStats, sent_bytes))};
    counters.received_bytes = {static_cast<uint16_t>(offsetof(TrafficStats, received_bytes))};
    counters.sampled_sent_bytes = {
        static_cast<uint16_t>(offsetof(TrafficStats, rates.sampled_sent_bytes))
    };
    counters.sampled_received_bytes = {
        static_cast<uint16_t>(offsetof(TrafficStats, rates.sampled_received_bytes))
    };
    counters.send_rate = {static_cast<uint16_t>(offsetof(TrafficStats, rates.send_rate))};
    counters.receive_rate = {static_cast<uint16_t>(offsetof(TrafficStats, rates.receive_rate))};
    counters.sample_time = {static_cast<uint16_t>(offsetof(TrafficStats, rates.sample_time))};
    return counters;
}

static_assert(std::is_standard_layout_v<oa::netgame::TrafficStats>);
static_assert(offsetof(oa::netgame::TrafficStats, rates.sample_time) <= 0xffff);

} // namespace

void draw_traffic_overlay(
    const MatchOverlay& overlay, oa::netgame::TrafficStats* traffic, uint32_t now_time
) {
    if (overlay.game == nullptr || overlay.font_height == nullptr || overlay.draw_text == nullptr ||
        overlay.fill_rect == nullptr)
        return;
    const oa::Game& game = *overlay.game;
    const int scale = std::max(overlay.scale, 1);
    const uint8_t bar_color = game.ui_colors[oa::present::world_renderer::ui_color_traffic_bar];
    if (game.show_bandwidth != 0) {
        constexpr uint16_t kDebugReadout = outcome_flag::debug_keys | outcome_flag::debug_toggle_i;
        const auto font = (game.outcome_flags & kDebugReadout) == kDebugReadout
                              ? OverlayFont::message_log
                              : OverlayFont::side_panel;
        DrawUser user{&overlay, font};
        tr::Canvas canvas{};
        canvas.user = &user;
        canvas.font_height = [](void* painter) {
            const DrawUser& drawn = *static_cast<const DrawUser*>(painter);
            return static_cast<int>(drawn.overlay->font_height(drawn.overlay->painter, drawn.font));
        };
        canvas.text = [](void* painter, int x, int y, const char* text, uint32_t color) {
            const DrawUser& drawn = *static_cast<const DrawUser*>(painter);
            drawn.overlay->draw_text(
                drawn.overlay->painter, drawn.font, x, y, text, static_cast<uint8_t>(color)
            );
        };
        canvas.fill = [](void* painter, int x, int y, int width, int height, uint32_t color) {
            const DrawUser& drawn = *static_cast<const DrawUser*>(painter);
            drawn.overlay->fill_rect(
                drawn.overlay->painter, x, y, width, height, static_cast<uint8_t>(color)
            );
        };
        tr::Place place{};
        place.origin_x = overlay.left;
        place.origin_y = overlay.bottom;
        place.label_x = kLabelInset;
        place.label_rise = kLabelRise;
        place.scale = scale;
        auto* bytes = traffic == nullptr ? nullptr : reinterpret_cast<uint8_t*>(traffic);
        const uint32_t bytes_n = traffic == nullptr ? 0u : static_cast<uint32_t>(sizeof(*traffic));
        tr::draw_rates(
            bytes, bytes_n, traffic_counters(), now_time, place, canvas, kLabelColor, bar_color
        );
    }
    if ((game.outcome_flags & outcome_flag::debug_keys) != 0 &&
        (game.session_flags & oa::netgame::match::kNetFlagLive) != 0 && traffic != nullptr) {
        char line[oa::netgame::traffic_debug_line_bytes];
        oa::netgame::traffic_stats_debug_line(traffic, now_time, line, sizeof line);
        if (auto* newline = std::strchr(line, '\n'))
            *newline = '\0';
        const int font_height = overlay.font_height(overlay.painter, OverlayFont::message_log);
        const int y = kDebugLineHeights * font_height - kDebugLineRise - kBattlefieldTop;
        overlay.draw_text(
            overlay.painter,
            OverlayFont::message_log,
            overlay.left + kDebugLineInset * scale,
            overlay.top + y * scale,
            line,
            bar_color
        );
    }
}

} // namespace oa::app
