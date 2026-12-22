// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live picture of a Kingdoms battle. The battle's view is held by the
// shared battle camera; this header names the refusal and the turned
// picture's unit tests over its projection.
#pragma once

#include "oa/present/live_camera.hpp"

#include <cstdint>
#include <ostream>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::live {

/// What the machine can draw.
struct Support {
    bool graphics{}; ///< the live picture can be drawn
};

/// Told to the player when Full 3D is asked for and the machine cannot draw it.
inline constexpr char refused_message[] =
    "Full 3D needs graphics support this machine does not have. The classic view is used.";

/// Which picture draws, and why a request was refused.
struct Decision {
    bool live{};           ///< draw with the live camera
    bool refused{};        ///< the asked picture was declined
    const char* message{}; ///< what the player is told; null when nothing was refused
};

/// Accepts the live picture when the machine can draw it. Without that
/// support the setting is refused and the classic view is used.
///
/// @param asked_live true when the player asked for the live picture
/// @param support what this machine can draw
/// @return the picture to draw, and the refusal when there is one
[[nodiscard]] inline Decision choose(bool asked_live, Support support) noexcept {
    if (!asked_live)
        return {};
    if (!support.graphics)
        return {false, true, refused_message};
    return {true, false, nullptr};
}

/// One pixel the classic projection may draw differently from the reference.
struct Difference {
    uint32_t x{};       ///< column
    uint32_t y{};       ///< row
    uint8_t channels{}; ///< largest gap allowed on any channel of that pixel
};

/// The stored list of pixels that may differ while the camera is at rest.
/// An empty list means the frames match. The classic projection matches the
/// reference, so no pixel is listed.
///
/// @return the allowance, for the life of the program
[[nodiscard]] inline std::span<const Difference> frame_allowance() noexcept {
    return {};
}

/// True when the stored allowance lists a pixel. The classic picture lists none.
///
/// @return false while frame_allowance is empty
[[nodiscard]] inline bool allowance_pending() noexcept {
    return !frame_allowance().empty();
}

/// A map cell.
struct Cell {
    int32_t x{};
    int32_t z{};
};

/// One corner of a unit footprint in model space.
struct Corner {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// One local unit the turned picture can name.
struct ScreenUnit {
    int slot{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    bool alive{};
};

/// A local unit as the screen report names it.
[[nodiscard]] ScreenUnit screen_unit(
    int slot, int32_t pos_x, int32_t pos_y, int32_t pos_z, uint32_t flags, int32_t health
) noexcept;

/// True when the viewport point lies in the unit's turned footprint.
/// The projection counts map pixels from the map's corner. The mouse is in
/// viewport pixels.
[[nodiscard]] bool footprint_hit(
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
);

/// Prints the screen point and cell of each local unit over the projection.
/// `at` returns the unit at a slot. `begin` and `end` are inclusive.
template <class At>
int report_unit_screens(
    const oa::app::renderer_live_camera::Matrix& matrix,
    int32_t play_x,
    int32_t play_y,
    std::ostream* report,
    int begin,
    int end,
    At at
) {
    if (report == nullptr || begin > end)
        return 0;
    int printed = 0;
    for (int slot = begin; slot <= end; ++slot) {
        const ScreenUnit unit = at(slot);
        if (!unit.alive)
            continue;
        const float wx = static_cast<float>(unit.pos_x >> 16);
        const float wy = static_cast<float>(unit.pos_y >> 16);
        const float wz = static_cast<float>(unit.pos_z >> 16);
        const auto at_screen = oa::app::renderer_live_camera::screen_point(matrix, wx, wy, wz);
        *report << "Slot " << unit.slot << " screen " << (at_screen[0] + play_x) << ','
                << (at_screen[1] + play_y) << " cell " << (unit.pos_x >> 20) << ','
                << (unit.pos_z >> 20) << '\n';
        ++printed;
        if (printed == 12)
            break;
    }
    return printed;
}

/// The order's target cell from the horizontal 16.16 words. point_y is the map z.
void write_order_cell(int32_t pos_x, int32_t pos_z, std::ostream* report);

} // namespace oa::kingdoms::present::live
