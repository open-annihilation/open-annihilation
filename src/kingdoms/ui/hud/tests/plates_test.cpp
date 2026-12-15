// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// World points on the radar, including negative elevations and wrapped products.
#include "oa/kingdoms/ui/hud/plates.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdint>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::hud;

// Reference cases, generated: set yphvhgtqnh, 4 cases. Do not edit by hand.
enum ProjectBuffer : int8_t { project_game, project_panel, project_point, project_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProjectRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProjectCase {
    ProjectRef self{};
    ProjectRef spot{};
    ProjectRef out_x{};
    ProjectRef out_y{};
    int32_t game_dx{};
    int32_t game_dy{};
    int32_t panel_x{};
    int32_t panel_y{};
    int32_t panel_left{};
    int32_t panel_top{};
    int32_t panel_width{};
    int32_t panel_height{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    ProjectRef match_ref{};
    /// Index into project_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ProjectCase project_cases[] = {
    {{project_panel, 0},
     {project_point, 0},
     {project_screen, 0},
     {project_screen, 4},
     99,
     131,
     4,
     9,
     17,
     -5,
     71,
     53,
     -5766847,
     -589791,
     5963782,
     {project_game, 0},
     0,
     5},
    {{project_panel, 0},
     {project_point, 0},
     {project_screen, 0},
     {project_screen, 4},
     17,
     21,
     -120,
     89,
     17,
     -5,
     115,
     50,
     328001,
     589857,
     -1376250,
     {project_game, 0},
     5,
     5},
    {{project_panel, 0},
     {project_point, 0},
     {project_screen, 0},
     {project_screen, 4},
     -3,
     7,
     2147483647,
     (-2147483647 - 1),
     17,
     -5,
     1234567,
     2345678,
     2147418433,
     2147418145,
     -2147483642,
     {project_game, 0},
     10,
     8},
    {{project_panel, 0},
     {project_point, 0},
     {project_screen, 0},
     {project_screen, 4},
     501,
     300,
     2,
     -1,
     17,
     -5,
     77,
     31,
     -65215,
     -65503,
     -65530,
     {project_game, 0},
     18,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ProjectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ProjectChange project_changes[] = {
    {project_screen, 0, 0xd6}, {project_screen, 1, 0xff}, {project_screen, 2, 0xff},
    {project_screen, 3, 0xff}, {project_screen, 4, 0x2a}, {project_screen, 0, 0xba},
    {project_screen, 1, 0xff}, {project_screen, 2, 0xff}, {project_screen, 3, 0xff},
    {project_screen, 4, 0x19}, {project_screen, 0, 0xe8}, {project_screen, 1, 0x1c},
    {project_screen, 2, 0x45}, {project_screen, 3, 0x5c}, {project_screen, 4, 0x3d},
    {project_screen, 5, 0x2f}, {project_screen, 6, 0xb8}, {project_screen, 7, 0x85},
    {project_screen, 0, 0x13}, {project_screen, 4, 0xfa}, {project_screen, 5, 0xff},
    {project_screen, 6, 0xff}, {project_screen, 7, 0xff},
};
// End of reference cases yphvhgtqnh.

void check_projection() {
    KingdomsGame game{};
    for (const auto& c : project_cases) {
        game.screen_div_x = c.game_dx;
        game.screen_div_y = c.game_dy;
        RadarPanel panel{};
        panel.x = c.panel_x;
        panel.y = c.panel_y;
        panel.inset_x = c.panel_left;
        panel.inset_y = c.panel_top;
        panel.map_width = c.panel_width;
        panel.map_height = c.panel_height;
        const auto point =
            ui_hud_project_radar_point(panel, game, {c.point_x, c.point_y, c.point_z});
        std::array<uint8_t, 8> expected{};
        for (const auto& change :
             std::span(project_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == project_screen);
            expected.at(change.offset) = change.value;
        }
        const auto actual = std::bit_cast<std::array<uint8_t, 8>>(point);
        OA_CHECK(actual == expected);
    }
}
} // namespace

int main() {
    OA_CHECK(not_implemented_plates().empty());
    check_projection();
    return oa::test::check_exit_status();
}
