// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A call of the battle display that its owner did not supply ends the program with its name.

#include "oa/kingdoms/ui/hud.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"

#include <cstddef>
#include <span>

int main() {
    namespace hud = oa::kingdoms::ui::hud;
    oa::test::expect_abort_with("not implemented: missing_display_routine", [] {
        hud::not_implemented("missing_display_routine");
    });
    oa::test::expect_abort_with("not implemented: terrain cell", [] {
        oa::kingdoms::KingdomsGame game{};
        game.map_tiles_x = 2;
        game.map_tiles_y = 2;
        hud::CellOverlay overlay{};
        overlay.mode = 2;
        hud::ui_hud_draw_footprint_cells({game}, overlay);
    });
    oa::test::expect_abort_with("not implemented: positive contour step", [] {
        oa::kingdoms::KingdomsGame game{};
        hud::ui_hud_trace_cell_span({game}, {}, {}, {});
    });
    oa::test::expect_abort_with("not implemented: interface lock", [] {
        (void)hud::ui_hud_pick_end_banner({});
    });
    oa::test::expect_abort_with("message logo side", [] {
        using namespace oa::kingdoms;
        KingdomsPlayerInfo info{};
        info.side = 16;
        hud::LogoHooks hooks{};
        hooks.context = &info;
        hooks.info = [](void* p, oa_ref32) -> const KingdomsPlayerInfo& {
            return *static_cast<const KingdomsPlayerInfo*>(p);
        };
        hud::ui_hud_draw_message_logo({}, {}, 0, 0, hooks);
    });
    const auto draw_layer = [](int height, size_t source_size, size_t tile_size) {
        using namespace oa::kingdoms;
        KingdomsDrawHolder holder{};
        hud::RadarDraw render{};
        render.draw.context = &holder;
        render.draw.holder = [](void* p) -> KingdomsDrawHolder& {
            return *static_cast<KingdomsDrawHolder*>(p);
        };
        render.draw.acquire = [](void*, KingdomsDrawHolder& h) {
            h.flag = 1;
            ++h.use_count;
            return h.backend;
        };
        uint8_t pixels[6]{};
        uint8_t tile[4]{};
        std::span<const uint8_t> source(pixels, source_size);
        render.tile = std::span(tile).first(tile_size);
        render.hooks.context = &source;
        render.hooks.picture = [](void*, oa_ref32) -> const present::core::PictureSurface& {
            static const present::core::PictureSurface picture{};
            return picture;
        };
        render.hooks.pixels = [](void* p, oa_ref32) {
            return *static_cast<const std::span<const uint8_t>*>(p);
        };
        hud::RadarPanel panel{};
        panel.width = 3;
        panel.height = 2;
        panel.tile_width = 2;
        panel.tile_height = height;
        hud::ui_hud_draw_rect_edge(panel, 0, 0, render);
    };
    oa::test::expect_abort_with("radar tile dimensions", [&] { draw_layer(0, 6, 4); });
    oa::test::expect_abort_with("picture tile storage", [&] { draw_layer(2, 5, 4); });
    oa::test::expect_abort_with("picture tile storage", [&] { draw_layer(2, 6, 3); });
    return oa::test::check_exit_status();
}
