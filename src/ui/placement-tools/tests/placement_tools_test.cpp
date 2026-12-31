// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where snapped clicks, drawn rows of buildings and drawn moves go.
#include "oa/test/check.hpp"
#include "oa/ui/placement_tools/move_formation.hpp"
#include "oa/ui/placement_tools/placement_tools.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

namespace placement = oa::ui::placement_tools;

void click_snap_search() {
    OA_CHECK(placement::click_snap_radius(3, 0) == 0);
    OA_CHECK(placement::click_snap_radius(3, 1) == 1);
    OA_CHECK(placement::click_snap_radius(-2, 5) == 0);
    OA_CHECK(placement::click_snap_radius(9, 12) == 9);
    OA_CHECK(placement::footprint_first_offset(1) == 0 && placement::footprint_last_offset(1) == 0);
    OA_CHECK(
        placement::footprint_first_offset(2) == -1 && placement::footprint_last_offset(2) == 0
    );
    OA_CHECK(
        placement::footprint_first_offset(3) == -1 && placement::footprint_last_offset(3) == 1
    );
    OA_CHECK(
        placement::footprint_first_offset(4) == -2 && placement::footprint_last_offset(4) == 1
    );
    OA_CHECK(placement::footprint_last_offset(0) < placement::footprint_first_offset(0));

    // Nothing scores: no snap.
    const auto none = [](int32_t, int32_t) { return 0; };
    OA_CHECK(!placement::snap_cell({10, 10}, 2, 168.0, 168.0, none));
    // The highest score wins over a nearer lower one.
    const auto scored = [](int32_t x, int32_t z) {
        if (x == 11 && z == 10)
            return 1;
        if (x == 8 && z == 12)
            return 3;
        return 0;
    };
    const auto best = placement::snap_cell({10, 10}, 2, 168.0, 168.0, scored);
    OA_CHECK(best && (*best)[0] == 8 && (*best)[1] == 12 && (*best)[2] == 3);
    // Out of the radius, a cell is not looked at.
    OA_CHECK((*placement::snap_cell({10, 10}, 1, 168.0, 168.0, scored))[0] == 11);
    // Equal scores: the cell whose middle is nearest the cursor.
    const auto both = [](int32_t x, int32_t z) { return (x == 9 || x == 11) && z == 10 ? 1 : 0; };
    // Cursor at pixel 180 (cell 11.25): cell 11's middle (11.5) is nearer.
    OA_CHECK((*placement::snap_cell({10, 10}, 1, 180.0, 168.0, both))[0] == 11);
    // Cursor at pixel 152 (cell 9.5): cell 9's middle is nearer.
    OA_CHECK((*placement::snap_cell({10, 10}, 1, 152.0, 168.0, both))[0] == 9);
    // Cursor at pixel 168 (cell 10.5): both lie one cell off; the first
    // taken, from the most negative offset, stays.
    OA_CHECK((*placement::snap_cell({10, 10}, 1, 168.0, 168.0, both))[0] == 9);
}

void build_tool_layouts() {
    using Slots = std::vector<placement::BuildSlot>;
    // A short drag lays the start alone; z wins a tie.
    auto still = placement::line_build_slots(100, 100, 110, 105, 2, 2, 0);
    OA_CHECK(
        still && still->axis == placement::LineAxis::down && still->slots == (Slots{{100, 100}})
    );
    // Across: 10 cells right, 2x2 buildings with no spacing: 5 steps of 32
    // pixels, 6 buildings, the row never moving.
    auto across = placement::line_build_slots(100, 100, 260, 110, 2, 2, 0);
    OA_CHECK(across && across->axis == placement::LineAxis::across);
    OA_CHECK(
        across->slots ==
        (Slots{{100, 100}, {132, 100}, {164, 100}, {196, 100}, {228, 100}, {260, 100}})
    );
    // Spacing 1 widens the step to 3 cells: 10 / 3 = 3 steps.
    auto spaced = placement::line_build_slots(100, 100, 260, 110, 2, 2, 1);
    OA_CHECK(
        spaced && spaced->slots.size() == 4 && spaced->slots[3] == (placement::BuildSlot{244, 100})
    );
    // Left and up: the cells count toward zero, the steps go negative.
    auto back = placement::line_build_slots(300, 300, 100, 260, 1, 1, 0);
    OA_CHECK(back && back->axis == placement::LineAxis::across && back->slots.size() == 13);
    OA_CHECK(
        back->slots[0] == (placement::BuildSlot{300, 300}) && back->slots[12].x == 300 - 12 * 16
    );
    // The two cells of z are spread over the 12 steps: z moves up by 16 at
    // the steps the straight line crosses a row.
    int moves = 0;
    for (std::size_t i = 1; i < back->slots.size(); ++i)
        if (back->slots[i].z != back->slots[i - 1].z) {
            OA_CHECK(back->slots[i].z == back->slots[i - 1].z - 16);
            ++moves;
        }
    OA_CHECK(moves == 2);
    // Down a diagonal: 4 cells each way, 2x2: 2 steps along z, x stepping
    // a cell at a time.
    auto diagonal = placement::line_build_slots(0, 0, 64, 64, 2, 2, 0);
    OA_CHECK(diagonal && diagonal->axis == placement::LineAxis::down);
    OA_CHECK(diagonal->slots == (Slots{{0, 0}, {32, 32}, {64, 64}}));
    // More than 999 steps lays nothing.
    OA_CHECK(!placement::line_build_slots(0, 0, 16 * 1000, 0, 1, 1, 0));
    OA_CHECK(placement::line_build_slots(0, 0, 16 * 999, 0, 1, 1, 0).has_value());

    // A grid of 2x2 buildings, 3 columns by 2 rows, the second row back.
    auto grid = placement::grid_build_slots(100, 100, 170, 60, 2, 2, 0);
    OA_CHECK(
        grid &&
        *grid == (Slots{{100, 100}, {132, 100}, {164, 100}, {164, 68}, {132, 68}, {100, 68}})
    );
    auto single = placement::grid_build_slots(100, 100, 110, 90, 2, 2, 0);
    OA_CHECK(single && *single == (Slots{{100, 100}}));
    // 27 by 37 is 999 buildings; one more column is too many.
    OA_CHECK(placement::grid_build_slots(0, 0, 26 * 16, 36 * 16, 1, 1, 0)->size() == 999);
    OA_CHECK(!placement::grid_build_slots(0, 0, 27 * 16, 36 * 16, 1, 1, 0));

    // Staggered double row: a line down whose x moves every other step.
    placement::BuildLine teeth{};
    teeth.axis = placement::LineAxis::down;
    teeth.slots = {{0, 0}, {16, 32}, {16, 64}, {32, 96}, {32, 128}, {48, 160}};
    placement::optimize_dt_rows(teeth);
    // From the second: x 16 next to x 16 swap z; then from the fourth: x 32
    // next to x 32 swap z.
    OA_CHECK(teeth.slots == (Slots{{0, 0}, {16, 64}, {16, 32}, {32, 128}, {32, 96}, {48, 160}}));
    placement::BuildLine every_other{};
    every_other.axis = placement::LineAxis::across;
    every_other.slots = {{0, 0}, {32, 16}, {64, 0}, {96, 16}, {128, 0}};
    placement::optimize_dt_rows(every_other);
    OA_CHECK(every_other.slots == (Slots{{0, 0}, {96, 16}, {64, 0}, {32, 16}, {128, 0}}));
    placement::BuildLine short_line{};
    short_line.slots = {{0, 0}, {0, 32}, {0, 64}};
    placement::optimize_dt_rows(short_line);
    OA_CHECK(short_line.slots == (Slots{{0, 0}, {0, 32}, {0, 64}}));

    // A ring of 1x1 buildings around a 2x2 rectangle at (32, 32): three a
    // side (2 / 1 + 1), clockwise from the top left.
    const auto ring = placement::ring_build_slots(32, 32, 2, 2, 1, 1, false);
    OA_CHECK(ring.size() == 12);
    OA_CHECK(
        ring[0] == (placement::BuildSlot{40, 24}) && ring[2] == (placement::BuildSlot{72, 24})
    );
    OA_CHECK(
        ring[3] == (placement::BuildSlot{72, 40}) && ring[5] == (placement::BuildSlot{72, 72})
    );
    OA_CHECK(
        ring[6] == (placement::BuildSlot{56, 72}) && ring[8] == (placement::BuildSlot{24, 72})
    );
    OA_CHECK(
        ring[9] == (placement::BuildSlot{24, 56}) && ring[11] == (placement::BuildSlot{24, 24})
    );
    // 2x2 around a 3x3 rectangle: 3 / 2 + 1 = 2 a side; full rings close
    // the corners with one more.
    OA_CHECK(placement::ring_build_slots(0, 0, 3, 3, 2, 2, false).size() == 8);
    OA_CHECK(placement::ring_build_slots(0, 0, 3, 3, 2, 2, true).size() == 12);
    // A footprint of 3 never gets the extra place, nor a side it divides.
    OA_CHECK(placement::ring_build_slots(0, 0, 4, 4, 3, 3, true).size() == 8);
    OA_CHECK(placement::ring_build_slots(0, 0, 4, 4, 2, 2, true).size() == 12);
    // Off the top left the coordinates wrap at 16 bits, as the game keeps them.
    const auto edge = placement::ring_build_slots(0, 0, 1, 1, 1, 1, false);
    OA_CHECK(edge[0] == (placement::BuildSlot{8, -8}));
}

// The tool lays a row, a grid or a ring by its own spacing.
void laying() {
    placement::BuildTool tool{};
    tool.footprint_x = tool.footprint_z = 2;
    tool.end_x = 64;
    placement::lay_row(tool, false);
    OA_CHECK(tool.layout.slots.empty());
    tool.drawing_line = true;
    placement::lay_row(tool, false);
    OA_CHECK(!tool.grid && tool.layout.slots.size() == 3);
    placement::change_spacing(tool, 1);
    placement::lay_row(tool, true);
    OA_CHECK(tool.grid && tool.layout.slots.size() == 2);
    placement::change_spacing(tool, -5);
    OA_CHECK(tool.spacing == 0);
    placement::change_spacing(tool, 99);
    OA_CHECK(tool.spacing == placement::build_tool_spacing_limit);
    tool.spacing = 0;
    placement::lay_ring(tool, 4, 4, 2, 2, false);
    OA_CHECK(tool.layout.slots.size() == 8);
}

// Places the same distance apart along a bent line, and the units that take them.
void drawn_moves() {
    namespace mf = oa::ui::move_formation;
    using Places = std::vector<mf::Place>;
    // An L of two 100-pixel legs: five places, 50 pixels of line apart.
    const Places bent{{0, 0}, {100, 0}, {100, 100}};
    OA_CHECK(
        mf::spread_along(bent, 5) == (Places{{0, 0}, {50, 0}, {100, 0}, {100, 50}, {100, 100}})
    );
    OA_CHECK(mf::spread_along(bent, 1) == (Places{{0, 0}}));
    OA_CHECK(mf::spread_along(bent, 0).empty() && mf::spread_along({}, 3).empty());
    const Places still{{7, 9}, {7, 9}};
    OA_CHECK(mf::spread_along(still, 3) == (Places{{7, 9}, {7, 9}, {7, 9}}));
    // Three units abreast take the three places ahead of them, whatever
    // order the line was drawn in.
    const Places row{{0, 0}, {100, 0}, {200, 0}};
    const Places drawn{{200, 300}, {100, 300}, {0, 300}};
    OA_CHECK(mf::share_places(row, drawn) == (std::vector<std::size_t>{2, 1, 0}));
    OA_CHECK(mf::share_places(row, bent).size() == 3);
    OA_CHECK(mf::share_places(row, Places{{0, 0}}).empty());
    // A crowd keeps its order along the line, and every place is taken once.
    Places crowd;
    for (std::size_t i = 0; i < mf::matched_units_limit + 50; ++i)
        crowd.push_back({static_cast<double>((i * 7) % 250), 0});
    const auto places = mf::spread_along(Places{{0, 500}, {1000, 500}}, crowd.size());
    const auto shares = mf::share_places(crowd, places);
    std::vector<bool> taken(crowd.size());
    for (std::size_t i = 0; i < shares.size(); ++i) {
        OA_CHECK(!taken[shares[i]]);
        taken[shares[i]] = true;
        OA_CHECK(shares[i] == static_cast<std::size_t>(crowd[i].x));
    }
}

} // namespace

int main() {
    click_snap_search();
    build_tool_layouts();
    laying();
    drawn_moves();
    return oa::test::check_exit_status();
}
