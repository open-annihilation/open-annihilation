// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live picture of a Kingdoms battle. The angles, the zoom and the reset
// are the shared live camera. This header names the actions and the refusal.
// The camera is not part of the match.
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

/// Presentation camera the battle stores. The match does not.
struct Pose {
    float yaw_degrees{};   ///< turn from the classic view, positive to the right
    float pitch_degrees{}; ///< elevation from the classic view
    float zoom{1};         ///< 1 is the classic scale
    bool unlocked{};       ///< the wider range, after the shared camera
    float focus_dx{};      ///< horizontal focus shift, in map pixels
    float focus_dz{};      ///< vertical focus shift, in map pixels
};

/// Applies one shared camera action to the pose.
///
/// `pointer.camera-orbit` adds the deltas in degrees. `camera.zoom-in` and
/// `camera.zoom-out` scale about the pointer by `notches` of the shared wheel
/// factor. `camera.classic-view` restores the classic projection, including
/// the zoom and the focus. `camera.unlocked` switches the wider range.
/// Any other id leaves the pose unchanged.
///
/// @param[in,out] pose the battle camera
/// @param action one shared camera action id
/// @param yaw_delta degrees added to the turn
/// @param pitch_delta degrees added to the pitch
/// @param notches wheel steps, positive
/// @param centre_x view-local horizontal centre, before the focus shift
/// @param centre_z view-local vertical centre, before the focus shift
/// @param height elevation at the centre, in map pixels
/// @param screen_x viewport centre column
/// @param screen_y viewport centre row
/// @param pointer_x pointer column in the viewport
/// @param pointer_y pointer row in the viewport
/// @param world_height terrain height under the pointer
/// @param report where a reset is announced; null writes nothing
/// @return true when the action was applied
[[nodiscard]] bool take_picture_input(
    Pose& pose,
    std::string_view action,
    float yaw_delta,
    float pitch_delta,
    float notches,
    float centre_x,
    float centre_z,
    float height,
    float screen_x,
    float screen_y,
    float pointer_x,
    float pointer_y,
    float world_height,
    std::ostream* report
);

/// Builds the shared projection for a battle picture.
///
/// The focus is the view-local centre plus the pose's focus shift. Classic
/// orientation keeps the centre's x and its z minus half the height.
///
/// @param pose the battle camera
/// @param centre_x view-local horizontal centre, before the focus shift
/// @param centre_z view-local vertical centre, before the focus shift
/// @param height elevation at the centre, in map pixels
/// @param screen_x viewport centre column
/// @param screen_y viewport centre row
/// @param[out] matrix the shared projection, unchanged on failure
/// @return false when the shared camera rejects the pose
[[nodiscard]] bool battle_matrix(
    const Pose& pose,
    float centre_x,
    float centre_z,
    float height,
    float screen_x,
    float screen_y,
    oa::app::renderer_live_camera::Matrix& matrix
);

} // namespace oa::kingdoms::present::live
