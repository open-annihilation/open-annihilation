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
#include "oa/app/shell/battle_camera.hpp"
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
#include <tuple>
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

void Runtime::start_turned_match(std::string_view map) {
    const auto require = [&map](bool met, const std::string& what) {
        if (!met)
            throw std::runtime_error("turned match on " + std::string(map) + ": " + what);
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
}

int Runtime::check_still_view(std::string_view map) {
    namespace choices = oa::ui::engine_settings;
    // A zoom has this many frames to arrive, and a turned view this many more
    // to settle, before those that are measured.
    constexpr int most_easing_frames = 150;
    constexpr int settling_frames = 10;
    constexpr int resting_frames = 60;
    constexpr uint64_t frame_ns = 33'333'333;
    constexpr double most_moved = 1.0;
    // From the nearest view out to the whole map, in notches of the wheel.
    constexpr std::array notches{20.0F, -8.0F, -7.0F, -60.0F};
    const auto number = [](const char* name, float otherwise) {
        const auto value = oa::platform::environment_value(name);
        return value ? std::strtof(value->c_str(), nullptr) : otherwise;
    };
    // OA_STILL_VIEW_WIDTH and OA_STILL_VIEW_HEIGHT are the window's size,
    // OA_STILL_VIEW_YAW and OA_STILL_VIEW_PITCH the turn in Full 3D, and
    // OA_STILL_VIEW_HELD=1 keeps the view on the map.
    const auto width = static_cast<int>(number("OA_STILL_VIEW_WIDTH", 640));
    const auto height = static_cast<int>(number("OA_STILL_VIEW_HEIGHT", 480));
    const float yaw = number("OA_STILL_VIEW_YAW", 0);
    const float pitch = number("OA_STILL_VIEW_PITCH", 0);
    const auto edge = number("OA_STILL_VIEW_HELD", 0) != 0 ? choices::ViewPastMapEdge::off
                                                           : choices::ViewPastMapEdge::one_half;
    const bool turns = yaw != 0 || pitch != 0;
    start_turned_match(map);
    const auto [map_width, map_height] = shown_map_size();
    // Where the picture last drawn shows the middle of the map.
    const auto shown_middle = [&] {
        const double x = map_width / 2.0;
        const double z = map_height / 2.0;
        if (live_renderer_active()) {
            const auto through = live_ground_projection().value_or(renderer_live_camera::Matrix{});
            return flat_point_shown(through, x, z);
        }
        const auto camera = view_camera();
        const auto zoom = static_cast<double>(match_zoom());
        return std::array{
            (x - camera[0] - accelerated_.frame_offset.x) * zoom,
            (z - camera[1] - accelerated_.frame_offset.y) * zoom
        };
    };
    int moving = 0;
    int rests = 0;
    for (const auto renderer : {
             choices::Renderer::software, choices::Renderer::hardware_2d, choices::Renderer::full_3d
         }) {
        if (turns && renderer != choices::Renderer::full_3d)
            continue;
        auto chosen = engine_settings();
        chosen.set_renderer(renderer);
        chosen.view_past_map_edge = edge;
        apply_engine_settings(chosen);
        match_layout_ = lay_out_match(width, height);
        match_zoom_ = match_zoom_target_ = 1.0F;
        if (turns)
            std::ignore = turn_live_camera(yaw, pitch);
        place_match_view(map_width / 3.0, map_height / 3.0);
        // The view from above is drawn from the camera alone.
        const auto frame = [&] {
            frame_time_ns_ += frame_ns;
            move_match_camera();
            if (turns)
                render_match_surface();
        };
        frame();
        for (const float notch : notches) {
            handle_match_zoom(
                notch,
                static_cast<float>(match_layout_.left + match_layout_.battlefield_width() / 2),
                static_cast<float>(match_layout_.top + match_layout_.battlefield_height() / 2),
                false
            );
            for (int eased = 0; eased < most_easing_frames && match_zoom() != match_zoom_target_;
                 ++eased)
                frame();
            for (int settled = 0; settled < settling_frames; ++settled)
                frame();
            render_match_surface();
            const bool drawn = live_renderer_active() == turns && !live_renderer_failed();
            const auto first = shown_middle();
            double moved = 0.0;
            for (int rested = 0; rested < resting_frames; ++rested) {
                frame();
                const auto now = shown_middle();
                moved = std::max(moved, std::hypot(now[0] - first[0], now[1] - first[1]));
            }
            const bool still = drawn && moved <= most_moved && match_zoom() == match_zoom_target_;
            ++rests;
            moving += still ? 0 : 1;
            std::cout << "view at rest: " << choices::renderer_text(renderer) << " zoom "
                      << match_zoom() << " of " << match_zoom_target_ << " moved " << moved
                      << " pixels" << (still ? "" : ", not still") << '\n';
        }
    }
    std::cout << "still view: " << map << ' ' << width << 'x' << height << ", " << rests
              << " rests of " << resting_frames << " frames, " << moving << " moving\n";
    return moving == 0 ? 0 : 1;
}

int Runtime::check_moving_view(std::string_view map) {
    namespace choices = oa::ui::engine_settings;
    enum class Act : uint8_t { turn, tilt, scroll, zoom };
    constexpr std::array<std::pair<Act, std::string_view>, 4> acts{
        {{Act::turn, "turn"}, {Act::tilt, "tilt"}, {Act::scroll, "scroll"}, {Act::zoom, "zoom"}}
    };
    constexpr uint64_t frame_ns = 33'333'333;
    constexpr int pictures = 8;
    constexpr float most_astray = 4.0F; // frame pixels
    // The small map's pixels are this many map pixels at the most, and the
    // zoom's first frame about a point aside goes a little on.
    constexpr double near_the_jump = 200.0;
    constexpr std::array<float, 2> scrolled{24.0F, -16.0F};
    start_turned_match(map);
    match_layout_ = lay_out_match(640, 480);
    const auto [map_width, map_height] = shown_map_size();
    const std::array middle{
        static_cast<float>(match_layout_.battlefield_width()) / 2.0F,
        static_cast<float>(match_layout_.battlefield_height()) / 2.0F
    };
    const auto frame = [&] {
        frame_time_ns_ += frame_ns;
        move_match_camera();
        render_match_surface();
    };
    int runs = 0;
    int stray = 0;
    // One run: how far any picture's ground strays from where it should be.
    const auto play = [&](std::string_view name,
                          Act act,
                          choices::ZoomOutLimit limit,
                          std::array<float, 2> pointer,
                          bool jumps) {
        const auto turn_wheel = [&](float notches) {
            oa::ui::key_bindings::InputEvent wheel;
            wheel.kind = oa::ui::key_bindings::InputKind::wheel;
            const CameraPointer at{
                .x = static_cast<float>(match_layout_.left) + pointer[0],
                .y = static_cast<float>(match_layout_.top) + pointer[1],
                .wheel = notches
            };
            tell_camera();
            return camera_->take_drag(&wheel, at) || camera_->take_wheel(wheel, at);
        };
        std::ignore = turn_live_camera(0.0F, 0.0F);
        match_zoom_ = match_zoom_target_ = 1.0F;
        place_match_view(map_width / 3.0, map_height / 3.0);
        frame();
        bool drawn = turn_wheel(6.0F);
        frame();
        camera_->turn_by(100.0F, -10.0F);
        frame();
        if (jumps) {
            center_camera_on_radar_point(
                static_cast<float>(radar_picture_.x) +
                    static_cast<float>(radar_picture_.width) / 2.0F,
                static_cast<float>(radar_picture_.y) +
                    static_cast<float>(radar_picture_.height) / 2.0F
            );
            frame();
            const auto place = match_view_place();
            const auto zoom = static_cast<double>(match_zoom());
            drawn = drawn && std::hypot(
                                 place[0] + middle[0] / zoom - map_width / 2.0,
                                 place[1] + middle[1] / zoom - map_height / 2.0
                             ) < near_the_jump;
        }
        float furthest = 0.0F;
        for (int picture = 0; picture < pictures; ++picture) {
            const auto before = camera_->state().view;
            const float zoom = match_zoom();
            // Where the ground in the middle goes before the zoom.
            auto to = middle;
            if (act == Act::turn) {
                camera_->turn_by(3.0F, 0.0F);
            } else if (act == Act::tilt) {
                camera_->turn_by(0.0F, -1.0F);
            } else if (act == Act::scroll) {
                scroll_match_view_by(scrolled[0], scrolled[1]);
                to = {middle[0] - scrolled[0], middle[1] - scrolled[1]};
            } else {
                camera_->turn_by(3.0F, 0.0F);
                if (picture == 1)
                    drawn = turn_wheel(3.0F) && drawn;
            }
            frame();
            drawn = drawn && live_renderer_active() && !live_renderer_failed() &&
                    (picture > 0 || match_zoom() != zoom);
            const auto through = live_ground_projection().value_or(renderer_live_camera::Matrix{});
            const auto shown = [&](std::size_t row) {
                return through[row] * before.focus_x + through[row + 1] * before.focus_y +
                       through[row + 2] * before.focus_z + through[row + 3];
            };
            const float scale = match_zoom() / zoom;
            furthest = std::max(
                furthest,
                std::hypot(
                    shown(0) - pointer[0] - (to[0] - pointer[0]) * scale,
                    shown(4) - pointer[1] - (to[1] - pointer[1]) * scale
                )
            );
        }
        const bool kept = drawn && furthest <= most_astray;
        ++runs;
        stray += kept ? 0 : 1;
        std::cout << "moving view: " << name << ", zoom out to "
                  << (limit == choices::ZoomOutLimit::whole_map ? "the whole map, "
                                                                : "the usual limit, ")
                  << (jumps ? "after a jump, " : "without a jump, ") << "pointer " << pointer[0]
                  << ',' << pointer[1] << ": " << furthest << " pixels astray"
                  << (drawn ? "" : ", not drawn as asked") << (kept ? "" : ", not kept") << '\n';
    };
    for (const auto limit : {choices::ZoomOutLimit::automatic, choices::ZoomOutLimit::whole_map}) {
        auto chosen = engine_settings();
        chosen.max_zoom_out = limit;
        apply_engine_settings(chosen);
        for (const auto& [act, name] : acts)
            for (const auto& pointer : {middle, std::array{middle[0] + 170.0F, middle[1] - 110.0F}})
                for (const bool jumps : {false, true})
                    play(name, act, limit, pointer, jumps);
    }
    std::cout << "moving view: " << map << ", " << runs << " runs, " << stray << " astray\n";
    return stray == 0 ? 0 : 1;
}

int Runtime::check_full_turn(std::string_view map) {
    const auto require = [&map](bool met, const std::string& what) {
        if (!met)
            throw std::runtime_error("full turn on " + std::string(map) + ": " + what);
    };
    start_turned_match(map);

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
