// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms battle calls take_picture_input and battle_matrix. Both hand
// the pose to the shared live camera.

#include "oa/kingdoms/present/live.hpp"

#include <cmath>
#include <string_view>

namespace oa::kingdoms::present::live {
namespace {

namespace cam = oa::app::renderer_live_camera;

constexpr bool linked = true;
static_assert(linked);

/// The view the shared camera projects, with the battle's focus shift.
cam::View placed(
    const Pose& pose, float centre_x, float centre_z, float height, float screen_x, float screen_y
) noexcept {
    cam::PlacedAim aim{};
    aim.centre_x = centre_x;
    aim.centre_y = centre_z;
    aim.height = height;
    aim.screen_x = screen_x;
    aim.screen_y = screen_y;
    aim.focus_dx = pose.focus_dx;
    aim.focus_dz = pose.focus_dz;
    aim.zoom = pose.zoom > 0.0F ? pose.zoom : 1.0F;
    return cam::view_from(aim);
}

cam::State angles(const Pose& pose) noexcept {
    return {pose.yaw_degrees, pose.pitch_degrees, pose.unlocked};
}

void keep_angles(Pose& pose, const cam::State& state) noexcept {
    pose.yaw_degrees = state.yaw_degrees;
    pose.pitch_degrees = state.pitch_degrees;
    pose.unlocked = state.unlocked;
}

} // namespace

bool take_picture_input(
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
) {
    if (action == "pointer.camera-orbit") {
        cam::State state = angles(pose);
        cam::orbit(state, yaw_delta, pitch_delta);
        keep_angles(pose, state);
        return true;
    }
    if (action == "camera.zoom-in" || action == "camera.zoom-out") {
        if (!std::isfinite(notches) || notches == 0.0F)
            return false;
        cam::State state = angles(pose);
        cam::View view = placed(pose, centre_x, centre_z, height, screen_x, screen_y);
        const float steps = std::fabs(notches);
        const float factor = std::pow(cam::zoom_wheel_factor, steps);
        const float zoom = action == "camera.zoom-in" ? view.zoom * factor : view.zoom / factor;
        if (!cam::zoom_about(state, view, zoom, pointer_x, pointer_y, world_height))
            return false;
        pose.zoom = view.zoom;
        pose.focus_dx = view.focus_x - centre_x;
        pose.focus_dz = view.focus_z - (centre_z + height * 0.5F);
        return true;
    }
    if (action == "camera.classic-view") {
        cam::State state = angles(pose);
        cam::reset(state);
        pose = {};
        keep_angles(pose, state);
        if (report != nullptr)
            *report << "Reset view: classic projection.\n";
        return true;
    }
    if (action == "camera.unlocked") {
        cam::State state = angles(pose);
        cam::set_unlocked(state, !state.unlocked);
        keep_angles(pose, state);
        return true;
    }
    return false;
}

bool battle_matrix(
    const Pose& pose,
    float centre_x,
    float centre_z,
    float height,
    float screen_x,
    float screen_y,
    cam::Matrix& matrix
) {
    return cam::projection(
        angles(pose), placed(pose, centre_x, centre_z, height, screen_x, screen_y), matrix
    );
}

} // namespace oa::kingdoms::present::live
