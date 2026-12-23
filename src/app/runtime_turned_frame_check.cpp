// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One windowless match whose view is turned, tilted and zoomed as the player
// turns it, drawn as the game draws its battlefield
// (Runtime::render_live_match_surface). The processor draws the scene where
// there is no graphics device, so the check runs on every machine.
#include "oa/app/runtime.hpp"

#include "engine_settings_state.hpp"
#include "oa/app/app.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace oa::app {

int Runtime::check_turned_frame() {
    const auto require = [](bool met, const std::string& what) {
        if (!met)
            throw std::runtime_error("turned frame: " + what);
    };
    turned_frame_check_ = true;
    require(SDL_InitSubSystem(SDL_INIT_VIDEO), "could not initialize windowless video");
    auto settings = engine_settings();
    settings.allow_full_3d = true;
    settings.sun_shadows = false;
    settings.set_renderer(oa::ui::engine_settings::Renderer::full_3d);
    apply_engine_settings(settings);
    load(Screen::main_menu);
    start_benchmark_skirmish();
    require(match_ != nullptr && selected_tnt_.has_value(), "the match did not start");
    constexpr uint32_t army = 8;
    spawn_combat_armies(army);
    select_local_commander();
    const auto commander = selected_match_unit_;
    require(commander != 0, "the match has no commander");
    match_layout_ = lay_out_match(640, 480);
    constexpr float zoom = 1.5F;
    match_zoom_ = match_zoom_target_ = zoom;
    require(turn_live_camera(25.0F, -20.0F), "the camera did not turn");
    center_camera_on_unit(commander);
    render_match_surface();
    require(live_renderer_active() && !live_renderer_failed(), "the turned view was not drawn");

    uint64_t digest = 0xcbf29ce484222325ULL;
    for (const uint8_t sample : match_world_cpu_.rgb) {
        digest ^= sample;
        digest *= 0x100000001b3ULL;
    }
    const auto angles = live_camera_angles();
    std::cout << "turned frame: " << match_world_cpu_.width << 'x' << match_world_cpu_.height
              << " yaw " << angles[0] << " pitch " << angles[1] << " zoom " << match_zoom()
              << (turned_view_device() == nullptr ? " by the processor" : " by the card")
              << ", digest " << std::hex << digest << std::dec << '\n';
    const auto bounds = live_unit_bounds(commander);
    require(bounds.has_value(), "the commander is not in the picture");
    std::cout << "turned commander: " << bounds->x1 << ',' << bounds->y1 << ".." << bounds->x2
              << ',' << bounds->y2 << '\n';

    // The ground picked under a point shows at that point again.
    std::size_t picked = 0;
    for (const auto& [x, y] : {std::pair{60, 50}, {256, 200}, {400, 90}, {130, 330}, {380, 300}}) {
        const int column = match_layout_.left + x;
        const int row = match_layout_.top + y;
        const auto hit = live_ground_hit(static_cast<float>(column), static_cast<float>(row));
        if (!hit)
            continue;
        constexpr float fixed = 65536.0F;
        const auto& ground = *hit;
        const auto at = live_project_world(
            static_cast<float>(ground[0]) / fixed,
            static_cast<float>(ground[1]) / fixed,
            static_cast<float>(ground[2]) / fixed
        );
        require(
            std::abs(at.x - static_cast<float>(column)) <= 1 &&
                std::abs(at.y - static_cast<float>(row)) <= 1,
            "the pick at " + std::to_string(x) + ',' + std::to_string(y) + " shows elsewhere"
        );
        std::cout << "turned pick: " << x << ',' << y << " is ground " << (ground[0] >> 16) << ','
                  << (ground[1] >> 16) << ',' << (ground[2] >> 16) << '\n';
        ++picked;
    }
    require(picked >= 3, "the picture's points show no ground");
    if (!options_.snapshot.empty())
        write_ppm(options_.snapshot / "turned-frame.ppm", match_world_cpu_);
    return 0;
}

} // namespace oa::app
