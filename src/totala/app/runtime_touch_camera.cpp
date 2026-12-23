// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The touch controls' camera: the map dragged under a finger, the pinch
// zoom applied at once about the fingers, inertia and auto-scroll
// (docs/touch-controls.md).
#include "oa/app/runtime.hpp"
#include "oa/app/far_view.hpp"
#include "touch_state.hpp"
#include "oa/app/shell/frame_pacing.hpp"
#include "oa/present/world_renderer/world_camera.hpp"
#include "oa/ui/touch_hud.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace oa::app {
namespace {

/// The time constant a pan's inertia decays with, seconds.
constexpr double kInertiaDecaySeconds = 0.25;
/// The speed under which a pan's inertia stops, points a second.
constexpr float kInertiaStopPointsPerSecond = 20.0F;

} // namespace

void Runtime::pan_match_camera_by(float dx, float dy) {
    if (screen_ != Screen::match || !selected_tnt_ || director_mode() || photo_camera_locked())
        return;
    tell_camera();
    stop_match_tracking();
    // The view's exact place moves by the finger's motion, held within the
    // view's limits as a scroll is, so that a drag past them does not have
    // to be undone before the view moves back.
    const auto zoom = static_cast<double>(match_zoom() <= 0.0F ? 1.0F : match_zoom());
    const auto view = match_view_place();
    camera_->place(
        view[0] + static_cast<double>(dx) / zoom, view[1] + static_cast<double>(dy) / zoom
    );
}

void Runtime::zoom_match_about(float factor, float x, float y) {
    if (screen_ != Screen::match)
        return;
    tell_camera();
    camera_->zoom_about(factor, x, y);
}

void TouchDispatchAccess::step_inertia(Runtime& runtime, uint64_t elapsed_ns) {
    auto& dispatch = runtime.touch_state().dispatch;
    // A lift in photo mode stops with the finger: the picture does not coast.
    if (runtime.photo_mode()) {
        dispatch.inertia_x = 0.0F;
        dispatch.inertia_y = 0.0F;
        return;
    }
    if (dispatch.inertia_x == 0.0F && dispatch.inertia_y == 0.0F)
        return;
    // A finger on the battlefield, another screen or a camera that cannot
    // move ends it.
    if (runtime.screen_ != Screen::match || dispatch.battlefield.fingers_down() != 0) {
        dispatch.inertia_x = 0.0F;
        dispatch.inertia_y = 0.0F;
        return;
    }
    if (elapsed_ns == 0)
        return;
    const double seconds = static_cast<double>(elapsed_ns) / 1e9;
    // The map keeps following the fingers' last motion.
    runtime.pan_match_camera_by(
        static_cast<float>(-static_cast<double>(dispatch.inertia_x) * seconds),
        static_cast<float>(-static_cast<double>(dispatch.inertia_y) * seconds)
    );
    const auto decay = static_cast<float>(std::exp(-seconds / kInertiaDecaySeconds));
    dispatch.inertia_x *= decay;
    dispatch.inertia_y *= decay;
    const float stop = points_to_pixels(runtime, kInertiaStopPointsPerSecond);
    if (std::hypot(dispatch.inertia_x, dispatch.inertia_y) < stop) {
        dispatch.inertia_x = 0.0F;
        dispatch.inertia_y = 0.0F;
    }
}

void TouchDispatchAccess::step_auto_scroll(Runtime& runtime, uint64_t elapsed_ns) {
    auto& state = runtime.touch_state();
    auto& dispatch = state.dispatch;
    dispatch.auto_scrolling = false;
    if (runtime.photo_mode())
        return;
    if (runtime.screen_ != Screen::match || !runtime.match_ ||
        !(dispatch.box_active || dispatch.ghost_drag))
        return;
    // The band lies inside the battlefield and the safe area, where a
    // finger can reach.
    const auto& layout = runtime.match_layout_;
    const int left = std::max(layout.left, layout.safe.left);
    const int top = std::max(layout.top, layout.safe.top);
    const int right =
        std::min(layout.left + layout.battlefield_width(), layout.width - layout.safe.right);
    const int bottom =
        std::min(layout.top + layout.battlefield_height(), layout.height - layout.safe.bottom);
    const float band = points_to_pixels(runtime, oa::ui::touch_hud::edge_scroll_points);
    const float x = dispatch.auto_scroll_x;
    const float y = dispatch.auto_scroll_y;
    const int way_x = x < static_cast<float>(left) + band     ? -1
                      : x >= static_cast<float>(right) - band ? 1
                                                              : 0;
    const int way_y = y < static_cast<float>(top) + band       ? -1
                      : y >= static_cast<float>(bottom) - band ? 1
                                                               : 0;
    if (way_x == 0 && way_y == 0)
        return;
    dispatch.auto_scrolling = true;
    // The keyboard's scroll rate: map pixels at zoom 1, which the pan
    // divides by the zoom as scroll_match_view does.
    const auto speed = runtime.match_->state().game.scroll_speed;
    const auto step = static_cast<float>(frame_pacing::scroll_distance(speed, elapsed_ns));
    if (step <= 0.0F)
        return;
    runtime.pan_match_camera_by(static_cast<float>(way_x) * step, static_cast<float>(way_y) * step);
    if (dispatch.box_active && runtime.match_drag_) {
        // The box's far corner is the ground now under the finger.
        runtime.match_pointer_x_ = x;
        runtime.match_pointer_y_ = y;
        runtime.track_match_drag();
    }
}

} // namespace oa::app
