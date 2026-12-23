// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/view.hpp"

#include "oa/base/geometry/camera.hpp"

#include <bit>

namespace oa::kingdoms::present::view {

void render_set_camera_to_start_entry(
    const KingdomsGame& game,
    const sim::scenario::ScenarioMarker* markers,
    int32_t count,
    const sim::scenario::map_script::MapScriptHooks& hooks
) {
    using sim::scenario::ScenarioMarker;
    using sim::scenario::map_script::ViewOrigin;
    const float width = game.map_x;
    const float height = game.map_y;
    oa::base::geometry::camera_to_start_entry(
        markers,
        count,
        std::bit_cast<int32_t>(width),
        std::bit_cast<int32_t>(height),
        [](const ScenarioMarker& marker) { return marker.id; },
        [](const ScenarioMarker& marker) { return marker.z; },
        [&](int32_t x, int32_t y, int32_t glide) {
            if (!hooks.set_view)
                not_implemented("render_set_view_or_target");
            hooks.set_view(hooks.context, x, y, glide, ViewOrigin::start);
        }
    );
}

std::span<const std::string_view> start_and_cursor_not_implemented() noexcept {
    return {};
}

} // namespace oa::kingdoms::present::view
