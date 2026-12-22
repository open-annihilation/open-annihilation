// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "contour_cases.hpp"
#include "oa/kingdoms/ui/hud/footprints.hpp"
#include "oa/present/world_renderer/world_overlays.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::hud;
using namespace recorded_contours;
namespace world = oa::present::world_renderer;

using Segment = std::array<int32_t, 4>;

struct Strokes {
    std::vector<Segment> segments;
    std::vector<uint32_t> inks;
};
} // namespace

int main() {
    KingdomsGame game{};
    uint32_t palette[256]{};
    for (const auto& sample : span_cases) {
        Strokes hud, overlay;
        game.sea_level = sample.game_sea;
        std::copy_n(sample.game_colors, 9, palette + 12);
        OverlayHooks hooks{};
        hooks.context = &hud;
        hooks.line = [](void* context, ScreenPoint a, ScreenPoint b, uint32_t ink) {
            auto& out = *static_cast<Strokes*>(context);
            out.segments.push_back({a.x, a.y, b.x, b.y});
            out.inks.push_back(ink);
        };
        ui_hud_trace_cell_span(
            {game, palette, sample.step, sample.phase, hooks},
            {{sample.ax, sample.ay}, sample.ah},
            {{sample.bx, sample.by}, sample.bh},
            {{sample.cx, sample.cy}, sample.ch}
        );
        world::OverlayRaster raster{};
        raster.user = &overlay;
        raster.line =
            [](
                void* context, oa::Surface*, int32_t x, int32_t y, int32_t u, int32_t v, uint8_t ink
            ) {
                auto& out = *static_cast<Strokes*>(context);
                out.segments.push_back({x, y, u, v});
                out.inks.push_back(ink);
            };
        world::overlay_contour_triangle(
            raster,
            nullptr,
            {sample.step, sample.phase, sample.game_sea},
            {sample.ax, sample.ay, sample.ah},
            {sample.bx, sample.by, sample.bh},
            {sample.cx, sample.cy, sample.ch}
        );
        OA_CHECK(hud.segments == overlay.segments);
        OA_CHECK(hud.segments.size() == sample.call_count);
        for (uint32_t i = 0; i < sample.call_count && i < hud.segments.size(); ++i) {
            const auto& args = span_calls[sample.first_call + i].arguments;
            for (std::size_t j = 0; j < 4; ++j)
                OA_CHECK(hud.segments[i][j] == static_cast<int32_t>(args[j].offset));
            OA_CHECK(hud.inks[i] == args[4].offset);
            // The three recorded colours straddle sea level in the overlay ramp.
            if (i < overlay.inks.size()) {
                const auto band = args[4].offset == 4278978564   ? 15
                                  : args[4].offset == 4279175685 ? 16
                                                                 : 17;
                OA_CHECK(overlay.inks[i] == world::contour_ramp[band]);
            }
        }
    }
    return oa::test::check_exit_status();
}
