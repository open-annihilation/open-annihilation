// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every pending routine of the battle display is registered, and a call ends the program.

#include "oa/kingdoms/ui/hud.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <span>
#include <string_view>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

struct Part {
    std::span<const std::string_view> (*list)() noexcept = nullptr;
    std::vector<std::string_view> expected;
};

void check_registered_names() {
    const Part parts[] = {
        {
            oa::kingdoms::ui::hud::not_implemented_footprints,
            {},
        },
        {
            oa::kingdoms::ui::hud::not_implemented_commands,
            {},
        },
        {
            oa::kingdoms::ui::hud::not_implemented_unit_card,
            {},
        },
        {
            oa::kingdoms::ui::hud::not_implemented_plates,
            {},
        },
        {
            oa::kingdoms::ui::hud::not_implemented_selection,
            {
                "ui_hud_refresh_ingame_desktop",
                "ui_hud_refresh_selection",
                "ui_hud_draw_selection_plate",
                "ui_hud_pose_unit_model",
            },
        },
        {
            oa::kingdoms::ui::hud::not_implemented_readout,
            {
                "ui_hud_format_path_debug",
                "ui_hud_format_unit_debug",
                "ui_hud_format_side_debug",
                "ui_hud_draw_selected_model",
            },
        },
        {
            oa::kingdoms::ui::hud::not_implemented_desktop,
            {},
        },
        {
            oa::kingdoms::ui::hud::not_implemented_battle_widgets,
            {},
        },
        {
            oa::kingdoms::ui::hud::not_implemented_messages,
            {},
        },
        {
            oa::kingdoms::ui::hud::not_implemented_playfield,
            {},
        },
    };
    std::size_t total = 0;
    for (const Part& part : parts) {
        const auto names = part.list();
        OA_CHECK(names.size() == part.expected.size());
        for (std::size_t i = 0; i < names.size(); ++i) {
            OA_CHECK(names[i] == part.expected[i]);
            std::fwrite("not implemented: ", 1, sizeof "not implemented: " - 1, stdout);
            std::fwrite(names[i].data(), 1, names[i].size(), stdout);
            std::fputc('\n', stdout);
        }
        total += names.size();
    }
    OA_CHECK(total == 8);
}

#ifndef _WIN32
template <class Action>
void check_stops(const char* expected, Action action) {
    int pipe_ends[2] = {-1, -1};
    if (pipe(pipe_ends) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(stdout);
    const pid_t child = fork();
    if (child < 0) {
        close(pipe_ends[0]);
        close(pipe_ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1)
            action();
        _exit(1);
    }
    close(pipe_ends[1]);
    char text[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof text) {
        const ssize_t got = read(pipe_ends[0], text + filled, sizeof text - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_ends[0]);
    text[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status));
    OA_CHECK(WTERMSIG(status) == SIGABRT);
    OA_CHECK(std::strstr(text, expected) != nullptr);
}
#endif

} // namespace

int main() {
    check_registered_names();
#ifndef _WIN32
    namespace hud = oa::kingdoms::ui::hud;
    check_stops("not implemented: missing_display_routine", [] {
        hud::not_implemented("missing_display_routine");
    });
    check_stops("not implemented: terrain cell", [] {
        oa::kingdoms::KingdomsGame game{};
        game.map_tiles_x = 2;
        game.map_tiles_y = 2;
        hud::CellOverlay overlay{};
        overlay.mode = 2;
        hud::ui_hud_draw_footprint_cells({game}, overlay);
    });
    check_stops("not implemented: positive contour step", [] {
        oa::kingdoms::KingdomsGame game{};
        hud::ui_hud_trace_cell_span({game}, {}, {}, {});
    });
    check_stops("not implemented: interface lock", [] { (void)hud::ui_hud_pick_end_banner({}); });
    check_stops("message logo side", [] {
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
    check_stops("radar tile dimensions", [&] { draw_layer(0, 6, 4); });
    check_stops("radar picture storage", [&] { draw_layer(2, 5, 4); });
    check_stops("radar picture storage", [&] { draw_layer(2, 6, 3); });
#endif
    return oa::test::check_exit_status();
}
