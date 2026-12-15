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
            {
                "ui_hud_query_desktop_panel",
                "ui_hud_query_desktop",
                "ui_hud_find_progress_bar",
                "ui_hud_find_progress",
                "ui_hud_find_progress_widget",
                "ui_hud_load_build_buttons",
                "ui_hud_close_build_menu",
                "ui_hud_refresh_build_menu",
                "ui_hud_merge_selected_orders",
                "ui_hud_build_command_menu",
                "ui_hud_set_unit_menu_help",
                "ui_hud_sync_patrol_buttons",
                "ui_hud_sync_command_buttons",
            },
        },
        {
            oa::kingdoms::ui::hud::not_implemented_unit_card,
            {
                "ui_hud_set_weapon_buttons",
                "BottomBar::construct",
                "ui_hud_place_unit_bars",
                "ui_hud_update_unit_info_text",
                "ui_hud_fill_selected_unit_card",
                "ui_hud_fill_unit_bars",
                "ui_hud_query_desktop_child",
                "ui_hud_find_group_box",
                "ui_hud_query_desktop_layer",
                "ui_hud_load_ingame_desktop",
                "ui_hud_load_unit_info_art",
                "ui_hud_open_unit_info",
                "ui_hud_format_motion_stats",
            },
        },
        {
            oa::kingdoms::ui::hud::not_implemented_plates,
            {
                "ui_hud_draw_rect_edge",
                "ui_hud_draw_rect_frame",
                "ui_hud_draw_profile_meters",
                "ui_hud_format_tenths",
            },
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
            {
                "ui_hud_query_desktop_root",
            },
        },
        {
            oa::kingdoms::ui::hud::not_implemented_battle_widgets,
            {
                "ui_hud_draw_world_line",
                "ui_hud_store_shade_pair",
                "ui_hud_copy_hover_unit_name",
                "RadarImage::construct",
                "RadarImage::class_name_is",
                "ui_hud_load_mission_radar",
                "ui_hud_load_saved_radar_image",
                "BuildButton::construct",
                "BuildButton::class_name_is",
                "ui_hud_build_button_press",
                "ui_hud_build_button_add",
                "ui_hud_build_button_subtract",
                "ui_hud_build_action",
                "ui_hud_close_overlay",
                "ui_hud_show_victory_text",
                "ui_hud_show_defeat_text",
                "ui_hud_destroy_desktop",
                "ui_hud_clear_low_byte",
            },
        },
        {
            oa::kingdoms::ui::hud::not_implemented_messages,
            {
                "ui_hud_query_desktop_slot",
                "ui_hud_draw_messages",
                "ui_hud_post_death_text",
            },
        },
        {
            oa::kingdoms::ui::hud::not_implemented_playfield,
            {
                "ui_hud_release_radar",
            },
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
    OA_CHECK(total == 61);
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
#endif
    return oa::test::check_exit_status();
}
