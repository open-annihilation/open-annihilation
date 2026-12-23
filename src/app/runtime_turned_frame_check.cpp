// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One windowless match whose view is turned, tilted and zoomed, drawn through
// the table by which a game with a battle of its own has its turned view drawn.
// Total Annihilation's frame, map and rules go in as that game's would.
#include "oa/app/runtime.hpp"

#include "live_battle.hpp"
#include "live_scene_frame.hpp"
#include "match_models.hpp"
#include "renderer_live_scene.hpp"
#include "oa/app/app.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace oa::app {

int Runtime::check_turned_frame() {
    const auto require = [](bool met, const std::string& what) {
        if (!met)
            throw std::runtime_error("turned frame: " + what);
    };
    require(SDL_InitSubSystem(SDL_INIT_VIDEO), "could not initialize windowless video");
    auto settings = engine_settings();
    settings.allow_full_3d = true;
    settings.set_renderer(oa::ui::engine_settings::Renderer::full_3d);
    apply_engine_settings(settings);
    load(Screen::main_menu);
    start_benchmark_skirmish();
    require(match_ != nullptr && selected_tnt_.has_value(), "the match did not start");
    constexpr uint32_t army = 8;
    spawn_combat_armies(army);
    select_local_commander();
    require(selected_match_unit_ != 0, "the match has no commander");
    match_layout_ = lay_out_match(640, 480);
    // The game plans the frame from above at the map's own scale, which reaches
    // past the nearer turned view on every side.
    match_zoom_ = match_zoom_target_ = 1.0F;
    center_camera_on_unit(selected_match_unit_);
    render_match_surface();

    auto& models = match_models();
    renderer_live_scene::Inputs named;
    name_planned_frame(named, models.draws, models.renderer);
    describe_meshes(models.draws, models.renderer);
    LiveBattle battle(false);
    const auto live = battle.hooks();
    require(live.ready(live.context, nullptr), "nothing can draw the turned view");
    const auto& profile = render_profile();
    LivePlace place{};
    place.terrain = profile.terrain;
    constexpr float zoom = 1.5F;
    renderer_live_camera::set_unlocked(place.pose, true);
    renderer_live_camera::orbit(place.pose, 25.0F, -20.0F);
    place.zoom = zoom;
    place.width = match_layout_.battlefield_width();
    place.height = match_layout_.battlefield_height();
    const auto corner = match_view_place();
    constexpr double nearer = (1 - 1 / double{zoom}) / 2;
    place.corner = {corner[0] + place.width * nearer, corner[1] + place.height * nearer};
    const auto camera = live.prepare(live.context, place);
    require(camera.has_value(), "the turned view shows nothing");
    const auto& sight = match_->sight();
    LiveView view{};
    view.frame = named.frame;
    view.profile = &profile;
    view.match = 1;
    view.camera = *camera;
    view.zoom = zoom;
    view.width = place.width;
    view.height = place.height;
    view.sight.coverage = match_->player_coverage(match_view_player());
    view.sight.player_bits = sight.player_bits;
    view.sight.width = sight.width;
    view.sight.height = sight.height;
    view.sight.mapped_bits = static_cast<uint16_t>(1U << (sight.viewpoint_player & 0x1fU));
    view.sight.line_of_sight = match_line_of_sight_on();
    view.sight.mapping = match_mapping_on();
    view.sun_shadows = false;
    view.name = "totala";
    std::vector<uint32_t> pixels(
        static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height)
    );
    LiveCounts counts{};
    std::string error;
    require(
        live.draw(live.context, view, pixels, counts, error) == LiveStop::none,
        "it was not drawn: " + error
    );

    uint64_t digest = 0xcbf29ce484222325ULL;
    for (const uint32_t pixel : pixels)
        for (int shift = 0; shift < 24; shift += 8) {
            digest ^= pixel >> shift & 0xffU;
            digest *= 0x100000001b3ULL;
        }
    std::cout << "turned frame: " << view.width << 'x' << view.height << " yaw "
              << place.pose.yaw_degrees << " pitch " << place.pose.pitch_degrees << " zoom " << zoom
              << (counts.by_processor ? " by the processor, " : " by the card, ") << counts.models
              << " models, " << counts.sprites << " sprites, " << counts.shadows << " shadows, "
              << counts.particles << " points, " << counts.lines << " lines, digest " << std::hex
              << digest << std::dec << '\n';

    // The ground picked under a point shows at that point again.
    std::size_t picked = 0;
    for (const auto& [x, y] : {std::pair{60, 50}, {256, 200}, {400, 90}, {130, 330}, {380, 300}}) {
        const auto hit =
            live.ground_hit(live.context, static_cast<float>(x), static_cast<float>(y));
        if (!hit)
            continue;
        constexpr float fixed = 65536.0F;
        const auto at = renderer_live_camera::screen_point(
            camera->projection,
            static_cast<float>((*hit)[0]) / fixed,
            static_cast<float>((*hit)[1]) / fixed,
            static_cast<float>((*hit)[2]) / fixed
        );
        require(
            std::abs(at[0] - x) <= 1 && std::abs(at[1] - y) <= 1,
            "the pick at " + std::to_string(x) + ',' + std::to_string(y) + " shows at " +
                std::to_string(at[0]) + ',' + std::to_string(at[1])
        );
        std::cout << "turned pick: " << x << ',' << y << " is ground " << ((*hit)[0] >> 16) << ','
                  << ((*hit)[1] >> 16) << ',' << ((*hit)[2] >> 16) << '\n';
        ++picked;
    }
    require(picked >= 3, "the picture's points show no ground");
    if (!options_.snapshot.empty()) {
        renderer::Surface picture;
        picture.width = static_cast<decltype(picture.width)>(view.width);
        picture.height = static_cast<decltype(picture.height)>(view.height);
        picture.rgb.reserve(pixels.size() * 3);
        for (const uint32_t pixel : pixels)
            for (int shift = 16; shift >= 0; shift -= 8)
                picture.rgb.push_back(static_cast<uint8_t>(pixel >> shift));
        write_ppm(options_.snapshot / "turned-frame.ppm", picture);
    }
    live.forget(live.context);
    require(!live.ground_hit(live.context, 256, 200), "a forgotten picture still picks ground");
    return 0;
}

} // namespace oa::app
