// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One windowless match whose view is turned, tilted and zoomed as the player
// turns it, drawn as the game draws its battlefield
// (Runtime::render_live_match_surface). The processor draws the scene where
// there is no graphics device, so the check runs on every machine.
#include "oa/app/runtime.hpp"

#include "engine_settings_state.hpp"
#include "match_models.hpp"
#include "renderer_weapon_style.hpp"
#include "oa/app/app.hpp"
#include "oa/app/shell/live_picture.hpp"
#include "oa/base/fnv1a.hpp"
#include "oa/platform/system.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace oa::app {

namespace {

/// @return a picture's digest, which any changed pixel changes
uint64_t digest_of(std::span<const uint8_t> samples) {
    return base::fnv1a::bytes64(base::fnv1a::basis64, samples);
}

} // namespace

int Runtime::check_turned_frame() {
    const auto require = [](bool met, const std::string& what) {
        if (!met)
            throw std::runtime_error("turned frame: " + what);
    };
    turned_frame_check_ = true;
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
    const auto commander = selected_match_unit_;
    require(commander != 0, "the match has no commander");
    match_layout_ = lay_out_match(640, 480);
    constexpr float zoom = 1.5F;
    match_zoom_ = match_zoom_target_ = zoom;
    require(turn_live_camera(25.0F, -20.0F), "the camera did not turn");
    center_camera_on_unit(commander);
    render_match_surface();
    require(live_renderer_active() && !live_renderer_failed(), "the turned view was not drawn");

    const uint64_t digest = digest_of(match_world_cpu_.rgb);
    const auto angles = live_camera_angles();
    std::cout << "turned frame: " << match_world_cpu_.width << 'x' << match_world_cpu_.height
              << " yaw " << angles[0] << " pitch " << angles[1] << " zoom " << match_zoom()
              << (turned_view_device() == nullptr ? " by the processor" : " by the card")
              << ", digest " << std::hex << digest << std::dec << '\n';
    const auto bounds = live_unit_bounds(commander);
    require(bounds.has_value(), "the commander is not in the picture");
    std::cout << "turned commander: " << bounds->x1 << ',' << bounds->y1 << ".." << bounds->x2
              << ',' << bounds->y2 << '\n';

    // The chosen commander's outline lies on the ground and is turned with the
    // view: no column of the picture holds a whole side of it.
    const auto outlined = [&](int x, int y) {
        const auto at = (static_cast<std::size_t>(y) * match_world_cpu_.width + x) * 3;
        const auto* pixel = match_world_cpu_.rgb.data() + at;
        return pixel[0] == 0 && pixel[1] == 255 && pixel[2] == 0;
    };
    const int picture_width = static_cast<int>(match_world_cpu_.width);
    const int picture_height = static_cast<int>(match_world_cpu_.height);
    int outline_top = picture_height;
    int outline_bottom = -1;
    int longest_side = 0;
    for (int x = 0; x < picture_width; ++x) {
        int run = 0;
        for (int y = 0; y < picture_height; ++y) {
            run = outlined(x, y) ? run + 1 : 0;
            longest_side = std::max(longest_side, run);
            if (run > 0) {
                outline_top = std::min(outline_top, y);
                outline_bottom = std::max(outline_bottom, y);
            }
        }
    }
    const int outline_height = outline_bottom - outline_top + 1;
    require(outline_height > 8, "the commander has no outline");
    require(
        longest_side * 2 < outline_height,
        "the commander's outline stands upright, " + std::to_string(longest_side) + " of " +
            std::to_string(outline_height) + " rows in one column"
    );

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

    // The armies fight. A machine gun's shots, their hits and the smoke are
    // the game's own pictures at their own size, as Software shows them.
    constexpr int fight_ticks = 600;
    constexpr int frames_wanted = 12;
    int frames_of_shots = 0;
    for (int tick = 0; tick < fight_ticks && frames_of_shots < frames_wanted; ++tick) {
        step_match_simulation();
        require(match_->fault() == nullptr, "the battle raised a simulation fault");
        const auto shots = match_->projectiles();
        const auto rapid = std::find_if(shots.begin(), shots.end(), [&](const Projectile& shot) {
            const WeaponDef* weapon = world_weapon_def(&match_->state(), shot.def);
            return weapon != nullptr && renderer_weapon_style::is_emg(*weapon);
        });
        if (rapid == shots.end())
            continue;
        center_camera_on_unit(commander);
        render_match_surface();
        require(live_renderer_active() && !live_renderer_failed(), "the battle was not drawn");
        ++frames_of_shots;
        for (const SpriteDraw& sprite : match_models().draws.sprites)
            require(
                sprite.effect_scale == 1.0F && sprite.effect_opacity == 1.0F && !sprite.soft_effect,
                "a picture of the game's was shrunk, faded or blurred"
            );
    }
    require(frames_of_shots == frames_wanted, "the armies fired no machine guns");
    return 0;
}

int Runtime::check_full_turn(std::string_view map) {
    const auto require = [&map](bool met, const std::string& what) {
        if (!met)
            throw std::runtime_error("full turn on " + std::string(map) + ": " + what);
    };
    turned_frame_check_ = true;
    require(SDL_InitSubSystem(SDL_INIT_VIDEO), "could not initialize windowless video");
    auto settings = engine_settings();
    settings.allow_full_3d = true;
    settings.set_renderer(oa::ui::engine_settings::Renderer::full_3d);
    settings.max_zoom_out = oa::ui::engine_settings::ZoomOutLimit::whole_map;
    apply_engine_settings(settings);
    load(Screen::main_menu);
    exercise_click(menu::resource_name(menu::Button::single_player));
    exercise_click(entry::resource_name(entry::Button::skirmish));
    skirmish_settings_.map_name = std::string(map);
    require(select_map(map) != 0, "the map is not installed");
    state_.player_count = 2;
    require(map_player_capacity() >= 2, "the map lacks two start positions");
    exercise_click(skirmish::resource_name(skirmish::Button::start));
    require(screen_ == Screen::match && match_ && selected_tnt_, "the match did not start");
    enter_console_check_line("+nowisee");
    clear_local_selection();

    // One of every type the game has, in a square about the map's middle.
    const uint32_t middle_x = selected_tnt_->tile_width * 16;
    const uint32_t middle_z = selected_tnt_->tile_height * 16;
    const auto types = static_cast<uint32_t>(spawn_type_names_.size());
    const auto side = static_cast<uint32_t>(std::ceil(std::sqrt(static_cast<double>(types))));
    const uint32_t spacing = std::min({64U, middle_x * 2 / (side + 1), middle_z * 2 / (side + 1)});
    std::size_t units = 0;
    for (uint32_t type = 1; type < types; ++type) {
        const uint32_t x = middle_x + type % side * spacing - side * spacing / 2;
        const uint32_t z = middle_z + type / side * spacing - side * spacing / 2;
        oa::sim::unit_spawn::Request request;
        request.player = static_cast<uint8_t>(type % 2);
        request.type = static_cast<uint16_t>(type);
        request.finished = true;
        request.state = kGroundOccupancyState;
        request.position = {
            x << 16, static_cast<uint32_t>(match_->map_height(x << 16, z << 16)) << 16, z << 16
        };
        const auto* placed = match_->create(request);
        units += placed != nullptr && placed->unit != nullptr;
    }
    match_layout_ = lay_out_match(1920, 1080);

    // OA_FULL_TURN_ZOOM is one zoom, held within the whole map's.
    const auto named = oa::platform::environment_value("OA_FULL_TURN_ZOOM");
    const float zoom = std::clamp(
        named.has_value() ? std::strtof(named->c_str(), nullptr) : 1.0F,
        least_match_zoom(),
        most_match_zoom()
    );
    const auto draw_at = [&](float yaw, float pitch) {
        match_zoom_ = match_zoom_target_ = zoom;
        require(turn_live_camera(yaw, pitch), "the camera did not turn");
        place_match_view(
            middle_x - visible_map_width() / 2.0, middle_z - visible_map_height() / 2.0
        );
        render_match_surface();
        require(!live_renderer_failed(), "the turned view failed");
    };

    // OA_CAMERA_STOPS is a number of times to move the camera a little and
    // let it rest, instead of turning it all the way round.
    const auto asked_stops = oa::platform::environment_value("OA_CAMERA_STOPS");
    const int stops = asked_stops ? std::atoi(asked_stops->c_str()) : 0;
    if (stops > 0) {
        const uint64_t before = live_repacks();
        for (int stop = 0; stop < stops; ++stop) {
            for (int moving = camera_stop_moves; moving-- != 0;) {
                const auto [yaw, pitch] = camera_stop(stop, moving);
                draw_at(yaw, pitch);
            }
            const auto [yaw, pitch] = camera_stop(stop);
            const uint64_t moved = live_repacks();
            for (int resting = 0; resting < camera_stop_rests; ++resting)
                draw_at(yaw, pitch);
            std::cout << "camera stop " << stop << ": " << live_repacks() - moved
                      << " repacks, picture " << std::hex << digest_of(match_world_cpu_.rgb)
                      << std::dec << '\n';
        }
        std::cout << "camera stops: " << map << " zoom " << zoom << ", " << units << " units, "
                  << stops << " stops, " << live_repacks() - before << " repacks\n";
        return 0;
    }

    constexpr std::array pitches{0.0F, -38.0F, 17.0F};
    constexpr int step = 15;
    std::size_t frames = 0;
    std::size_t still = 0;
    for (const float pitch : pitches)
        for (int angle = step; angle <= 360; angle += step) {
            // Half a degree on, so that no frame asks for the classic view.
            const float yaw = static_cast<float>(angle < 180 ? angle : angle - 360) + 0.5F;
            draw_at(yaw, pitch);
            ++frames;
            const auto drawn = live_camera_angles();
            if (live_picture_built_at(yaw, pitch, zoom))
                continue;
            if (still++ == 0)
                std::cout << "full turn: asked for yaw " << yaw << " pitch " << pitch << " zoom "
                          << zoom << ", drawn at yaw " << drawn[0] << " pitch " << drawn[1]
                          << " zoom " << match_zoom() << '\n';
        }
    std::cout << "full turn: " << map << " zoom " << zoom << ", " << units << " units, " << frames
              << " frames, " << still << " not as asked\n";
    if (!options_.snapshot.empty())
        write_ppm(options_.snapshot / "full-turn.ppm", match_world_cpu_);
    return still == 0 ? 0 : 1;
}

} // namespace oa::app
