// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every named routine of the battle display is registered, and a call ends the program.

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
    std::span<const std::string_view> (*list)() noexcept;
    std::vector<std::string_view> expected;
};

void check_registered_names() {
    const Part parts[] = {
        {
            oa::kingdoms::ui::hud::not_implemented_footprints,
            {
                "ui_hud_draw_footprint_cells",
                "ui_hud_walk_cell_row",
                "ui_hud_trace_cell_span",
                "ui_hud_draw_polygon_hack",
                "ui_hud_pick_end_banner",
                "ui_hud_query_desktop_page",
            },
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
                "ui_hud_query_desktop_slot",
                "ui_hud_load_unit_info_art",
                "ui_hud_open_unit_info",
                "ui_hud_format_motion_stats",
            },
        },
        {
            oa::kingdoms::ui::hud::not_implemented_overlay,
            {
                "ui_hud_submit_overlay_quad",
                "ui_hud_bind_composite_buffer",
                "ui_hud_draw_overlay_layer",
                "ui_hud_draw_overlay_scene",
                "ui_hud_build_overlay_mesh",
            },
        },
        {
            oa::kingdoms::ui::hud::not_implemented_picture,
            {
                "ui_hud_project_overlay_point",
            },
        },
        {
            oa::kingdoms::ui::hud::not_implemented_plates,
            {
                "ui_hud_draw_rect_edge",
                "ui_hud_draw_rect_frame",
                "ui_hud_draw_debug_plate",
                "ui_hud_draw_cell_quad",
                "ui_hud_draw_scene_node",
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
                "ui_hud_mark_magic_death",
            },
        },
        {
            oa::kingdoms::ui::hud::not_implemented_readout,
            {
                "ui_hud_format_path_debug",
                "ui_hud_format_unit_debug",
                "ui_hud_format_bandwidth",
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
            oa::kingdoms::ui::hud::not_implemented_radar,
            {
                "render_plot_radar_blob",
                "ui_hud_overlay_span_edge",
                "ui_hud_build_overlay_span",
                "ui_hud_overlay_span_case",
                "ui_hud_project_overlay_span",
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
    OA_CHECK(total == 62);
}

#ifndef _WIN32
void check_not_implemented_ends_the_program() {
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
            oa::kingdoms::ui::hud::not_implemented("ui_hud_draw_footprint_cells");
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
    OA_CHECK(std::strstr(text, "not implemented: ui_hud_draw_footprint_cells") != nullptr);
}
#endif

} // namespace

int main() {
    check_registered_names();
#ifndef _WIN32
    check_not_implemented_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
