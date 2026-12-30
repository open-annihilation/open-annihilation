// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The turned picture's unit tests over the shared battle camera's projection.

#include "oa/kingdoms/present/live.hpp"

#include "oa/kingdoms/present/core/picture_points.hpp"
#include "oa/kingdoms/sim/core/vector_turns.hpp"

namespace oa::kingdoms::present::live {

namespace {

constexpr uint32_t unit_alive = 0x01000000u;
constexpr uint16_t plot_obscured = 0x2000;
constexpr uint32_t script_hidden = 4;
constexpr int fixed_shift = 16;
constexpr int cell_shift = 20;

} // namespace

ScreenUnit screen_unit(
    int slot, int32_t pos_x, int32_t pos_y, int32_t pos_z, uint32_t flags, int32_t health
) noexcept {
    return {slot, pos_x, pos_y, pos_z, (flags & unit_alive) != 0 && health > 0};
}

bool footprint_hit(
    const oa::app::renderer_live_camera::Matrix& matrix,
    int32_t pos_x,
    int32_t pos_y,
    int32_t pos_z,
    int16_t bank,
    int16_t heading,
    int16_t pitch,
    Corner low,
    Corner high,
    int32_t mouse_x,
    int32_t mouse_y,
    bool has_plot,
    uint16_t marks,
    uint32_t script_bits
) {
    using oa::kingdoms::sim::core::battle::AxisAngles;
    using oa::kingdoms::sim::core::battle::AxisVector;
    using oa::kingdoms::sim::core::battle::sim_rotate_vector_three_axes;
    const AxisVector corners[] = {
        {low.x, low.y, low.z},
        {high.x, low.y, low.z},
        {high.x, low.y, high.z},
        {low.x, low.y, high.z}
    };
    const AxisAngles angles{bank, heading, pitch};
    oa::kingdoms::present::core::PicturePoint screen[4]{};
    for (int index = 0; index < 4; ++index) {
        AxisVector rotated{};
        sim_rotate_vector_three_axes(corners[index], rotated, angles);
        const auto wx = static_cast<int32_t>(
            (static_cast<uint32_t>(pos_x) + static_cast<uint32_t>(rotated.x)) >> fixed_shift
        );
        const auto wy = static_cast<int32_t>(
            (static_cast<uint32_t>(pos_y) + static_cast<uint32_t>(rotated.y)) >> fixed_shift
        );
        const auto wz = static_cast<int32_t>(
            (static_cast<uint32_t>(pos_z) - static_cast<uint32_t>(rotated.z)) >> fixed_shift
        );
        const auto at = oa::app::renderer_live_camera::screen_point(
            matrix, static_cast<float>(wx), static_cast<float>(wy), static_cast<float>(wz)
        );
        screen[index] = {at[0], at[1]};
    }
    if (!oa::kingdoms::present::core::render_point_in_polygon(screen, 4, mouse_x, mouse_y))
        return false;
    if (!has_plot)
        return true;
    return (marks & plot_obscured) == 0 || (script_bits & script_hidden) == 0;
}

void write_order_cell(int32_t pos_x, int32_t pos_z, std::ostream* report) {
    if (report == nullptr)
        return;
    const auto cell = [](int32_t fixed) {
        return static_cast<int32_t>(static_cast<uint32_t>(fixed) >> cell_shift);
    };
    *report << "Order target cell " << cell(pos_x) << ',' << cell(pos_z) << '\n';
}

} // namespace oa::kingdoms::present::live
