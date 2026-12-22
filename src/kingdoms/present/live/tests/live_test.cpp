// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live picture's refusal, and its unit tests over the shared battle
// camera's projection, counted from the map's corner.

#include "oa/kingdoms/present/live.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <sstream>

namespace {

using oa::kingdoms::present::live::Corner;
using oa::kingdoms::present::live::ScreenUnit;
using oa::kingdoms::present::live::Support;
using oa::kingdoms::present::live::allowance_pending;
using oa::kingdoms::present::live::choose;
using oa::kingdoms::present::live::footprint_hit;
using oa::kingdoms::present::live::frame_allowance;
using oa::kingdoms::present::live::refused_message;
using oa::kingdoms::present::live::report_unit_screens;
using oa::kingdoms::present::live::screen_unit;
using oa::kingdoms::present::live::write_order_cell;

void check_refusal() {
    OA_CHECK(frame_allowance().empty());
    OA_CHECK(!allowance_pending());
    const auto decision = choose(false, Support{true});
    OA_CHECK(!decision.live && !decision.refused);
    const auto refused = choose(true, Support{false});
    OA_CHECK(!refused.live && refused.refused);
    OA_CHECK(refused.message == refused_message);
    const auto accepted = choose(true, Support{true});
    OA_CHECK(accepted.live && !accepted.refused);
}

void check_units_over_projection() {
    OA_CHECK(screen_unit(3, 1, 2, 3, 0x01000000u, 5).alive);
    OA_CHECK(!screen_unit(3, 1, 2, 3, 0x01000000u, 0).alive);
    OA_CHECK(!screen_unit(3, 1, 2, 3, 0, 5).alive);

    std::ostringstream cell;
    write_order_cell(41 << 16, 186 << 16, &cell);
    OA_CHECK(cell.str() == "Order target cell 2,11\n");
    write_order_cell(1, 2, nullptr);

    // A view centred on map pixel (256, 220), eight high, turned a little.
    oa::app::renderer_live_camera::Matrix matrix{};
    const oa::app::renderer_live_camera::State pose{10.0F, 4.0F, false};
    const oa::app::renderer_live_camera::View view{256.0F, 8.0F, 224.0F, 256.0F, 216.0F, 1.0F};
    OA_CHECK(oa::app::renderer_live_camera::projection(pose, view, matrix));

    const int32_t pixel = 8 << 16;
    const Corner low{-pixel, 0, -pixel};
    const Corner high{pixel, 0, pixel};
    const int32_t pos_x = 256 << 16;
    const int32_t pos_y = 8 << 16;
    const int32_t pos_z = 220 << 16;
    OA_CHECK(footprint_hit(matrix, pos_x, pos_y, pos_z, 0, 0, 0, low, high, 256, 216, true, 0, 0));
    OA_CHECK(!footprint_hit(matrix, pos_x, pos_y, pos_z, 0, 0, 0, low, high, 0, 0, true, 0, 0));
    OA_CHECK(
        footprint_hit(matrix, pos_x, pos_y, pos_z, 0, 0, 0, low, high, 256, 216, false, 0x2000, 4)
    );
    OA_CHECK(
        !footprint_hit(matrix, pos_x, pos_y, pos_z, 0, 0, 0, low, high, 256, 216, true, 0x2000, 4)
    );

    std::ostringstream report;
    const auto at = [&](int slot) {
        if (slot == 4)
            return screen_unit(slot, pos_x, pos_y, pos_z, 0x01000000u, 5);
        return screen_unit(slot, pos_x, pos_y, pos_z, 0, 5);
    };
    OA_CHECK(report_unit_screens(matrix, 0, 0, &report, 3, 5, at) == 1);
    OA_CHECK(report.str().find("Slot 4 screen ") != std::string::npos);
    OA_CHECK(report.str().find(" cell 16,13\n") != std::string::npos);
    OA_CHECK(report_unit_screens(matrix, 0, 0, nullptr, 3, 5, at) == 0);
}

} // namespace

int main() {
    check_refusal();
    check_units_over_projection();
    return oa::test::check_exit_status();
}
