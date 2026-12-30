// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// World points on the radar, including negative elevations and wrapped products.
#include "oa/kingdoms/ui/hud/radar_frame.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstdint>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::hud;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/hud/tests/cases/radar_projection_test.txt"
};

enum ProjectBuffer : int8_t { project_game, project_panel, project_point, project_screen };

struct ProjectCase {
    oa::test::Ref self{};
    oa::test::Ref spot{};
    oa::test::Ref out_x{};
    oa::test::Ref out_y{};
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
    oa::test::Ref match_ref{};
    /// Index into project_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& project_cases = reference_file.cases<ProjectCase, 4>("project");
inline const auto& project_changes = reference_file.changes<23>("project");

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
    check_projection();
    return oa::test::check_exit_status();
}
