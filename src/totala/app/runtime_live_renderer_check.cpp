// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Windowless Skirmish coverage of the live camera, rendered world, command
// picking and orders, camera reset, render target resizing and advancing simulation.
#include "oa/app/runtime.hpp"
#include "ta_render_profile.hpp"
#include "sun_shadow_check.hpp"
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "bench_timers.hpp"
#include "oa/app/shell/frame_pacing.hpp"
#include "engine_settings_state.hpp"
#include "full_presentation.hpp"
#include "live_scene_frame.hpp"
#include "map_terrain.hpp"
#include "match_models.hpp"
#include "device_state.hpp"
#include "renderer_effect_sources.hpp"
#include "renderer_live_scene.hpp"
#include "renderer_live_camera.hpp"
#include "presentation_policy.hpp"
#include "runtime_ground_query_check.hpp"
#include "oa/data/enhanced_mode.hpp"
#include "oa/sim/unit_movement/terrain.hpp"
#include "oa/present/model/shadow_fade.hpp"
#include "renderer_water.hpp"
#include "presentation_interpolation.hpp"
#include "plan_work_counts.hpp"
#include "root_prefix_counts.hpp"
#include "world_bands.hpp"
#include "world_draws.hpp"
#include "oa/formats/png.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/core/weapon_def.h"
#include "oa/sim/messages.hpp"
#include "oa/ui/hud/health_bar.hpp"
#include "oa/ui/hud/order_overlays.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/platform/system.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

/// Mouse travel that produces a visibly different constrained view.
[[maybe_unused]] constexpr float orbit_travel = 48.0F;
/// Target dimensions used to exercise render target replacement.
[[maybe_unused]] constexpr int resized_width = 960;
[[maybe_unused]] constexpr int resized_height = 640;
/// The window the queued building's box is checked in: 1080 rows.
constexpr int tall_width = 1920;
constexpr int tall_height = 1080;
/// Exit code where SDL makes no graphics device the live renderer can draw with.
constexpr int unavailable_exit = 77;

/// Keeps observations confined to the dedicated windowless renderer check.
struct GroundQueryObservations {
    GroundQueryObservations() { ground_query_check::begin(); }

    ~GroundQueryObservations() { ground_query_check::end(); }
};

/// Ends the native check with a specific explanation.
[[maybe_unused]] void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(std::string("live renderer check: ") + message);
}

/// Save a world picture for inspection without creating a window.
[[maybe_unused]] void write_picture(const fs::path& path, const renderer::Surface& frame) {
    constexpr uint8_t channel_bits = 8;
    const formats::png::Header header{
        frame.width, frame.height, channel_bits, formats::png::ColorType::rgb, {}
    };
    std::vector<uint8_t> file;
    require(formats::png::write({header, {}, frame.rgb}, &file), "could not encode a capture");
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(
        reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size())
    );
    require(static_cast<bool>(output), "could not write a capture");
}

} // namespace

int Runtime::check_live_renderer() {
    // OA_SUN_SHADOWS=1 runs the sun-shadow match and returns before the
    // ordinary live-renderer checks. Any other value leaves those checks.
    if (sun_shadow_check_on())
        return check_sun_shadows();
    // OA_INSTALLED_FACE=1 runs the installed-picture match and returns before
    // the ordinary live-renderer checks. Any other value leaves those checks.
    const auto installed = oa::platform::environment_value("OA_INSTALLED_FACE");
    if (installed.has_value() && !installed->empty() && installed->front() == '1')
        return check_installed_face();
    // OA_PACK_LIMITS=1 runs the graphics-pack limits match the same way.
    const auto limits = oa::platform::environment_value("OA_PACK_LIMITS");
    if (limits.has_value() && !limits->empty() && limits->front() == '1')
        return check_pack_limits();
    // OA_TURNED_FRAME=1 draws one turned frame as the match draws it.
    const auto turned_frame = oa::platform::environment_value("OA_TURNED_FRAME");
    if (turned_frame.has_value() && !turned_frame->empty() && turned_frame->front() == '1')
        return check_turned_frame();
    // OA_FULL_TURN names a map to turn the view all the way round on.
    const auto full_turn = oa::platform::environment_value("OA_FULL_TURN");
    if (full_turn.has_value() && !full_turn->empty())
        return check_full_turn(*full_turn);
    // OA_STILL_VIEW names a map to zoom over and rest, the view held still.
    const auto still_view = oa::platform::environment_value("OA_STILL_VIEW");
    if (still_view.has_value() && !still_view->empty())
        return check_still_view(*still_view);
    // OA_MOVING_VIEW names a map to turn, tilt, scroll and zoom over while a
    // zoom still eases.
    const auto moving_view = oa::platform::environment_value("OA_MOVING_VIEW");
    if (moving_view.has_value() && !moving_view->empty())
        return check_moving_view(*moving_view);
    // OA_MOD_PACKS=draws or none runs the mod's graphics packs match.
    const auto mod_packs = oa::platform::environment_value("OA_MOD_PACKS");
    if (mod_packs.has_value() && !mod_packs->empty())
        return check_mod_packs();
    // OA_PACK_SURFACES names the example pack's folder and runs the match
    // that draws its model's own pictures.
    const auto pack_surfaces = oa::platform::environment_value("OA_PACK_SURFACES");
    if (pack_surfaces.has_value() && !pack_surfaces->empty())
        return check_pack_surfaces(oa::platform::path_from_utf8(*pack_surfaces));
    // OA_PACK_SWITCH names the example pack's folder and runs the match
    // that turns the pack off and on in Settings; OA_PACK_SWITCH_KEPT=1 is
    // the run that starts after the pack was left off, and
    // OA_PACK_SWITCH_RENDERER=software has Software draw it, not Full 3D.
    const auto pack_switch = oa::platform::environment_value("OA_PACK_SWITCH");
    if (pack_switch.has_value() && !pack_switch->empty()) {
        const auto kept = oa::platform::environment_value("OA_PACK_SWITCH_KEPT");
        return check_graphics_pack_switch(
            oa::platform::path_from_utf8(*pack_switch),
            kept.has_value() && !kept->empty() && kept->front() == '1',
            oa::platform::environment_value("OA_PACK_SWITCH_RENDERER") == "software"
                ? oa::ui::engine_settings::Renderer::software
                : oa::ui::engine_settings::Renderer::full_3d
        );
    }
    const bool root_prefix_requested = options_.prototype_root_prefix;

    struct RestoreRootPrefix {
        bool& flag;
        bool requested;

        ~RestoreRootPrefix() { flag = requested; }
    } restore_root_prefix{options_.prototype_root_prefix, root_prefix_requested};

    // Existing pixel and picking controls always exercise their released path.
    options_.prototype_root_prefix = false;
    const GroundQueryObservations ground_query_observations;
    // Check the production gate independently of the check-only headless
    // override. Compact markers follow Enhanced Mode, not the graphics option.
    {
        PresentationInputs inputs;
        inputs.enhanced = true;
        inputs.global_dots = true;
        inputs.gpu_ready = true;
        inputs.tier = PresentationTier::card;
        require(
            presentation_policy(inputs).compact_markers, "enhanced dots omitted compact markers"
        );
        inputs.lighter_far_units = true;
        require(
            presentation_policy(inputs).compact_markers,
            "compact markers waited on the graphics option"
        );
        inputs.lighter_far_units = false;
        inputs.enhanced = false;
        require(
            !presentation_policy(inputs).compact_markers, "disabled Enhanced Mode selected markers"
        );
        inputs.enhanced = true;
        inputs.global_dots = false;
        require(!presentation_policy(inputs).compact_markers, "an excluded frame selected markers");
        inputs.global_dots = true;
        inputs.gpu_ready = false;
        require(!presentation_policy(inputs).compact_markers, "an excluded frame selected markers");
        inputs.gpu_ready = true;
        inputs.debug_lines = true;
        require(!presentation_policy(inputs).compact_markers, "an excluded frame selected markers");
        inputs.debug_lines = false;
        inputs.director = true;
        require(!presentation_policy(inputs).compact_markers, "an excluded frame selected markers");
        inputs.director = false;
        inputs.retained = true;
        require(!presentation_policy(inputs).compact_markers, "an excluded frame selected markers");
        inputs.retained = false;
        inputs.headless = true;
        require(!presentation_policy(inputs).compact_markers, "an excluded frame selected markers");
        inputs.explicit_check = true;
        inputs.enhanced = false;
        require(
            presentation_policy(inputs).compact_markers, "the dedicated headless check is excluded"
        );
        inputs.director = true;
        require(
            !presentation_policy(inputs).compact_markers, "the check bypassed a director exclusion"
        );
    }
    // SDL's GPU backend needs the native video driver, but no window or
    // visible renderer is created by this check.
    require(SDL_InitSubSystem(SDL_INIT_VIDEO), "could not initialize windowless video");
    require(sdl_.window == nullptr, "the check must not own a visible window");
    options_.experimental_3d = false;
    // The rotated view draws on Full, where each of the four effects is on
    // at its own default; the check's named preferences file is Off, which
    // reads them as off.
    require(engine_settings_ != nullptr, "the check has no graphics settings");
    {
        using oa::ui::engine_settings::HardwareAcceleration;
        for (const auto& slider : oa::ui::engine_settings::effect_sliders)
            if (slider.follows_acceleration)
                engine_settings_->current.*slider.percent =
                    oa::ui::engine_settings::default_effect_intensity(
                        slider.percent, HardwareAcceleration::full
                    );
    }
    // The snapshot-only water capture later in this check fails a borrowed-vertex
    // compare on the base app as well, so the option pictures are taken first.
    if (!options_.snapshot.empty()) {
        namespace mode = oa::data::enhanced_mode;
        const auto kept_settings = engine_settings();
        fs::create_directories(options_.snapshot);
        const auto differing_pixels = [](const renderer::Surface& left,
                                         const renderer::Surface& right) {
            if (left.width != right.width || left.height != right.height ||
                left.rgb.size() != right.rgb.size())
                return static_cast<std::size_t>(-1);
            std::size_t count = 0;
            for (std::size_t pixel = 0; pixel + 2 < left.rgb.size(); pixel += 3)
                if (left.rgb[pixel] != right.rgb[pixel] ||
                    left.rgb[pixel + 1] != right.rgb[pixel + 1] ||
                    left.rgb[pixel + 2] != right.rgb[pixel + 2])
                    ++count;
            return count;
        };
        const auto begin_picture_match = [&] {
            leave_match();
            load(Screen::main_menu);
            // Each picture match takes one hold. Drop the previous one first.
            release_enhanced_rules_once(true);
            require(
                hold_enhanced_rules_once(mode::Choice{1, mode::revision_features(1)}),
                "the card pictures could not select Enhanced rules"
            );
            start_benchmark_skirmish();
            require(
                match_->rules().setup.enhanced_mode.enabled,
                "the card pictures did not start Enhanced Mode"
            );
            select_local_commander();
            match_layout_ = lay_out_match(1280, 800);
            require(turn_live_camera(20, -53), "the card pictures' camera did not turn");
            render_match_surface();
            require(
                live_renderer_active() && !live_renderer_failed(),
                "the card pictures did not draw on the card"
            );
        };
        begin_picture_match();
        constexpr int32_t picture_fixed = 65536;
        require(selected_tnt_.has_value(), "the card pictures have no map");
        const oa::sim::unit_movement::Terrain picture_terrain(*selected_tnt_);
        const auto picture_anchor = match_->world().record.units[selected_match_unit_].position;
        oa::sim::unit_spawn::Request picture_request;
        picture_request.player = match_local_player_;
        picture_request.type = oa::sim::unit_spawn::find_type_index(spawn_type_names_, "ARMPW");
        picture_request.finished = true;
        picture_request.state = kGroundOccupancyState;
        picture_request.position = {
            static_cast<uint32_t>(picture_anchor.x + 96 * picture_fixed),
            0,
            static_cast<uint32_t>(picture_anchor.z)
        };
        const auto picture_floor = picture_terrain.height(
            static_cast<int32_t>(picture_request.position[0]),
            static_cast<int32_t>(picture_request.position[2])
        );
        require(
            picture_request.type != 0 && picture_floor >= picture_terrain.sea_level(),
            "the card pictures lack a dry ARMPW spawn"
        );
        picture_request.position[1] = static_cast<uint32_t>(picture_floor * picture_fixed);
        auto* picture_placed = match_->create(picture_request);
        require(picture_placed && picture_placed->unit, "the card picture ARMPW did not spawn");
        picture_placed->unit->object_present = true;
        const auto picture_walker = picture_placed->unit_index;
        require(match_->takes_move_order(picture_walker), "the card picture unit cannot walk");
        match_layout_ = lay_out_match(1280, 800);
        {
            auto chosen = kept_settings;
            chosen.lighter_far_units = true;
            chosen.zoomed_out_units = oa::ui::engine_settings::ZoomedOutUnits::rendered;
            chosen.smooth_motion = true;
            apply_engine_settings(chosen);
        }
        match_zoom_ = match_zoom_target_ = 0.315F;
        require(turn_live_camera(20, -20), "the card pictures' camera did not turn");
        center_camera_on_unit(picture_walker);
        bool picture_walked = false;
        const int32_t picture_map_width = static_cast<int32_t>(selected_tnt_->attribute_width) * 16;
        const int32_t picture_map_height =
            static_cast<int32_t>(selected_tnt_->attribute_height) * 16;
        for (const auto& picture_direction :
             std::array<std::array<int32_t, 2>, 4>{{{256, 0}, {0, 256}, {-256, 0}, {0, -256}}}) {
            const auto here = match_->world().record.units[picture_walker].position;
            const int32_t picture_x = here.x / picture_fixed + picture_direction[0];
            const int32_t picture_z = here.z / picture_fixed + picture_direction[1];
            if (picture_x < 16 || picture_z < 16 || picture_x >= picture_map_width - 16 ||
                picture_z >= picture_map_height - 16)
                continue;
            const auto destination_floor =
                picture_terrain.height(picture_x * picture_fixed, picture_z * picture_fixed);
            if (destination_floor < picture_terrain.sea_level())
                continue;
            (void)match_->issue_ground_move(
                picture_walker,
                {picture_x * picture_fixed,
                 destination_floor * picture_fixed,
                 picture_z * picture_fixed},
                false
            );
            for (unsigned picture_step = 0; picture_step < 80 && !picture_walked; ++picture_step) {
                const auto before = match_->world().record.units[picture_walker].position;
                step_match_simulation();
                set_presentation_alpha(0.5F);
                render_match_surface();
                const auto after = match_->world().record.units[picture_walker].position;
                const auto& motion = match_models().presentation.units[picture_walker];
                picture_walked =
                    (before.x != after.x || before.z != after.z) && motion.pieces_moved;
            }
            if (picture_walked)
                break;
        }
        require(picture_walked, "the card picture ARMPW did not walk");
        set_presentation_alpha(0.5F);
        const auto picture_shot = [&](bool on, float zoom, const char* zoom_name) {
            auto chosen = engine_settings();
            chosen.lighter_far_units = on;
            chosen.zoomed_out_units = oa::ui::engine_settings::ZoomedOutUnits::rendered;
            apply_engine_settings(chosen);
            match_zoom_ = match_zoom_target_ = zoom;
            center_camera_on_unit(picture_walker);
            render_match_surface();
            write_picture(
                options_.snapshot /
                    (std::string("card-") + zoom_name + "-option-" + (on ? "on" : "off") + ".png"),
                match_world_cpu_
            );
            return match_world_cpu_;
        };
        for (const auto& picture_zoom : std::array<std::pair<float, const char*>, 3>{
                 {{1.0F, "1"}, {0.5F, "0.5"}, {0.315F, "0.315"}}
             }) {
            const auto picture_off = picture_shot(false, picture_zoom.first, picture_zoom.second);
            const auto picture_on = picture_shot(true, picture_zoom.first, picture_zoom.second);
            std::cout << "live renderer check: option pictures card-" << picture_zoom.second
                      << " differing_pixels " << differing_pixels(picture_off, picture_on)
                      << " body_lod_models " << bench_timers::body_counts.body_lod_models << '\n';
        }
        const auto card_switch = [&](bool lighter) {
            begin_picture_match();
            auto chosen = engine_settings();
            chosen.lighter_far_units = lighter;
            chosen.smooth_motion = true;
            chosen.zoomed_out_units = oa::ui::engine_settings::ZoomedOutUnits::dots;
            chosen.zoomed_out_after = oa::ui::engine_settings::ZoomedOutAfter::one_half;
            apply_engine_settings(chosen);
            set_presentation_alpha(0.0F);
            match_zoom_ = match_zoom_target_ = 0.25F;
            for (int picture_step = 0; picture_step < 30; ++picture_step) {
                step_match_simulation();
                render_match_surface();
            }
            require(dots_frame(), "the card switch-over did not draw dots");
            match_zoom_ = match_zoom_target_ = 1.0F;
            set_presentation_alpha(0.5F);
            require(!dots_frame(), "the card switch-over stayed on dots at zoom 1");
            render_match_surface();
            std::size_t primed = 0;
            for (const auto& unit : match_models().presentation.units)
                if (unit.rig_primed)
                    ++primed;
            std::cout << "live renderer check: root-capture switch-over card"
                      << (lighter ? " option-on" : " option-off") << " primed=" << primed << '\n';
            return match_world_cpu_;
        };
        const auto card_off = card_switch(false);
        const auto card_on = card_switch(true);
        std::cout << "live renderer check: root-capture switch-over card differing_pixels "
                  << differing_pixels(card_off, card_on) << '\n';
        apply_engine_settings(kept_settings);
        leave_match();
        release_enhanced_rules_once(true);
        load(Screen::main_menu);
    }
    start_benchmark_skirmish();
    require(match_ != nullptr, "Skirmish did not create a match");
    require(
        !match_->rules().setup.enhanced_mode.enabled,
        "the released renderer fixtures did not start with Enhanced Mode off"
    );
    const auto& model_display = match_models().display;
    require(
        display_.context.shade_table != nullptr &&
            std::equal(
                model_display.shade.begin(), model_display.shade.end(), display_.context.shade_table
            ),
        "the models' shade table differs from the one the game loaded"
    );
    select_local_commander();
    require(selected_match_unit_ != 0, "Skirmish did not select a commander");
    const auto commander = selected_match_unit_;
    const auto tick = match_timing_.tick;
    const auto initial_layout = match_layout_;
    const auto initial_view = match_view_place();
    const auto initial_status = status_;
    const auto save_picture = [&](const char* name, const renderer::Surface& frame) {
        if (!options_.snapshot.empty()) {
            fs::create_directories(options_.snapshot);
            write_picture(options_.snapshot / name, frame);
        }
    };
    uint64_t borrowed_vertex_frames{}, borrowed_vertex_models{};
    const auto bounds_and_picks = [&] {
        std::vector<int32_t> result;
        for (const auto& slot : match_->world().slots)
            if (const auto bounds = live_unit_bounds(slot.unit_index)) {
                const float x = static_cast<float>((int64_t{bounds->x1} + bounds->x2) * 0.5);
                const float y = static_cast<float>((int64_t{bounds->y1} + bounds->y2) * 0.5);
                result.insert(
                    result.end(),
                    {slot.unit_index,
                     bounds->x1,
                     bounds->y1,
                     bounds->x2,
                     bounds->y2,
                     live_unit_under(x, y)}
                );
            }
        return result;
    };
    const auto snapshot = [&](bool compare_vertex_storage = true) {
        // Console echoes are transient interface messages, not battlefield
        // changes; keep them out of frozen-frame comparisons.
        oa::sim::messages::clear_messages(match_->state().game);
        // The reference owns every model's planned vertices. Normal frames
        // borrow exclusive original or presentation instances through the
        // scene join; all existing moving and water fixtures
        // compare their pixels, bounds and picks against that reference.
        const bool compare_vertices = compare_vertex_storage && live_renderer_active();
        const auto tick_before = match_timing_.tick;
        renderer::Surface captured;
        std::vector<int32_t> captured_picks;
        auto& plans = match_models().unit_plans;
        if (compare_vertices) {
            plans.snapshot_unlinked_vertices = true;
            const bool models_ready = live_models_on_card();
            const auto differences = draw_turned_frame_both_ways();
            if (!differences.empty())
                throw std::runtime_error(
                    "live renderer check: captured vertex reference changed the card's picture: " +
                    differences
                );
            // A cold frame prepares model lighting and switches from
            // projected shadow images to the card's casts. Compare two
            // frames of the same ordinary path after that transition.
            if (models_ready != live_models_on_card())
                require(
                    draw_turned_frame_both_ways().empty(),
                    "warmed captured vertex reference changed the card's picture"
                );
            captured = match_world_cpu_;
            captured_picks = bounds_and_picks();
            plans.snapshot_unlinked_vertices = false;
        }
        // Every turned frame is drawn again on the card, its overlay added
        // there, and shows what the processor's frame shows.
        const auto differences = draw_turned_frame_both_ways();
        require(match_->fault() == nullptr, "rendering raised a simulation fault");
        require(!match_world_cpu_.rgb.empty(), "Skirmish produced an empty world picture");
        if (!differences.empty())
            throw std::runtime_error(
                "live renderer check: the turned frame on the card is not the processor's: " +
                differences
            );
        if (compare_vertices) {
            require(
                match_world_cpu_.width == captured.width &&
                    match_world_cpu_.height == captured.height &&
                    match_world_cpu_.rgb == captured.rgb,
                "borrowed unit vertices differ from the captured reference picture"
            );
            require(
                bounds_and_picks() == captured_picks,
                "borrowed unit vertices differ from the captured reference bounds or picks"
            );
            require(match_timing_.tick == tick_before, "vertex comparison advanced simulation");
            ++borrowed_vertex_frames;
            for (const auto& draw : match_models().draws.models)
                borrowed_vertex_models +=
                    draw.stand_in < 0 && draw.plan.linked.drawn && !draw.preplan_omitted &&
                    draw.shown_position.has_value() && draw.shown_vertices.empty();
        }
        return match_world_cpu_;
    };
    // Frozen view comparisons use a fixed settling interval on both sides.
    // The live scene holds moving terrain for ten builds; overlay redraws
    // reuse that scene, so leave two additional stationary snapshots.
    const auto settled_snapshot = [&] {
        constexpr uint32_t stationary_snapshots = 12;
        renderer::Surface picture;
        for (uint32_t frame = 0; frame < stationary_snapshots; ++frame)
            picture = snapshot();
        return picture;
    };
    // A key goes in as the event loop takes it: with the place a keyboard
    // sends, fed to the action dispatcher first, whose actions the live
    // renderer answers, and then let go.
    const auto key = [&](SDL_Keycode code, SDL_Keymod modifiers = SDL_KMOD_NONE) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = code;
        event.key.scancode = SDL_GetScancodeFromKey(code, nullptr);
        event.key.down = true;
        event.key.mod = modifiers;
        std::ignore = feed_input_actions(event);
        const bool taken = live_renderer_take_event(event);
        SDL_Event release = event;
        release.type = SDL_EVENT_KEY_UP;
        release.key.down = false;
        std::ignore = feed_input_actions(release);
        return taken;
    };
    const auto orbit = [&](uint8_t button = SDL_BUTTON_MIDDLE, float travel = orbit_travel) {
        const float x = static_cast<float>(match_layout_.left) +
                        static_cast<float>(match_layout_.battlefield_width()) * 0.5F;
        const float y = static_cast<float>(match_layout_.top) +
                        static_cast<float>(match_layout_.battlefield_height()) * 0.5F;
        const auto modifiers = SDL_GetModState();
        SDL_SetModState(SDL_KMOD_ALT);
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.button = button;
        event.button.down = true;
        event.button.x = x;
        event.button.y = y;
        const bool began = live_renderer_take_event(event);
        SDL_SetModState(modifiers);
        require(began, "modified drag did not start camera orbit");
        event = {};
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.state = SDL_BUTTON_MASK(button);
        event.motion.x = x + travel;
        event.motion.y = y + travel;
        event.motion.xrel = travel;
        event.motion.yrel = travel;
        require(live_renderer_take_event(event), "orbit motion was not consumed");
        event = {};
        event.type = SDL_EVENT_MOUSE_BUTTON_UP;
        event.button.button = button;
        event.button.x = x + travel;
        event.button.y = y + travel;
        require(live_renderer_take_event(event), "orbit release was not consumed");
        require(live_renderer_active(), "orbit left the camera at classic orientation");
    };

    require(!live_renderer_active(), "Skirmish did not start at classic orientation");
    // Below Full no rotated view is drawn: Alt, its drags and its keys stay
    // the game's, with no status line in their place.
    {
        require(!full_presentation(), "the check's preferences do not keep the match below Full");
        const bool was_headless = options_.headless_check;
        options_.headless_check = false;
        const auto saved_modifiers = SDL_GetModState();
        SDL_SetModState(SDL_KMOD_ALT);
        bool taken = false;
        for (const uint8_t button : {uint8_t{SDL_BUTTON_LEFT}, uint8_t{SDL_BUTTON_MIDDLE}}) {
            SDL_Event press{};
            press.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
            press.button.button = button;
            press.button.down = true;
            press.button.x = static_cast<float>(match_layout_.left + 32);
            press.button.y = static_cast<float>(match_layout_.top + 32);
            taken = live_renderer_take_event(press) || taken;
            SDL_Event motion{};
            motion.type = SDL_EVENT_MOUSE_MOTION;
            motion.motion.state = SDL_BUTTON_MASK(button);
            motion.motion.x = press.button.x + orbit_travel;
            motion.motion.y = press.button.y + orbit_travel;
            motion.motion.xrel = orbit_travel;
            motion.motion.yrel = orbit_travel;
            taken = live_renderer_take_event(motion) || taken;
            SDL_Event release = press;
            release.type = SDL_EVENT_MOUSE_BUTTON_UP;
            release.button.down = false;
            taken = live_renderer_take_event(release) || taken;
        }
        SDL_SetModState(saved_modifiers);
        taken = key(SDLK_R, SDL_KMOD_ALT) || key(SDLK_U, SDL_KMOD_ALT) || taken;
        options_.headless_check = was_headless;
        require(!taken, "below Full the camera took Alt input from the game");
        require(status_ == initial_status, "below Full the camera answered with a status line");
        require(!live_renderer_active(), "below Full an Alt+drag turned the camera");
    }
    // A camera click with no motion still owns its release after Option is
    // released; ordinary classic-view clicks must remain gameplay input.
    for (const bool modified : {false, true}) {
        const auto saved_modifiers = SDL_GetModState();
        SDL_SetModState(modified ? SDL_KMOD_ALT : SDL_KMOD_NONE);
        SDL_Event click{};
        click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        click.button.button = SDL_BUTTON_LEFT;
        click.button.down = true;
        click.button.x = static_cast<float>(match_layout_.left + 32);
        click.button.y = static_cast<float>(match_layout_.top + 32);
        require(
            live_renderer_take_event(click) == modified, "classic left press did not respect Option"
        );
        SDL_SetModState(SDL_KMOD_NONE);
        click.type = SDL_EVENT_MOUSE_BUTTON_UP;
        click.button.down = false;
        const bool consumed = live_renderer_take_event(click);
        SDL_SetModState(saved_modifiers);
        require(consumed == modified, "a stationary Option click lost ownership of its release");
        require(!live_renderer_active(), "a stationary camera click changed the orientation");
    }
    const auto classic = snapshot();
    save_picture("classic.png", classic);
    require(snapshot().rgb == classic.rgb, "a stationary classic frame changed without a tick");
    orbit(SDL_BUTTON_LEFT);
    // The first turned frame makes the card ready to draw the units from
    // their models, so it lists them in its vertices and lays their shadows
    // from their pictures; from the next the card draws them and casts their
    // shadows, whose edges may fall a texel from the laid ones'.
    snapshot();
    const auto rotated = settled_snapshot();
    const auto same_live_terrain = [](const renderer::Surface& one,
                                      const renderer::Surface& other) {
        return one.width == other.width && one.height == other.height && one.rgb == other.rgb;
    };
    if (live_renderer_unavailable()) {
        std::cout << "live renderer check: skipped: no supported GPU device is available\n";
        return unavailable_exit;
    }
    require(!live_renderer_failed(), "the live GPU frame failed");
    // Text over the turned battlefield in the modern fonts, a message's
    // line and the frame statistics' panel over its shaded backdrop: their
    // letters' edges, outlines and shadows and the backdrop's blend reach the
    // picture under the overlay canvas, which the card makes as the
    // painters would have made them on the picture.
    {
        auto& text = engine_settings_->current;
        const bool modern = text.modern_fonts;
        text.modern_fonts = true;
        frame_stats_shown_ = true;
        post_match_message("Fusion Reactor: Under Attack", oa::sim::messages::kind_status);
        const auto differences = draw_turned_frame_both_ways();
        const auto operations = turned_overlay_operation_count();
        // The processor's drawing of the frame, the +stats panel on it with
        // the card's memory and the turned view's device.
        save_picture("frame-stats.png", match_world_cpu_);
        frame_stats_shown_ = false;
        text.modern_fonts = modern;
        oa::sim::messages::clear_messages(match_->state().game);
        if (!differences.empty())
            throw std::runtime_error(
                "live renderer check: text on the card is not the processor's: " + differences
            );
        require(operations > 0, "no text or blend over the turned battlefield reached its picture");
    }
    require(live_renderer_vertex_count() != 0, "the live frame contained no world geometry");
    save_picture("rotated.png", rotated);
    require(
        rotated.width == classic.width && rotated.height == classic.height,
        "orbit changed the battlefield dimensions"
    );
    require(classic.rgb != rotated.rgb, "orbit did not change the battlefield");

    // Held arrows and the edge-scroll directions move the view along the
    // screen axes after orbiting, rather than along the map's fixed axes.
    const auto before_scroll_view = match_view_place();
    const auto before_scroll_hold = view_hold_;
    const auto before_scroll_time = frame_time_ns_;
    const auto before_scroll_clock = scroll_clock_;
    const auto before_scroll_speed = match_->state().game.scroll_speed;
    constexpr uint64_t scroll_frame_ns = 33'333'333;
    constexpr int32_t check_scroll_speed = 16;
    constexpr double edge_travel = 16;
    const std::array<SDL_Scancode, 4> arrows{
        SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN
    };
    const std::array<std::array<int32_t, 2>, 4> directions{{{-1, 0}, {1, 0}, {0, -1}, {0, 1}}};
    match_->state().game.scroll_speed = check_scroll_speed;
    frame_time_ns_ = std::max<uint64_t>(frame_time_ns_, 1);
    for (const bool arrow : {true, false})
        for (std::size_t direction = 0; direction < directions.size(); ++direction) {
            const auto before = live_project_world(0, 0, 0);
            const auto way = directions[direction];
            if (arrow) {
                scroll_clock_ = frame_time_ns_;
                frame_time_ns_ += scroll_frame_ns;
                device_state::hold_key(arrows[direction], true);
                move_match_camera();
                device_state::hold_key(arrows[direction], false);
            } else {
                scroll_match_view(way[0], way[1], edge_travel);
            }
            snapshot();
            const auto after = live_project_world(0, 0, 0);
            require(
                way[0] != 0
                    ? (after.x - before.x) * way[0] < 0 && std::abs(after.y - before.y) <= 1
                    : (after.y - before.y) * way[1] < 0 && std::abs(after.x - before.x) <= 1,
                arrow ? "held arrow did not pan the rotated view in its screen direction"
                      : "edge scroll did not pan the rotated view in its screen direction"
            );
        }
    match_->state().game.scroll_speed = before_scroll_speed;
    frame_time_ns_ = before_scroll_time;
    scroll_clock_ = before_scroll_clock;
    view_hold_ = before_scroll_hold;
    place_match_view(before_scroll_view[0], before_scroll_view[1]);
    require(
        same_live_terrain(settled_snapshot(), rotated),
        "scrolling back changed the frozen rotated view"
    );

    // In play, Right held for 20 seconds at Full's widest zoom stays within
    // the view's limits. A further pan stays there, the frame is still drawn,
    // and Full stays on. This frame stands Full up, as the classic capture
    // does, and puts it back. Camera state, projected bounds and picking
    // return exactly; later pixel controls freeze their own restored scene.
    {
        require(!photo_mode(), "the play pan ran in photo mode");
        require(live_renderer_active(), "the play pan's view was not turned");
        const auto play_place = match_view_place();
        const auto play_angles = live_camera_angles();
        const auto play_origin = live_project_world(0, 0, 0);
        const auto projected_depths = [&] {
            return std::array{
                live_project_depth(0, 0, 0),
                live_project_depth(1, 0, 0),
                live_project_depth(0, 1, 0),
                live_project_depth(0, 0, 1)
            };
        };
        const auto play_depths = projected_depths();
        const auto play_bounds = bounds_and_picks();
        const bool play_unlocked = live_renderer_unlocked();
        const auto play_selected = selected_match_unit_;
        const auto play_tick = match_timing_.tick;
        const uint32_t play_simulation_tick = match_->simulation().tick;
        const std::array<float, 2> play_pointer{pointer_x_, pointer_y_};
        const auto play_hover = hovered_match_unit_;
        const auto play_cursor = match_->state().game.cursor_unit_id;
        const auto play_layout = match_layout_;
        const auto play_hold = view_hold_;
        const auto play_time = frame_time_ns_;
        const auto play_scroll_clock = scroll_clock_;
        const auto play_zoom = match_zoom_;
        const auto play_zoom_target = match_zoom_target_;
        const auto play_focus = zoom_focus_;
        const auto play_zoom_clock = zoom_clock_;
        const bool play_zoom_clock_valid = zoom_clock_valid_;
        const bool play_between = view_between_pixels_;
        const bool play_on_grid = view_on_scene_grid_;
        const bool play_moved_by_card = view_moved_by_card_;
        const bool play_headless = options_.headless_check;
        const bool play_accelerated = accelerated_.on;
        const auto play_rung = accelerated_.rung;
        const auto play_texture_limit = accelerated_.texture_limit;
        const bool play_layers = match_use_layers_;
        SDL_Surface* play_canvas =
            SDL_CreateSurface(match_layout_.width, match_layout_.height, SDL_PIXELFORMAT_XRGB8888);
        require(play_canvas != nullptr, "the play pan's canvas allocation failed");
        sdl_.renderer = SDL_CreateSoftwareRenderer(play_canvas);
        if (sdl_.renderer == nullptr) {
            SDL_DestroySurface(play_canvas);
            require(false, "the play pan's windowless renderer failed");
        }
        bool play_released = false;
        const auto play_release = [&] {
            if (play_released)
                return;
            play_released = true;
            device_state::hold_key(SDL_SCANCODE_RIGHT, false);
            set_full_presentation(false);
            free_accelerated_presentation();
            destroy_match_layer_textures();
            accelerated_.on = play_accelerated;
            accelerated_.rung = play_rung;
            accelerated_.texture_limit = play_texture_limit;
            match_use_layers_ = play_layers;
            if (sdl_.renderer != nullptr) {
                SDL_DestroyRenderer(sdl_.renderer);
                sdl_.renderer = nullptr;
            }
            if (play_canvas != nullptr) {
                SDL_DestroySurface(play_canvas);
                play_canvas = nullptr;
            }
            options_.headless_check = play_headless;
            match_zoom_ = play_zoom;
            match_zoom_target_ = play_zoom_target;
            zoom_focus_ = play_focus;
            zoom_clock_ = play_zoom_clock;
            zoom_clock_valid_ = play_zoom_clock_valid;
            frame_time_ns_ = play_time;
            scroll_clock_ = play_scroll_clock;
            view_between_pixels_ = play_between;
            view_on_scene_grid_ = play_on_grid;
            view_moved_by_card_ = play_moved_by_card;
            place_match_view(play_place[0], play_place[1]);
            match_layout_ = play_layout;
            view_hold_ = play_hold;
        };
        const auto play_within = [&](const char* play_why) {
            const auto play_at = match_view_place();
            const auto play_limited = view_within_limits(play_at[0], play_at[1]);
            require(play_limited.has_value(), play_why);
            require(
                std::abs(play_at[0] - (*play_limited)[0]) < 1.0 &&
                    std::abs(play_at[1] - (*play_limited)[1]) < 1.0,
                play_why
            );
        };
        try {
            options_.headless_check = false;
            switch_accelerated_presentation(true, play_rung);
            set_full_presentation(true);
            require(full_presentation(), "Full did not come on for the play pan");
            require(live_renderer_active(), "standing Full up ended the turned view");
            // Full's floor, the widest zoom play offers while Full draws.
            // The place is held as a zoom out holds it, so the pan starts
            // inside the limits the wide view draws.
            const float play_wide = least_match_zoom();
            match_zoom_ = play_wide;
            match_zoom_target_ = play_wide;
            const auto play_opened = match_view_place();
            if (const auto play_opened_held = view_within_limits(play_opened[0], play_opened[1])) {
                place_match_view((*play_opened_held)[0], (*play_opened_held)[1]);
                remember_placed_view((*play_opened_held)[0], (*play_opened_held)[1]);
            }
            // The pan measures screen pixels through the frame's projection,
            // so the frame at this zoom is drawn before the view moves.
            render_match_surface();
            require(
                live_renderer_active() && !live_renderer_failed() && full_presentation(),
                "the turned play frame was not drawn at Full's widest zoom"
            );
            require(
                std::abs(match_zoom_ - play_wide) < 0.001F, "the play pan left Full's widest zoom"
            );
            const auto play_before = match_view_place();
            // Twenty seconds at the scroll clock, one step a frame.
            constexpr int play_pan_frames = 20 * 30;
            device_state::hold_key(SDL_SCANCODE_RIGHT, true);
            for (int play_frame = 0; play_frame < play_pan_frames; ++play_frame) {
                frame_time_ns_ += scroll_frame_ns;
                move_match_camera();
            }
            device_state::hold_key(SDL_SCANCODE_RIGHT, false);
            const auto play_after = match_view_place();
            require(
                std::abs(play_after[0] - play_before[0]) >= 1.0 ||
                    std::abs(play_after[1] - play_before[1]) >= 1.0,
                "holding Right did not pan the turned view"
            );
            play_within("20 seconds of Right left the turned view's limits");
            scroll_match_view(1, 0, 1.0e7);
            play_within("a further pan left the turned view's limits");
            const int32_t play_stopped_x = match_camera_x_;
            const int32_t play_stopped_z = match_camera_z_;
            scroll_match_view(1, 0, 1.0e7);
            require(
                match_camera_x_ == play_stopped_x && match_camera_z_ == play_stopped_z,
                "a further pan did not stop at the turned view's limit"
            );
            render_match_surface();
            require(live_renderer_active(), "the play pan left the turned view");
            require(!live_renderer_failed(), "the play pan was refused");
            require(full_presentation(), "the play pan turned Full off");
            play_within("the frame after the play pan left the turned view's limits");
            // A drag onward past the limit. The drag's own hold stops it:
            // scroll right is place + pan_delta(+screen), and a drag subtracts
            // pan_delta(xrel), so a negative travel continues the same way.
            // The place is read before the next frame.
            {
                const float play_at_x =
                    static_cast<float>(match_layout_.left + match_layout_.battlefield_width() / 2);
                const float play_at_y =
                    static_cast<float>(match_layout_.top + match_layout_.battlefield_height() / 2);
                constexpr float play_drag_travel = -2000.0F;
                SDL_Event play_drag{};
                play_drag.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
                play_drag.button.button = SDL_BUTTON_MIDDLE;
                play_drag.button.down = true;
                play_drag.button.x = play_at_x;
                play_drag.button.y = play_at_y;
                require(live_renderer_take_event(play_drag), "a drag past the limit did not begin");
                play_drag = {};
                play_drag.type = SDL_EVENT_MOUSE_MOTION;
                play_drag.motion.state = SDL_BUTTON_MASK(SDL_BUTTON_MIDDLE);
                play_drag.motion.x = play_at_x + play_drag_travel;
                play_drag.motion.y = play_at_y;
                play_drag.motion.xrel = play_drag_travel;
                play_drag.motion.yrel = 0.0F;
                require(
                    live_renderer_take_event(play_drag), "a drag past the limit was not consumed"
                );
                play_drag = {};
                play_drag.type = SDL_EVENT_MOUSE_BUTTON_UP;
                play_drag.button.button = SDL_BUTTON_MIDDLE;
                play_drag.button.x = play_at_x + play_drag_travel;
                play_drag.button.y = play_at_y;
                require(live_renderer_take_event(play_drag), "a drag past the limit did not end");
                play_within("a drag past the limit left the turned view's limits");
                const auto play_dragged = match_view_place();
                require(
                    std::abs(play_dragged[0] - play_after[0]) < 1.0 &&
                        std::abs(play_dragged[1] - play_after[1]) < 1.0,
                    "a drag past the limit moved the turned view"
                );
            }
            // A wheel zoom in about the outward edge of the battlefield. An
            // unheld zoom walks the centre past the limit; the wheel's own
            // hold pulls it back within the closer view. Then the frame.
            {
                require(!live_renderer_failed(), "the turned view had already failed");
                const float play_wheel_x =
                    static_cast<float>(match_layout_.left + match_layout_.battlefield_width() - 4);
                const float play_wheel_y =
                    static_cast<float>(match_layout_.top + match_layout_.battlefield_height() / 2);
                SDL_Event play_wheel{};
                play_wheel.type = SDL_EVENT_MOUSE_WHEEL;
                play_wheel.wheel.y = 8.0F;
                play_wheel.wheel.mouse_x = play_wheel_x;
                play_wheel.wheel.mouse_y = play_wheel_y;
                require(
                    live_renderer_take_event(play_wheel),
                    "a wheel zoom in at the limit was not consumed"
                );
                require(match_zoom_ > play_wide, "a wheel zoom in at the limit did not zoom in");
                play_within("a wheel zoom in at the limit left the turned view's limits");
                render_match_surface();
                require(live_renderer_active(), "the wheel zoom in left the turned view");
                require(!live_renderer_failed(), "the wheel zoom in was refused");
                require(full_presentation(), "the wheel zoom in turned Full off");
                play_within("the frame after the wheel zoom in left the turned view's limits");
            }
            // A view wider than the map, at Full's widest zoom, sits its
            // centre past the map. Zooming in with the zoom key pulls that
            // centre back within the closer view. No frame is drawn at this
            // size: the place is what the card would be asked for.
            {
                const auto [play_map_w, play_map_h] = shown_map_size();
                require(play_map_w > 0 && play_map_h > 0, "the wide corner has no map");
                match_layout_ = oa::ui::display_layout::make_battlefield_layout(
                    play_map_w + 480, play_map_h + 480
                );
                const float play_corner_zoom = least_match_zoom();
                match_zoom_ = play_corner_zoom;
                match_zoom_target_ = play_corner_zoom;
                const auto play_corner_held = view_within_limits(-1.0e9, -1.0e9);
                require(play_corner_held.has_value(), "the wide corner has no limits");
                place_match_view((*play_corner_held)[0], (*play_corner_held)[1]);
                remember_placed_view((*play_corner_held)[0], (*play_corner_held)[1]);
                const auto play_corner = match_view_place();
                const float play_close = std::min(most_match_zoom(), play_corner_zoom * 8.0F);
                match_zoom_ = play_close;
                const auto play_close_limits = view_within_limits(play_corner[0], play_corner[1]);
                match_zoom_ = play_corner_zoom;
                match_zoom_target_ = play_corner_zoom;
                remember_placed_view(play_corner[0], play_corner[1]);
                require(play_close_limits.has_value(), "the closer zoom has no limits");
                require(
                    std::abs(play_corner[0] - (*play_close_limits)[0]) >= 1.0 ||
                        std::abs(play_corner[1] - (*play_close_limits)[1]) >= 1.0,
                    "the wide corner was already inside the closer zoom"
                );
                // Wheel steps from the corner, pointed near that corner of
                // the battlefield. A remembered centre would leave the place
                // past the closer limits; each step has to come back inside.
                // No frame is drawn at this size.
                {
                    require(live_renderer_active(), "the wide corner wheel's view was not turned");
                    std::size_t play_vertices = 0;
                    require(
                        aim_live_view_at_match(true, play_vertices),
                        "the wide corner wheel has no projection"
                    );
                    const float play_near_x = static_cast<float>(match_layout_.left + 8);
                    const float play_near_y = static_cast<float>(match_layout_.top + 8);
                    for (int play_wheel_step = 0; play_wheel_step < 6; ++play_wheel_step) {
                        const float play_zoom_before = match_zoom_;
                        SDL_Event play_corner_wheel{};
                        play_corner_wheel.type = SDL_EVENT_MOUSE_WHEEL;
                        play_corner_wheel.wheel.y = 1.0F;
                        play_corner_wheel.wheel.mouse_x = play_near_x;
                        play_corner_wheel.wheel.mouse_y = play_near_y;
                        require(
                            live_renderer_take_event(play_corner_wheel),
                            "a wheel zoom in from the wide corner was not consumed"
                        );
                        require(
                            match_zoom_ > play_zoom_before,
                            "a wheel zoom in from the wide corner did not zoom in"
                        );
                        play_within(
                            "a wheel zoom in from the wide corner left the turned view's limits"
                        );
                    }
                    restore_live_ground(play_vertices);
                }
                match_zoom_ = play_corner_zoom;
                match_zoom_target_ = play_corner_zoom;
                place_match_view(play_corner[0], play_corner[1]);
                remember_placed_view(play_corner[0], play_corner[1]);
                stop_match_tracking();
                for (int play_zoom_step = 0; play_zoom_step < 24; ++play_zoom_step) {
                    require(
                        zoom_match_from_key("camera.zoom-in-key"),
                        "the wide corner did not take a zoom key"
                    );
                    for (int play_ease = 0; play_ease < 6; ++play_ease) {
                        frame_time_ns_ += 50'000'000ULL;
                        step_match_zoom();
                        play_within("a zoom in from the wide corner left the turned view's limits");
                    }
                }
                require(
                    match_zoom_ > play_corner_zoom * 2.0F, "the wide corner zoom did not come in"
                );
                const auto play_pulled = match_view_place();
                require(
                    std::abs(play_pulled[0] - play_corner[0]) >= 1.0 ||
                        std::abs(play_pulled[1] - play_corner[1]) >= 1.0,
                    "a zoom in from the wide corner did not pull the view back"
                );
                match_layout_ = play_layout;
            }
            // The classic view under Full, with no turn. A zoom in from a
            // corner of a view wider than the map leaves the place past the
            // closer limits and remembers that centre. The pan role's drag
            // moves by the drag, and does not jump onto the limits. The
            // camera, the layout and the modifiers come back here; the zoom
            // and the place come back with the play pan.
            {
                const auto classic_angles = live_camera_angles();
                const bool classic_unlocked = live_renderer_unlocked();
                const auto classic_mods = SDL_GetModState();
                restore_live_camera(0.0F, 0.0F, classic_unlocked);
                require(!live_renderer_active(), "the classic drag's view was still turned");
                require(full_presentation(), "the classic drag lost Full");
                const auto [classic_map_w, classic_map_h] = shown_map_size();
                require(classic_map_w > 0 && classic_map_h > 0, "the classic drag has no map");
                match_layout_ = oa::ui::display_layout::make_battlefield_layout(
                    classic_map_w + 480, classic_map_h + 480
                );
                const float classic_wide = least_match_zoom();
                match_zoom_ = classic_wide;
                match_zoom_target_ = classic_wide;
                const auto classic_corner_held = view_within_limits(-1.0e9, -1.0e9);
                require(classic_corner_held.has_value(), "the classic corner has no limits");
                place_match_view((*classic_corner_held)[0], (*classic_corner_held)[1]);
                const auto classic_corner = match_view_place();
                const float classic_close =
                    std::min(most_match_zoom(), std::max(classic_wide * 8.0F, 1.0F));
                match_zoom_ = classic_close;
                match_zoom_target_ = classic_close;
                remember_placed_view(classic_corner[0], classic_corner[1]);
                const auto classic_close_limits =
                    view_within_limits(classic_corner[0], classic_corner[1]);
                require(classic_close_limits.has_value(), "the classic closer zoom has no limits");
                require(
                    std::abs(classic_corner[0] - (*classic_close_limits)[0]) >= 1.0 ||
                        std::abs(classic_corner[1] - (*classic_close_limits)[1]) >= 1.0,
                    "the classic corner was already inside the closer zoom"
                );
                std::size_t classic_vertices = 0;
                require(
                    aim_live_view_at_match(false, classic_vertices),
                    "the classic drag has no projection"
                );
                const auto classic_before = match_view_place();
                constexpr float classic_travel = 30.0F;
                const float classic_at_x = static_cast<float>(match_layout_.left + 8);
                const float classic_at_y = static_cast<float>(match_layout_.top + 8);
                SDL_SetModState(SDL_KMOD_ALT | SDL_KMOD_SHIFT);
                SDL_Event classic_drag{};
                classic_drag.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
                classic_drag.button.button = SDL_BUTTON_LEFT;
                classic_drag.button.down = true;
                classic_drag.button.x = classic_at_x;
                classic_drag.button.y = classic_at_y;
                const bool classic_began = live_renderer_take_event(classic_drag);
                classic_drag = {};
                classic_drag.type = SDL_EVENT_MOUSE_MOTION;
                classic_drag.motion.state = SDL_BUTTON_MASK(SDL_BUTTON_LEFT);
                classic_drag.motion.x = classic_at_x - classic_travel;
                classic_drag.motion.y = classic_at_y - classic_travel;
                classic_drag.motion.xrel = -classic_travel;
                classic_drag.motion.yrel = -classic_travel;
                const bool classic_moved = live_renderer_take_event(classic_drag);
                classic_drag = {};
                classic_drag.type = SDL_EVENT_MOUSE_BUTTON_UP;
                classic_drag.button.button = SDL_BUTTON_LEFT;
                classic_drag.button.x = classic_at_x - classic_travel;
                classic_drag.button.y = classic_at_y - classic_travel;
                const bool classic_ended = live_renderer_take_event(classic_drag);
                SDL_SetModState(classic_mods);
                require(classic_began, "a classic pan-role drag did not begin");
                require(classic_moved, "a classic pan-role drag was not consumed");
                require(classic_ended, "a classic pan-role drag did not end");
                const auto classic_after = match_view_place();
                const double classic_step =
                    static_cast<double>(classic_travel) / static_cast<double>(classic_close);
                require(
                    std::abs((classic_after[0] - classic_before[0]) - classic_step) < 1.0 &&
                        std::abs((classic_after[1] - classic_before[1]) - classic_step) < 1.0,
                    "a classic pan-role drag did not move by the drag"
                );
                // Turning from this classic place, past the closer limits,
                // pulls the turned view inside them and draws the frame.
                // Turning back leaves the classic place and the centre it
                // remembered. The frame is the window's battlefield: the
                // wide layout only made the classic corner.
                {
                    const auto turn_place = match_view_place();
                    const auto turn_hold = view_hold_;
                    match_layout_ = play_layout;
                    const auto turn_limits = view_within_limits(turn_place[0], turn_place[1]);
                    require(
                        turn_limits.has_value(), "the turn from the classic place has no limits"
                    );
                    require(
                        std::abs(turn_place[0] - (*turn_limits)[0]) >= 1.0 ||
                            std::abs(turn_place[1] - (*turn_limits)[1]) >= 1.0,
                        "the classic place was already inside the turned view's limits"
                    );
                    require(
                        turn_live_camera(30.0F, 12.0F), "the classic place did not turn the view"
                    );
                    render_match_surface();
                    const auto turn_angles = live_camera_angles();
                    require(
                        std::abs(turn_angles[0] - 30.0F) < 0.01F &&
                            std::abs(turn_angles[1] - 12.0F) < 0.01F,
                        "the turn from the classic place did not keep its angle"
                    );
                    require(
                        live_renderer_active(),
                        "the turn from the classic place left the turned view"
                    );
                    require(!live_renderer_failed(), "the turn from the classic place was refused");
                    require(full_presentation(), "the turn from the classic place turned Full off");
                    const auto turned_place = match_view_place();
                    const auto turned_limits = view_within_limits(turned_place[0], turned_place[1]);
                    require(turned_limits.has_value(), "the turned place has no limits");
                    require(
                        std::abs(turned_place[0] - (*turned_limits)[0]) < 1.0 &&
                            std::abs(turned_place[1] - (*turned_limits)[1]) < 1.0,
                        "the turn from the classic place left the turned view's limits"
                    );
                    require(
                        std::abs(turned_place[0] - turn_place[0]) >= 1.0 ||
                            std::abs(turned_place[1] - turn_place[1]) >= 1.0,
                        "the turn from the classic place did not pull the view back"
                    );
                    restore_live_camera(0.0F, 0.0F, classic_unlocked);
                    require(!live_renderer_active(), "turning back left the view turned");
                    const auto classic_back = match_view_place();
                    require(
                        std::abs(classic_back[0] - turn_place[0]) < 1.0 &&
                            std::abs(classic_back[1] - turn_place[1]) < 1.0,
                        "turning back moved the classic place"
                    );
                    require(
                        view_hold_.held == turn_hold.held &&
                            view_hold_.centre_x == turn_hold.centre_x &&
                            view_hold_.centre_z == turn_hold.centre_z,
                        "turning back moved the classic centre"
                    );
                }
                restore_live_ground(classic_vertices);
                restore_live_camera(classic_angles[0], classic_angles[1], classic_unlocked);
                require(live_renderer_active(), "the classic drag did not turn the view back");
                match_layout_ = play_layout;
            }
            play_release();
            // Distant views can repack the terrain's atlas. Prove exact
            // restoration of the camera, geometry bounds and picking without
            // comparing texel interpolation through different atlas places.
            const auto play_restored = settled_snapshot();
            require(
                match_view_place() == play_place && live_camera_angles() == play_angles &&
                    live_renderer_unlocked() == play_unlocked && match_zoom_ == play_zoom &&
                    match_zoom_target_ == play_zoom_target,
                "Full pan checks did not restore the exact camera and zoom"
            );
            require(
                match_layout_.width == play_layout.width &&
                    match_layout_.height == play_layout.height &&
                    match_layout_.left == play_layout.left &&
                    match_layout_.top == play_layout.top &&
                    match_layout_.bottom == play_layout.bottom &&
                    play_restored.width == rotated.width && play_restored.height == rotated.height,
                "Full pan checks did not restore the battlefield layout"
            );
            require(
                view_hold_.held == play_hold.held && view_hold_.centre_x == play_hold.centre_x &&
                    view_hold_.centre_z == play_hold.centre_z,
                "Full pan checks did not restore the exact view hold"
            );
            require(
                projected_depths() == play_depths && bounds_and_picks() == play_bounds,
                "Full pan checks changed unrounded depth projections, unit bounds or picks"
            );
            require(
                selected_match_unit_ == play_selected && match_timing_.tick == play_tick &&
                    match_->simulation().tick == play_simulation_tick,
                "Full pan checks changed the selection or advanced simulation"
            );
            if (!same_live_terrain(play_restored, rotated)) {
                std::size_t changed_pixels = 0;
                int32_t left = static_cast<int32_t>(rotated.width);
                int32_t top = static_cast<int32_t>(rotated.height);
                int32_t right = -1;
                int32_t bottom = -1;
                if (play_restored.width == rotated.width &&
                    play_restored.height == rotated.height &&
                    play_restored.rgb.size() == rotated.rgb.size())
                    for (std::size_t pixel = 0; pixel < rotated.rgb.size() / 3; ++pixel) {
                        const auto at = pixel * 3;
                        if (std::equal(
                                rotated.rgb.begin() + at,
                                rotated.rgb.begin() + at + 3,
                                play_restored.rgb.begin() + at
                            ))
                            continue;
                        ++changed_pixels;
                        const auto x = static_cast<int32_t>(pixel % rotated.width);
                        const auto y = static_cast<int32_t>(pixel / rotated.width);
                        left = std::min(left, x);
                        top = std::min(top, y);
                        right = std::max(right, x);
                        bottom = std::max(bottom, y);
                    }
                const auto restored_place = match_view_place();
                const auto restored_angles = live_camera_angles();
                const auto restored_origin = live_project_world(0, 0, 0);
                std::cerr << std::setprecision(17)
                          << "live renderer check: Full pan terrain atlas: picture "
                          << rotated.width << 'x' << rotated.height << " -> " << play_restored.width
                          << 'x' << play_restored.height << "; changed pixels " << changed_pixels
                          << " in " << left << ',' << top << ".." << right << ',' << bottom
                          << "; place " << play_place[0] << ',' << play_place[1] << " -> "
                          << restored_place[0] << ',' << restored_place[1] << "; angles "
                          << play_angles[0] << ',' << play_angles[1] << " -> " << restored_angles[0]
                          << ',' << restored_angles[1] << "; origin " << play_origin.x << ','
                          << play_origin.y << " -> " << restored_origin.x << ','
                          << restored_origin.y << "; pointer " << play_pointer[0] << ','
                          << play_pointer[1] << " -> " << pointer_x_ << ',' << pointer_y_
                          << "; hover " << play_hover << " -> " << hovered_match_unit_
                          << "; cursor " << play_cursor << " -> "
                          << match_->state().game.cursor_unit_id << "; selected " << commander
                          << " -> " << selected_match_unit_ << "; tick " << tick << " -> "
                          << match_timing_.tick << '\n';
                save_picture("rotated-before-full-pan.png", rotated);
                save_picture("rotated-after-full-pan.png", play_restored);
            }
        } catch (...) {
            play_release();
            throw;
        }
    }

    // Keep one owned reference for the controls after the independent Full
    // fixture. A menu never repacks a moved camera's terrain, so it must
    // preserve these exact pixels, as must turning the contour back off.
    const auto restored_rotated = settled_snapshot();
    // Menu keys keep the gameplay dispatcher while the battlefield is rotated.
    // Exercise the full event route, including a selected unit and open panels.
    const auto press_menu_key = [&](SDL_Keycode code, SDL_Scancode scancode) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = code;
        event.key.scancode = scancode;
        event.key.down = true;
        bool running = true;
        dispatch_event(event, running);
        require(running, "a rotated-view menu key ended the run");
        require(live_renderer_active(), "a menu key reset the rotated camera");
    };
    const std::array<float, 2> menu_pointer{pointer_x_, pointer_y_};
    const auto menu_hover = hovered_match_unit_;
    const auto menu_cursor = match_->state().game.cursor_unit_id;
    const auto menu_modifiers = SDL_GetModState();
    SDL_SetModState(SDL_KMOD_ALT);
    SDL_Event menu_drag{};
    menu_drag.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    menu_drag.button.button = SDL_BUTTON_LEFT;
    menu_drag.button.down = true;
    menu_drag.button.x = static_cast<float>(match_layout_.left + 32);
    menu_drag.button.y = static_cast<float>(match_layout_.top + 32);
    const bool menu_drag_began = live_renderer_take_event(menu_drag);
    SDL_SetModState(menu_modifiers);
    require(menu_drag_began, "camera drag before opening the menu did not begin");
    const auto menu_pressed = snapshot();
    if (!same_live_terrain(menu_pressed, restored_rotated)) {
        std::cerr << "live renderer check: menu camera press: pointer " << menu_pointer[0] << ','
                  << menu_pointer[1] << " -> " << pointer_x_ << ',' << pointer_y_ << "; hover "
                  << menu_hover << " -> " << hovered_match_unit_ << "; cursor " << menu_cursor
                  << " -> " << match_->state().game.cursor_unit_id << '\n';
        save_picture("rotated-menu-press.png", menu_pressed);
        require(false, "the camera press changed the frozen rotated battlefield before the menu");
    }
    press_menu_key(SDLK_F2, SDL_SCANCODE_F2);
    require(match_paused_, "F2 did not open the menu over the rotated battlefield");
    require(
        match_hud_panel_ == oa::data::defs::gui_path("ARMOPT.GUI"),
        "F2 did not show the in-game menu"
    );
    menu_drag.type = SDL_EVENT_MOUSE_BUTTON_UP;
    menu_drag.button.down = false;
    require(!live_renderer_take_event(menu_drag), "camera captured a release over the menu");
    save_picture("rotated-menu.png", snapshot());
    press_menu_key(SDLK_O, SDL_SCANCODE_O);
    require(
        match_hud_panel_ == oa::data::defs::gui_path("PREFS.GUI"),
        "O did not open Options over the rotated battlefield"
    );
    press_menu_key(SDLK_C, SDL_SCANCODE_C);
    require(
        match_hud_panel_ == oa::data::defs::gui_path("ARMOPT.GUI"),
        "C did not cancel Options over the rotated battlefield"
    );
    press_menu_key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
    require(!match_paused_, "Escape did not resume the rotated match");
    SDL_Event menu_motion{};
    menu_motion.type = SDL_EVENT_MOUSE_MOTION;
    menu_motion.motion.x = menu_drag.button.x + orbit_travel;
    menu_motion.motion.y = menu_drag.button.y;
    menu_motion.motion.xrel = orbit_travel;
    require(!live_renderer_take_event(menu_motion), "camera drag stayed latched after menu close");
    require(selected_match_unit_ == commander, "menu navigation lost the selected commander");
    require(
        same_live_terrain(snapshot(), restored_rotated),
        "closing the menu changed the rotated battlefield"
    );

    // Escape preserves its cancel-first behavior; the menu is the next
    // action only when that setting is enabled, including isolated profiles.
    require(engine_settings_ != nullptr, "the menu check has no engine settings");
    const bool saved_escape_menu = engine_settings_->current.escape_opens_menu;
    engine_settings_->current.escape_opens_menu = true;
    press_menu_key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
    require(
        !match_paused_ && !has_local_selection(),
        "Escape did not clear the rotated-view selection before opening a menu"
    );
    press_menu_key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
    require(match_paused_, "enabled Escape did not open the rotated-view menu");
    press_menu_key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
    require(!match_paused_, "Escape did not close the rotated-view menu");
    engine_settings_->current.escape_opens_menu = false;
    press_menu_key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE);
    require(!match_paused_, "disabled Escape unexpectedly opened the rotated-view menu");
    engine_settings_->current.escape_opens_menu = saved_escape_menu;
    select_local_commander();

    // Restrict effect visibility to row intervals without changing samples
    // within them. Unrequested pixels retain the empty-mask values.
    std::vector<uint8_t> full_visibility;
    std::vector<float> full_depth;
    live_scene_visibility(full_visibility, full_depth);
    std::vector<uint32_t> row_left(restored_rotated.height);
    std::vector<uint32_t> row_right(restored_rotated.height);
    for (uint32_t row = 0; row < restored_rotated.height; ++row) {
        row_left[row] = row % 3 == 0 ? 0 : restored_rotated.width / 4;
        row_right[row] = row % 3 == 0 ? 0 : restored_rotated.width * 3 / 4;
    }
    std::vector<uint8_t> clipped_visibility;
    std::vector<float> clipped_depth;
    live_scene_visibility(clipped_visibility, clipped_depth, false, row_left, row_right);
    require(
        full_visibility.size() ==
                static_cast<std::size_t>(restored_rotated.width) * restored_rotated.height &&
            full_depth.size() == full_visibility.size() &&
            full_visibility.size() == clipped_visibility.size() &&
            full_depth.size() == clipped_depth.size(),
        "clipped visibility changed the output dimensions"
    );
    for (uint32_t row = 0; row < restored_rotated.height; ++row)
        for (uint32_t column = 0; column < restored_rotated.width; ++column) {
            const auto pixel = static_cast<std::size_t>(row) * restored_rotated.width + column;
            if (column >= row_left[row] && column < row_right[row]) {
                require(
                    clipped_visibility[pixel] == full_visibility[pixel] &&
                        clipped_depth[pixel] == full_depth[pixel],
                    "clipping changed visibility or depth inside a requested interval"
                );
            } else {
                require(
                    clipped_visibility[pixel] == 0 &&
                        clipped_depth[pixel] == -std::numeric_limits<float>::infinity(),
                    "clipped visibility painted outside the requested interval"
                );
            }
        }

    // Separated light rectangles leave gaps even within a row's enclosing
    // interval. Sparse masking must preserve exactly the requested samples.
    std::vector<uint8_t> requested_pixels(full_visibility.size(), 0);
    for (uint32_t row = 0; row < restored_rotated.height; ++row)
        for (uint32_t column = row_left[row]; column < row_right[row]; ++column) {
            constexpr uint32_t stripe_width = 16;
            if ((column / stripe_width + row / stripe_width) % 2 == 0)
                requested_pixels[static_cast<std::size_t>(row) * restored_rotated.width + column] =
                    1;
        }
    std::vector<uint8_t> sparse_visibility;
    std::vector<float> sparse_depth;
    live_scene_visibility(
        sparse_visibility, sparse_depth, false, row_left, row_right, requested_pixels
    );
    require(
        sparse_visibility.size() == full_visibility.size() &&
            sparse_depth.size() == full_depth.size(),
        "sparse visibility changed output dimensions"
    );
    for (std::size_t pixel = 0; pixel < requested_pixels.size(); ++pixel) {
        if (requested_pixels[pixel]) {
            require(
                sparse_visibility[pixel] == full_visibility[pixel] &&
                    sparse_depth[pixel] == full_depth[pixel],
                "sparse masking changed a requested visibility or depth sample"
            );
        } else {
            require(
                sparse_visibility[pixel] == 0 &&
                    sparse_depth[pixel] == -std::numeric_limits<float>::infinity(),
                "sparse visibility painted an unrequested pixel"
            );
        }
    }

    // The visibility and depth come out byte for byte the same with any
    // number of draw threads, and with none, for every kind of request.
    {
        std::vector<uint8_t> terrain_visibility;
        std::vector<float> terrain_depth;
        live_scene_visibility(terrain_visibility, terrain_depth, true);
        const auto same = [](const std::vector<uint8_t>& visibility,
                             const std::vector<float>& depth,
                             const std::vector<uint8_t>& expected_visibility,
                             const std::vector<float>& expected_depth) {
            return visibility == expected_visibility && depth.size() == expected_depth.size() &&
                   std::memcmp(depth.data(), expected_depth.data(), depth.size() * sizeof(float)) ==
                       0;
        };
        constexpr std::array<uint32_t, 6> thread_counts{0, 1, 2, 3, 5, 8};
        for (const uint32_t threads : thread_counts) {
            std::unique_ptr<oa::platform::job_pool::Pool> pool;
            if (threads != 0)
                pool = std::make_unique<oa::platform::job_pool::Pool>(threads);
            std::swap(draw_pool_, pool);
            std::vector<uint8_t> visibility;
            std::vector<float> depth;
            live_scene_visibility(visibility, depth);
            const bool full_same = same(visibility, depth, full_visibility, full_depth);
            live_scene_visibility(visibility, depth, false, row_left, row_right);
            const bool clipped_same = same(visibility, depth, clipped_visibility, clipped_depth);
            live_scene_visibility(visibility, depth, false, row_left, row_right, requested_pixels);
            const bool sparse_same = same(visibility, depth, sparse_visibility, sparse_depth);
            live_scene_visibility(visibility, depth, true);
            const bool terrain_same = same(visibility, depth, terrain_visibility, terrain_depth);
            std::swap(draw_pool_, pool);
            require(
                full_same && clipped_same && sparse_same && terrain_same,
                "the scene's visibility changed with the number of draw threads"
            );
        }
    }

    // The physical key below Escape toggles projected bars through the gameplay dispatcher.
    const auto saved_graphics = match_->state().game.graphics_flags;
    match_->state().game.graphics_flags &= ~oa::ui::hud::kGraphicsDamageBars;
    const auto without_bars = snapshot();
    SDL_Event bars_key{};
    bars_key.type = SDL_EVENT_KEY_DOWN;
    bars_key.key.key = SDLK_GRAVE;
    bars_key.key.scancode = SDL_SCANCODE_GRAVE;
    bool running = true;
    handle_sdl_event(bars_key, running);
    const auto with_bars = snapshot();
    require(!drawn_health_bars_.empty(), "backtick did not draw projected health bars");
    require(with_bars.rgb != without_bars.rgb, "projected health bars changed no pixels");
    save_picture("health-bars.png", with_bars);
    handle_sdl_event(bars_key, running);
    require(snapshot().rgb == without_bars.rgb, "backtick left health bars behind");
    match_->state().game.graphics_flags = saved_graphics;

    // Contours may affect known ground, but must not paint over objects or
    // reveal unexplored terrain. Exercise this before the reveal cheat.
    const auto terrain_mask = live_terrain_visibility_mask();
    require(
        terrain_mask.size() ==
            static_cast<std::size_t>(restored_rotated.width) * restored_rotated.height,
        "the rotated terrain visibility mask has the wrong dimensions"
    );
    enter_console_check_line("+contour 3");
    const auto fog_contoured = snapshot();
    std::size_t protected_pixels{};
    std::size_t changed_ground_pixels{};
    for (std::size_t pixel = 0; pixel < terrain_mask.size(); ++pixel) {
        const auto at = pixel * 3;
        const bool changed = restored_rotated.rgb[at] != fog_contoured.rgb[at] ||
                             restored_rotated.rgb[at + 1] != fog_contoured.rgb[at + 1] ||
                             restored_rotated.rgb[at + 2] != fog_contoured.rgb[at + 2];
        if (terrain_mask[pixel] == 0) {
            ++protected_pixels;
            require(!changed, "contour changed an object or unexplored terrain pixel");
        } else if (changed) {
            ++changed_ground_pixels;
        }
    }
    require(protected_pixels != 0, "the contour fog fixture has no protected pixels");
    require(changed_ground_pixels != 0, "contour did not mark any known rotated terrain");
    save_picture("contour-fog.png", fog_contoured);
    enter_console_check_line("+contour 0");
    const auto fog_contour_off = snapshot();
    save_picture("contour-fog-off.png", fog_contour_off);
    require(
        fog_contour_off.rgb == restored_rotated.rgb,
        "disabling contour changed the fogged battlefield"
    );

    const auto saved_pointer = std::array{pointer_x_, pointer_y_};
    const auto commander_bounds = live_unit_bounds(commander);
    require(commander_bounds.has_value(), "the rotated commander has no projected bounds");
    std::optional<std::array<float, 2>> commander_pixel;
    for (int y = commander_bounds->y1; y <= commander_bounds->y2 && !commander_pixel; ++y)
        for (int x = commander_bounds->x1; x <= commander_bounds->x2; ++x)
            if (live_unit_under(static_cast<float>(x), static_cast<float>(y)) == commander) {
                commander_pixel = std::array{static_cast<float>(x), static_cast<float>(y)};
                break;
            }
    require(commander_pixel.has_value(), "no visible commander triangle could be picked");
    clear_local_selection();
    select_match_unit((*commander_pixel)[0], (*commander_pixel)[1], 1);
    require(
        selected_match_unit_ == commander, "rotated triangle click did not select the commander"
    );
    clear_local_selection();
    // A rotated box selection speaks and visits for 'n' as a classic one does.
    oa::sim::selection::clear_cycle_marks(match_->state());
    for (std::size_t pump = 0; pump < oa::audio::game_audio::AnnouncementQueue::capacity; ++pump)
        (void)offline_services_.pump_announcements();
    box_select_units(
        commander_bounds->x1 - 4,
        commander_bounds->y1 - 4,
        commander_bounds->x2 + 4,
        commander_bounds->y2 + 4,
        false
    );
    require(selected_match_unit_ == commander, "rotated drag box did not select the commander");
    {
        std::size_t select_lines = 0;
        for (std::size_t pump = 0; pump < oa::audio::game_audio::AnnouncementQueue::capacity;
             ++pump)
            for (const auto& event : offline_services_.pump_announcements())
                select_lines += event.unit_index == commander &&
                                        event.category ==
                                            oa::audio::game_audio::UnitAnnouncementCategory::select
                                    ? 1
                                    : 0;
        require(select_lines == 1, "the rotated drag box's commander did not speak its line once");
        require(
            (match_->world().slots[commander].record.flags & OA_UNIT_FLAG_CYCLE_VISITED) != 0,
            "the rotated drag box did not visit the commander for 'n'"
        );
        require(status_ == "1 selected", "the rotated drag box did not report its selection");
    }
    // A cloaked unit is blended at half its opacity, as the classic view
    // blends it, over the opaque scene, and can still be picked.
    {
        clear_local_selection();
        const auto solid = snapshot();
        auto& record = match_->world().record.units[commander];
        const uint8_t kept_state = record.state_flags;
        record.state_flags = static_cast<uint8_t>(record.state_flags | OA_UNIT_STATE_CLOAKED);
        const auto cloaked = snapshot();
        const auto cloaked_bounds = live_unit_bounds(commander);
        const auto cloaked_pick = live_unit_under((*commander_pixel)[0], (*commander_pixel)[1]);
        record.state_flags = kept_state;
        save_picture("cloaked-commander.png", cloaked);
        require(cloaked.rgb != solid.rgb, "a cloaked unit drew as it does uncloaked");
        require(cloaked_bounds.has_value(), "a cloaked unit lost its projected bounds");
        require(cloaked_pick == commander, "a cloaked unit could not be picked");
        // Only the unit's own pixels change.
        bool outside = false;
        for (uint32_t y = 0; y < cloaked.height && !outside; ++y)
            for (uint32_t x = 0; x < cloaked.width && !outside; ++x) {
                const std::size_t at = (static_cast<std::size_t>(y) * cloaked.width + x) * 3;
                if (std::equal(
                        cloaked.rgb.begin() + static_cast<std::ptrdiff_t>(at),
                        cloaked.rgb.begin() + static_cast<std::ptrdiff_t>(at + 3),
                        solid.rgb.begin() + static_cast<std::ptrdiff_t>(at)
                    ))
                    continue;
                const int32_t frame_x = static_cast<int32_t>(x) + match_layout_.left;
                const int32_t frame_y = static_cast<int32_t>(y) + match_layout_.top;
                outside = frame_x < cloaked_bounds->x1 - 1 || frame_x > cloaked_bounds->x2 + 1 ||
                          frame_y < cloaked_bounds->y1 - 1 || frame_y > cloaked_bounds->y2 + 1;
            }
        require(!outside, "cloaking a unit changed the picture away from it");
        select_match_unit((*commander_pixel)[0], (*commander_pixel)[1], 1);
        require(selected_match_unit_ == commander, "the commander could not be selected again");
    }
    // The models the card draws from their types' models give the picture,
    // the bounds and the picks the frame's own vertices give them: over the
    // battlefield, and at every pixel about the commander. A card that adds
    // no lights draws every model from the vertices.
    if (live_models_on_card()) {
        const auto picks = [&] {
            std::vector<uint16_t> found;
            const int32_t left = match_layout_.left;
            const int32_t top = match_layout_.top;
            for (int32_t y = top; y < top + match_layout_.battlefield_height(); y += 7)
                for (int32_t x = left; x < left + match_layout_.battlefield_width(); x += 7)
                    found.push_back(live_unit_under(static_cast<float>(x), static_cast<float>(y)));
            for (int32_t y = commander_bounds->y1 - 2; y <= commander_bounds->y2 + 2; ++y)
                for (int32_t x = commander_bounds->x1 - 2; x <= commander_bounds->x2 + 2; ++x)
                    for (const float half : {0.0F, 0.5F})
                        found.push_back(live_unit_under(float(x) + half, float(y) + half));
            for (const auto& slot : match_->world().slots)
                if (const auto bounds = live_unit_bounds(slot.unit_index))
                    found.insert(
                        found.end(),
                        {slot.unit_index,
                         static_cast<uint16_t>(bounds->x1),
                         static_cast<uint16_t>(bounds->y1),
                         static_cast<uint16_t>(bounds->x2),
                         static_cast<uint16_t>(bounds->y2)}
                    );
            return found;
        };
        // The shadows the card casts are its own; the rest of the picture
        // is compared without them, and they are checked apart below.
        auto& graphics = match_->state().game.graphics_flags;
        const auto graphics_kept = graphics;
        graphics = static_cast<uint16_t>(graphics & ~oa::present::model::graphics_shadows);
        const auto on_card = snapshot();
        const std::size_t card_models = live_renderer_card_model_count();
        require(card_models != 0, "the card drew no model from its types' models");
        const auto card_picks = picks();
        const auto card_commander = live_unit_under((*commander_pixel)[0], (*commander_pixel)[1]);
        set_live_models_on_card(false);
        const auto from_vertices = snapshot();
        require(
            live_renderer_card_model_count() == 0, "a card not allowed to draw models drew them"
        );
        const auto vertex_picks = picks();
        set_live_models_on_card(true);
        require(
            from_vertices.rgb == on_card.rgb,
            "the models drawn on the card differ from the frame's vertices"
        );
        require(
            card_picks == vertex_picks,
            "the models drawn on the card are picked otherwise than the frame's vertices"
        );
        require(card_commander == commander, "the commander drawn on the card could not be picked");
        std::cout << "live renderer check: " << card_models
                  << " models drawn on the card give the picture, picks and bounds of the "
                     "frame's vertices\n";
        // The shadows the card casts darken the picture, and darken only;
        // neither they nor the decals laid with the models in the vertices
        // change a pick or a unit's bounds.
        graphics = static_cast<uint16_t>(
            graphics | oa::present::model::graphics_shadows |
            oa::present::model::graphics_vehicle_shadows
        );
        const auto shadowed = snapshot();
        const auto shadowed_picks = picks();
        set_live_models_on_card(false);
        snapshot();
        const auto decal_picks = picks();
        set_live_models_on_card(true);
        graphics = graphics_kept;
        require(
            shadowed_picks == card_picks && decal_picks == card_picks,
            "the units' shadows changed a pick or a unit's bounds"
        );
        std::size_t darkened = 0;
        bool lighter = false;
        for (std::size_t at = 0; at < shadowed.rgb.size(); ++at) {
            darkened += shadowed.rgb[at] < on_card.rgb[at] ? 1 : 0;
            lighter = lighter || shadowed.rgb[at] > on_card.rgb[at];
        }
        require(darkened != 0, "the shadows cast on the card darkened nothing");
        require(!lighter, "the shadows cast on the card lightened the picture");
    }
    // These are real Runtime frames, not direct Scene fixtures. The check's
    // explicit headless gate exercises the optional packet path while the
    // match keeps its original rules and simulation clock.
    const auto check_markers = [&](uint16_t centre,
                                   uint16_t hidden = 0,
                                   bool require_visible = true) {
        const auto tick_kept = match_timing_.tick;
        using oa::ui::engine_settings::ZoomedOutAfter;
        using oa::ui::engine_settings::ZoomedOutUnits;
        auto& settings = engine_settings_->current;
        const auto units_kept = settings.zoomed_out_units;
        const auto after_kept = settings.zoomed_out_after;
        const auto zoom_kept = match_zoom_;
        const auto target_kept = match_zoom_target_;
        const auto view_kept = match_view_place();
        settings.zoomed_out_units = ZoomedOutUnits::dots;
        settings.zoomed_out_after = ZoomedOutAfter::normal_size;
        match_zoom_ = match_zoom_target_ = 0.25F;
        center_camera_on_unit(centre);
        const auto dense_picks = [&] {
            std::vector<int32_t> found = bounds_and_picks();
            for (int32_t y = match_layout_.top;
                 y < match_layout_.top + match_layout_.battlefield_height();
                 y += 7)
                for (int32_t x = match_layout_.left;
                     x < match_layout_.left + match_layout_.battlefield_width();
                     x += 7)
                    found.push_back(live_unit_under(static_cast<float>(x), static_cast<float>(y)));
            for (const auto& slot : match_->world().slots)
                if (const auto bounds = live_unit_bounds(slot.unit_index))
                    for (int32_t y = bounds->y1 - 2; y <= bounds->y2 + 2; ++y)
                        for (int32_t x = bounds->x1 - 2; x <= bounds->x2 + 2; ++x)
                            for (const float half : {0.0F, 0.5F})
                                found.push_back(live_unit_under(float(x) + half, float(y) + half));
            return found;
        };
        set_live_markers_on_card(true);
        const auto compact = snapshot(false);
        const auto marker_count = live_renderer_marker_count();
        const auto compact_picks = dense_picks();
        if (live_markers_on_card()) {
            require(
                !require_visible || marker_count != 0,
                "the eligible Runtime frame emitted no compact markers"
            );
            if (hidden != 0)
                require(!live_unit_bounds(hidden), "a hidden unit entered compact picking");
            for (const auto& slot : match_->world().slots)
                if (slot.unit_index != 0 && slot.record.type_index == 0)
                    require(
                        !live_unit_bounds(slot.unit_index), "an empty slot entered compact picking"
                    );
            set_live_markers_on_card(false);
            const auto scalar = snapshot(false);
            require(live_renderer_marker_count() == 0, "disabled marker resources emitted packets");
            require(scalar.rgb == compact.rgb, "compact Runtime markers changed the picture");
            require(
                dense_picks() == compact_picks, "compact Runtime markers changed picks or bounds"
            );
            set_live_markers_on_card(true);
            require(
                snapshot(false).rgb == compact.rgb,
                "re-enabling compact markers changed the picture"
            );
            require(
                live_renderer_marker_count() == marker_count,
                "re-enabled markers changed membership"
            );
            if (marker_count != 0) {
                fail_live_markers_once();
                require(
                    snapshot(false).rgb == compact.rgb,
                    "optional marker failure changed the fallback picture"
                );
                require(
                    live_renderer_marker_count() == 0,
                    "optional marker failure did not rebuild ordinary triangles"
                );
                require(
                    dense_picks() == compact_picks,
                    "optional marker failure changed picks or bounds"
                );
            }
            set_live_markers_on_card(true);
            require(
                snapshot(false).rgb == compact.rgb, "compact markers did not recover after fallback"
            );
            require(
                live_renderer_marker_count() == marker_count, "restored marker membership changed"
            );
            std::cout << "live renderer check: " << marker_count
                      << " compact Runtime markers match ordinary pixels, dense and half-pixel "
                         "picks and bounds"
                      << (marker_count != 0 ? ", including resource fallback\n" : "\n");
        }
        settings.zoomed_out_units = units_kept;
        settings.zoomed_out_after = after_kept;
        match_zoom_ = zoom_kept;
        match_zoom_target_ = target_kept;
        place_match_view(view_kept[0], view_kept[1]);
        snapshot(false);
        require(match_timing_.tick == tick_kept, "compact marker checks advanced simulation");
    };
    check_markers(commander);
    std::optional<oa::sim::ground_orders::Point> destination;
    std::optional<oa::sim::ground_orders::Point> destination_hit;
    std::array<float, 2> destination_pixel{};
    for (int offset = 80; offset <= 240 && !destination; offset += 40) {
        for (const int sign : {-1, 1}) {
            const float x = (*commander_pixel)[0] + sign * offset;
            const float y = (*commander_pixel)[1] + 48;
            if (live_unit_under(x, y) != 0)
                continue;
            if (const auto ground = live_ground_point(x, y)) {
                destination = ground;
                destination_hit = live_ground_hit(x, y);
                destination_pixel = {x, y};
                break;
            }
        }
    }
    require(
        destination.has_value() && destination_hit.has_value(),
        "no terrain destination was visible in the rotated view"
    );
    const auto projected_ground = live_project_world(
        (*destination_hit)[0] / 65536.0F,
        (*destination_hit)[1] / 65536.0F,
        (*destination_hit)[2] / 65536.0F
    );
    require(
        std::abs(projected_ground.x - destination_pixel[0]) <= 1 &&
            std::abs(projected_ground.y - destination_pixel[1]) <= 1,
        "terrain ray intersection did not project back to the order click"
    );
    // The order takes the hit's whole map pixel at the simulation's terrain
    // height, as a classic pick does, never the mesh's height between cells.
    {
        const int32_t pixel_x = (*destination_hit)[0] >> 16;
        const int32_t pixel_z = (*destination_hit)[2] >> 16;
        const oa::sim::unit_movement::Terrain terrain(*selected_tnt_);
        const int32_t height = std::max<int32_t>(
            terrain.sea_level(), terrain.height(pixel_x * 65536, pixel_z * 65536)
        );
        require(
            (*destination)[0] == pixel_x * 65536 && (*destination)[2] == pixel_z * 65536 &&
                (*destination)[1] == height * 65536,
            "the rotated ground pick was not a whole map pixel at the terrain's height"
        );
    }
    SDL_Event ordinary{};
    ordinary.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    ordinary.button.button = SDL_BUTTON_LEFT;
    ordinary.button.x = destination_pixel[0];
    ordinary.button.y = destination_pixel[1];
    require(!live_renderer_take_event(ordinary), "ordinary rotated-view click was swallowed");
    match_command_ = MatchCommand::move;
    handle_match_left_click(destination_pixel[0], destination_pixel[1], 1);
    std::array<oa::sim::match_runtime::Match::OrderRecordView, 4> orders{};
    require(
        match_->queue_records(commander, false, orders.data(), orders.size()) > 0,
        "rotated move click did not issue an order"
    );
    require(
        orders[0].point[0] == (*destination)[0] && orders[0].point[2] == (*destination)[2],
        "rotated move order did not retain the terrain intersection"
    );
    const auto shift_before_orders = shift_held_by_check_;
    shift_held_by_check_ = false;
    const auto without_orders = snapshot();
    shift_held_by_check_ = true;
    const auto with_orders = snapshot();
    shift_held_by_check_ = shift_before_orders;
    require(with_orders.rgb != without_orders.rgb, "Shift did not draw the rotated order queue");
    save_picture("move-queue.png", with_orders);

    // A fractional trackpad wheel and its flipped counterpart must reverse
    // one another while keeping the terrain under the pointer anchored.
    const auto zoom_before = match_zoom_;
    SDL_Event wheel{};
    wheel.type = SDL_EVENT_MOUSE_WHEEL;
    wheel.wheel.y = 0.5F;
    wheel.wheel.mouse_x = destination_pixel[0];
    wheel.wheel.mouse_y = destination_pixel[1];
    require(live_renderer_take_event(wheel), "the rotated view did not consume a fractional wheel");
    snapshot();
    require(match_zoom_ > zoom_before, "wheel up did not zoom into the rotated view");
    const auto anchored = live_ground_point(destination_pixel[0], destination_pixel[1]);
    constexpr int32_t anchor_tolerance = 2 * 65536;
    require(
        anchored && std::abs((*anchored)[0] - (*destination)[0]) <= anchor_tolerance &&
            std::abs((*anchored)[2] - (*destination)[2]) <= anchor_tolerance,
        "wheel zoom moved the terrain point under the pointer"
    );
    save_picture("zoomed.png", match_world_cpu_);
    wheel.wheel.direction = SDL_MOUSEWHEEL_FLIPPED;
    require(live_renderer_take_event(wheel), "the rotated view did not consume a flipped wheel");
    snapshot();
    require(std::abs(match_zoom_ - zoom_before) < 0.001F, "flipped wheel did not reverse zoom");
    // Invert mouse zoom turns the same turn round, so the wheel zooms the
    // rotated view out; Invert 3D camera pan and rotation leave the wheel as
    // it was. The view and the zoom come back as the flipped wheel left them.
    {
        const auto camera_settings = engine_settings();
        const auto zoom_kept = match_zoom_;
        const auto target_kept = match_zoom_target_;
        const auto wheel_kept = zoom_wheel_;
        const auto view_kept = match_view_place();
        const auto hold_kept = view_hold_;
        const auto focus_kept = zoom_focus_;
        const auto zoom_after = [&](bool pan, bool rotation, bool zoom) {
            auto chosen = camera_settings;
            chosen.invert_3d_camera_pan = pan;
            chosen.invert_3d_camera_rotation = rotation;
            chosen.invert_mouse_zoom = zoom;
            apply_engine_settings(chosen);
            match_zoom_ = match_zoom_target_ = zoom_before;
            place_match_view(view_kept[0], view_kept[1]);
            SDL_Event turn = wheel;
            turn.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
            require(
                live_renderer_take_event(turn), "the rotated view did not consume an inverted wheel"
            );
            return match_zoom_;
        };
        require(
            zoom_after(false, false, true) < zoom_before,
            "Invert mouse zoom did not zoom the rotated view out"
        );
        require(
            zoom_after(true, true, false) > zoom_before,
            "Invert 3D camera pan or rotation turned the rotated view's wheel round"
        );
        require(
            zoom_after(true, true, true) < zoom_before,
            "Invert mouse zoom did not zoom out beside the drags' switches"
        );
        apply_engine_settings(camera_settings);
        match_zoom_ = zoom_kept;
        match_zoom_target_ = target_kept;
        zoom_wheel_ = wheel_kept;
        place_match_view(view_kept[0], view_kept[1]);
        view_hold_ = hold_kept;
        zoom_focus_ = focus_kept;
    }
    // Keep the exact classic-reset comparison independent of camera clamping.
    place_match_view(initial_view[0], initial_view[1]);
    snapshot();

    match_->stop_orders(commander);
    match_command_ = MatchCommand::none;
    hovered_match_unit_ = 0;
    match_->state().game.cursor_unit_id = 0;
    pointer_x_ = saved_pointer[0];
    pointer_y_ = saved_pointer[1];
    status_ = initial_status;
    const auto view_before_pan = match_view_place();
    const auto map_size = shown_map_size();
    const float pan_travel =
        view_before_pan[0] < static_cast<double>(map_size[0]) * 0.5 ? -orbit_travel : orbit_travel;
    const float pan_x = static_cast<float>(match_layout_.left) +
                        static_cast<float>(match_layout_.battlefield_width()) * 0.5F;
    const float pan_y = static_cast<float>(match_layout_.top) +
                        static_cast<float>(match_layout_.battlefield_height()) * 0.5F;
    for (const uint8_t button : std::array<uint8_t, 2>{SDL_BUTTON_MIDDLE, SDL_BUTTON_LEFT}) {
        const auto before_drag = match_view_place();
        const auto modifiers = SDL_GetModState();
        SDL_SetModState(
            button == SDL_BUTTON_LEFT ? static_cast<SDL_Keymod>(SDL_KMOD_ALT | SDL_KMOD_SHIFT)
                                      : SDL_KMOD_NONE
        );
        SDL_Event pan{};
        pan.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        pan.button.button = button;
        pan.button.down = true;
        pan.button.x = pan_x;
        pan.button.y = pan_y;
        const bool pan_began = live_renderer_take_event(pan);
        SDL_SetModState(modifiers);
        require(pan_began, "middle-drag did not start a pan");
        pan = {};
        pan.type = SDL_EVENT_MOUSE_MOTION;
        pan.motion.state = SDL_BUTTON_MASK(button);
        pan.motion.x = pan_x + pan_travel;
        pan.motion.y = pan_y;
        pan.motion.xrel = pan_travel;
        require(live_renderer_take_event(pan), "pan motion was not consumed");
        pan = {};
        pan.type = SDL_EVENT_MOUSE_BUTTON_UP;
        pan.button.button = button;
        pan.button.x = pan_x + pan_travel;
        pan.button.y = pan_y;
        require(live_renderer_take_event(pan), "pan release was not consumed");
        require(match_view_place() != before_drag, "a camera pan binding did not move the view");
    }
    const auto panned_view = match_view_place();
    require(panned_view != view_before_pan, "middle-drag did not move the camera");
    const auto panned = snapshot();
    require(
        !live_renderer_failed() && panned.rgb != restored_rotated.rgb,
        "middle-drag did not change the rendered world"
    );
    save_picture("panned.png", panned);
    // Invert 3D camera rotation turns both orbit bindings' turn and tilt
    // round, and Invert 3D camera pan both pan bindings' motion: a drag one
    // way moves the view as a plain drag the other way does. Each leaves the
    // other's drags, and Invert mouse zoom leaves both, as they were. The
    // camera and the view come back as the pan left them.
    {
        const auto camera_settings = engine_settings();
        const auto angles_kept = live_camera_angles();
        const auto pointer_kept = std::array{pointer_x_, pointer_y_};
        const auto set_inversions = [&](bool pan, bool rotation, bool zoom) {
            auto chosen = camera_settings;
            chosen.invert_3d_camera_pan = pan;
            chosen.invert_3d_camera_rotation = rotation;
            chosen.invert_mouse_zoom = zoom;
            apply_engine_settings(chosen);
        };
        // A press on the battlefield's middle with the binding's modifiers
        // held, one motion, and the release.
        const auto camera_drag = [&](uint8_t button,
                                     SDL_Keymod modifiers,
                                     float travel_x,
                                     float travel_y) {
            const auto held = SDL_GetModState();
            SDL_SetModState(modifiers);
            SDL_Event event{};
            event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
            event.button.button = button;
            event.button.down = true;
            event.button.x = pan_x;
            event.button.y = pan_y;
            const bool began = live_renderer_take_event(event);
            SDL_SetModState(held);
            require(began, "a camera binding's press did not start its drag");
            event = {};
            event.type = SDL_EVENT_MOUSE_MOTION;
            event.motion.state = SDL_BUTTON_MASK(button);
            event.motion.x = pan_x + travel_x;
            event.motion.y = pan_y + travel_y;
            event.motion.xrel = travel_x;
            event.motion.yrel = travel_y;
            require(live_renderer_take_event(event), "a camera drag's motion was not consumed");
            event = {};
            event.type = SDL_EVENT_MOUSE_BUTTON_UP;
            event.button.button = button;
            event.button.x = pan_x + travel_x;
            event.button.y = pan_y + travel_y;
            require(live_renderer_take_event(event), "a camera drag's release was not consumed");
        };
        // An orbit from a turn inside the locked range: 16 points across and
        // 8 down are 4 degrees of turn and 2 of tilt.
        constexpr float start_yaw = 10.0F;
        constexpr float start_pitch = 5.0F;
        const auto orbit_change = [&](uint8_t button, bool pan, bool rotation, bool zoom) {
            set_inversions(pan, rotation, zoom);
            require(turn_live_camera(start_yaw, start_pitch), "the camera did not turn");
            camera_drag(button, SDL_KMOD_ALT, 16.0F, 8.0F);
            const auto angles = live_camera_angles();
            return std::array{angles[0] - start_yaw, angles[1] - start_pitch};
        };
        for (const uint8_t button : std::array<uint8_t, 2>{SDL_BUTTON_LEFT, SDL_BUTTON_MIDDLE}) {
            const auto plain = orbit_change(button, false, false, false);
            require(plain[0] > 0 && plain[1] > 0, "a plain orbit did not turn and tilt the camera");
            const auto turned = orbit_change(button, false, true, false);
            require(
                turned[0] == -plain[0] && turned[1] == -plain[1],
                "Invert 3D camera rotation did not turn an orbit binding round"
            );
            require(
                orbit_change(button, true, false, true) == plain,
                "Invert 3D camera pan or Invert mouse zoom changed an orbit"
            );
            require(
                orbit_change(button, true, true, true) == turned,
                "Invert 3D camera rotation did not turn an orbit round beside the other switches"
            );
        }
        // The turn the pan left, held within the range Unlocked camera says.
        require(turn_live_camera(angles_kept[0], angles_kept[1]), "the camera did not turn back");
        apply_live_camera_settings(camera_settings.allow_full_3d, camera_settings.unlocked_camera);
        // A pan from the view the pan left, towards the map's middle.
        const auto pan_change =
            [&](uint8_t button, float travel, bool pan, bool rotation, bool zoom) {
                set_inversions(pan, rotation, zoom);
                place_match_view(panned_view[0], panned_view[1]);
                camera_drag(
                    button,
                    button == SDL_BUTTON_LEFT
                        ? static_cast<SDL_Keymod>(SDL_KMOD_ALT | SDL_KMOD_SHIFT)
                        : SDL_KMOD_NONE,
                    travel,
                    0.0F
                );
                const auto moved = match_view_place();
                return std::array{moved[0] - panned_view[0], moved[1] - panned_view[1]};
            };
        for (const uint8_t button : std::array<uint8_t, 2>{SDL_BUTTON_MIDDLE, SDL_BUTTON_LEFT}) {
            const auto plain = pan_change(button, pan_travel, false, false, false);
            require(plain != std::array{0.0, 0.0}, "a plain camera pan did not move the view");
            require(
                pan_change(button, -pan_travel, true, false, false) == plain,
                "Invert 3D camera pan did not turn a pan binding round"
            );
            require(
                pan_change(button, pan_travel, false, true, true) == plain,
                "Invert 3D camera rotation or Invert mouse zoom changed a camera pan"
            );
            require(
                pan_change(button, -pan_travel, true, true, true) == plain,
                "Invert 3D camera pan did not turn a pan round beside the other switches"
            );
        }
        apply_engine_settings(camera_settings);
        place_match_view(panned_view[0], panned_view[1]);
        pointer_x_ = pointer_kept[0];
        pointer_y_ = pointer_kept[1];
    }
    require(
        key(SDLK_U, SDL_KMOD_ALT) && live_renderer_unlocked(), "Option+U did not unlock the camera"
    );
    require(
        key(SDLK_U, SDL_KMOD_ALT) && !live_renderer_unlocked(),
        "Option+U did not restrict the camera"
    );
    require(
        key(SDLK_R, SDL_KMOD_ALT) && !live_renderer_active(), "Option+R did not reset the camera"
    );
    require(match_view_place() == panned_view, "Option+R discarded the camera pan");
    const auto camera_settings = engine_settings();
    auto restricted_settings = camera_settings;
    restricted_settings.allow_full_3d = false;
    apply_engine_settings(restricted_settings);
    require(!live_renderer_active(), "disabling 3D left the camera active");
    require(!key(SDLK_U, SDL_KMOD_ALT), "disabled 3D consumed the unlock shortcut");
    restricted_settings.allow_full_3d = true;
    restricted_settings.unlocked_camera = true;
    apply_engine_settings(restricted_settings);
    require(live_renderer_unlocked(), "the camera ignored the menu unlock setting");
    require(!live_renderer_active(), "unlocking at rest changed the classic starting view");
    orbit();
    require(live_renderer_active(), "the default-enabled camera still needed the legacy flag");
    restricted_settings.allow_full_3d = false;
    apply_engine_settings(restricted_settings);
    require(!live_renderer_active(), "turning 3D off did not restore classic orientation");
    apply_engine_settings(camera_settings);

    orbit();
    require(!key(SDLK_F8) && live_renderer_active(), "F8 changed the camera");
    require(!key(SDLK_F9) && !live_renderer_unlocked(), "F9 changed the camera lock");
    require(!key(SDLK_F9, SDL_KMOD_CTRL), "the camera consumed the screenshot shortcut");
    require(
        key(SDLK_R, SDL_KMOD_ALT) && !live_renderer_active(), "Option+R did not reset the camera"
    );
    require(match_view_place() == panned_view, "reset discarded the camera pan");
    place_match_view(initial_view[0], initial_view[1]);
    const auto reset_picture = snapshot();
    save_picture("reset.png", reset_picture);
    require(
        reset_picture.rgb == classic.rgb, "reset did not restore the exact classic battlefield"
    );

    match_layout_ = lay_out_match(resized_width, resized_height);
    orbit();
    const auto resized = snapshot();
    require(!live_renderer_failed(), "resizing the live GPU target failed");
    require(
        resized.width != classic.width || resized.height != classic.height,
        "the live framebuffer did not follow the resized battlefield"
    );
    // A wide, zoomed-out viewport can see ground far from its orbit pivot,
    // including when the map itself is small. Pan the pivot past each side
    // while keeping the map center on screen, then pick its terrain.
    constexpr float distant_pivot = 2304.0F;
    constexpr float wide_zoom = 0.125F;
    constexpr float map_cell = 16.0F;
    constexpr float height_projection = 0.5F;
    constexpr float fixed_scale = 65536.0F;
    constexpr float ground_tolerance = 128.0F;
    constexpr int wide_width = 1280;
    constexpr int wide_height = 960;
    const auto before_wide_view = match_view_place();
    const float before_wide_zoom = match_zoom_;
    const float before_wide_target = match_zoom_target_;
    const auto column = selected_tnt_->attribute_width / 2;
    const auto row = selected_tnt_->attribute_height / 2;
    const float probe_x = (static_cast<float>(column) + 0.5F) * map_cell;
    const float probe_y = (static_cast<float>(row) + 0.5F) * map_cell;
    const float probe_height =
        selected_tnt_
            ->attributes[static_cast<std::size_t>(row) * selected_tnt_->attribute_width + column]
            .height;
    match_layout_ = lay_out_match(wide_width, wide_height);
    match_zoom_ = match_zoom_target_ = wide_zoom;
    for (const auto offset : std::array<std::array<float, 2>, 4>{
             {{distant_pivot, 0}, {-distant_pivot, 0}, {0, distant_pivot}, {0, -distant_pivot}}
         }) {
        orbit();
        place_match_view(
            probe_x + offset[0] - match_layout_.battlefield_width() / (2 * wide_zoom),
            probe_y + offset[1] - match_layout_.battlefield_height() / (2 * wide_zoom)
        );
        snapshot();
        require(!live_renderer_failed(), "zoomed-out panned terrain failed to render");
        const auto pixel =
            live_project_world(probe_x, probe_height, probe_y + probe_height * height_projection);
        require(
            battlefield_contains(static_cast<float>(pixel.x), static_cast<float>(pixel.y)),
            "the distant terrain probe was not inside the viewport"
        );
        const auto ground =
            live_ground_point(static_cast<float>(pixel.x), static_cast<float>(pixel.y));
        require(ground.has_value(), "zoomed-out terrain stopped before a visible ground point");
        const float picked_x = static_cast<float>((*ground)[0]) / fixed_scale;
        const float picked_y = (static_cast<float>((*ground)[2]) -
                                static_cast<float>((*ground)[1]) * height_projection) /
                               fixed_scale;
        require(
            std::abs(picked_x - probe_x) < ground_tolerance &&
                std::abs(picked_y - probe_y) < ground_tolerance,
            "zoomed-out terrain picking reached a different part of the map"
        );
    }
    match_zoom_ = before_wide_zoom;
    match_zoom_target_ = before_wide_target;
    place_match_view(before_wide_view[0], before_wide_view[1]);
    reset_live_renderer();
    match_layout_ = initial_layout;
    require(snapshot().rgb == classic.rgb, "reset after resizing changed the classic battlefield");
    orbit();
    require(
        !snapshot().rgb.empty() && !live_renderer_failed(),
        "the live GPU target could not be reused after reset"
    );
    // Backend rejection must release the camera into usable classic controls,
    // and a later gesture must be able to create a working live frame again.
    const auto recovery_layout = match_layout_;
    const auto recovery_view = match_view_place();
    const auto recovery_zoom = match_zoom_;
    const auto recovery_target = match_zoom_target_;
    constexpr int rejected_width = 4608;
    constexpr int rejected_height = 480;
    match_layout_ = lay_out_match(rejected_width, rejected_height);
    require(
        match_layout_.battlefield_width() > 4096,
        "failure fixture did not exceed the GPU dimension limit"
    );
    // The failed rotated frame is drawn once, classically: the extension's
    // HUD is asked for once, and the frame is the classic frame that follows.
    int hud_draws = 0;
    const Extension saved_extension = extension_;
    extension_ = {};
    extension_.context = &hud_draws;
    extension_.draw_match_hud = [](void* context, Runtime&) { ++*static_cast<int*>(context); };
    // This draw-count fixture deliberately has no reference draw.
    const auto fallback = snapshot(false);
    extension_ = saved_extension;
    require(
        live_renderer_failed() && !live_renderer_active(),
        "GPU rejection did not release the failed camera to classic controls"
    );
    require(hud_draws == 1, "the failed rotated frame was drawn more than once");
    require(
        snapshot().rgb == fallback.rgb,
        "the failed rotated frame did not fall back to a classic one"
    );
    match_layout_ = recovery_layout;
    SDL_Event recovery_wheel{};
    recovery_wheel.type = SDL_EVENT_MOUSE_WHEEL;
    recovery_wheel.wheel.y = 1.0F;
    recovery_wheel.wheel.mouse_x = static_cast<float>(match_layout_.left + 100);
    recovery_wheel.wheel.mouse_y = static_cast<float>(match_layout_.top + 100);
    const auto failed_zoom_target = match_zoom_target_;
    require(
        !live_renderer_take_event(recovery_wheel),
        "the failed renderer consumed the wheel before classic fallback"
    );
    // This fixture has no SDL renderer for window-to-canvas conversion;
    // hand its already-canvas coordinates to the ordinary classic handler.
    handle_match_zoom(
        recovery_wheel.wheel.y, recovery_wheel.wheel.mouse_x, recovery_wheel.wheel.mouse_y, true
    );
    require(
        match_zoom_target_ > failed_zoom_target,
        "the failed renderer trapped wheel zoom instead of allowing classic fallback"
    );
    orbit();
    snapshot();
    require(
        !live_renderer_failed() && live_renderer_active(),
        "a new camera gesture did not recover after GPU rejection"
    );
    for (int repeat = 0; repeat < 2; ++repeat)
        for (const float direction : {1.0F, -1.0F}) {
            reset_live_renderer();
            require(!live_renderer_failed(), "camera reset retained a sticky renderer failure");
            orbit();
            recovery_wheel.wheel.y = direction * 100.0F;
            require(
                live_renderer_take_event(recovery_wheel),
                "live camera did not accept the zoom-limit gesture"
            );
            const auto limit = direction > 0 ? most_match_zoom() : least_match_zoom();
            require(
                std::abs(match_zoom_ - limit) < 0.001F,
                "wheel gesture did not reach the configured zoom limit"
            );
            snapshot();
            require(!live_renderer_failed(), "a valid zoom limit rejected live scene geometry");
        }
    // The camera unlocked and as low as it goes, zoomed out as far as the
    // wheel goes over the middle of the map: the frame is drawn from that
    // camera, its angle, place and zoom, and the view never goes back, to
    // classic or anywhere else.
    {
        constexpr float low_yaw = 30.0F;
        constexpr float low_pitch = -53.0F;
        match_layout_ = lay_out_match(wide_width, wide_height);
        reset_live_renderer();
        require(turn_live_camera(low_yaw, low_pitch), "the low unlocked camera did not turn");
        SDL_Event out{};
        out.type = SDL_EVENT_MOUSE_WHEEL;
        out.wheel.y = -100.0F;
        out.wheel.mouse_x =
            static_cast<float>(match_layout_.left + match_layout_.battlefield_width() / 2);
        out.wheel.mouse_y =
            static_cast<float>(match_layout_.top + match_layout_.battlefield_height() / 2);
        require(
            live_renderer_take_event(out),
            "the low unlocked camera did not take the zoom-out gesture"
        );
        const float low_zoom = match_zoom_;
        place_match_view(
            selected_tnt_->attribute_width * map_cell / 2 -
                match_layout_.battlefield_width() / (2 * low_zoom),
            selected_tnt_->attribute_height * map_cell / 2 -
                match_layout_.battlefield_height() / (2 * low_zoom)
        );
        const auto low_view = match_view_place();
        snapshot();
        require(
            live_renderer_active() && !live_renderer_failed(),
            "the low view of the whole map went back to the classic view"
        );
        require(
            std::abs(match_zoom_ - least_match_zoom()) < 0.001F && match_zoom_ == low_zoom &&
                match_view_place() == low_view,
            "the low view of the whole map did not draw where it was zoomed out to"
        );
        require(live_renderer_vertex_count() != 0, "the low view of the whole map drew nothing");
        match_layout_ = recovery_layout;
    }
    reset_live_renderer();
    match_zoom_ = recovery_zoom;
    match_zoom_target_ = recovery_target;
    place_match_view(recovery_view[0], recovery_view[1]);
    orbit();
    snapshot();

    // Existing enemy units remain unpickable under fog, then become attack targets
    // when the game's own reveal command makes them visible.
    uint16_t enemy{};
    for (const auto& slot : match_->world().slots)
        if (slot.unit && slot.unit_index != 0 && slot.owner_index != match_local_player_ &&
            slot.record.type_index != 0) {
            enemy = slot.unit_index;
            break;
        }
    require(enemy != 0, "Skirmish has no enemy for attack picking");
    center_camera_on_unit(enemy);
    snapshot();
    if (!match_->unit_shown(match_view_player(), enemy))
        require(!live_unit_bounds(enemy), "an enemy under fog entered live picking geometry");
    if (!match_->unit_shown(match_view_player(), enemy))
        check_markers(commander, enemy);
    enter_console_check_line("+nowisee");
    require(
        match_->unit_shown(match_view_player(), enemy),
        "the reveal command did not expose the enemy"
    );
    snapshot();
    const auto enemy_bounds = live_unit_bounds(enemy);
    check_markers(enemy);
    require(enemy_bounds.has_value(), "a visible enemy has no live bounds");
    std::optional<std::array<float, 2>> enemy_pixel;
    for (int y = enemy_bounds->y1; y <= enemy_bounds->y2 && !enemy_pixel; ++y)
        for (int x = enemy_bounds->x1; x <= enemy_bounds->x2; ++x)
            if (live_unit_under(static_cast<float>(x), static_cast<float>(y)) == enemy) {
                enemy_pixel = std::array{static_cast<float>(x), static_cast<float>(y)};
                break;
            }
    require(enemy_pixel.has_value(), "the visible enemy model could not be picked");
    clear_local_selection();
    adopt_selection(commander);
    match_command_ = MatchCommand::attack;
    handle_match_left_click((*enemy_pixel)[0], (*enemy_pixel)[1], 1);
    require(hovered_match_unit_ == enemy, "the rotated attack click picked a different unit");
    require(
        match_->queue_records(commander, false, orders.data(), orders.size()) > 0 &&
            orders[0].target == enemy,
        "the rotated attack click did not queue the enemy target"
    );
    save_picture("attack-target.png", snapshot());
    require(match_timing_.tick == tick, "camera checks advanced the simulation");
    // Empty slots and the no-hover sentinel have no visibility bounds. Rebuilding
    // gameplay picking between advancing ticks must leave simulation faults clear.
    require(!live_unit_bounds(0), "the no-unit sentinel has projected bounds");
    bool checked_empty_slot{};
    for (const auto& slot : match_->world().slots)
        if (slot.unit_index != 0 && slot.record.type_index == 0) {
            require(!live_unit_bounds(slot.unit_index), "an unused unit slot has projected bounds");
            checked_empty_slot = true;
            break;
        }
    require(checked_empty_slot, "Skirmish has no unused slot for the visibility check");
    // Console terrain overlays must survive the replacement of the flat
    // battlefield with the live GPU frame and disappear when disabled.
    center_camera_on_unit(commander);
    const auto no_contour = snapshot();
    enter_console_check_line("+contour 3");
    const auto contoured = snapshot();
    require(contoured.rgb != no_contour.rgb, "+contour did not change the rotated terrain");
    save_picture("contour.png", contoured);
    enter_console_check_line("+contour 0");
    require(snapshot().rgb == no_contour.rgb, "disabling contour left marks in the rotated view");

    constexpr int advancing_frames = 8;
    hovered_match_unit_ = 0;
    for (int frame = 0; frame < advancing_frames; ++frame) {
        rebuild_on_screen_units();
        require(match_->fault() == nullptr, "live picking raised a simulation fault");
        step_match_simulation();
        snapshot();
    }
    require(match_timing_.tick == tick + advancing_frames, "the live match did not advance");
    // A real moving commander must occupy intermediate screen positions
    // between ticks, including the bounds used for selection and picking.
    match_->stop_orders(commander);
    (void)match_->issue_ground_move(commander, *destination, false);
    center_camera_on_unit(commander);
    bool moving{};
    constexpr int movement_start_ticks = 150;
    for (int frame = 0; frame < movement_start_ticks && !moving; ++frame) {
        const auto before = match_->world().record.units[commander].position;
        step_match_simulation();
        observe_match_tick(match_models(), *match_, draw_pool_.get());
        const auto after = match_->world().record.units[commander].position;
        moving = std::abs(after.x - before.x) >= 65536 || std::abs(after.z - before.z) >= 65536;
        require(match_->fault() == nullptr, "the moving commander raised a simulation fault");
    }
    require(moving, "the commander did not move for the interpolation check");
    snapshot();
    step_match_simulation();
    const auto sample_bounds = [&](float alpha, const char* name) {
        set_presentation_alpha(alpha);
        const auto picture = snapshot();
        const auto bounds = live_unit_bounds(commander);
        set_presentation_alpha(1.0F);
        require(bounds.has_value(), "the interpolated commander lost its picking bounds");
        save_picture(name, picture);
        return *bounds;
    };
    const auto from = sample_bounds(0.0F, "motion-start.png");
    const auto middle = sample_bounds(0.5F, "motion-half.png");
    const auto to = sample_bounds(1.0F, "motion-end.png");
    const int from_x = from.x1 + from.x2;
    const int from_y = from.y1 + from.y2;
    const int middle_x = middle.x1 + middle.x2;
    const int middle_y = middle.y1 + middle.y2;
    const int to_x = to.x1 + to.x2;
    const int to_y = to.y1 + to.y2;
    require(from_x != to_x || from_y != to_y, "the live commander snapped to one whole-tick pose");
    constexpr int midpoint_tolerance = 8;
    require(
        std::abs(2 * middle_x - from_x - to_x) <= midpoint_tolerance &&
            std::abs(2 * middle_y - from_y - to_y) <= midpoint_tolerance,
        "the live commander's half-tick bounds are not between its whole-tick bounds"
    );

    // Find an actual legal construction site and let the builder reach it.
    // This exercises construction and nanolathe rendering while simulation
    // and visibility advance, rather than injecting decorative particles.
    match_->stop_orders(commander);
    const auto solar = oa::sim::unit_spawn::find_type_index(spawn_type_names_, "ARMSOLAR");
    require(solar != 0 && solar < spawn_types_.size(), "the construction fixture lacks ARMSOLAR");
    const auto position = match_->world().record.units[commander].position;
    const int32_t cell_x = position.x >> 20;
    const int32_t cell_z = position.z >> 20;
    std::optional<PendingBuildSite> site;
    pending_build_type_ = solar;
    constexpr int nearest_site = 4;
    constexpr int farthest_site = 14;
    for (int ring = nearest_site; ring < farthest_site && !site; ++ring)
        for (int dz = -ring; dz <= ring && !site; dz += 2)
            for (int dx = -ring; dx <= ring && !site; dx += 2) {
                if (std::abs(dx) != ring && std::abs(dz) != ring)
                    continue;
                const auto& type = spawn_types_[solar];
                const oa::sim::ground_orders::Point point{
                    ((cell_x + dx) * 16 + type.footprint_x * 8) * 65536,
                    0,
                    ((cell_z + dz) * 16 + type.footprint_z * 8) * 65536
                };
                if (auto candidate = pending_build_site(point); candidate && candidate->legal)
                    site = candidate;
            }
    pending_build_type_ = 0;
    require(site.has_value(), "no legal construction site was available near the commander");
    (void)match_->issue_mobile_build(commander, solar, site->world, false);
    const auto shift_before_build = shift_held_by_check_;
    // A window of 1080 rows, where the card's bands are two pixels thick at zoom 1.
    const auto layout_before_build = match_layout_;
    match_layout_ = lay_out_match(tall_width, tall_height);
    center_camera_on_unit(commander);
    shift_held_by_check_ = false;
    const auto unqueued_picture = snapshot();
    shift_held_by_check_ = true;
    const auto queued_picture = snapshot();
    save_picture("build-queue.png", queued_picture);
    shift_held_by_check_ = shift_before_build;
    // With Shift held the queued building's box has two bands on each side, each as thick as
    // the card draws them (full_site_band_width), against each other, along every side of
    // the turned view: the colours of a selected unit's box cover about as many pixels as
    // the box's four sides and the band's thickness say, and not as many as one-pixel lines.
    {
        std::array<oa::sim::match_runtime::Match::OrderRecordView, 1> head{};
        require(
            match_->queue_records(commander, false, head.data(), head.size()) == 1,
            "the build order did not queue"
        );
        const auto& def = match_->state().unit_defs[solar];
        const auto corner = [&](int32_t x, int32_t z) {
            const auto frame_point = live_project_world(
                static_cast<float>(x) / 65536.0F,
                static_cast<float>(head[0].point[1]) / 65536.0F,
                static_cast<float>(z) / 65536.0F
            );
            return std::array<double, 2>{
                static_cast<double>(frame_point.x), static_cast<double>(frame_point.y)
            };
        };
        const int32_t box_left = head[0].point[0] + def.bounds_min_x;
        const int32_t box_right = head[0].point[0] + def.bounds_max_x;
        const int32_t box_top = head[0].point[2] + def.bounds_min_z;
        const int32_t box_bottom = head[0].point[2] + def.bounds_max_z;
        const auto top_left = corner(box_left, box_top);
        const auto top_right = corner(box_right, box_top);
        const auto bottom_left = corner(box_left, box_bottom);
        const double perimeter =
            2.0 * (std::hypot(top_right[0] - top_left[0], top_right[1] - top_left[1]) +
                   std::hypot(bottom_left[0] - top_left[0], bottom_left[1] - top_left[1]));
        const int band =
            full_site_band_width(build_site_outline_width(match_zoom()), match_layout_.height);
        const auto outer = ui_color_rgb(oa::ui::hud::kUiColorSiteOuterSelected);
        const auto inner = ui_color_rgb(oa::ui::hud::kUiColorSiteInnerSelected);
        require(
            queued_picture.width == unqueued_picture.width &&
                queued_picture.height == unqueued_picture.height,
            "Shift changed the size of the rotated battlefield"
        );
        double outer_pixels = 0.0;
        double inner_pixels = 0.0;
        for (std::size_t at = 0; at + 2 < queued_picture.rgb.size(); at += 3) {
            const std::array<uint8_t, 3> now{
                queued_picture.rgb[at], queued_picture.rgb[at + 1], queued_picture.rgb[at + 2]
            };
            const std::array<uint8_t, 3> before{
                unqueued_picture.rgb[at], unqueued_picture.rgb[at + 1], unqueued_picture.rgb[at + 2]
            };
            if (now == before)
                continue;
            outer_pixels += now == outer ? 1.0 : 0.0;
            inner_pixels += now == inner ? 1.0 : 0.0;
        }
        // A band of the thickness over every side covers about the side's length times it; the
        // lines the game draws would cover the half of that, at a thickness of 2.
        const double wanted = perimeter * band;
        const std::string drawn =
            "the rotated queued building's box has " + std::to_string(outer_pixels) +
            " outer and " + std::to_string(inner_pixels) + " inner pixels, not about " +
            std::to_string(wanted) + " of each for " + std::to_string(band) +
            "-pixel bands around " + std::to_string(perimeter) + " pixels of sides";
        require(
            outer_pixels >= wanted * 0.75 && outer_pixels <= wanted * 1.5 + 16.0 * band * band &&
                inner_pixels >= wanted * 0.75 && inner_pixels <= wanted * 1.5,
            drawn.c_str()
        );
        require(band >= 2, "the queued building's box was not checked at a band over one pixel");
    }
    match_layout_ = layout_before_build;
    snapshot();
    constexpr int construction_start_ticks = 300;
    bool building{};
    for (int frame = 0; frame < construction_start_ticks && !building; ++frame) {
        auto& player = match_->world().players[match_local_player_];
        player.metal = player.metal_cap;
        player.energy = player.energy_cap;
        step_match_simulation();
        require(match_->fault() == nullptr, "construction raised a simulation fault");
        building = match_->effects().nano.live != 0;
    }
    require(building, "the commander did not produce a nanolathe stream at its build site");
    center_camera_on_unit(commander);
    save_picture("construction-nanolathe.png", snapshot());
    require(
        live_renderer_nano_particle_count() != 0,
        "the live frame omitted active visible nanolathe particles"
    );
    require(
        live_renderer_emissive_vertex_count() != 0,
        "active construction and nanolathe particles produced no emissive geometry"
    );
    for (int frame = 0; frame < advancing_frames; ++frame) {
        rebuild_on_screen_units();
        step_match_simulation();
        snapshot();
    }
    require(!live_renderer_failed(), "the live frame failed during construction");
    // The same real sources must light both the classic battlefield and the
    // rotated view. Disabling their settings must leave composition inert.
    require(engine_settings_ != nullptr, "the effects check has no graphics settings");
    const auto saved_effect_settings = engine_settings_->current;
    for (const auto& slider : oa::ui::engine_settings::effect_sliders)
        require(
            oa::ui::engine_settings::default_effect_intensity(
                slider.percent, oa::ui::engine_settings::HardwareAcceleration::full
            ) != 0,
            "an effect is not on by default with Full acceleration"
        );
    const auto effects_enabled = [&](bool enabled) {
        auto& settings = engine_settings_->current;
        settings.weapon_lighting = enabled ? 100 : 0;
        settings.nanolathe_lighting = enabled ? 100 : 0;
        settings.wreck_glow = enabled ? 100 : 0;
        settings.heat_distortion = enabled ? 100 : 0;
    };
    const auto inspect_effect_views = [&](const char* name, renderer_effect_sources::Kind kind) {
        for (const bool live : {true, false}) {
            if (live && !live_renderer_active())
                orbit();
            if (!live)
                reset_live_renderer();
            effects_enabled(false);
            const auto plain = snapshot();
            auto disabled = plain;
            compose_match_effects(disabled, live);
            require(disabled.rgb == plain.rgb, "disabled effects changed battlefield pixels");
            auto& settings = engine_settings_->current;
            settings.weapon_lighting = kind == renderer_effect_sources::Kind::weapon ? 100 : 0;
            settings.nanolathe_lighting =
                kind == renderer_effect_sources::Kind::nanolathe ? 100 : 0;
            settings.wreck_glow = kind == renderer_effect_sources::Kind::wreck ? 100 : 0;
            settings.heat_distortion = 0;
            const auto lit = snapshot();
            const std::string effect_context = std::string(name) + (live ? " 3D" : " classic");
            require(
                lit.rgb != plain.rgb, (effect_context + " did not light the battlefield").c_str()
            );
            // Light alone only adds to the battlefield, which Full's effects
            // pass does without reading the world back.
            require(
                !match_effects_distort(),
                (effect_context + " counted light alone as heat distortion").c_str()
            );
            if (live) {
                std::vector<uint8_t> terrain_visibility;
                std::vector<float> terrain_depth;
                live_scene_visibility(terrain_visibility, terrain_depth, true);
                std::size_t lit_ground_pixels = 0;
                for (std::size_t pixel = 0; pixel < terrain_visibility.size(); ++pixel)
                    if (terrain_visibility[pixel] != 0 && pixel * 3 + 2 < lit.rgb.size() &&
                        (lit.rgb[pixel * 3] != plain.rgb[pixel * 3] ||
                         lit.rgb[pixel * 3 + 1] != plain.rgb[pixel * 3 + 1] ||
                         lit.rgb[pixel * 3 + 2] != plain.rgb[pixel * 3 + 2]))
                        ++lit_ground_pixels;
                require(
                    lit_ground_pixels != 0,
                    (effect_context + " did not spill light onto visible terrain").c_str()
                );
            }
            require(snapshot().rgb == lit.rgb, "same-tick effects changed on a repeated frame");
            auto& intensity =
                kind == renderer_effect_sources::Kind::weapon      ? settings.weapon_lighting
                : kind == renderer_effect_sources::Kind::nanolathe ? settings.nanolathe_lighting
                                                                   : settings.wreck_glow;
            intensity = 50;
            const auto subtle = snapshot();
            intensity = 200;
            const auto strong = snapshot();
            require(
                subtle.rgb != lit.rgb && strong.rgb != lit.rgb && subtle.rgb != strong.rgb,
                (effect_context + " ignored the effect intensity").c_str()
            );
            intensity = 100;
            const std::string stem = std::string(name) + (live ? "-3d" : "-classic");
            save_picture((stem + "-off.png").c_str(), plain);
            save_picture((stem + "-on.png").c_str(), lit);
            if (kind != renderer_effect_sources::Kind::nanolathe) {
                settings.heat_distortion = 100;
                require(
                    match_effects_distort(),
                    (effect_context + " did not count its heat distortion").c_str()
                );
                const auto shimmer = snapshot();
                require(
                    shimmer.rgb != lit.rgb,
                    (effect_context + " heat distortion did not change the battlefield").c_str()
                );
                require(
                    snapshot().rgb == shimmer.rgb, "paused heat distortion changed between frames"
                );
                save_picture((stem + "-heat.png").c_str(), shimmer);
            } else {
                // A nanolathe is never hot: its glow alone reaches the view
                // whatever Heat distortion is set to.
                settings.heat_distortion = 100;
                require(
                    !match_effects_distort(),
                    (effect_context + " counted the nanolathe glow as heat distortion").c_str()
                );
                settings.heat_distortion = 0;
            }
        }
    };
    const auto has_source = [&](renderer_effect_sources::Kind kind) {
        const auto sources = collect_match_effect_sources();
        return std::any_of(sources.begin(), sources.end(), [kind](const auto& source) {
            return source.kind == kind && (source.intensity > 0 || source.glow > 0);
        });
    };
    require(
        has_source(renderer_effect_sources::Kind::nanolathe), "construction has no light source"
    );
    inspect_effect_views("nanolathe-effects", renderer_effect_sources::Kind::nanolathe);

    // Capture the same real unit as construction replaces its open skeleton
    // with textured surfaces. Advance funded simulation rather than changing
    // the unit's canonical progress for the pictures.
    uint16_t construction_unit{};
    for (const auto& slot : match_->world().slots)
        if (slot.unit != nullptr && slot.record.type_index == solar &&
            slot.record.owner_index == match_local_player_ && slot.record.build_remaining > 0) {
            construction_unit = slot.unit_index;
            break;
        }
    require(construction_unit != 0, "the nanolathe fixture has no unfinished solar collector");
    if (!live_renderer_active())
        orbit();
    effects_enabled(true);
    save_picture("construction-early.png", snapshot());
    constexpr std::array progress_remaining{0.5F, 0.1F};
    constexpr std::array progress_names{"construction-middle.png", "construction-late.png"};
    constexpr int construction_finish_ticks = 3600;
    std::size_t stage{};
    for (int frame = 0; frame < construction_finish_ticks && stage < progress_remaining.size();
         ++frame) {
        auto& player = match_->world().players[match_local_player_];
        player.metal = player.metal_cap;
        player.energy = player.energy_cap;
        step_match_simulation();
        require(match_->fault() == nullptr, "staged construction raised a simulation fault");
        if (match_->world().slots[construction_unit].record.build_remaining <=
            progress_remaining[stage]) {
            save_picture(progress_names[stage], snapshot());
            ++stage;
        }
    }
    require(stage == progress_remaining.size(), "construction did not reach its detailed stage");

    // A factory's unfinished product is attached to its build piece. Its
    // geometry must reach the live scene independently of the factory image.
    const auto lab_type = oa::sim::unit_spawn::find_type_index(spawn_type_names_, "ARMLAB");
    const auto kbot_type = oa::sim::unit_spawn::find_type_index(spawn_type_names_, "ARMCK");
    require(lab_type != 0 && kbot_type != 0, "factory fixture lacks ARMLAB or ARMCK");
    auto* lab = place_finished_structure(lab_type, commander);
    require(lab != nullptr, "could not place the factory construction fixture");
    const uint16_t factory = lab->unit_index;
    match_->queue_factory_build(factory, kbot_type, 1);
    uint16_t factory_subject = 0;
    constexpr int factory_start_ticks = 1200;
    for (int frame = 0; frame < factory_start_ticks && !factory_subject; ++frame) {
        auto& player = match_->world().players[match_local_player_];
        player.metal = player.metal_cap;
        player.energy = player.energy_cap;
        step_match_simulation();
        require(match_->fault() == nullptr, "factory construction raised a simulation fault");
        for (const auto& slot : match_->world().slots)
            if (slot.unit && slot.record.type_index == kbot_type &&
                slot.record.attach_parent != 0 && slot.record.build_remaining > 0.1F &&
                slot.record.build_remaining < 0.95F)
                factory_subject = slot.unit_index;
    }
    require(factory_subject != 0, "factory did not begin its attached construction Kbot");
    center_camera_on_unit(factory);
    if (!live_renderer_active())
        orbit();
    save_picture("factory-nanoframe.png", snapshot());
    const auto& factory_draws = match_models().draws.models;
    const auto subject_draw =
        std::find_if(factory_draws.begin(), factory_draws.end(), [&](const ModelDraw& draw) {
            return draw.model.unit && draw.model.unit->id == factory_subject &&
                   draw.plan.linked.drawn;
        });
    require(
        subject_draw != factory_draws.end(),
        "live model plans omitted the factory's attached nanoframe"
    );
    require(
        subject_draw->shown_position.has_value() && !subject_draw->shown_vertices.empty(),
        "factory nanoframe omitted its prepared attachment pose"
    );
    require(
        subject_draw->model.unit->build_remaining > 0.0F &&
            subject_draw->model.unit->build_remaining < 1.0F,
        "factory nanoframe lost its actual construction progress"
    );
    require(
        live_unit_bounds(factory_subject).has_value(),
        "factory nanoframe produced no projected live geometry"
    );
    center_camera_on_unit(commander);

    // Fire the commander's real D-gun before spawning combat armies, so its
    // light-table flashes cannot be mistaken for a different weapon's blast.
    match_->stop_orders(commander);
    const auto gun_position = match_->world().record.units[commander].position;
    const int32_t toward_center =
        (gun_position.x >> 16) < static_cast<int32_t>(selected_tnt_->tile_width * 16U) ? 1 : -1;
    const oa::sim::ground_orders::Point gun_target{
        gun_position.x + toward_center * 120 * 65536, gun_position.y, gun_position.z
    };
    (void)match_->issue_attack_special(commander, gun_target, false);
    const auto gun_definition = match_->world().slots[commander].record.weapons[2].def;
    bool gun_fired{};
    bool gun_flash{};
    constexpr int gun_start_ticks = 300;
    for (int frame = 0; frame < gun_start_ticks && !gun_flash; ++frame) {
        auto& player = match_->world().players[match_local_player_];
        player.energy = player.energy_cap;
        step_match_simulation();
        require(match_->fault() == nullptr, "D-gun rendering raised a simulation fault");
        const auto& world = match_->state();
        for (int32_t shot = 0; shot < world.game.projectile_count; ++shot)
            gun_fired = gun_fired ||
                        (world.projectiles[shot].def == gun_definition &&
                         world.projectiles[shot].source == oa::oa_unit_ref_from_slot(commander));
        if (!gun_fired)
            continue;
        const auto picture = snapshot();
        const auto& models = match_models();
        WorldDrawList flashes;
        for (const auto& draw : models.draws.draws)
            if (draw.kind == WorldDrawKind::lit_sprite) {
                flashes.draws.push_back(
                    {WorldDrawKind::lit_sprite, static_cast<uint32_t>(flashes.sprites.size())}
                );
                flashes.sprites.push_back(models.draws.sprites[draw.index]);
            }
        if (flashes.sprites.empty())
            continue;
        renderer_live_scene::Inputs inputs;
        inputs.terrain = render_profile().terrain;
        inputs.palette = &match_palette_;
        inputs.gray_table = picture_colours(oa::present::PictureUse::terrain).gray;
        name_planned_frame(inputs, flashes, models.renderer);
        flashes.view.sea_level = 0;
        inputs.sight.mapping = false;
        inputs.sight.line_of_sight = false;
        inputs.left = inputs.top = std::numeric_limits<int32_t>::max();
        inputs.right = inputs.bottom = std::numeric_limits<int32_t>::min();
        for (const auto& sprite : flashes.sprites) {
            const auto& flash_frame = *sprite.frame;
            const int32_t left = flashes.view.camera_x + sprite.place.x - flash_frame.origin_x;
            const int32_t top = flashes.view.camera_y + sprite.place.y - flash_frame.origin_y;
            inputs.left = std::min(inputs.left, left);
            inputs.top = std::min(inputs.top, top);
            inputs.right = std::max(inputs.right, left + static_cast<int32_t>(flash_frame.width));
            inputs.bottom = std::max(inputs.bottom, top + static_cast<int32_t>(flash_frame.height));
        }
        renderer_live_scene::Scene flash_scene;
        std::string error;
        require(renderer_live_scene::build(inputs, flash_scene, error), error.c_str());
        require(
            flash_scene.vertices.size() > flash_scene.terrain_vertex_count,
            "D-gun flash emitted no terrain geometry"
        );
        const auto height_limits = std::minmax_element(
            selected_tnt_->attributes.begin(),
            selected_tnt_->attributes.end(),
            [](const auto& a, const auto& b) { return a.height < b.height; }
        );
        for (std::size_t vertex = flash_scene.terrain_vertex_count;
             vertex < flash_scene.vertices.size();
             ++vertex) {
            const float height = flash_scene.vertices[vertex].height;
            require(
                height >= height_limits.first->height &&
                    height <= height_limits.second->height + 0.1F,
                "D-gun light mask rose above or clipped beneath the terrain"
            );
        }
        save_picture("dgun-ground-flash.png", picture);
        gun_flash = true;
    }
    require(gun_fired && gun_flash, "the commander's D-gun produced no captured ground flash");
    match_->stop_orders(commander);

    // The installed units fire real weapons; record their live light sources
    // while the match advances without rendering every intervening tick.
    spawn_combat_armies(8);
    constexpr int combat_start_ticks = 300;
    bool projectile_light{};
    bool muzzle_light{};
    bool impact_light{};
    for (int frame = 0;
         frame < combat_start_ticks && !(projectile_light && muzzle_light && impact_light);
         ++frame) {
        step_match_simulation();
        require(match_->fault() == nullptr, "weapon effects raised a simulation fault");
        const auto sources = collect_match_effect_sources();
        bool projectile_now{};
        bool impact_now{};
        for (const auto& source : sources) {
            projectile_now =
                projectile_now || source.origin == renderer_effect_sources::Origin::projectile;
            impact_now = impact_now || source.origin == renderer_effect_sources::Origin::impact;
            muzzle_light = muzzle_light || source.origin == renderer_effect_sources::Origin::muzzle;
        }
        if (projectile_now && !projectile_light) {
            projectile_light = true;
            center_camera_on_unit(commander);
            inspect_effect_views("weapon-effects", renderer_effect_sources::Kind::weapon);
        }
        if (impact_now && !impact_light) {
            impact_light = true;
            center_camera_on_unit(commander);
            inspect_effect_views("impact-effects", renderer_effect_sources::Kind::weapon);
        }
    }
    require(projectile_light, "the combat fixture produced no projectile lighting");
    require(muzzle_light, "the combat fixture produced no muzzle lighting");
    require(impact_light, "the combat fixture produced no impact lighting");

    // A light final hit leaves a real tank wreck. Its visual heat must be
    // born hot, then cool as simulation time advances.
    const auto tank_type = oa::sim::unit_spawn::find_type_index(spawn_type_names_, "ARMSTUMP");
    require(tank_type != 0, "the wreck fixture lacks ARMSTUMP");
    const auto commander_position = match_->world().record.units[commander].position;
    oa::sim::unit_spawn::Request wreck_request;
    wreck_request.player = match_local_player_;
    wreck_request.type = tank_type;
    wreck_request.finished = true;
    wreck_request.state = kGroundOccupancyState;
    wreck_request.position = {
        static_cast<uint32_t>(commander_position.x + 96 * 65536),
        static_cast<uint32_t>(commander_position.y),
        static_cast<uint32_t>(commander_position.z)
    };
    auto* wreck_unit = match_->create(wreck_request);
    require(wreck_unit != nullptr && wreck_unit->unit != nullptr, "the wreck tank did not spawn");
    wreck_unit->unit->object_present = true;
    wreck_unit->unit->health = 1;
    wreck_unit->unit->previous_health_percent = 0;
    const auto wreck_slot = wreck_unit->unit_index;
    (void)collect_match_effect_sources();
    const auto wreck_count_before = match_->wrecks().size();
    const float wreck_x = static_cast<float>(wreck_request.position[0]) / 65536.0F;
    const float wreck_z = static_cast<float>(wreck_request.position[2]) / 65536.0F;
    const auto is_new_wreck = [&](const renderer_effect_sources::Source& source) {
        constexpr float wreck_position_tolerance = 32.0F;
        return source.kind == renderer_effect_sources::Kind::wreck &&
               std::abs(source.x - wreck_x) <= wreck_position_tolerance &&
               std::abs(source.z - wreck_z) <= wreck_position_tolerance;
    };
    match_->apply_damage_event(*wreck_unit, nullptr, 2, 1, 0);
    constexpr int wreck_start_ticks = 180;
    bool hot_wreck{};
    for (int frame = 0; frame < wreck_start_ticks && !hot_wreck; ++frame) {
        step_match_simulation();
        require(match_->fault() == nullptr, "wreck effects raised a simulation fault");
        const auto sources = collect_match_effect_sources();
        hot_wreck = match_->wrecks().size() > wreck_count_before &&
                    std::any_of(sources.begin(), sources.end(), is_new_wreck);
    }
    require(hot_wreck, "the destroyed tank produced no hot wreck source");
    check_markers(commander, wreck_slot, false);
    center_camera_on_unit(commander);
    inspect_effect_views("wreck-effects", renderer_effect_sources::Kind::wreck);
    const auto sources_before_cooling = collect_match_effect_sources();
    const auto hot =
        std::find_if(sources_before_cooling.begin(), sources_before_cooling.end(), is_new_wreck);
    require(hot != sources_before_cooling.end(), "the hot wreck disappeared before cooling");
    const auto tracked_wreck = *hot;
    constexpr int cooling_ticks = 30;
    for (int frame = 0; frame < cooling_ticks; ++frame) {
        step_match_simulation();
        (void)collect_match_effect_sources();
    }
    const auto cooled_sources = collect_match_effect_sources();
    const auto cooled =
        std::find_if(cooled_sources.begin(), cooled_sources.end(), [&](const auto& source) {
            return source.kind == renderer_effect_sources::Kind::wreck &&
                   source.x == tracked_wreck.x && source.z == tracked_wreck.z;
        });
    require(
        cooled != cooled_sources.end() && cooled->glow < tracked_wreck.glow &&
            cooled->heat < tracked_wreck.heat,
        "the same wreck did not cool as simulation time advanced"
    );
    // Photo mode turns and tilts within the same limits as Alt and a drag,
    // locked and unlocked, and the live renderer draws each. Leaving puts
    // back the classic orientation this section started from, after a reset,
    // and the turn the section opened on. It runs as the first match ends:
    // its far turned frames leave the ground's atlas packed from them, as a
    // far zoom in play does, and the frozen frames above would differ by a
    // few texels. The next match starts its scene afresh.
    {
        constexpr float locked_yaw = 45.0F;
        constexpr float locked_pitch = 20.0F;
        constexpr float classic_elevation = 63.4349488F;
        constexpr float lowest_pitch = 10.0F - classic_elevation;
        constexpr float highest_pitch = 85.0F - classic_elevation;
        constexpr float angle_slack = 0.05F;
        const auto near_angle = [](float got, float want) {
            return std::fabs(got - want) < angle_slack;
        };
        const auto saved_angles = live_camera_angles();
        const bool saved_unlocked = live_renderer_unlocked();

        // photo_turn reads Unlocked camera from the settings. Put back the
        // value this check found, including when a require fails.
        struct UnlockedSetting {
            Runtime& runtime;
            bool saved;

            UnlockedSetting(Runtime& host, bool found) : runtime(host), saved(found) {}

            ~UnlockedSetting() { runtime.engine_settings_->current.unlocked_camera = saved; }
        } unlocked_setting{*this, engine_settings_->current.unlocked_camera};

        engine_settings_->current.unlocked_camera = false;

        struct CameraRestore {
            Runtime& runtime;
            float yaw;
            float pitch;
            bool unlocked;

            CameraRestore(Runtime& host, float saved_yaw, float saved_pitch, bool saved_unlocked)
                : runtime(host), yaw(saved_yaw), pitch(saved_pitch), unlocked(saved_unlocked) {}

            ~CameraRestore() {
                runtime.leave_photo_mode();
                runtime.restore_live_camera(yaw, pitch, unlocked);
            }
        } camera_restore{*this, saved_angles[0], saved_angles[1], saved_unlocked};

        // A picture is held only in a match shared with other machines. The
        // skirmish reads as one while a step below holds a picture, and the
        // extension's own state comes back however the section ends.
        struct SharedMatch {
            Runtime& runtime;
            uint32_t (*state)(void*, const Runtime&);

            static uint32_t shared(void*, const Runtime&) {
                return extension_state::multiplayer | extension_state::shared_match;
            }

            explicit SharedMatch(Runtime& host) : runtime(host), state(host.extension_.state) {}

            SharedMatch(const SharedMatch&) = delete;
            SharedMatch& operator=(const SharedMatch&) = delete;

            void begin() { runtime.extension_.state = shared; }

            void end() { runtime.extension_.state = state; }

            ~SharedMatch() { end(); }
        } shared_match{*this};

        reset_live_renderer();
        require(enter_photo_mode(), "photo mode did not open");
        require(photo_turn_reason().empty(), "the turned view refused a photo turn");
        require(!live_renderer_unlocked(), "photo mode unlocked the camera");
        require(photo_turn(locked_yaw + 1.0F), "a locked turn was refused");
        require(near_angle(live_camera_angles()[0], locked_yaw), "yaw did not stop at 45");
        require(photo_turn(5.0F), "a turn at the limit was refused");
        require(near_angle(live_camera_angles()[0], locked_yaw), "yaw passed 45");
        require(photo_tilt(locked_pitch + 1.0F), "a locked tilt was refused");
        require(near_angle(live_camera_angles()[1], locked_pitch), "pitch did not stop at 20");
        require(
            photo_tilt(-2.0F * locked_pitch - 5.0F), "a tilt toward the other limit was refused"
        );
        require(near_angle(live_camera_angles()[1], -locked_pitch), "pitch did not stop at -20");
        require(photo_turn(-2.0F * locked_yaw - 5.0F), "a turn toward the other limit was refused");
        require(near_angle(live_camera_angles()[0], -locked_yaw), "yaw did not stop at -45");
        require(photo_turn(2.0F * locked_yaw), "the locked turn back was refused");
        require(photo_tilt(2.0F * locked_pitch), "the locked tilt back was refused");
        require(
            near_angle(live_camera_angles()[0], locked_yaw) &&
                near_angle(live_camera_angles()[1], locked_pitch),
            "the locked limits were not reached"
        );
        const auto draw_turned = [&](const char* what) {
            render_match_surface();
            require(live_renderer_active(), what);
            require(!live_renderer_failed(), "the live GPU frame failed");
            require(live_renderer_vertex_count() > 0, "the turned frame drew no battlefield");
            require(!full_frame_drawn(), "Full's classic view drew the turned frame");
        };
        draw_turned("the locked turn was not drawn by the turned view");
        // reset() leaves the camera locked. A turn reads the setting itself,
        // as a drag does, with no apply_live_camera_settings before it.
        reset_live_renderer();
        engine_settings_->current.unlocked_camera = true;
        require(photo_turn(100.0F), "an unlocked turn from the setting was refused");
        require(
            std::fabs(live_camera_angles()[0]) > locked_yaw,
            "Unlocked camera on still stopped the turn at 45"
        );
        engine_settings_->current.unlocked_camera = false;
        reset_live_renderer();
        require(photo_turn(100.0F), "a locked turn from the setting was refused");
        require(
            near_angle(live_camera_angles()[0], locked_yaw),
            "Unlocked camera off let the turn pass 45"
        );
        engine_settings_->current.unlocked_camera = true;
        apply_live_camera_settings(true, true);
        require(live_renderer_unlocked(), "the camera did not unlock");
        const float yaw_now = live_camera_angles()[0];
        require(photo_turn(180.0F - yaw_now), "an unlocked turn was refused");
        require(
            near_angle(std::fabs(live_camera_angles()[0]), 180.0F),
            "an unlocked turn stayed inside 45 degrees"
        );
        require(photo_turn(15.0F), "a further unlocked turn was refused");
        require(
            std::fabs(live_camera_angles()[0]) > locked_yaw + 1.0F,
            "an unlocked turn was held to 45 degrees"
        );
        require(
            photo_tilt(highest_pitch - live_camera_angles()[1] + 5.0F),
            "an unlocked tilt was refused"
        );
        require(
            near_angle(live_camera_angles()[1], highest_pitch), "pitch did not stop at 85 degrees"
        );
        draw_turned("the unlocked tilt was not drawn by the turned view");
        require(
            photo_tilt(lowest_pitch - live_camera_angles()[1] - 5.0F),
            "a tilt toward 10 degrees was refused"
        );
        require(
            near_angle(live_camera_angles()[1], lowest_pitch), "pitch did not stop at 10 degrees"
        );
        draw_turned("the low tilt was not drawn by the turned view");
        // The low tilt looks past the map from an edge. The pan is a moderate
        // turn, which still looks at the ground, at the whole map and at
        // eight times. It stays within the view's limits, the frame is still
        // drawn, and the tier does not change: a card refusal would drop Full.
        reset_live_renderer();
        require(photo_turn(20.0F) && photo_tilt(-8.0F), "the pan's turn was refused");
        require(live_renderer_active(), "the pan's turn did not turn the view");
        const bool tier_full = full_presentation();
        const auto hold_edge = [&](float zoom, int32_t way_x, int32_t way_z) {
            match_zoom_ = zoom;
            match_zoom_target_ = zoom;
            // The pan measures screen pixels through the frame's projection,
            // so the frame at this zoom is drawn before the view moves.
            render_match_surface();
            const std::string where = " at zoom " + std::to_string(zoom) + " toward " +
                                      std::to_string(way_x) + "," + std::to_string(way_z);
            require(
                live_renderer_active() && !live_renderer_failed(),
                ("the turned photo frame was not drawn" + where).c_str()
            );
            const int32_t before_x = match_camera_x_;
            const int32_t before_z = match_camera_z_;
            scroll_match_view(way_x, way_z, 1.0e7);
            require(
                match_camera_x_ != before_x || match_camera_z_ != before_z,
                ("the turned photo pan did not travel from " + std::to_string(before_x) + "," +
                 std::to_string(before_z) + where)
                    .c_str()
            );
            const std::array<int32_t, 2> limited = view_camera();
            require(
                match_camera_x_ == limited[0] && match_camera_z_ == limited[1],
                "the turned photo pan left the view's limits"
            );
            const int32_t stopped_x = match_camera_x_;
            const int32_t stopped_z = match_camera_z_;
            scroll_match_view(way_x, way_z, 1.0e7);
            require(
                match_camera_x_ == stopped_x && match_camera_z_ == stopped_z,
                "the turned photo pan did not stop at its limit"
            );
            render_match_surface();
            require(
                live_renderer_active(),
                ("the turned photo pan left the turned view" + where).c_str()
            );
            require(
                !live_renderer_failed(),
                ("the turned photo pan was refused by the card" + where).c_str()
            );
            require(
                full_presentation() == tier_full,
                ("the turned photo pan changed the tier" + where).c_str()
            );
        };
        const std::array<float, 2> photo_ends = photo_zoom_limits();
        const std::array<std::array<int32_t, 2>, 4> edges{{{-1, 0}, {1, 0}, {0, -1}, {0, 1}}};
        for (const float zoom : {photo_ends[0], photo_ends[1]})
            for (const auto& edge : edges)
                hold_edge(zoom, edge[0], edge[1]);
        // A zoom in from a corner of a view wider than the map pulls the
        // centre back within the closer view. The layout, the zoom and the
        // place come back for the held picture below.
        {
            const auto photo_layout = match_layout_;
            const auto photo_place = match_view_place();
            const auto photo_hold = view_hold_;
            const float photo_zoom = match_zoom_;
            const float photo_zoom_target = match_zoom_target_;
            const auto photo_focus = zoom_focus_;
            const auto photo_zoom_clock = zoom_clock_;
            const bool photo_zoom_clock_valid = zoom_clock_valid_;
            const auto photo_time = frame_time_ns_;
            const auto photo_wheel = zoom_wheel_;
            const auto [photo_map_w, photo_map_h] = shown_map_size();
            require(photo_map_w > 0 && photo_map_h > 0, "the photo corner has no map");
            match_layout_ = oa::ui::display_layout::make_battlefield_layout(
                photo_map_w + 480, photo_map_h + 480
            );
            const std::array<float, 2> photo_wide_ends = photo_zoom_limits();
            match_zoom_ = photo_wide_ends[0];
            match_zoom_target_ = photo_wide_ends[0];
            const auto photo_corner_held = view_within_limits(-1.0e9, -1.0e9);
            require(photo_corner_held.has_value(), "the photo corner has no limits");
            place_match_view((*photo_corner_held)[0], (*photo_corner_held)[1]);
            remember_placed_view((*photo_corner_held)[0], (*photo_corner_held)[1]);
            const auto photo_corner = match_view_place();
            const float photo_close =
                std::min(photo_wide_ends[1], std::max(photo_wide_ends[0] * 8.0F, 1.5F));
            match_zoom_ = photo_close;
            const auto photo_close_limits = view_within_limits(photo_corner[0], photo_corner[1]);
            match_zoom_ = photo_wide_ends[0];
            match_zoom_target_ = photo_wide_ends[0];
            remember_placed_view(photo_corner[0], photo_corner[1]);
            require(photo_close_limits.has_value(), "the closer photo zoom has no limits");
            require(
                std::abs(photo_corner[0] - (*photo_close_limits)[0]) >= 1.0 ||
                    std::abs(photo_corner[1] - (*photo_close_limits)[1]) >= 1.0,
                "the photo corner was already inside the closer zoom"
            );
            stop_match_tracking();
            for (int photo_zoom_step = 0; photo_zoom_step < 24; ++photo_zoom_step) {
                require(
                    zoom_match_from_key("camera.zoom-in-key"),
                    "the photo corner did not take a zoom key"
                );
                for (int photo_ease = 0; photo_ease < 6; ++photo_ease) {
                    frame_time_ns_ += 50'000'000ULL;
                    step_match_zoom();
                    const auto photo_at = match_view_place();
                    const auto photo_limited = view_within_limits(photo_at[0], photo_at[1]);
                    require(
                        photo_limited.has_value(), "a photo zoom in left the view without limits"
                    );
                    require(
                        std::abs(photo_at[0] - (*photo_limited)[0]) < 1.0 &&
                            std::abs(photo_at[1] - (*photo_limited)[1]) < 1.0,
                        "a photo zoom in from the corner left the turned view's limits"
                    );
                }
            }
            require(
                match_zoom_ > photo_wide_ends[0] * 2.0F, "the photo corner zoom did not come in"
            );
            const auto photo_pulled = match_view_place();
            require(
                std::abs(photo_pulled[0] - photo_corner[0]) >= 1.0 ||
                    std::abs(photo_pulled[1] - photo_corner[1]) >= 1.0,
                "a photo zoom in from the corner did not pull the view back"
            );
            match_layout_ = photo_layout;
            match_zoom_ = photo_zoom;
            match_zoom_target_ = photo_zoom_target;
            zoom_focus_ = photo_focus;
            zoom_clock_ = photo_zoom_clock;
            zoom_clock_valid_ = photo_zoom_clock_valid;
            frame_time_ns_ = photo_time;
            zoom_wheel_ = photo_wheel;
            place_match_view(photo_place[0], photo_place[1]);
            view_hold_ = photo_hold;
        }
        // A picture held in the turned view keeps its camera. A turn, a tilt,
        // the wheel and the zoom keys are refused, a frame drawn under the
        // hold moves nothing, and letting go gives back that same camera.
        {
            match_zoom_ = photo_ends[0];
            match_zoom_target_ = photo_ends[0];
            render_match_surface();
            require(
                live_renderer_active() && !live_renderer_failed(),
                "the turned whole map was not drawn before the hold"
            );
            const std::array<float, 2> held_angles = live_camera_angles();
            const int32_t held_x = match_camera_x_;
            const int32_t held_z = match_camera_z_;
            const auto camera_kept = [&] {
                return live_camera_angles() == held_angles && match_camera_x_ == held_x &&
                       match_camera_z_ == held_z && match_zoom_ == photo_ends[0] &&
                       match_zoom_target_ == photo_ends[0];
            };
            shared_match.begin();
            require(photo_hold_picture(), "the turned view did not hold the picture");
            require(photo_picture_held(), "the turned view's picture is not held");
            require(!photo_turn(15.0F), "a held picture accepted a turn");
            require(!photo_tilt(-5.0F), "a held picture accepted a tilt");
            handle_match_zoom(
                1.0F,
                static_cast<float>(match_layout_.left + match_layout_.battlefield_width() / 2),
                static_cast<float>(match_layout_.top + match_layout_.battlefield_height() / 2),
                false
            );
            require(
                zoom_match_from_key("camera.zoom-in-key"), "the held picture let the zoom key go"
            );
            require(camera_kept(), "a turn, a tilt or a zoom moved the held picture");
            render_match_surface();
            require(camera_kept(), "a frame drawn under the hold moved the held picture");
            require(photo_hold_picture(), "the held picture was not let go");
            shared_match.end();
            require(!photo_picture_held(), "the turned view's picture stayed held");
            require(camera_kept(), "letting go did not give back the turned camera");
        }
        // Classic view while the zoom is the whole map. The check's window
        // can fit that map above Full's floor, so the frame is 320 by 240,
        // where this map's whole view lies past the floor. The preferences
        // keep the match below Full, and the headless flag blocks the card,
        // so this one frame stands Full up as the classic capture does and
        // puts it back. The zoom goes to Full's floor before the frame is
        // drawn, and Full draws it.
        match_layout_ = oa::ui::display_layout::make_battlefield_layout(320, 240);
        const float whole_map = photo_zoom_limits()[0];
        require(
            whole_map < kMinFullBattlefieldZoom,
            (std::string("the whole map is not past Full's floor (") + std::to_string(whole_map) +
             ")")
                .c_str()
        );
        // First the turned whole map at this size is held. Under Full, a
        // failed turned frame leaves the view classic below the floor; the
        // held picture keeps its zoom until it is let go.
        match_zoom_ = whole_map;
        match_zoom_target_ = whole_map;
        render_match_surface();
        require(
            live_renderer_active() && !live_renderer_failed(),
            "the turned whole map was not drawn at 320 by 240"
        );
        const std::array<float, 2> turned_angles = live_camera_angles();
        shared_match.begin();
        require(photo_hold_picture(), "the turned whole map was not held");
        const bool was_headless = options_.headless_check;
        const bool was_accelerated = accelerated_.on;
        const auto saved_rung = accelerated_.rung;
        const auto saved_texture_limit = accelerated_.texture_limit;
        const bool was_layers = match_use_layers_;
        SDL_Surface* full_canvas =
            SDL_CreateSurface(match_layout_.width, match_layout_.height, SDL_PIXELFORMAT_XRGB8888);
        require(full_canvas != nullptr, "the Full canvas allocation failed");
        sdl_.renderer = SDL_CreateSoftwareRenderer(full_canvas);
        if (sdl_.renderer == nullptr) {
            SDL_DestroySurface(full_canvas);
            require(false, "the windowless Full renderer failed");
        }
        bool full_released = false;
        const auto release_full = [&] {
            if (full_released)
                return;
            full_released = true;
            set_full_presentation(false);
            free_accelerated_presentation();
            destroy_match_layer_textures();
            accelerated_.on = was_accelerated;
            accelerated_.rung = saved_rung;
            accelerated_.texture_limit = saved_texture_limit;
            match_use_layers_ = was_layers;
            if (sdl_.renderer != nullptr) {
                SDL_DestroyRenderer(sdl_.renderer);
                sdl_.renderer = nullptr;
            }
            if (full_canvas != nullptr) {
                SDL_DestroySurface(full_canvas);
                full_canvas = nullptr;
            }
            options_.headless_check = was_headless;
        };
        try {
            options_.headless_check = false;
            switch_accelerated_presentation(true, saved_rung);
            set_full_presentation(true);
            require(full_presentation(), "Full did not come on for the classic frame");
            require(live_renderer_active(), "standing Full up ended the turned view");
            reset_live_renderer();
            render_match_surface();
            require(
                match_zoom_ == whole_map && match_zoom_target_ == whole_map,
                "the held picture's zoom was moved to Full's floor"
            );
            require(photo_hold_picture(), "the held whole map was not let go");
            shared_match.end();
            require(
                match_zoom_ == whole_map && match_zoom_target_ == whole_map &&
                    live_camera_angles() == turned_angles,
                "letting go did not give back the turned whole map"
            );
            match_zoom_ = whole_map;
            match_zoom_target_ = whole_map;
            reset_live_renderer();
            render_match_surface();
            require(full_frame_drawn(), "Full did not draw the frame under its floor");
            require(!far_view_frame(), "the processor drew Full's frame under its floor");
            require(!live_renderer_active(), "the turned view stayed up after Classic view");
            require(
                match_zoom_ == kMinFullBattlefieldZoom &&
                    match_zoom_target_ == kMinFullBattlefieldZoom,
                "the zoom did not reach Full's floor in that frame"
            );
            release_full();
        } catch (...) {
            release_full();
            throw;
        }
        leave_photo_mode();
        require(!photo_mode(), "leaving did not end photo mode");
        require(
            near_angle(live_camera_angles()[0], 0.0F) && near_angle(live_camera_angles()[1], 0.0F),
            "leaving did not put the classic orientation back"
        );
        require(!photo_turn(12.0F) && !photo_tilt(12.0F), "a turn outside photo mode was accepted");
        require(photo_turn_reason().empty(), "a reason was given with photo mode closed");
        require(
            near_angle(live_camera_angles()[0], 0.0F) && near_angle(live_camera_angles()[1], 0.0F),
            "a refused turn moved the camera"
        );
    }
    engine_settings_->current = saved_effect_settings;
    reset_live_renderer();
    return_to_skirmish_menu();
    // Installed coast terrain exercises water boundaries and actual naval models.
    skirmish_settings_.map_name = "Coast to Coast";
    require(select_map("Coast to Coast"), "the water fixture map is missing");
    state_.player_count = 2;
    exercise_click(skirmish::resource_name(skirmish::Button::start));
    require(match_ && selected_tnt_, "the water Skirmish did not start");
    enter_console_check_line("+nowisee");
    clear_local_selection();
    const auto& water_map = *selected_tnt_;
    constexpr int cell_edge = 16;
    constexpr int minimum_depth = 32;
    constexpr int shore_distance_cells = 16;
    constexpr int submarine_offset_cells = 6;
    int water_x = -1;
    int water_z = -1;
    const auto sea = static_cast<int>(water_map.sea_level);
    for (int water_row = shore_distance_cells;
         water_x < 0 &&
         water_row + shore_distance_cells < static_cast<int>(water_map.attribute_height);
         ++water_row) {
        for (int water_column = shore_distance_cells;
             water_column + shore_distance_cells < static_cast<int>(water_map.attribute_width);
             ++water_column) {
            const auto height_at = [&](int x, int z) {
                return static_cast<int>(
                    water_map
                        .attributes[static_cast<std::size_t>(z) * water_map.attribute_width + x]
                        .height
                );
            };
            if (height_at(water_column, water_row) > sea - minimum_depth ||
                height_at(water_column + submarine_offset_cells, water_row) > sea - minimum_depth)
                continue;
            if (height_at(water_column + shore_distance_cells, water_row) < sea &&
                height_at(water_column - shore_distance_cells, water_row) < sea &&
                height_at(water_column, water_row + shore_distance_cells) < sea &&
                height_at(water_column, water_row - shore_distance_cells) < sea)
                continue;
            water_x = water_column * cell_edge;
            water_z = water_row * cell_edge;
            break;
        }
    }
    require(water_x >= 0, "the installed map has no deep water near a shore");
    const auto place_naval = [&](const char* name, int x_offset, int height, bool enemy = false) {
        oa::sim::unit_spawn::Request request;
        request.player = enemy ? (match_local_player_ == 0 ? 1 : 0) : match_local_player_;
        request.type = oa::sim::unit_spawn::find_type_index(spawn_type_names_, name);
        require(request.type != 0, "the water fixture naval type is missing");
        request.finished = true;
        request.state = kGroundOccupancyState;
        request.position = {
            static_cast<uint32_t>((water_x + x_offset) * 65536),
            static_cast<uint32_t>(height * 65536),
            static_cast<uint32_t>(water_z * 65536)
        };
        auto* placed = match_->create(request);
        require(placed && placed->unit, "a naval fixture unit did not spawn");
        placed->unit->object_present = true;
        return placed->unit_index;
    };
    const auto battleship = place_naval("ARMBATS", 0, sea);
    const auto submarine =
        place_naval("ARMSUB", submarine_offset_cells * cell_edge, sea - minimum_depth / 2);
    require(
        match_->world().record.units[submarine].position.y < sea * 65536,
        "the submarine fixture is not submerged"
    );
    match_layout_ = lay_out_match(1280, 800);
    match_zoom_ = match_zoom_target_ = 1.0F;
    center_camera_on_unit(battleship);
    orbit();
    const auto water_settings_saved = engine_settings_->current;
    const auto water_level = [&](uint32_t level) {
        auto& settings = engine_settings_->current;
        settings.water_ripples = settings.coastal_waves = settings.underwater_shimmer =
            settings.naval_reflections = level;
    };
    water_level(0);
    const auto water_plain = snapshot();
    const auto* naval_draws = drawn_match_models();
    require(naval_draws != nullptr, "the water fixture has no world draws");
    const auto submerged_draw = std::find_if(
        naval_draws->draws.models.begin(), naval_draws->draws.models.end(), [&](const auto& draw) {
            return draw.model.unit && draw.model.unit->id == submarine;
        }
    );
    require(submerged_draw != naval_draws->draws.models.end(), "the submarine is not drawn");
    const auto sub_position =
        submerged_draw->shown_position.value_or(submerged_draw->model.unit->position);
    int32_t sub_bottom = std::numeric_limits<int32_t>::max();
    int32_t sub_top = std::numeric_limits<int32_t>::min();
    std::size_t sub_pieces{};
    const auto sub_geometry = submerged_draw->model.instance->pieces();
    for (std::size_t piece = 0; piece < sub_geometry.size(); ++piece) {
        const auto& points = piece < submerged_draw->shown_vertices.size()
                                 ? submerged_draw->shown_vertices[piece]
                                 : sub_geometry[piece].transformed_vertices;
        if (!points.empty())
            ++sub_pieces;
        for (const auto& point : points) {
            sub_bottom = std::min(sub_bottom, sub_position.y + point.y);
            sub_top = std::max(sub_top, sub_position.y + point.y);
        }
    }
    const auto sub_floor = match_->map_height(sub_position.x, sub_position.z);
    std::cout << "water submarine: pieces=" << sub_pieces << " bottom=" << sub_bottom / 65536.0F
              << " top=" << sub_top / 65536.0F << " seabed=" << sub_floor << " sea=" << sea << '\n';
    require(
        sub_pieces > 1 && sub_top < sea * 65536 && sub_bottom >= sub_floor * 65536,
        "the multi-piece submarine is not wholly between seabed and waterline"
    );
    save_picture("water-disabled.png", water_plain);
    require(snapshot().rgb == water_plain.rgb, "disabled water changed a frozen frame");
    const std::array<const char*, 4> water_names{
        "water-ripples.png", "water-coast.png", "water-submerged.png", "water-reflections.png"
    };
    for (std::size_t effect = 0; effect < water_names.size(); ++effect) {
        water_level(0);
        auto& settings = engine_settings_->current;
        const std::array<uint32_t*, 4> levels{
            &settings.water_ripples,
            &settings.coastal_waves,
            &settings.underwater_shimmer,
            &settings.naval_reflections
        };
        *levels[effect] = 100;
        const auto picture = snapshot();
        require(!live_renderer_failed(), "the water GPU frame failed");
        require(picture.rgb != water_plain.rgb, water_names[effect]);
        require(snapshot().rgb == picture.rgb, "paused water effects changed between frames");
        save_picture(water_names[effect], picture);
    }
    // Timings include CPU preparation and synchronous GPU readback. Each
    // sample draws one ordinary frame, without a vertex-storage reference.
    // They are diagnostic costs, not the displayed game's frame rate.
    constexpr std::size_t timing_samples = 7;
    for (const float zoom : {1.0F, 0.25F}) {
        match_zoom_ = match_zoom_target_ = zoom;
        center_camera_on_unit(battleship);
        std::size_t disabled_water_vertices{};
        renderer::Surface disabled_water_picture;
        for (const uint32_t level : {0U, 100U}) {
            water_level(level);
            const auto water_picture = snapshot(false);
            if (level == 0) {
                disabled_water_vertices = live_renderer_vertex_count();
                disabled_water_picture = water_picture;
            } else if (zoom == 0.25F) {
                require(
                    live_renderer_vertex_count() == disabled_water_vertices,
                    "distant water effects added imperceptible geometry"
                );
                require(
                    water_picture.rgb == disabled_water_picture.rgb,
                    "distant water effects did not fade completely"
                );
            }
            std::array<double, timing_samples> timings{};
            for (auto& elapsed : timings) {
                const auto begin = std::chrono::steady_clock::now();
                snapshot(false);
                elapsed = std::chrono::duration<double, std::milli>(
                              std::chrono::steady_clock::now() - begin
                )
                              .count();
            }
            std::sort(timings.begin(), timings.end());
            std::cout << "water diagnostic: zoom=" << zoom << " intensity=" << level
                      << " median render/readback ms=" << timings[timing_samples / 2]
                      << " vertices=" << live_renderer_vertex_count() << '\n';
        }
        save_picture(zoom == 1.0F ? "water-all.png" : "water-distant.png", snapshot(false));
    }
    if (!options_.snapshot.empty()) {
        // Canonical wind changes must not turn or restart stable map water flow.
        // The following motion sequence advances continuously without resetting it.
        const auto capture_flow = [&](const char* backend, const auto& picture) {
            auto& game = match_->state().game;
            const auto saved_vector = game.wind_vector;
            const auto saved_factor = game.wind_factor;
            water_level(100);
            const auto still = picture();
            for (int direction = 0; direction < 4; ++direction) {
                game.wind_vector =
                    direction == 0
                        ? oa::FixedVec3{}
                        : oa::FixedVec3{direction == 2 ? 0 : 10000, 0, direction == 2 ? -10000 : 0};
                game.wind_factor = direction == 0 ? 0 : (direction == 3 ? 1.0F : 0.5F);
                require(
                    picture().rgb == still.rgb,
                    "canonical wind changed stable map water flow at a frozen tick"
                );
            }
            game.wind_vector = saved_vector;
            game.wind_factor = saved_factor;
            save_picture((std::string(backend) + "-flow-start.png").c_str(), still);
            for (int frame = 0; frame < 60; ++frame) {
                for (int tick = 0; tick < 2; ++tick)
                    step_match_simulation();
                const auto name = std::string(backend) + "-flow-motion-" + (frame < 10 ? "0" : "") +
                                  std::to_string(frame) + ".png";
                save_picture(name.c_str(), picture());
            }
        };
        match_zoom_ = match_zoom_target_ = 1.0F;
        water_level(100);
        constexpr int wreck_offset = -96;
        const auto wreck_floor = match_->map_height(
            static_cast<uint32_t>((water_x + wreck_offset) * 65536),
            static_cast<uint32_t>(water_z * 65536)
        );
        const auto sunk_tank = place_naval("ARMSTUMP", wreck_offset, wreck_floor);
        auto& sunk = match_->world().slots[sunk_tank];
        sunk.unit->health = 1;
        sunk.unit->previous_health_percent = 0;
        const auto water_wreck_count = match_->wrecks().size();
        match_->apply_damage_event(sunk, nullptr, 2, 1, 0);
        constexpr int wreck_wait_ticks = 180;
        for (int elapsed = 0;
             elapsed < wreck_wait_ticks && match_->wrecks().size() == water_wreck_count;
             ++elapsed)
            step_match_simulation();
        require(
            match_->wrecks().size() > water_wreck_count,
            "the underwater capture did not produce a wreck"
        );
        const auto enemy_ship = place_naval("CORROY", 320, sea, true);
        constexpr int shot_offset = 240;
        constexpr int shot_z_offset = -128;
        const oa::sim::ground_orders::Point water_aim{
            (water_x + shot_offset) * 65536, sea * 65536, (water_z + shot_z_offset) * 65536
        };
        require(
            match_->issue_attack_ground(battleship, water_aim, false) != nullptr,
            "the battleship did not accept an attack-water order"
        );
        constexpr int aim_warmup_ticks = 90;
        for (int frame = 0; frame < aim_warmup_ticks; ++frame)
            step_match_simulation();
        bool saw_firing{};
        bool saw_water_hit{};
        bool saw_target_hit{};
        constexpr int animation_frames = 120;
        constexpr int ticks_per_animation_frame = 2;
        for (int frame = 0; frame < animation_frames; ++frame) {
            // Keep the target available for several real volleys in this capture.
            match_->world().slots[enemy_ship].unit->health = 30000;
            if (frame == 45)
                require(
                    match_->issue_attack(battleship, enemy_ship, false),
                    "the battleship did not accept an attack-ship order"
                );
            if (frame == animation_frames / 2)
                orbit();
            for (int step = 0; step < ticks_per_animation_frame; ++step)
                step_match_simulation();
            require(!match_->fault(), "the water animation raised a simulation fault");
            center_camera_on_unit(battleship);
            const auto name = std::string("water-animation-") + (frame < 10 ? "0" : "") +
                              std::to_string(frame) + ".png";
            save_picture(name.c_str(), snapshot());
            for (const auto& disturbance : water_disturbances()) {
                saw_firing |= disturbance.kind == renderer_water::Kind::firing;
                saw_water_hit |= disturbance.kind == renderer_water::Kind::water_impact;
                saw_target_hit |= disturbance.kind == renderer_water::Kind::hit;
            }
        }
        capture_flow("live-metal", snapshot);
        match_zoom_ = match_zoom_target_ = 2.0F;
        center_camera_on_unit(submarine);
        for (int angle = 0; angle < 2; ++angle) {
            const auto prefix = "water-sub-close-" + std::to_string(angle);
            water_level(0);
            save_picture((prefix + "-off.png").c_str(), snapshot());
            water_level(100);
            save_picture((prefix + "-on.png").c_str(), snapshot());
            orbit();
        }
        // Render actual planned models through the production GPU backend with
        // explicit camera matrices, including the exact default orientation.
        // Isolated draw lists make the hull and shadow masks independent of
        // the reflection/shadow algorithms being checked.
        const auto aircraft = place_naval("ARMBRAWL", 0, sea);
        const auto water_commander = place_naval("ARMCOM", 160, sea - 24);
        const auto shipyard = place_naval("ARMSY", 224, sea - 24);
        snapshot();
        const auto& planned = match_models();
        const auto model_for = [&](uint16_t unit) {
            const auto found = std::find_if(
                planned.draws.models.begin(), planned.draws.models.end(), [&](const auto& draw) {
                    return draw.model.unit && draw.model.unit->id == unit;
                }
            );
            require(found != planned.draws.models.end(), "the GPU fixture model is missing");
            auto model = *found;
            // This fixture retains the draw while changing unit positions;
            // own the posed geometry instead of borrowing the live instance.
            if (model.shown_vertices.empty())
                for (const auto& piece : model.model.instance->pieces())
                    model.shown_vertices.push_back(piece.transformed_vertices);
            return model;
        };
        const auto boat_model = model_for(battleship);
        const auto aircraft_model = model_for(aircraft);
        auto commander_water_model = model_for(water_commander);
        auto shipyard_water_model = model_for(shipyard);
        const auto half_submerge = [&](auto& model) {
            int32_t low = std::numeric_limits<int32_t>::max();
            int32_t high = std::numeric_limits<int32_t>::min();
            for (const auto& piece : model.shown_vertices)
                for (const auto& vertex : piece) {
                    low = std::min(low, vertex.y);
                    high = std::max(high, vertex.y);
                }
            require(low < high, "the waterline fixture has no vertical model extent");
            auto position = model.shown_position.value_or(model.model.unit->position);
            position.y = sea * 65536 - (low + high) / 2;
            model.shown_position = position;
            match_->world().record.units[model.model.unit->id].position.y = position.y;
            std::cout << "controlled waterline model: unit=" << model.model.unit->id
                      << " below=" << (position.y + low) / 65536.0F
                      << " above=" << (position.y + high) / 65536.0F << " sea=" << sea << '\n';
            return position.y;
        };
        const auto commander_water_height = half_submerge(commander_water_model);
        const auto shipyard_water_height = half_submerge(shipyard_water_model);
        renderer_live_scene::Scene diagnostic_scene;
        renderer_live_gpu::Context diagnostic_gpu;
        constexpr uint32_t diagnostic_width = 800;
        constexpr uint32_t diagnostic_height = 600;
        constexpr float diagnostic_zoom = 2;
        const std::array<renderer_live_camera::State, 3> diagnostic_angles{
            {{}, {18, 12}, {38, -18}}
        };
        // New unit shadows for the diagnostic draws; the aircraft's proof
        // draws its shadow both ways.
        bool diagnostic_new_shadows = true;
        const auto render_diagnostic = [&](WorldDrawList& draws,
                                           const renderer_live_camera::State& camera,
                                           float x,
                                           float height,
                                           float z,
                                           bool reflections,
                                           float shimmer = 0.0F,
                                           bool dry_triangles_only = false) {
            renderer_live_camera::Matrix projection{};
            require(
                renderer_live_camera::projection(
                    camera,
                    {x,
                     height,
                     z,
                     diagnostic_width / 2.0F,
                     diagnostic_height / 2.0F,
                     diagnostic_zoom},
                    projection
                ),
                "the diagnostic camera is invalid"
            );
            const MapTerrain water_terrain(water_map);
            renderer_live_scene::Inputs inputs{};
            inputs.terrain = &water_terrain.source();
            inputs.palette = &match_palette_;
            inputs.gray_table = picture_colours(oa::present::PictureUse::terrain).gray;
            name_planned_frame(inputs, draws, planned.renderer);
            describe_meshes(draws, planned.renderer);
            draws.view.sea_level = sea;
            inputs.shade_table = planned.display.shade;
            inputs.detail_scale = diagnostic_zoom;
            inputs.clip_projection = projection;
            inputs.clip_width = diagnostic_width;
            inputs.clip_height = diagnostic_height;
            inputs.view_direction = {projection[8], projection[9], projection[10]};
            inputs.sight.mapping = false;
            inputs.sight.line_of_sight = false;
            inputs.tick = match_->simulation().tick;
            inputs.water.sea_level = static_cast<float>(sea);
            inputs.water.seconds = inputs.tick / 30.0F;
            inputs.water.reflections = reflections ? 1.0F : 0.0F;
            inputs.water.shimmer = shimmer;
            inputs.new_unit_shadows = diagnostic_new_shadows;
            renderer_live_camera::TerrainBounds bounds{};
            require(
                renderer_live_camera::visible_terrain_bounds(
                    projection, diagnostic_width, diagnostic_height, 32, bounds
                ),
                "the diagnostic terrain bounds are invalid"
            );
            inputs.left = std::max(0, static_cast<int>(std::floor(bounds.min_x)));
            inputs.top = std::max(0, static_cast<int>(std::floor(bounds.min_y)));
            inputs.right = std::min(
                static_cast<int>(water_map.attribute_width) * cell_edge,
                static_cast<int>(std::ceil(bounds.max_x))
            );
            inputs.bottom = std::min(
                static_cast<int>(water_map.attribute_height) * cell_edge,
                static_cast<int>(std::ceil(bounds.max_y))
            );
            std::string error;
            require(renderer_live_scene::build(inputs, diagnostic_scene, error), error.c_str());
            if (dry_triangles_only) {
                std::vector<renderer_live_gpu::Vertex> dry;
                for (std::size_t i = 0; i + 2 < diagnostic_scene.vertices.size(); i += 3)
                    if (diagnostic_scene.vertices[i].height > sea + 1 &&
                        diagnostic_scene.vertices[i + 1].height > sea + 1 &&
                        diagnostic_scene.vertices[i + 2].height > sea + 1)
                        dry.insert(
                            dry.end(),
                            diagnostic_scene.vertices.begin() + i,
                            diagnostic_scene.vertices.begin() + i + 3
                        );
                // Ground at most a step above the sea may leave no triangle
                // dry: the picture is then the empty frame, which one
                // triangle of no area draws, as the card draws no empty list.
                if (dry.empty() && !diagnostic_scene.vertices.empty())
                    dry.assign(3, diagnostic_scene.vertices.front());
                diagnostic_scene.vertices = std::move(dry);
            }
            std::vector<uint8_t> rgba;
            require(
                renderer_live_gpu::render(
                    diagnostic_gpu,
                    diagnostic_scene.vertices,
                    diagnostic_scene.texture_rgba,
                    diagnostic_scene.texture_width,
                    diagnostic_scene.texture_height,
                    diagnostic_scene.texture_revision,
                    diagnostic_width,
                    diagnostic_height,
                    projection,
                    rgba,
                    error,
                    1,
                    &diagnostic_scene.atlas_update,
                    &inputs.water
                ) == renderer_live_gpu::Result::success,
                error.c_str()
            );
            renderer::Surface picture;
            picture.width = diagnostic_width;
            picture.height = diagnostic_height;
            picture.rgb.resize(static_cast<std::size_t>(diagnostic_width) * diagnostic_height * 3);
            for (std::size_t pixel = 0; pixel < picture.rgb.size() / 3; ++pixel)
                std::copy_n(rgba.data() + pixel * 4, 3, picture.rgb.data() + pixel * 3);
            return picture;
        };
        const auto differs = [](const renderer::Surface& a,
                                const renderer::Surface& b,
                                std::size_t pixel) {
            return !std::equal(
                a.rgb.begin() + pixel * 3, a.rgb.begin() + pixel * 3 + 3, b.rgb.begin() + pixel * 3
            );
        };
        const auto boat_position =
            boat_model.shown_position.value_or(boat_model.model.unit->position);
        for (std::size_t angle = 0; angle < diagnostic_angles.size(); ++angle) {
            WorldDrawList draws;
            draws.shadow_level = 0;
            const auto empty = render_diagnostic(
                draws,
                diagnostic_angles[angle],
                boat_position.x / 65536.0F,
                static_cast<float>(sea),
                boat_position.z / 65536.0F,
                false
            );
            draws.models.push_back(boat_model);
            const auto plain = render_diagnostic(
                draws,
                diagnostic_angles[angle],
                boat_position.x / 65536.0F,
                static_cast<float>(sea),
                boat_position.z / 65536.0F,
                false
            );
            const auto reflected = render_diagnostic(
                draws,
                diagnostic_angles[angle],
                boat_position.x / 65536.0F,
                static_cast<float>(sea),
                boat_position.z / 65536.0F,
                true
            );
            std::vector<bool> hull(diagnostic_width * diagnostic_height);
            for (std::size_t pixel = 0; pixel < hull.size(); ++pixel)
                if (differs(plain, empty, pixel)) {
                    const int x = static_cast<int>(pixel % diagnostic_width);
                    const int y = static_cast<int>(pixel / diagnostic_width);
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx)
                            if (x + dx >= 0 && y + dy >= 0 &&
                                x + dx < static_cast<int>(diagnostic_width) &&
                                y + dy < static_cast<int>(diagnostic_height))
                                hull[(y + dy) * diagnostic_width + x + dx] = true;
                }
            std::size_t reflection_outside_hull{};
            for (std::size_t pixel = 0; pixel < hull.size(); ++pixel)
                reflection_outside_hull += !hull[pixel] && differs(reflected, plain, pixel);
            std::cout << "naval reflection proof: angle=" << angle
                      << " changed pixels outside independent hull=" << reflection_outside_hull
                      << '\n';
            const auto prefix = "naval-reflection-" + std::to_string(angle);
            save_picture((prefix + "-off.png").c_str(), plain);
            save_picture((prefix + "-on.png").c_str(), reflected);
            require(
                reflection_outside_hull > 8, "the naval reflection stays hidden beneath its hull"
            );
        }
        int dry_x = water_x;
        int dry_z = water_z;
        bool found_dry{};
        for (int dry_row = 24;
             !found_dry && dry_row + 24 < static_cast<int>(water_map.attribute_height);
             ++dry_row)
            for (int dry_column = 24; dry_column + 24 < static_cast<int>(water_map.attribute_width);
                 ++dry_column)
                if (water_map
                        .attributes
                            [static_cast<std::size_t>(dry_row) * water_map.attribute_width +
                             dry_column]
                        .height > sea + 8) {
                    dry_x = dry_column * cell_edge;
                    dry_z = dry_row * cell_edge;
                    found_dry = true;
                    break;
                }
        require(found_dry, "the aircraft fixture lacks dry ground");
        // Frozen simulation and continuous camera movement straddle the former
        // reflection cutoff at abs(view_direction.y)==0.2.
        for (int frame = 0; frame < 24; ++frame) {
            const renderer_live_camera::State camera{-150, -49.0F - frame * 0.19F, true};
            WorldDrawList draws;
            draws.shadow_level = 0;
            draws.models.push_back(boat_model);
            const auto off = render_diagnostic(
                draws,
                camera,
                boat_position.x / 65536.0F,
                float(sea),
                boat_position.z / 65536.0F,
                false
            );
            const auto on = render_diagnostic(
                draws,
                camera,
                boat_position.x / 65536.0F,
                float(sea),
                boat_position.z / 65536.0F,
                true
            );
            uint64_t energy{};
            for (std::size_t i = 0; i < on.rgb.size(); ++i)
                energy += std::abs(int(on.rgb[i]) - int(off.rgb[i]));
            std::cout << "reflection sweep: frame=" << frame << " pitch=" << camera.pitch_degrees
                      << " energy=" << energy << '\n';
            const auto prefix =
                std::string("reflection-sweep-") + (frame < 10 ? "0" : "") + std::to_string(frame);
            save_picture((prefix + "-off.png").c_str(), off);
            save_picture((prefix + "-on.png").c_str(), on);
        }

        for (const bool yard : {false, true}) {
            const auto& model = yard ? shipyard_water_model : commander_water_model;
            const auto water_position = *model.shown_position;
            for (std::size_t angle = 0; angle < diagnostic_angles.size(); ++angle) {
                WorldDrawList draws;
                draws.shadow_level = 0;
                const auto empty = render_diagnostic(
                    draws,
                    diagnostic_angles[angle],
                    water_position.x / 65536.0F,
                    float(sea),
                    water_position.z / 65536.0F,
                    false
                );
                draws.models.push_back(model);
                const auto off = render_diagnostic(
                    draws,
                    diagnostic_angles[angle],
                    water_position.x / 65536.0F,
                    float(sea),
                    water_position.z / 65536.0F,
                    false
                );
                const auto on = render_diagnostic(
                    draws,
                    diagnostic_angles[angle],
                    water_position.x / 65536.0F,
                    float(sea),
                    water_position.z / 65536.0F,
                    false,
                    1
                );
                const auto dry_model = render_diagnostic(
                    draws,
                    diagnostic_angles[angle],
                    water_position.x / 65536.0F,
                    float(sea),
                    water_position.z / 65536.0F,
                    false,
                    0,
                    true
                );
                draws.models.clear();
                const auto dry_empty = render_diagnostic(
                    draws,
                    diagnostic_angles[angle],
                    water_position.x / 65536.0F,
                    float(sea),
                    water_position.z / 65536.0F,
                    false,
                    0,
                    true
                );
                std::size_t above{}, above_changed{}, changed{};
                for (std::size_t pixel = 0; pixel < off.rgb.size() / 3; ++pixel)
                    if (differs(empty, off, pixel)) {
                        changed += differs(off, on, pixel);
                        // Only full triangles physically above sea, still visible
                        // in the unfiltered image, form this independent dry mask.
                        if (differs(dry_empty, dry_model, pixel) &&
                            !differs(dry_model, off, pixel)) {
                            ++above;
                            above_changed += differs(off, on, pixel);
                        }
                    }
                std::cout << "waterline proof: " << (yard ? "shipyard" : "commander")
                          << " angle=" << angle << " changed hull=" << changed
                          << " upper hull=" << above << " upper changed=" << above_changed << '\n';
                const auto prefix = std::string("waterline-") +
                                    (yard ? "shipyard-" : "commander-") + std::to_string(angle);
                save_picture((prefix + "-off.png").c_str(), off);
                save_picture((prefix + "-on.png").c_str(), on);
                require(
                    changed > 0 && above > 0 && above_changed == 0,
                    "partial immersion must affect submerged hull and preserve upper hull"
                );
            }
        }

        constexpr std::array<int, 3> flight_heights{32, 112, 224};
        // How far the darkest shading of an aircraft's shadow may differ
        // between heights: its silhouette keeps the vehicles' darkness, and
        // only its edge widens.
        constexpr int darkness_tolerance = 2;
        for (const bool water_receiver : {false, true}) {
            const int x = water_receiver ? water_x : dry_x;
            const int z = water_receiver ? water_z : dry_z;
            const int receiver = std::max(sea, match_->map_height(x * 65536, z * 65536));
            for (std::size_t angle = 0; angle < diagnostic_angles.size(); ++angle) {
                std::size_t previous_area{};
                int first_darkness = -1;
                for (const int altitude : flight_heights) {
                    WorldDrawList draws;
                    draws.shadow_level = 0;
                    draws.models.push_back(aircraft_model);
                    draws.models.back().shown_position =
                        oa::FixedVec3{x * 65536, (receiver + altitude) * 65536, z * 65536};
                    const auto plain = render_diagnostic(
                        draws,
                        diagnostic_angles[angle],
                        static_cast<float>(x),
                        static_cast<float>(receiver),
                        static_cast<float>(z),
                        false
                    );
                    draws.shadow_level = oa::present::model::shadow_full_level;
                    const auto shadowed = render_diagnostic(
                        draws,
                        diagnostic_angles[angle],
                        static_cast<float>(x),
                        static_cast<float>(receiver),
                        static_cast<float>(z),
                        false
                    );
                    std::size_t area{};
                    int darkest{};
                    for (std::size_t pixel = 0; pixel < plain.rgb.size() / 3; ++pixel) {
                        if (!differs(plain, shadowed, pixel))
                            continue;
                        ++area;
                        for (std::size_t channel = 0; channel < 3; ++channel)
                            darkest = std::max(
                                darkest,
                                static_cast<int>(plain.rgb[pixel * 3 + channel]) -
                                    shadowed.rgb[pixel * 3 + channel]
                            );
                    }
                    std::cout << "aircraft shadow proof: water=" << water_receiver
                              << " angle=" << angle << " altitude=" << altitude
                              << " pixels=" << area << " maximum darkening=" << darkest << '\n';
                    const auto prefix = "aircraft-shadow-" +
                                        std::string(water_receiver ? "water-" : "land-") +
                                        std::to_string(angle) + "-" + std::to_string(altitude);
                    save_picture((prefix + "-off.png").c_str(), plain);
                    save_picture((prefix + "-on.png").c_str(), shadowed);
                    require(area > 0, "an aircraft has no visible terrain/water shadow");
                    if (first_darkness < 0)
                        first_darkness = darkest;
                    require(
                        area >= previous_area &&
                            std::abs(darkest - first_darkness) <= darkness_tolerance,
                        "aircraft shadows do not keep their darkness as their edge widens"
                    );
                    previous_area = area;
                    // With New unit shadows off the same aircraft casts the
                    // game's silhouette where the game lays it, on the
                    // ground or the sea bed under it, by the ground its plan
                    // holds, here the ground where it is shown: over land as
                    // dark, and with no soft edge smaller than the soft one;
                    // the lower the aircraft flies, the more of either it
                    // covers.
                    draws.models.back().plan.model.ground =
                        match_->map_height(x * 65536, z * 65536);
                    diagnostic_new_shadows = false;
                    const auto as_the_game = render_diagnostic(
                        draws,
                        diagnostic_angles[angle],
                        static_cast<float>(x),
                        static_cast<float>(receiver),
                        static_cast<float>(z),
                        false
                    );
                    diagnostic_new_shadows = true;
                    std::size_t game_area{};
                    int game_darkest{};
                    for (std::size_t pixel = 0; pixel < plain.rgb.size() / 3; ++pixel) {
                        if (!differs(plain, as_the_game, pixel))
                            continue;
                        ++game_area;
                        for (std::size_t channel = 0; channel < 3; ++channel)
                            game_darkest = std::max(
                                game_darkest,
                                static_cast<int>(plain.rgb[pixel * 3 + channel]) -
                                    as_the_game.rgb[pixel * 3 + channel]
                            );
                    }
                    std::cout << "aircraft shadow proof: water=" << water_receiver
                              << " angle=" << angle << " altitude=" << altitude
                              << " game shadow pixels=" << game_area
                              << " maximum darkening=" << game_darkest << '\n';
                    save_picture((prefix + "-game.png").c_str(), as_the_game);
                    if (!water_receiver)
                        require(
                            game_area > 0 && game_area < area &&
                                std::abs(game_darkest - first_darkness) <= darkness_tolerance,
                            "an aircraft's game shadow is not its plain silhouette at the "
                            "shadows' darkness"
                        );
                }
            }
        }
        // The Brawler belongs only to the isolated aircraft-shadow proof.
        // Relocate it away from the naval showcase before any classic capture.
        match_->world().record.units[aircraft].position.x = 16 * 65536;
        match_->world().record.units[aircraft].position.z = 16 * 65536;
        match_zoom_ = match_zoom_target_ = 1.0F;
        center_camera_on_unit(battleship);
        capture_flow("live-metal-naval", [&] {
            match_->world().record.units[water_commander].position.y = commander_water_height;
            match_->world().record.units[shipyard].position.y = shipyard_water_height;
            return snapshot();
        });
        // Exercise the actual classic Full presenter, including its water
        // hooks and AA resolve, on an SDL software surface with no window.
        require(
            sdl_.renderer == nullptr && sdl_.window == nullptr,
            "the classic Full capture must not borrow a user renderer"
        );
        const auto classic_settings = engine_settings_->current;
        const auto classic_rung = accelerated_.rung;
        const bool was_headless = options_.headless_check;
        auto classic_capture_settings = classic_settings;
        classic_capture_settings.anti_aliasing = oa::ui::engine_settings::AntiAliasing::x2;
        classic_capture_settings.weapon_lighting = 0;
        classic_capture_settings.nanolathe_lighting = 0;
        classic_capture_settings.wreck_glow = 0;
        classic_capture_settings.heat_distortion = 0;
        apply_engine_settings(classic_capture_settings);
        constexpr int classic_width = 1280;
        constexpr int classic_height = 800;
        SDL_Surface* classic_canvas =
            SDL_CreateSurface(classic_width, classic_height, SDL_PIXELFORMAT_XRGB8888);
        require(classic_canvas != nullptr, "the classic Full canvas allocation failed");
        sdl_.renderer = SDL_CreateSoftwareRenderer(classic_canvas);
        require(sdl_.renderer != nullptr, "the windowless classic Full renderer failed");
        const auto release_classic = [&] {
            set_full_presentation(false);
            free_accelerated_presentation();
            destroy_match_layer_textures();
            accelerated_.on = false;
            SDL_DestroyRenderer(sdl_.renderer);
            sdl_.renderer = nullptr;
            SDL_DestroySurface(classic_canvas);
            options_.headless_check = was_headless;
            apply_engine_settings(classic_settings);
        };
        try {
            options_.headless_check = false;
            switch_accelerated_presentation(true, classic_rung);
            set_full_presentation(true);
            reset_live_renderer();
            match_layout_ = lay_out_match(classic_width, classic_height);
            match_zoom_ = match_zoom_target_ = 1.0F;
            center_camera_on_unit(battleship);
            bool dry_colour_fixture = false;
            bool maintain_waterline_fixture = true;
            const auto classic_picture = [&] {
                if (maintain_waterline_fixture) {
                    match_->world().record.units[water_commander].position.y =
                        dry_colour_fixture ? (sea + 64) * 65536 : commander_water_height;
                    match_->world().record.units[shipyard].position.y =
                        dry_colour_fixture ? (sea + 64) * 65536 : shipyard_water_height;
                }
                oa::sim::messages::clear_messages(match_->state().game);
                render_match_surface();
                require(
                    full_presentation() && full_frame_drawn() && !live_renderer_active(),
                    "the actual classic Full draw path was not selected"
                );
                require(
                    present_full_match_layers(false) && full_->drawn,
                    "the actual classic Full card presenter failed or fell back"
                );
                require(
                    full_supersample() == 2, "the classic Full capture did not use requested 2x2 AA"
                );
                const SDL_Rect area{
                    match_layout_.left,
                    match_layout_.top,
                    match_layout_.battlefield_width(),
                    match_layout_.battlefield_height()
                };
                SDL_Surface* readback = SDL_RenderReadPixels(sdl_.renderer, &area);
                require(readback != nullptr, "the classic Full readback failed");
                SDL_Surface* rgb = SDL_ConvertSurface(readback, SDL_PIXELFORMAT_RGB24);
                SDL_DestroySurface(readback);
                require(rgb != nullptr, "the classic Full RGB conversion failed");
                renderer::Surface picture;
                picture.width = static_cast<uint32_t>(rgb->w);
                picture.height = static_cast<uint32_t>(rgb->h);
                picture.rgb.resize(static_cast<std::size_t>(rgb->w) * rgb->h * 3);
                for (int row = 0; row < rgb->h; ++row)
                    std::copy_n(
                        static_cast<const uint8_t*>(rgb->pixels) + row * rgb->pitch,
                        rgb->w * 3,
                        picture.rgb.data() + row * rgb->w * 3
                    );
                SDL_DestroySurface(rgb);
                return picture;
            };
            for (const float zoom : {1.0F, 1.31F}) {
                match_zoom_ = match_zoom_target_ = zoom;
                center_camera_on_unit(battleship);
                water_level(0);
                const auto off = classic_picture();
                const auto prefix = zoom == 1.0F ? "classic-full-zoom1" : "classic-full-zoom131";
                save_picture((std::string(prefix) + "-off.png").c_str(), off);
                for (const bool reflection : {false, true}) {
                    water_level(0);
                    if (reflection)
                        engine_settings_->current.naval_reflections = 100;
                    else
                        engine_settings_->current.water_ripples = 100;
                    const auto on = classic_picture();
                    std::size_t changed{};
                    unsigned maximum{};
                    uint64_t total{};
                    for (std::size_t pixel = 0; pixel < off.rgb.size() / 3; ++pixel) {
                        changed += differs(off, on, pixel);
                        for (std::size_t channel = 0; channel < 3; ++channel) {
                            const auto delta = static_cast<unsigned>(std::abs(
                                int(off.rgb[pixel * 3 + channel]) - int(on.rgb[pixel * 3 + channel])
                            ));
                            maximum = std::max(maximum, delta);
                            total += delta;
                        }
                    }
                    const auto name =
                        std::string(prefix) + (reflection ? "-reflection.png" : "-ripples.png");
                    save_picture(name.c_str(), on);
                    std::cout << "actual classic Full: zoom=" << zoom
                              << " AA=2x2 effect=" << (reflection ? "reflection" : "ripples")
                              << " changed=" << changed << " max=" << maximum << " total=" << total
                              << '\n';
                    require(
                        changed > 0, "the actual classic Full water effect has no visible pixels"
                    );
                    require(
                        classic_picture().rgb == on.rgb,
                        "the classic Full water effect changed at a frozen tick"
                    );
                }
            }
            match_zoom_ = match_zoom_target_ = 1.0F;
            center_camera_on_unit(battleship);
            for (const bool dry : {false, true}) {
                dry_colour_fixture = dry;
                for (const uint32_t effects : {0U, 100U}) {
                    water_level(effects);
                    const auto colour_classic = classic_picture();
                    set_full_presentation(false);
                    options_.headless_check = true;
                    orbit(SDL_BUTTON_MIDDLE, 0.001F);
                    const auto live = snapshot();
                    require(
                        live.width == colour_classic.width && live.height == colour_classic.height,
                        "near-default live/classic comparison dimensions differ"
                    );
                    const auto prefix = std::string("view-colour-") + (dry ? "dry-" : "half-") +
                                        std::to_string(effects);
                    save_picture((prefix + "-classic-full.png").c_str(), colour_classic);
                    save_picture((prefix + "-near-default-live.png").c_str(), live);
                    std::array<uint64_t, 3> classic_sum{}, live_sum{};
                    std::size_t count{};
                    // Stable dry coastal patch in this fixed showcase framing.
                    for (uint32_t y = 200; y < std::min(400U, colour_classic.height); ++y)
                        for (uint32_t x = 10; x < std::min(90U, colour_classic.width); ++x) {
                            const auto pixel = (y * colour_classic.width + x) * 3;
                            for (std::size_t channel = 0; channel < 3; ++channel) {
                                classic_sum[channel] += colour_classic.rgb[pixel + channel];
                                live_sum[channel] += live.rgb[pixel + channel];
                            }
                            ++count;
                        }
                    std::cout << "near-default colour: dry=" << dry << " effects=" << effects;
                    for (std::size_t channel = 0; channel < 3; ++channel)
                        std::cout << " channel" << channel
                                  << " classic=" << double(classic_sum[channel]) / count
                                  << " live=" << double(live_sum[channel]) / count;
                    std::cout << '\n';
                    reset_live_renderer();
                    options_.headless_check = false;
                    set_full_presentation(true);
                }
            }
            dry_colour_fixture = false;
            for (const auto unit : {water_commander, shipyard}) {
                match_zoom_ = match_zoom_target_ = 2.0F;
                center_camera_on_unit(unit);
                water_level(0);
                const auto off = classic_picture();
                engine_settings_->current.underwater_shimmer = 100;
                const auto on = classic_picture();
                const auto prefix = std::string("classic-waterline-") +
                                    (unit == water_commander ? "commander" : "shipyard");
                save_picture((prefix + "-off.png").c_str(), off);
                save_picture((prefix + "-on.png").c_str(), on);
                require(off.rgb != on.rgb, "classic partially submerged models show no shimmer");
            }
            match_zoom_ = match_zoom_target_ = 1.0F;
            center_camera_on_unit(battleship);
            std::vector<int16_t> previous_ripple_delta;
            bool ripple_moved{};
            constexpr int classic_frames = 30;
            for (int frame = 0; frame < classic_frames; ++frame) {
                step_match_simulation();
                step_match_simulation();
                water_level(0);
                const auto off = classic_picture();
                engine_settings_->current.water_ripples = 100;
                const auto on = classic_picture();
                std::vector<int16_t> delta(off.rgb.size());
                for (std::size_t index = 0; index < delta.size(); ++index)
                    delta[index] = int16_t(on.rgb[index]) - int16_t(off.rgb[index]);
                if (!previous_ripple_delta.empty())
                    ripple_moved |= delta != previous_ripple_delta;
                previous_ripple_delta = std::move(delta);
                const auto name = "classic-full-motion-" + std::string(frame < 10 ? "0" : "") +
                                  std::to_string(frame) + ".png";
                save_picture(name.c_str(), on);
            }
            require(ripple_moved, "actual classic Full ripples did not animate as ticks advanced");
            capture_flow("classic-full", classic_picture);
            // Fresh canonical combat separates underwater torpedoes from the
            // earlier battleship surface-shell fixture. No injected shots,
            // damage, altered weapon definitions or target health replenishment.
            maintain_waterline_fixture = false;
            reset_live_renderer();
            options_.headless_check = true;
            return_to_skirmish_menu();
            skirmish_settings_.map_name = "Coast to Coast";
            require(select_map("Coast to Coast"), "the torpedo fixture map is missing");
            state_.player_count = 2;
            exercise_click(skirmish::resource_name(skirmish::Button::start));
            require(match_ && selected_tnt_, "the torpedo Skirmish did not start");
            enter_console_check_line("+nowisee");
            clear_local_selection();
            const auto torpedo_sub = place_naval("ARMSUB", 96, sea - 16);
            const auto torpedo_target = place_naval("CORSUB", 352, sea - 16, true);
            require(
                match_->world().record.units[torpedo_sub].position.y < sea * 65536 &&
                    match_->world().record.units[torpedo_target].position.y < sea * 65536,
                "torpedo combat participants must actually be submerged"
            );
            require(
                match_->issue_attack(torpedo_sub, torpedo_target, false),
                "the actual submarine did not accept its attack order"
            );
            const auto initial_target_health = match_->world().record.units[torpedo_target].health;
            match_layout_ = lay_out_match(classic_width, classic_height);
            match_zoom_ = match_zoom_target_ = 1.5F;
            center_camera_on_unit(torpedo_sub);
            water_level(100);
            engine_settings_->current.weapon_lighting = 100;
            bool torpedo_seen{}, torpedo_hit{}, underwater_impact{}, torpedo_model{};
            bool hit_saved{};
            float torpedo_low = float(sea), torpedo_high = -10000;
            int torpedo_frames{};
            for (int torpedo_tick = 0; torpedo_tick < 480 && torpedo_frames < 90; ++torpedo_tick) {
                step_match_simulation();
                require(!match_->fault(), "actual torpedo combat raised a simulation fault");
                auto& world = match_->world().record;
                for (int32_t shot = 0; shot < world.game.projectile_count; ++shot) {
                    const auto& projectile = world.projectiles[shot];
                    if (projectile.source != oa::oa_unit_ref_from_slot(torpedo_sub))
                        continue;
                    const auto* definition = oa::world_weapon_def(&world, projectile.def);
                    require(
                        definition && (definition->flags & OA_WEAPON_FLAG_WATER_WEAPON) != 0,
                        "the installed submarine emitted a non-water weapon"
                    );
                    const float height = projectile.position.y / 65536.0F;
                    require(height < sea, "the real torpedo trajectory left the water");
                    torpedo_low = std::min(torpedo_low, height);
                    torpedo_high = std::max(torpedo_high, height);
                    torpedo_seen = true;
                }
                torpedo_hit |= world.units[torpedo_target].health < initial_target_health;
                for (const auto& source : collect_match_effect_sources())
                    underwater_impact |= source.origin == renderer_effect_sources::Origin::impact &&
                                         source.height < sea;
                require(
                    water_disturbances().empty(),
                    "actual underwater torpedoes incorrectly emitted surface rings"
                );
                if (!torpedo_seen || torpedo_tick % 2 != 0)
                    continue;
                reset_live_renderer();
                options_.headless_check = false;
                set_full_presentation(true);
                const auto torpedo_classic = classic_picture();
                if (const auto* draws = drawn_match_models())
                    for (const auto& shot : draws->draws.projectiles)
                        torpedo_model |= shot.body.object != nullptr;
                // Headless mode bypasses Full without destroying its cached
                // targets between paired captures of the same simulation tick.
                options_.headless_check = true;
                orbit();
                const auto live = snapshot();
                const auto number =
                    (torpedo_frames < 10 ? "0" : "") + std::to_string(torpedo_frames);
                save_picture(("torpedo-classic-" + number + ".png").c_str(), torpedo_classic);
                save_picture(("torpedo-live-" + number + ".png").c_str(), live);
                if (torpedo_hit && underwater_impact && !hit_saved) {
                    save_picture("torpedo-hit-classic.png", torpedo_classic);
                    save_picture("torpedo-hit-live.png", live);
                    hit_saved = true;
                }
                ++torpedo_frames;
            }
            std::cout << "actual torpedo proof: frames=" << torpedo_frames
                      << " projectile=" << torpedo_seen << " model=" << torpedo_model
                      << " height=" << torpedo_low << ".." << torpedo_high << " sea=" << sea
                      << " target-damaged=" << torpedo_hit
                      << " underwater-impact=" << underwater_impact
                      << " surface-rings=" << water_disturbances().size() << '\n';
            require(
                torpedo_seen && torpedo_model && torpedo_hit && underwater_impact && hit_saved,
                "the actual torpedo fixture lacks trajectory/model/underwater-hit evidence"
            );
            reset_live_renderer();
            options_.headless_check = false;
            require(sdl_.window == nullptr, "the classic Full fixture created a visible window");
        } catch (...) {
            release_classic();
            throw;
        }
        release_classic();
        std::cout << "water weapon events: firing=" << saw_firing
                  << " water-impact=" << saw_water_hit << " target-hit=" << saw_target_hit << '\n';
        require(
            saw_firing && saw_water_hit && saw_target_hit,
            "the naval capture lacks actual firing, water impact or target hit events"
        );
    }
    engine_settings_->current = water_settings_saved;
    require(
        borrowed_vertex_frames != 0 && borrowed_vertex_models != 0,
        "no exclusive unit instance exercised borrowed vertex planning"
    );
    require(
        ground_query_check::read().attempts == 0 && ground_query_check::read().api_calls == 0,
        "released matches attempted initial ground-query preparation"
    );
    // The actual caller waits for retained terrain, prepares one frozen
    // Enhanced frame without changing its inputs or picks, and never
    // rearms on ordinary presentation changes within that Scene lifetime.
    const bool ground_check_headless = options_.headless_check;
    options_.headless_check = true;
    const auto finish_ground_check = [&] {
        release_enhanced_rules_once(true);
        options_.headless_check = ground_check_headless;
    };
    try {
        namespace mode = oa::data::enhanced_mode;
        constexpr unsigned maximum_preparation_frames = 8;
        constexpr unsigned held_preparation_frames = 4;
        constexpr float ground_check_yaw = 20;
        constexpr float ground_check_pitch = -53;
        constexpr float ground_check_angle_step = 5;
        constexpr double ground_check_pan = 16;
        const mode::Choice revision_one{1, mode::revision_features(1)};
        const auto start_ground_match = [&](std::string_view map = {}) {
            leave_match();
            load(Screen::main_menu);
            require(
                hold_enhanced_rules_once(revision_one),
                "the ground-query fixture could not select Enhanced rules"
            );
            if (map.empty()) {
                start_benchmark_skirmish();
            } else {
                exercise_click(menu::resource_name(menu::Button::single_player));
                exercise_click(entry::resource_name(entry::Button::skirmish));
                skirmish_settings_.map_name = std::string{map};
                require(select_map(map) != 0, "the stock map is unavailable");
                state_.player_count = 2;
                require(map_player_capacity() >= 2, "the stock map lacks two start positions");
                exercise_click(skirmish::resource_name(skirmish::Button::start));
                require(screen_ == Screen::match, "the stock map did not enter the match");
            }
            require(match_ != nullptr, "the Enhanced ground-query match did not start");
            const auto& enhanced = match_->rules().setup.enhanced_mode;
            require(
                enhanced.enabled && mode::features(match_->rules()) == revision_one.features,
                "the ground-query fixture did not start the requested real Enhanced match"
            );
            select_local_commander();
            require(selected_match_unit_ != 0, "the Enhanced match has no selected commander");
        };
        const auto draw_ground_frame = [&] {
            const auto presentation_tick = match_timing_.tick;
            const uint32_t simulation_tick = match_->simulation().tick;
            render_match_surface();
            require(
                match_timing_.tick == presentation_tick &&
                    match_->simulation().tick == simulation_tick,
                "initial ground-query preparation advanced simulation"
            );
            require(match_->fault() == nullptr, "initial ground-query rendering raised a fault");
            require(!live_renderer_failed(), "the Enhanced ground-query frame failed");
            if (live_renderer_active()) {
                const auto* models = drawn_match_models();
                require(
                    models != nullptr &&
                        std::none_of(
                            models->draws.sprites.begin(),
                            models->draws.sprites.end(),
                            [](const auto& sprite) { return sprite.surface_effect; }
                        ),
                    "the query-free ground fixture already has a surface effect"
                );
            }
        };
        const auto reach_ground_attempt = [&](uint64_t expected) {
            for (unsigned frame = 0; frame < maximum_preparation_frames &&
                                     ground_query_check::read().attempts < expected;
                 ++frame)
                draw_ground_frame();
            require(
                ground_query_check::read().attempts == expected,
                "the actual retained Enhanced frame did not consume exactly one attempt"
            );
        };
        ground_query_check::begin();
        start_ground_match();
        require(!live_renderer_active(), "the Enhanced match did not start in classic view");
        draw_ground_frame();
        require(
            ground_query_check::read().attempts == 0 && ground_query_check::read().api_calls == 0,
            "a classic Enhanced frame attempted ground-query preparation"
        );
        require(
            turn_live_camera(ground_check_yaw, ground_check_pitch),
            "the initial ground-query camera did not turn"
        );
        // One production render, without snapshot()'s paired reference
        // draws, observes the cold retained/unretained boundary itself.
        draw_ground_frame();
        const auto cold_ground = ground_query_check::read();
        require(
            cold_ground.attempts == static_cast<uint64_t>(cold_ground.retained),
            "an initial ground-query attempt preceded retained publication"
        );
        require(
            cold_ground.retained || cold_ground.waiting_frames != 0,
            "the initial unretained frame did not remain pending"
        );
        reach_ground_attempt(1);
        const auto prepared_ground = ground_query_check::read();
        require(
            prepared_ground.api_calls == 1 && prepared_ground.successes == 1 &&
                prepared_ground.failures == 0 && prepared_ground.simulated_failures == 0 &&
                prepared_ground.retained && prepared_ground.cache_valid &&
                prepared_ground.consumed_before_call && prepared_ground.unchanged &&
                prepared_ground.ground_revision != 0 &&
                prepared_ground.query_revision == prepared_ground.ground_revision &&
                prepared_ground.terrain_vertices != 0 &&
                prepared_ground.last_attempt_scene == prepared_ground.scenes,
            "the actual initial preparation did not preserve and prepare its published frame"
        );
        const auto held_ground_picture = snapshot();
        const auto held_ground_picks = bounds_and_picks();
        require(
            !held_ground_picture.rgb.empty() && !held_ground_picks.empty(),
            "the prepared ground fixture has no actual pixels or picks to compare"
        );
        const auto held_ground_tick = match_timing_.tick;
        for (unsigned frame = 0; frame < held_preparation_frames; ++frame) {
            require(
                snapshot().rgb == held_ground_picture.rgb &&
                    bounds_and_picks() == held_ground_picks,
                "initial preparation changed a held Enhanced picture, bounds or picks"
            );
            require(
                ground_query_check::read().attempts == 1 &&
                    ground_query_check::read().api_calls == 1,
                "held query-free frames repeated initial preparation"
            );
        }
        require(match_timing_.tick == held_ground_tick, "held ground checks advanced simulation");
        const auto held_ground_layout = match_layout_;
        const auto held_ground_view = match_view_place();
        const auto retained_ground_revision = ground_query_check::read().ground_revision;
        require(
            turn_live_camera(
                ground_check_yaw + ground_check_angle_step,
                ground_check_pitch + ground_check_angle_step
            ),
            "the ground-query camera-axis fixture did not turn"
        );
        draw_ground_frame();
        place_match_view(
            held_ground_view[0] + ground_check_pan, held_ground_view[1] + ground_check_pan
        );
        draw_ground_frame();
        match_layout_ = lay_out_match(resized_width, resized_height);
        draw_ground_frame();
        require(
            ground_query_check::read().ground_revision != retained_ground_revision,
            "the ground-query fixture did not replace its geometry"
        );
        reset_live_renderer();
        require(!live_renderer_active(), "the ground-query reset did not restore classic view");
        draw_ground_frame();
        match_layout_ = held_ground_layout;
        place_match_view(held_ground_view[0], held_ground_view[1]);
        require(
            turn_live_camera(ground_check_yaw, ground_check_pitch),
            "the ground-query camera did not leave classic view again"
        );
        draw_ground_frame();
        require(
            ground_query_check::read().attempts == 1 && ground_query_check::read().api_calls == 1 &&
                ground_query_check::read().scenes == prepared_ground.scenes &&
                ground_query_check::read().destructions == prepared_ground.destructions,
            "camera, geometry or classic-view changes rearmed initial preparation"
        );

        // The check simulates a false result at the caller boundary. It
        // deliberately makes no API call or failed allocation; the CPU
        // Scene suite independently refuses each real API allocation.
        ground_query_check::begin(true);
        start_ground_match();
        require(
            turn_live_camera(ground_check_yaw, ground_check_pitch),
            "the false-boundary ground-query camera did not turn"
        );
        reach_ground_attempt(1);
        const auto refused_ground = ground_query_check::read();
        require(
            refused_ground.api_calls == 0 && refused_ground.successes == 0 &&
                refused_ground.failures == 0 && refused_ground.simulated_failures == 1 &&
                refused_ground.consumed_before_call && refused_ground.unchanged &&
                refused_ground.retained && !refused_ground.fail_next &&
                refused_ground.index_attempts == 0,
            "the false-boundary simulation was confused with an API call or index build"
        );
        const auto refused_ground_picture = snapshot();
        const auto refused_ground_picks = bounds_and_picks();
        require(
            !refused_ground_picture.rgb.empty() && !refused_ground_picks.empty(),
            "the false-boundary ground fixture has no actual pixels or picks to compare"
        );
        const auto refused_ground_tick = match_timing_.tick;
        for (unsigned frame = 0; frame < held_preparation_frames; ++frame) {
            require(
                snapshot().rgb == refused_ground_picture.rgb &&
                    bounds_and_picks() == refused_ground_picks,
                "a false preparation boundary changed held pixels, bounds or picks"
            );
            const auto held = ground_query_check::read();
            require(
                held.attempts == 1 && held.api_calls == 0 && held.simulated_failures == 1 &&
                    held.index_attempts == 0,
                "a false preparation boundary retried on a later query-free frame"
            );
        }
        require(
            match_timing_.tick == refused_ground_tick,
            "the false-boundary ground check advanced simulation"
        );
        const auto prior_ground_lifetime = ground_query_check::read();
        start_ground_match();
        require(
            ground_query_check::read().scenes > prior_ground_lifetime.scenes &&
                ground_query_check::read().destructions > prior_ground_lifetime.destructions,
            "the new Enhanced match did not replace its private Scene lifetime"
        );
        draw_ground_frame();
        require(
            ground_query_check::read().attempts == 1 && ground_query_check::read().api_calls == 0,
            "a new classic frame consumed the next Scene's initial preparation"
        );
        require(
            turn_live_camera(ground_check_yaw, ground_check_pitch),
            "the replacement Scene's ground-query camera did not turn"
        );
        reach_ground_attempt(2);
        const auto replacement_ground = ground_query_check::read();
        require(
            replacement_ground.api_calls == 1 && replacement_ground.successes == 1 &&
                replacement_ground.failures == 0 && replacement_ground.simulated_failures == 1 &&
                replacement_ground.consumed_before_call && replacement_ground.unchanged &&
                replacement_ground.cache_valid &&
                replacement_ground.query_revision == replacement_ground.ground_revision &&
                replacement_ground.last_attempt_scene > prior_ground_lifetime.last_attempt_scene,
            "a replacement Scene did not receive exactly one fresh preparation"
        );
        std::cout << "live renderer check: initial ground queries: Off 0 calls; Enhanced "
                  << prepared_ground.api_calls << " real call; caller-boundary simulation "
                  << refused_ground.simulated_failures << " without an API call; new Scene "
                  << replacement_ground.api_calls
                  << " real call, with exact pixels, inputs, bounds and picks preserved\n";
        // Exercise the actual pixel planner and retained-type provider, then
        // remove that provider after planning so the normal failure branch
        // must repeat this frozen frame with genuine classic pixels.
        {
            namespace drawing = oa::present::model;
            constexpr int32_t shadow_unit_offset = 96;
            constexpr int32_t shadow_fixed = 65536;
            const auto& anchor = match_->world().record.units[selected_match_unit_].position;
            oa::sim::unit_spawn::Request request;
            request.player = match_local_player_;
            request.type = oa::sim::unit_spawn::find_type_index(spawn_type_names_, "ARMPW");
            request.finished = true;
            request.state = kGroundOccupancyState;
            request.position = {
                static_cast<uint32_t>(anchor.x + shadow_unit_offset * shadow_fixed),
                static_cast<uint32_t>(anchor.y),
                static_cast<uint32_t>(anchor.z)
            };
            const oa::sim::unit_movement::Terrain shadow_terrain(*selected_tnt_);
            const int32_t shadow_ground = shadow_terrain.height(
                static_cast<int32_t>(request.position[0]), static_cast<int32_t>(request.position[2])
            );
            require(
                shadow_ground >= match_->state().game.sea_level,
                "the metadata-shadow fixture has no dry ground beside its commander"
            );
            request.position[1] = static_cast<uint32_t>(shadow_ground * shadow_fixed);
            require(request.type != 0, "the metadata-shadow fixture lacks ARMPW");
            auto* placed = match_->create(request);
            require(placed && placed->unit, "the metadata-shadow unit did not spawn");
            placed->unit->object_present = true;
            const auto shadow_slot = placed->unit_index;
            const auto shadow_id = placed->record.id;
            auto& graphics = match_->state().game.graphics_flags;
            graphics = static_cast<uint16_t>(
                graphics | drawing::graphics_shadows | drawing::graphics_vehicle_shadows
            );
            match_zoom_ = match_zoom_target_ = 1.0F;
            presentation_alpha_ = 1.0F;
            center_camera_on_unit(shadow_slot);
            const uint32_t frozen_shadow_tick = match_->simulation().tick;
            const auto frozen_presentation_tick = match_timing_.tick;
            auto& plans = match_models().unit_plans;
            plans.snapshot_unlinked_vertices = true;
            render_match_surface();
            render_match_surface();
            require(
                live_renderer_active() && live_models_on_card() && !live_renderer_failed(),
                "the metadata-shadow fixture did not warm its real GPU model type"
            );
            const auto find_shadow_draw = [&]() -> const ModelDraw* {
                const auto& draws = match_models().draws.models;
                const auto found =
                    std::find_if(draws.begin(), draws.end(), [&](const ModelDraw& draw) {
                        return draw.model.unit != nullptr && draw.model.unit->id == shadow_id &&
                               draw.plan.linked.drawn;
                    });
                return found != draws.end() ? &*found : nullptr;
            };
            const auto target_has_geometry = [&] {
                const auto bounds = live_unit_bounds(shadow_id);
                if (!bounds || bounds->x2 <= bounds->x1 || bounds->y2 <= bounds->y1)
                    return false;
                constexpr int32_t pick_divisions = 6;
                for (int32_t y = 1; y < pick_divisions; ++y)
                    for (int32_t x = 1; x < pick_divisions; ++x) {
                        const float across =
                            bounds->x1 + float(bounds->x2 - bounds->x1) * x / pick_divisions;
                        const float down =
                            bounds->y1 + float(bounds->y2 - bounds->y1) * y / pick_divisions;
                        if (live_unit_under(across, down) == shadow_id)
                            return true;
                    }
                return false;
            };
            const auto* warm_draw = find_shadow_draw();
            require(warm_draw && warm_draw->model.state, "the ground model was not planned");
            require(
                warm_draw->model.def != nullptr &&
                    (warm_draw->model.def->flags & OA_UNIT_DEF_FLAG_NO_SHADOW) == 0,
                "the actual ground fixture type does not require a shadow"
            );
            auto* state = warm_draw->model.state;
            require(
                live_geometry_shadow_type(warm_draw->model),
                "the retained model type did not match the actual pixel planner"
            );
            state->cache.draws = 0;
            render_match_surface();
            const auto reference_picture = match_world_cpu_;
            const auto reference_picks = bounds_and_picks();
            require(
                !reference_picture.rgb.empty() && !reference_picks.empty() &&
                    state->image.sprite.data != nullptr && !state->deferred_image &&
                    target_has_geometry(),
                "the metadata-shadow reference did not own real pixels and picks"
            );
            plans.snapshot_unlinked_vertices = false;
            state->cache.draws = 0;
            render_match_surface();
            const auto* deferred_draw = find_shadow_draw();
            require(
                deferred_draw && deferred_draw->model.state == state && state->deferred_image &&
                    state->image.sprite.data == nullptr && state->image.pixels.empty() &&
                    deferred_draw->plan.model.from_image &&
                    deferred_draw->shown_position.has_value() &&
                    int64_t(deferred_draw->shown_position->y) >=
                        int64_t(match_->state().game.sea_level) * shadow_fixed &&
                    match_models().draws.shadow_level != 0 &&
                    (match_models().renderer.graphics_flags & drawing::graphics_shadows) != 0 &&
                    (match_models().renderer.graphics_flags & drawing::graphics_vehicle_shadows) !=
                        0,
                "the actual supported ground planner did not defer its cached pixels"
            );
            require(
                !live_renderer_failed() && match_world_cpu_.rgb == reference_picture.rgb &&
                    bounds_and_picks() == reference_picks && target_has_geometry(),
                "geometry-shadow metadata changed actual 3D pixels, bounds or picks"
            );
            try {
                set_live_models_on_card(false);
                require(
                    !render_live_match_surface() && !live_renderer_active() &&
                        live_renderer_failed(),
                    "a lost shadow producer did not request the ordinary classic replan"
                );
                render_match_surface();
                require(
                    !state->deferred_image && state->image.sprite.data != nullptr &&
                        !state->image.pixels.empty() && !match_world_cpu_.rgb.empty(),
                    "the classic fallback did not materialize the deferred image"
                );
                const auto fallback_picture = match_world_cpu_;
                render_match_surface();
                require(
                    match_world_cpu_.rgb == fallback_picture.rgb,
                    "the pixel fallback differs from its ordinary frozen redraw"
                );
            } catch (...) {
                set_live_models_on_card(true);
                throw;
            }
            set_live_models_on_card(true);
            require(
                match_->simulation().tick == frozen_shadow_tick &&
                    match_timing_.tick == frozen_presentation_tick && !match_->fault(),
                "metadata-shadow rendering or fallback advanced simulation"
            );
            std::cout << "live renderer check: actual supported ground image deferred with exact "
                         "3D pixels, bounds and picks; lost producer repeated the frozen frame "
                         "with genuine classic pixels\n";
        }

        // A real walking rig must enter the caller's from-copies path before
        // any frozen comparison. No record position, piece pose or tick is
        // manufactured to make the visibility proof succeed.
        struct DeferredProof {
            float zoom;
            bool lighter_far_units;
        };

        for (const DeferredProof proof : std::array<DeferredProof, 4>{{
                 {1.0F, false},
                 {0.35F, false},
                 {1.0F, true},
                 {0.35F, true},
             }}) {
            const float preplan_zoom = proof.zoom;
            start_ground_match();
            {
                auto chosen = engine_settings();
                chosen.lighter_far_units = proof.lighter_far_units;
                apply_engine_settings(chosen);
            }
            const bool deferred_geometry_preset = frame_presentation().deferred_geometry;
            enter_console_check_line("+nowisee");
            constexpr int32_t fixed = 65536;
            constexpr float preplan_pitch = -20;
            const auto anchor = match_->world().record.units[selected_match_unit_].position;
            clear_local_selection();
            const oa::sim::unit_movement::Terrain terrain(*selected_tnt_);
            oa::sim::unit_spawn::Request request;
            request.player = match_local_player_;
            request.type = oa::sim::unit_spawn::find_type_index(spawn_type_names_, "ARMPW");
            request.finished = true;
            request.state = kGroundOccupancyState;
            request.position = {
                static_cast<uint32_t>(anchor.x + 96 * fixed), 0, static_cast<uint32_t>(anchor.z)
            };
            const auto floor = terrain.height(
                static_cast<int32_t>(request.position[0]), static_cast<int32_t>(request.position[2])
            );
            require(
                request.type != 0 && floor >= terrain.sea_level(),
                "the pre-planning fixture lacks a dry ARMPW spawn"
            );
            request.position[1] = static_cast<uint32_t>(floor * fixed);
            auto* placed = match_->create(request);
            require(placed && placed->unit, "the pre-planning ARMPW did not spawn");
            placed->unit->object_present = true;
            auto walker = placed->unit_index;
            auto walker_id = placed->record.id;
            require(match_->takes_move_order(walker), "the pre-planning unit cannot walk");
            match_layout_ = lay_out_match(1280, 800);
            match_zoom_ = match_zoom_target_ = preplan_zoom;
            require(
                turn_live_camera(ground_check_yaw, preplan_pitch),
                "the pre-planning camera did not turn"
            );
            center_camera_on_unit(walker);
            auto& models = match_models();
            auto& visibility = models.preplanning_visibility;
            preplanning_visibility::FrameView cold_sentinel;
            cold_sentinel.frame = 0x12345678;
            cold_sentinel.width = 13;
            cold_sentinel.height = 29;
            const auto cold_expected = cold_sentinel;
            const auto cold_tick = uint32_t{match_->simulation().tick};
            const auto cold_random = match_->random_state();
            require(
                !prepare_preplanning_visibility_frame(cold_sentinel) &&
                    cold_sentinel == cold_expected && match_->simulation().tick == cold_tick &&
                    match_->random_state() == cold_random,
                "cold pre-planning preparation changed its sentinel, simulation or RNG"
            );
            visibility.force_ordinary = true;
            const auto find_walker = [&]() -> const ModelDraw* {
                const auto found = std::find_if(
                    models.draws.models.begin(), models.draws.models.end(), [&](const auto& draw) {
                        return draw.model.unit && draw.model.unit->id == walker_id;
                    }
                );
                return found == models.draws.models.end() ? nullptr : &*found;
            };
            const auto walker_visible = [&] {
                const auto* draw = find_walker();
                const auto bounds = live_unit_bounds(walker_id);
                return draw && draw->plan.linked.drawn && !draw->preplan_omitted && bounds &&
                       bounds->x2 > bounds->x1 && bounds->y2 > bounds->y1;
            };
            const auto walker_omitted = [&] {
                const auto* draw = find_walker();
                return draw && draw->preplan_omitted && !draw->plan.linked.drawn &&
                       draw->shown_vertices.empty() && visibility.omitted_count != 0;
            };
            try {
                bool walked_and_animated{};
                constexpr std::array<std::array<int32_t, 2>, 4> walk_directions{
                    {{256, 0}, {0, 256}, {-256, 0}, {0, -256}}
                };
                const int32_t map_width = static_cast<int32_t>(selected_tnt_->attribute_width) * 16;
                const int32_t map_height =
                    static_cast<int32_t>(selected_tnt_->attribute_height) * 16;
                for (const auto& direction : walk_directions) {
                    const auto here = match_->world().record.units[walker].position;
                    const int32_t x = here.x / fixed + direction[0];
                    const int32_t z = here.z / fixed + direction[1];
                    if (x < 16 || z < 16 || x >= map_width - 16 || z >= map_height - 16)
                        continue;
                    const auto destination_floor = terrain.height(x * fixed, z * fixed);
                    if (destination_floor < terrain.sea_level())
                        continue;
                    (void)match_->issue_ground_move(
                        walker, {x * fixed, destination_floor * fixed, z * fixed}, false
                    );
                    for (unsigned walk_tick = 0; walk_tick < 120 && !walked_and_animated;
                         ++walk_tick) {
                        const auto before = match_->world().record.units[walker].position;
                        step_match_simulation();
                        set_presentation_alpha(0.5F);
                        render_match_surface();
                        require(
                            !match_->fault() && live_renderer_active() && !live_renderer_failed(),
                            "the real pre-planning walk failed to simulate or render"
                        );
                        const auto after = match_->world().record.units[walker].position;
                        const auto& motion = models.presentation.units[walker];
                        walked_and_animated = (before.x != after.x || before.z != after.z) &&
                                              motion.continued && motion.moved &&
                                              motion.pieces_moved && motion.rig_valid &&
                                              !motion.rig_primed;
                    }
                    if (walked_and_animated)
                        break;
                }
                require(
                    walked_and_animated,
                    "the real ARMPW did not supply moving root and animated piece endpoints"
                );
                set_presentation_alpha(0.5F);
                render_match_surface();
                render_match_surface();
                require(
                    walker_visible() && live_models_on_card(),
                    "the real walking GPU model did not warm on screen"
                );
#include "runtime_live_body_lod_check.inc"
                const auto centered = match_view_place();
                std::array<double, 2> outside_view{};
                bool naturally_omitted{};
                constexpr std::array<std::array<double, 2>, 8> offsets{
                    {{1.5, 0}, {-1.5, 0}, {0, 1.5}, {0, -1.5}, {2, 1}, {-2, 1}, {2, -1}, {-2, -1}}
                };
                const auto frozen_tick = uint32_t{match_->simulation().tick};
                const auto frozen_presentation = match_timing_.tick;
                const auto frozen_random = match_->random_state();
                for (const auto& offset : offsets) {
                    place_match_view(
                        centered[0] + offset[0] * match_layout_.battlefield_width() / preplan_zoom,
                        centered[1] + offset[1] * match_layout_.battlefield_height() / preplan_zoom
                    );
                    visibility.force_ordinary = true;
                    for (unsigned warm = 0; warm < 4; ++warm)
                        render_match_surface();
                    visibility.force_ordinary = false;
                    render_match_surface();
                    if (walker_omitted()) {
                        outside_view = match_view_place();
                        naturally_omitted = true;
                        break;
                    }
                }
                require(
                    naturally_omitted && visibility.view,
                    "the actual caller did not omit the offscreen moving/animated ARMPW"
                );
                visibility.force_ordinary = true;
                render_match_surface();
                require(
                    visibility.omitted_count == 0 && find_walker() &&
                        find_walker()->plan.linked.drawn,
                    "the ordinary pre-planning reference did not plan the real walker"
                );
                const auto ordinary_surface = match_world_cpu_;
                const auto ordinary_picks = bounds_and_picks();
                const auto ordinary_readback = match_draw_read_back();
                visibility.force_ordinary = false;
                render_match_surface();
                require(
                    walker_omitted() && match_world_cpu_.rgb == ordinary_surface.rgb &&
                        bounds_and_picks() == ordinary_picks && !live_renderer_failed() &&
                        visibility.copy_preplan_omitted_count != 0 &&
                        visibility.whole_tick_postplan_omitted_count == 0 && visibility.view &&
                        visibility.view->width == match_world_cpu_.width &&
                        visibility.view->height == match_world_cpu_.height &&
                        match_zoom() == preplan_zoom,
                    "natural pre-planning omission changed frozen pixels, bounds or picks"
                );
                const auto copied_readback = match_draw_read_back();
                if (const char* difference =
                        draw_read_back_difference(ordinary_readback, copied_readback))
                    throw std::runtime_error(
                        std::string("copied-pose omission changed derived readback: ") + difference
                    );
                require(
                    match_->simulation().tick == frozen_tick &&
                        match_timing_.tick == frozen_presentation &&
                        match_->random_state() == frozen_random,
                    "pre-planning frozen comparisons changed simulation, presentation or RNG"
                );
                if (preplan_zoom < 1) {
                    // Hold the actual omitted input while the target changes;
                    // the old projection must not reach the resized consumer.
                    const auto held_layout = match_layout_;
                    match_layout_ = lay_out_match(resized_width, resized_height);
                    require(
                        !render_live_match_surface() && !live_renderer_active() &&
                            live_renderer_failed(),
                        "a low-zoom resized target accepted the held omitted frame"
                    );
                    render_match_surface();
                    require(
                        visibility.omitted_count == 0 &&
                            std::none_of(
                                models.draws.models.begin(),
                                models.draws.models.end(),
                                [](const auto& draw) { return draw.preplan_omitted; }
                            ) &&
                            match_world_cpu_.width ==
                                static_cast<uint32_t>(match_layout_.battlefield_width()) &&
                            match_world_cpu_.height ==
                                static_cast<uint32_t>(match_layout_.battlefield_height()) &&
                            match_->simulation().tick == frozen_tick &&
                            match_->random_state() == frozen_random && !match_->fault(),
                        "low-zoom target resize did not finish an ordinary unchanged-state replan"
                    );
                    match_layout_ = held_layout;
                    require(
                        turn_live_camera(ground_check_yaw, preplan_pitch),
                        "the low-zoom camera did not restore after target resize"
                    );
                    place_match_view(outside_view[0], outside_view[1]);
                    for (unsigned warm = 0; warm < maximum_preparation_frames && !walker_omitted();
                         ++warm)
                        render_match_surface();
                    require(
                        walker_omitted() && visibility.view &&
                            visibility.view->width == match_world_cpu_.width &&
                            visibility.view->height == match_world_cpu_.height,
                        "low-zoom resized-target recovery did not restore current-frame omission"
                    );
                }
                // A HELD RENDERER INPUT control changes the camera only
                // after the natural caller produced tagged omissions. The
                // late consumer must reject that exact stale frame contract.
                UnitPose mismatch_before, mismatch_after;
                capture_unit_pose(
                    match_->world().record.units[walker],
                    match_->runtime_state(walker).instance->model(),
                    mismatch_before
                );
                const auto mismatch_flags = match_->world().record.units[walker].flags;
                const auto mismatch_health = match_->world().record.units[walker].health;
                require(
                    turn_live_camera(ground_check_yaw + 7, preplan_pitch),
                    "the held pre-planning camera did not change"
                );
                require(
                    !render_live_match_surface() && !live_renderer_active() &&
                        live_renderer_failed(),
                    "a late camera mismatch accepted a held tagged model frame"
                );
                render_match_surface();
                capture_unit_pose(
                    match_->world().record.units[walker],
                    match_->runtime_state(walker).instance->model(),
                    mismatch_after
                );
                require(
                    visibility.omitted_count == 0 &&
                        std::none_of(
                            models.draws.models.begin(),
                            models.draws.models.end(),
                            [](const auto& draw) { return draw.preplan_omitted; }
                        ) &&
                        !match_world_cpu_.rgb.empty() && match_->simulation().tick == frozen_tick &&
                        match_timing_.tick == frozen_presentation &&
                        match_->random_state() == frozen_random &&
                        poses_equal(mismatch_before, mismatch_after) &&
                        match_->world().record.units[walker].flags == mismatch_flags &&
                        match_->world().record.units[walker].health == mismatch_health,
                    "late camera mismatch did not finish an ordinary replan with unchanged state"
                );
                require(
                    turn_live_camera(ground_check_yaw, preplan_pitch),
                    "the natural pre-planning camera did not restore after mismatch"
                );
                center_camera_on_unit(walker);
                render_match_surface();
                require(
                    walker_visible(),
                    "camera ingress did not rebuild the omitted real animated geometry"
                );
                const auto ingress = match_world_cpu_;
                const auto ingress_picks = bounds_and_picks();
                visibility.force_ordinary = true;
                render_match_surface();
                require(
                    match_world_cpu_.rgb == ingress.rgb && bounds_and_picks() == ingress_picks,
                    "camera ingress differs from its ordinary frozen reference"
                );
                visibility.force_ordinary = false;
                bool visible_animation{};
                for (unsigned animation_tick = 0; animation_tick < 12 && !visible_animation;
                     ++animation_tick) {
                    step_match_simulation();
                    set_presentation_alpha(0.5F);
                    render_match_surface();
                    visible_animation = walker_visible() &&
                                        models.presentation.units[walker].pieces_moved &&
                                        match_world_cpu_.rgb != ingress.rgb;
                }
                require(
                    visible_animation && !match_->fault(),
                    "the reentered real walking model did not continue visibly animating"
                );
                place_match_view(outside_view[0], outside_view[1]);
                render_match_surface();
                require(walker_omitted(), "the real moving walker was not omitted again");
                const auto fallback_tick = uint32_t{match_->simulation().tick};
                const auto fallback_random = match_->random_state();
                {
                    // An explicitly synthetic HELD RENDERER INPUT control:
                    // only actual caller-produced omissions may remain live.
                    // Preserve every index; no World, pose or tick is changed.
                    struct RestoreModels {
                        std::vector<ModelDraw>& target;
                        std::vector<ModelDraw> complete;

                        ~RestoreModels() { target = std::move(complete); }
                    } restore{models.draws.models, models.draws.models};

                    for (auto& draw : models.draws.models)
                        if (!draw.preplan_omitted)
                            draw.plan.linked.drawn = false;
                    require(
                        std::all_of(
                            models.draws.models.begin(),
                            models.draws.models.end(),
                            [](const auto& draw) { return !draw.plan.linked.drawn; }
                        ),
                        "the held omitted-only renderer control retained an active model"
                    );
                    set_live_models_on_card(false);
                    require(
                        !render_live_match_surface() && !live_renderer_active() &&
                            live_renderer_failed(),
                        "an omitted-only held frame lost its GPU without requesting replan"
                    );
                } // Restore the complete caller list before the classic replan.
                render_match_surface();
                require(
                    visibility.omitted_count == 0 &&
                        std::none_of(
                            models.draws.models.begin(),
                            models.draws.models.end(),
                            [](const auto& draw) { return draw.preplan_omitted; }
                        ) &&
                        !match_world_cpu_.rgb.empty(),
                    "classic fallback retained pre-planning omission tags"
                );
                require(
                    match_->simulation().tick == fallback_tick &&
                        match_->random_state() == fallback_random && !match_->fault(),
                    "the omitted-frame classic replan changed simulation or RNG"
                );
                // Preset 8 keeps cached ARMPW image history. Presets 10 and 11 may
                // leave invisible cached limbs and an uncached ARMJAM fork
                // waiting, then rebuild current geometry and fresh images.
                for (const bool stationary : {false, true}) {
                    if (stationary && !deferred_geometry_preset)
                        continue;
                    if (stationary) {
                        auto jammer_request = request;
                        jammer_request.type =
                            oa::sim::unit_spawn::find_type_index(spawn_type_names_, "ARMJAM");
                        require(jammer_request.type != 0, "the lazy fixture lacks stock ARMJAM");
                        const auto origin = match_->world().record.units[walker].position;
                        oa::sim::unit_spawn::Slot* jammer{};
                        constexpr std::array<std::array<int32_t, 2>, 4> spawn_offsets{
                            {{96, 0}, {-96, 0}, {0, 96}, {0, -96}}
                        };
                        for (const auto& offset : spawn_offsets) {
                            const int32_t x = origin.x + offset[0] * fixed;
                            const int32_t z = origin.z + offset[1] * fixed;
                            const auto ground = terrain.height(x, z);
                            if (ground < terrain.sea_level())
                                continue;
                            jammer_request.position = {
                                static_cast<uint32_t>(x),
                                static_cast<uint32_t>(ground * fixed),
                                static_cast<uint32_t>(z)
                            };
                            jammer = match_->create(jammer_request);
                            if (jammer && jammer->unit)
                                break;
                        }
                        require(jammer && jammer->unit, "the stock ARMJAM did not spawn");
                        jammer->unit->object_present = true;
                        walker = jammer->unit_index;
                        walker_id = jammer->record.id;
                        match_->set_unit_state_flags(
                            walker, oa::present::model::kUnitStateActivated, true
                        );
                        set_live_models_on_card(true);
                        require(
                            turn_live_camera(ground_check_yaw, preplan_pitch),
                            "the stationary geometry camera did not restore"
                        );
                        center_camera_on_unit(walker);
                        visibility.force_ordinary = true;
                        set_presentation_alpha(1);
                        step_match_simulation();
                        render_match_surface();
                        require(walker_visible(), "the activated stock ARMJAM did not warm");
                    }
                    namespace pacing = frame_pacing;
                    require(
                        match_timing_.actual_rate == oa::base::game_loop::normal_game_speed,
                        "the whole-tick fixture is not running at normal game speed"
                    );
                    const auto advance_slow_frame = [&](uint32_t batch) {
                        const auto before = match_timing_.tick;
                        for (uint32_t step = 0; step < batch; ++step)
                            step_match_simulation();
                        pacing::FrameTicks actual{};
                        actual.owed = static_cast<int32_t>(batch);
                        actual.ran = match_timing_.tick - before;
                        const float alpha = pacing::next_presentation_alpha(
                            tick_presentation_, match_timing_, actual, frame_time_ns_
                        );
                        require(
                            actual.ran == batch && !actual.whole && alpha == 1.0F,
                            "production presentation did not hold the real slow batch whole"
                        );
                        set_presentation_alpha(alpha);
                        observe_match_tick(models, *match_, draw_pool_.get());
                    };
                    const auto sprite_offset = [&](const present::SpriteBuffer& source,
                                                   const void* pointer) -> uint64_t {
                        if (!pointer)
                            return std::numeric_limits<uint64_t>::max();
                        const auto start = reinterpret_cast<uintptr_t>(source.pixels.data());
                        const auto at = reinterpret_cast<uintptr_t>(pointer);
                        require(
                            !source.pixels.empty() && at >= start &&
                                at - start < source.pixels.size(),
                            "the lifecycle fixture sprite does not own its image plane"
                        );
                        return at - start;
                    };
                    const auto clone_sprite = [&](const present::SpriteBuffer& source) {
                        present::SpriteBuffer copy{source.sprite, source.pixels};
                        const auto relocate = [&](const void* pointer) -> void* {
                            if (!pointer)
                                return nullptr;
                            return copy.pixels.data() + sprite_offset(source, pointer);
                        };
                        copy.sprite.data = relocate(source.sprite.data);
                        copy.sprite.aux = relocate(source.sprite.aux);
                        return copy;
                    };
                    const auto clone_state = [&](const present::model::ModelState& source) {
                        require(
                            !source.finer && !source.build_bands,
                            "the lifecycle fixture unexpectedly has a sampled/build override"
                        );
                        present::model::ModelState copy;
                        copy.cache = source.cache;
                        copy.transforms_dirty = source.transforms_dirty;
                        copy.image = clone_sprite(source.image);
                        copy.deferred_image = source.deferred_image;
                        copy.deferred_image_depth = source.deferred_image_depth;
                        copy.image_unfinished = source.image_unfinished;
                        copy.shadow = clone_sprite(source.shadow);
                        copy.shift = source.shift;
                        copy.pieces = source.pieces;
                        copy.image_builds = source.image_builds;
                        copy.build_bands = source.build_bands;
                        return copy;
                    };

                    struct Lifecycle {
                        std::vector<uint64_t> fields;
                        std::vector<uint8_t> image, shadow;
                        bool operator==(const Lifecycle&) const = default;
                    };

                    const auto lifecycle = [&](const present::model::ModelState& state,
                                               bool image_history_only = false) {
                        Lifecycle out;
                        const auto add = [&](auto value) {
                            out.fields.push_back(static_cast<uint64_t>(value));
                        };
                        if (!image_history_only)
                            add(state.cache.draws);
                        add(state.cache.has_image);
                        add(state.cache.image_has_mask);
                        add(state.cache.anchor_x);
                        add(state.cache.anchor_y);
                        if (!image_history_only)
                            add(state.transforms_dirty);
                        add(state.deferred_image_depth);
                        add(state.image_unfinished);
                        add(state.image_builds);
                        if (!image_history_only) {
                            add(state.shift.xy);
                            add(state.shift.xz);
                            add(state.shift.yz);
                        }
                        add(bool(state.deferred_image));
                        if (state.deferred_image) {
                            add(state.deferred_image->width);
                            add(state.deferred_image->height);
                            add(state.deferred_image->origin_x);
                            add(state.deferred_image->origin_y);
                        }
                        add(bool(state.finer));
                        add(bool(state.build_bands));
                        const auto sprite = [&](const present::SpriteBuffer& buffer) {
                            const auto& header = buffer.sprite;
                            add(header.width);
                            add(header.height);
                            add(header.origin_x);
                            add(header.origin_y);
                            add(header.key);
                            add(header.encoding);
                            add(header.child_count);
                            add(header.child_draw_mode);
                            add(header.reserved_after_child_draw_mode);
                            add(sprite_offset(buffer, header.data));
                            add(sprite_offset(buffer, header.aux));
                        };
                        sprite(state.image);
                        sprite(state.shadow);
                        add(state.pieces.size());
                        for (const auto& piece : state.pieces) {
                            add(piece.translation.x);
                            add(piece.translation.y);
                            add(piece.translation.z);
                            add(piece.rotation.xy);
                            add(piece.rotation.xz);
                            add(piece.rotation.yz);
                            add(piece.flags);
                        }
                        out.image = state.image.pixels;
                        out.shadow = state.shadow.pixels;
                        return out;
                    };
                    const auto same_vector = [](const auto& a, const auto& b) {
                        return a.x == b.x && a.y == b.y && a.z == b.z;
                    };
                    const auto same_rotation = [](const auto& a, const auto& b) {
                        return a.xy == b.xy && a.xz == b.xz && a.yz == b.yz;
                    };
                    const auto same_derived = [&](const auto& a, const auto& b) {
                        if (a.model_handle() != b.model_handle() ||
                            a.owner_token() != b.owner_token() ||
                            a.root_piece() != b.root_piece() ||
                            a.transforms_dirty() != b.transforms_dirty() ||
                            a.pieces().size() != b.pieces().size())
                            return false;
                        for (std::size_t index = 0; index < a.pieces().size(); ++index) {
                            const auto& x = a.pieces()[index];
                            const auto& y = b.pieces()[index];
                            if (x.object_index != y.object_index || x.parent != y.parent ||
                                x.first_child != y.first_child ||
                                x.next_sibling != y.next_sibling || x.flags != y.flags ||
                                x.transform_marker != y.transform_marker ||
                                !same_vector(x.translation, y.translation) ||
                                !same_rotation(x.rotation, y.rotation) ||
                                !same_vector(x.built_translation, y.built_translation) ||
                                !same_rotation(x.built_rotation, y.built_rotation) ||
                                !same_vector(x.transformed_origin, y.transformed_origin) ||
                                x.transformed_vertices.size() != y.transformed_vertices.size())
                                return false;
                            for (std::size_t vertex = 0; vertex < x.transformed_vertices.size();
                                 ++vertex)
                                if (!same_vector(
                                        x.transformed_vertices[vertex],
                                        y.transformed_vertices[vertex]
                                    ))
                                    return false;
                        }
                        return true;
                    };
                    const auto same_points = [&](const auto& first, const auto& second) {
                        if (first.pieces().size() != second.pieces().size())
                            return false;
                        for (std::size_t piece = 0; piece < first.pieces().size(); ++piece) {
                            const auto& a = first.pieces()[piece];
                            const auto& b = second.pieces()[piece];
                            if (!same_vector(a.transformed_origin, b.transformed_origin) ||
                                a.transformed_vertices.size() != b.transformed_vertices.size())
                                return false;
                            for (std::size_t vertex = 0; vertex < a.transformed_vertices.size();
                                 ++vertex)
                                if (!same_vector(
                                        a.transformed_vertices[vertex],
                                        b.transformed_vertices[vertex]
                                    ))
                                    return false;
                        }
                        return true;
                    };
                    auto& canonical = match_->runtime_state(walker).instance->model();
                    auto& canonical_state = models.units[walker].state;
                    const auto far_geometry =
                        preplanning_visibility::prepare_geometry(canonical.model_handle());
                    preplanning_visibility::Scratch far_scratch;
                    std::size_t far_bound_frames{};
                    std::size_t far_rejected_frames{};
                    const auto check_far_geometry = [&] {
                        const auto box = preplanning_visibility::bound_far_instance(
                            far_geometry, canonical, far_scratch
                        );
                        require(bool(box), "the real stock pose refused the integer-radius bound");
                        std::vector<std::string_view> names;
                        names.reserve(canonical.pieces().size());
                        for (const auto& piece : canonical.pieces())
                            names.push_back(
                                canonical.model_handle()->objects[piece.object_index].name
                            );
                        auto fresh = oa::sim::model_runtime::make_instance(
                            canonical.model_handle(), canonical.owner_token(), names
                        );
                        require(
                            fresh.pieces().size() == canonical.pieces().size(),
                            "the fresh stock radius reference changed the piece count"
                        );
                        for (std::size_t piece = 0; piece < canonical.pieces().size(); ++piece) {
                            const auto& raw = canonical.pieces()[piece];
                            auto& target = fresh.pieces()[piece];
                            require(
                                raw.object_index == target.object_index,
                                "the fresh stock radius reference changed the COB piece order"
                            );
                            target.translation = raw.translation;
                            target.rotation = raw.rotation;
                            target.flags = raw.flags;
                        }
                        present::model::ModelState fresh_state;
                        fresh_state.shift = canonical_state.shift;
                        present::model::ModelRef reference;
                        reference.instance = &fresh;
                        reference.state = &fresh_state;
                        reference.unit = &match_->world().record.units[walker];
                        present::model::set_model_shift(
                            reference,
                            {reference.unit->bank,
                             static_cast<int16_t>(reference.unit->heading),
                             reference.unit->pitch}
                        );
                        fresh.rebuild_transforms(fresh_state.shift);
                        constexpr auto visible =
                            static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::visible);
                        for (const auto& piece : fresh.pieces())
                            if ((piece.flags & visible) != 0)
                                for (const auto& vertex : piece.transformed_vertices)
                                    require(
                                        vertex.x >= box->low.x && vertex.x <= box->high.x &&
                                            vertex.y >= box->low.y && vertex.y <= box->high.y &&
                                            vertex.z >= box->low.z && vertex.z <= box->high.z,
                                        "the integer-radius cube missed a fresh stock vertex"
                                    );
                        ++far_bound_frames;
                    };
                    // Build an independent current-pose reference. No retained recipe
                    // or production deferred-image resolver participates in it.
                    const auto current_geometry = [&](const auto& source, const auto& state) {
                        auto current = source;
                        present::model::ModelState fresh;
                        fresh.shift = state.shift;
                        present::model::ModelRef reference;
                        reference.instance = &current;
                        reference.state = &fresh;
                        reference.unit = &match_->world().record.units[walker];
                        present::model::update_model_transforms(reference);
                        return current;
                    };
                    const auto fresh_image_state = [&](const auto& state) {
                        present::model::ModelState fresh;
                        fresh.shift = state.shift;
                        fresh.image_builds = state.image_builds;
                        return fresh;
                    };
                    const auto draw_count_waited = [](uint32_t current, uint32_t previous) {
                        return current == previous || current == 0;
                    };
                    const auto canonical_plan = [&] {
                        const auto plan = std::find_if(
                            models.unit_plans.plans.begin(),
                            models.unit_plans.plans.end(),
                            [&](const auto& candidate) { return candidate.unit_index == walker; }
                        );
                        return plan != models.unit_plans.plans.end() && !plan->from_copies &&
                               plan->model.instance == &canonical &&
                               plan->shown.instance == &canonical &&
                               plan->shown.state == &canonical_state;
                    };
                    set_live_models_on_card(true);
                    require(
                        turn_live_camera(ground_check_yaw, preplan_pitch),
                        "the whole-tick camera did not restore"
                    );
                    place_match_view(outside_view[0], outside_view[1]);
                    visibility.force_ordinary = true;
                    render_match_surface();
                    std::size_t lazy_frames{};
                    constexpr unsigned maximum_lazy_attempts = 8;
                    const auto copied_plan = [&] {
                        const auto found = std::find_if(
                            models.unit_plans.plans.begin(),
                            models.unit_plans.plans.end(),
                            [&](const auto& candidate) { return candidate.unit_index == walker; }
                        );
                        return found != models.unit_plans.plans.end() && found->from_copies &&
                               found->model.instance == &canonical &&
                               found->shown.instance == &models.presentation.units[walker].instance;
                    };
                    if (deferred_geometry_preset && !stationary) {
                        // Each attempt starts a real tick and draws the optimized
                        // copy first. Effects may already have refreshed one tick's
                        // geometry; require an actual geometry deferral within the bound.
                        auto canonical_before_copy = canonical;
                        auto state_before_copy = clone_state(canonical_state);
                        uint32_t copy_tick{};
                        auto copy_random = match_->random_state();
                        auto copy_world = match_draw_read_back().world;
                        UnitPose copy_pose_before, copy_pose_after;
                        bool geometry_waited{};
                        for (unsigned attempt = 0;
                             attempt < maximum_lazy_attempts && !geometry_waited;
                             ++attempt) {
                            step_match_simulation();
                            observe_match_tick(models, *match_, draw_pool_.get());
                            set_presentation_alpha(0.5F);
                            visibility.force_ordinary = false;
                            canonical_before_copy = canonical;
                            state_before_copy = clone_state(canonical_state);
                            const auto copy_builds =
                                models.presentation.units[walker].state.image_builds;
                            const auto copy_draws =
                                models.presentation.units[walker].state.cache.draws;
                            copy_tick = match_->simulation().tick;
                            copy_random = match_->random_state();
                            copy_world = match_draw_read_back().world;
                            capture_unit_pose(
                                match_->world().record.units[walker], canonical, copy_pose_before
                            );
                            render_match_surface();
                            const auto& fresh = models.deferred_geometry.units.at(walker);
                            require(
                                copied_plan() && walker_omitted() && fresh.fresh_source_images &&
                                    fresh.fresh_copy_images &&
                                    visibility.copy_preplan_omitted_count != 0 &&
                                    same_points(canonical, canonical_before_copy) &&
                                    canonical.materialization_revision() ==
                                        canonical_before_copy.materialization_revision() &&
                                    lifecycle(canonical_state, true) ==
                                        lifecycle(state_before_copy, true) &&
                                    draw_count_waited(
                                        canonical_state.cache.draws, state_before_copy.cache.draws
                                    ) &&
                                    models.presentation.units[walker].state.image_builds ==
                                        copy_builds &&
                                    models.presentation.units[walker].state.cache.draws <=
                                        copy_draws &&
                                    match_->simulation().tick == copy_tick &&
                                    match_->random_state() == copy_random,
                                "the optimized-first copy did not defer both image plans"
                            );
                            geometry_waited = fresh.fresh_geometry;
                        }
                        require(
                            geometry_waited,
                            "the optimized-first copy never deferred current canonical geometry"
                        );
                        set_presentation_alpha(1);
                        render_match_surface();
                        const auto& fresh = models.deferred_geometry.units.at(walker);
                        require(
                            canonical_plan() && walker_omitted() && fresh.fresh_geometry &&
                                fresh.fresh_source_images && fresh.fresh_copy_images &&
                                same_points(canonical, canonical_before_copy) &&
                                canonical.materialization_revision() ==
                                    canonical_before_copy.materialization_revision() &&
                                lifecycle(canonical_state, true) ==
                                    lifecycle(state_before_copy, true) &&
                                draw_count_waited(
                                    canonical_state.cache.draws, state_before_copy.cache.draws
                                ),
                            "copy-to-whole invisibility advanced geometry or stale image history"
                        );
                        capture_unit_pose(
                            match_->world().record.units[walker], canonical, copy_pose_after
                        );
                        require(
                            poses_equal(copy_pose_before, copy_pose_after) &&
                                match_draw_read_back().world == copy_world &&
                                match_->simulation().tick == copy_tick &&
                                match_->random_state() == copy_random,
                            "copy-to-whole rendering changed raw pose, world, clock or RNG"
                        );
                        visibility.force_ordinary = true;
                    }
                    for (const uint32_t batch : {2U, 3U, 4U}) {
                        const auto fixed_position = match_->world().record.units[walker].position;
                        advance_slow_frame(batch);
                        if (stationary) {
                            const auto current = match_->world().record.units[walker].position;
                            require(
                                current.x == fixed_position.x && current.z == fixed_position.z,
                                "the stationary ARMJAM moved during its animation ticks"
                            );
                        }
                        const auto before_instance = canonical;
                        const auto before_deferred =
                            walker < models.deferred_geometry.units.size()
                                ? std::optional{models.deferred_geometry.units[walker]}
                                : std::nullopt;
                        const auto before_state = clone_state(canonical_state);
                        if (deferred_geometry_preset) {
                            check_far_geometry();
                            require(
                                same_derived(canonical, before_instance) &&
                                    canonical.materialization_revision() ==
                                        before_instance.materialization_revision() &&
                                    lifecycle(canonical_state) == lifecycle(before_state),
                                "the stock radius reference materialized canonical renderer state"
                            );
                        }
                        const auto batch_tick = uint32_t{match_->simulation().tick};
                        const auto random = match_->random_state();
                        UnitPose raw_before, raw_after;
                        capture_unit_pose(
                            match_->world().record.units[walker], canonical, raw_before
                        );
                        visibility.force_ordinary = true;
                        render_match_surface();
                        const auto* ordinary_draw = find_walker();
                        require(
                            canonical_plan() && ordinary_draw && ordinary_draw->plan.linked.drawn &&
                                ordinary_draw->model.instance == &canonical &&
                                ordinary_draw->model.state == &canonical_state &&
                                visibility.whole_tick_postplan_omitted_count == 0 &&
                                visibility.whole_tick_preplan_omitted_count == 0,
                            "slow-frame ordinary reference did not use the canonical model"
                        );
                        const auto ordinary_picture = match_world_cpu_;
                        const auto ordinary_bounds = bounds_and_picks();
                        const auto ordinary_instance = canonical;
                        const auto ordinary_lifecycle = lifecycle(canonical_state);
                        const auto ordinary_batch_readback = match_draw_read_back();
                        if (deferred_geometry_preset) {
                            preplanning_visibility::FrameView far_view;
                            require(
                                prepare_preplanning_visibility_frame(far_view),
                                "the real stock radius proof lacks its current native frame"
                            );
                            const auto plan = std::find_if(
                                models.unit_plans.plans.begin(),
                                models.unit_plans.plans.end(),
                                [&](const auto& candidate) {
                                    return candidate.unit_index == walker;
                                }
                            );
                            require(
                                plan != models.unit_plans.plans.end(),
                                "the real stock radius proof lost its canonical plan"
                            );
                            preplanning_visibility::Eligibility gate;
                            gate.enhanced = gate.local = gate.rig_resolved = gate.ground_resolved =
                                gate.gpu_type_supported = gate.budget_safe =
                                    gate.native_geometry_resolved = gate.fog_seen =
                                        gate.ordinary_model_path = true;
                            gate.frame = models.presentation.draw;
                            gate.owner_token = plan->preplanning_owner;
                            gate.generation = plan->preplanning_generation;
                            gate.rig_generation =
                                models.presentation.units[walker].instance_generation;
                            gate.sea_level = match_->state().game.sea_level;
                            gate.ground_height = ordinary_draw->plan.model.ground;
                            far_rejected_frames += preplanning_visibility::far_rejection_proof(
                                far_geometry, ordinary_draw->model, far_view, gate, far_scratch
                            );
                        }
                        if (!stationary && deferred_geometry_preset)
                            require(
                                canonical_state.image_builds > before_state.image_builds,
                                "the real cached ARMPW animation did not require an image rebuild"
                            );
                        // Replay exactly the same renderer-owned starting state;
                        // no raw World pose, clock, script or RNG is changed.
                        canonical = before_instance;
                        canonical_state = clone_state(before_state);
                        if (before_deferred)
                            models.deferred_geometry.units.at(walker) = *before_deferred;
                        visibility.force_ordinary = false;
                        render_match_surface();
                        const auto* postplan = find_walker();
                        const auto* waiting = walker < models.deferred_geometry.units.size()
                                                  ? &models.deferred_geometry.units[walker]
                                                  : nullptr;
                        const bool fresh_images = waiting && waiting->fresh_source_images;
                        const bool lazy = waiting && waiting->fresh_geometry;
                        if (deferred_geometry_preset)
                            require(
                                fresh_images,
                                "the enhanced preset did not defer offscreen image planning"
                            );
                        require(
                            canonical_plan() && postplan && postplan->preplan_omitted &&
                                !postplan->plan.linked.drawn &&
                                postplan->model.instance == &canonical &&
                                postplan->model.state == &canonical_state &&
                                (visibility.whole_tick_postplan_omitted_count != 0 ||
                                 visibility.whole_tick_preplan_omitted_count != 0),
                            "real slow-frame canonical planning did not activate omission"
                        );
                        require(
                            match_world_cpu_.rgb == ordinary_picture.rgb &&
                                bounds_and_picks() == ordinary_bounds,
                            "whole-tick omission changed GPU output or picking"
                        );
                        const auto postplan_readback = match_draw_read_back();
                        if (fresh_images) {
                            lazy_frames += lazy;
                            require(
                                draw_count_waited(
                                    canonical_state.cache.draws, before_state.cache.draws
                                ) && lifecycle(canonical_state, true) ==
                                         lifecycle(before_state, true),
                                "fresh-image deferral advanced invisible image/cache planning"
                            );
                            require(
                                (!lazy || visibility.deferred_geometry_count != 0) &&
                                    same_points(canonical, before_instance) &&
                                    canonical.materialization_revision() ==
                                        before_instance.materialization_revision(),
                                "lazy planning rebuilt the retained canonical vectors"
                            );
                            if (lazy) {
                                const auto resolved = current_geometry(canonical, canonical_state);
                                require(
                                    same_derived(resolved, ordinary_instance),
                                    "independent current geometry differs from the eager geometry"
                                );
                            } else {
                                require(
                                    same_derived(canonical, ordinary_instance),
                                    "fresh effects geometry changed during image-only deferral"
                                );
                            }
                            const auto retained = canonical;
                            const auto revision = canonical.materialization_revision();
                            const auto repeated_readback = match_draw_read_back();
                            require(
                                same_derived(canonical, retained) && waiting->fresh_source_images &&
                                    waiting->fresh_geometry == lazy &&
                                    canonical.materialization_revision() == revision &&
                                    repeated_readback.pieces == postplan_readback.pieces,
                                "raw draw readback materialized pending canonical geometry"
                            );
                            require(
                                std::memcmp(
                                    ordinary_batch_readback.game.get(),
                                    postplan_readback.game.get(),
                                    sizeof(oa::Game)
                                ) == 0 &&
                                    ordinary_batch_readback.on_screen ==
                                        postplan_readback.on_screen &&
                                    ordinary_batch_readback.world == postplan_readback.world,
                                "lazy planning changed game state, on-screen order or world digest"
                            );
                        } else {
                            require(
                                same_derived(canonical, ordinary_instance) &&
                                    lifecycle(canonical_state) == ordinary_lifecycle,
                                "eager omission changed derived geometry or image/cache history"
                            );
                            if (const char* difference = draw_read_back_difference(
                                    ordinary_batch_readback, postplan_readback
                                ))
                                throw std::runtime_error(
                                    std::string("whole-tick post-plan draw changed ") + difference
                                );
                        }
                        capture_unit_pose(
                            match_->world().record.units[walker], canonical, raw_after
                        );
                        require(
                            poses_equal(raw_before, raw_after) &&
                                match_->simulation().tick == batch_tick &&
                                match_->random_state() == random && !match_->fault(),
                            "whole-tick frozen replay changed canonical pose, tick or RNG"
                        );
                    }
                    const bool lazy_preset = deferred_geometry_preset;
                    if (lazy_preset)
                        require(
                            far_bound_frames == 3 && far_rejected_frames != 0,
                            "the real stock radius bound did not enclose and reject actual frames"
                        );
                    require(
                        lazy_preset ? lazy_frames != 0 : lazy_frames == 0,
                        "the whole-tick lazy-geometry preset did not match actual activation"
                    );
                    if (lazy_preset) {
                        auto& pending = models.deferred_geometry.units.at(walker);
                        for (unsigned attempt = 0;
                             attempt < maximum_lazy_attempts && !pending.fresh_geometry;
                             ++attempt) {
                            advance_slow_frame(2);
                            render_match_surface();
                        }
                        require(
                            pending.fresh_geometry && canonical.transforms_dirty(),
                            "the real walking fixture did not retain dirty geometry for SFX"
                        );
                        auto expected_effect = canonical;
                        const auto& record = match_->world().record.units[walker];
                        expected_effect.rebuild_transforms(
                            {record.bank, static_cast<int16_t>(record.heading), record.pitch}
                        );
                        const auto effect_revision = canonical.materialization_revision();
                        const auto effect_tick = uint32_t{match_->simulation().tick};
                        const auto effect_random = match_->random_state();
                        // An unhandled code refreshes and reads the real effect origin,
                        // then emits no particle and consumes no random number.
                        constexpr int32_t unhandled_origin_effect = 0x100;
                        offline_effects_.emit_sfx(
                            match_->world().slots[walker],
                            canonical.root_piece(),
                            unhandled_origin_effect
                        );
                        require(
                            canonical.materialization_revision() != effect_revision &&
                                same_derived(canonical, expected_effect),
                            "the actual SFX adapter did not refresh retained canonical geometry"
                        );
                        const auto effect_geometry = canonical;
                        const auto refreshed_revision = canonical.materialization_revision();
                        pending.observe_fresh(canonical);
                        require(
                            !pending.fresh_geometry && pending.fresh_source_images &&
                                same_derived(canonical, effect_geometry) &&
                                canonical.materialization_revision() == refreshed_revision &&
                                match_->simulation().tick == effect_tick &&
                                match_->random_state() == effect_random,
                            "an old draw recipe replaced newer SFX geometry or changed simulation"
                        );
                        for (unsigned attempt = 0;
                             attempt < maximum_lazy_attempts && !pending.fresh_geometry;
                             ++attempt) {
                            advance_slow_frame(2);
                            render_match_surface();
                        }
                        require(
                            pending.fresh_geometry,
                            "the walker did not reenter lazy residency before camera ingress"
                        );
                    }
                    center_camera_on_unit(walker);
                    render_match_surface();
                    require(
                        walker_visible() && canonical_plan() &&
                            (walker >= models.deferred_geometry.units.size() ||
                             (!models.deferred_geometry.units[walker].fresh_geometry &&
                              !models.deferred_geometry.units[walker].fresh_source_images)),
                        "whole-tick camera ingress did not resolve canonical animated geometry"
                    );
                    const auto ingress_instance = canonical;
                    const auto whole_ingress = match_world_cpu_;
                    const auto whole_ingress_bounds = bounds_and_picks();
                    visibility.force_ordinary = true;
                    if (lazy_preset)
                        canonical_state = fresh_image_state(canonical_state);
                    render_match_surface();
                    require(
                        match_world_cpu_.rgb == whole_ingress.rgb &&
                            bounds_and_picks() == whole_ingress_bounds &&
                            same_derived(canonical, ingress_instance),
                        "whole-tick ingress differs from ordinary rendering"
                    );
                    visibility.force_ordinary = false;
                    if (lazy_preset && !stationary) {
                        require(
                            models.deferred_geometry.units.at(walker).fresh_copy_images,
                            "a whole-frame consumer discarded the unused copy-image obligation"
                        );
                        step_match_simulation();
                        observe_match_tick(models, *match_, draw_pool_.get());
                        set_presentation_alpha(0.5F);
                        render_match_surface();
                        auto& motion = models.presentation.units[walker];
                        require(
                            copied_plan() && walker_visible() &&
                                !models.deferred_geometry.units.at(walker).fresh_copy_images,
                            "the visible copy did not consume its own fresh image and geometry"
                        );
                        const auto copy_picture = match_world_cpu_;
                        const auto copy_picks = bounds_and_picks();
                        const auto copy_geometry = motion.instance;
                        const auto copy_tick = uint32_t{match_->simulation().tick};
                        const auto copy_random = match_->random_state();
                        const auto copy_world = match_draw_read_back().world;
                        motion.state = fresh_image_state(motion.state);
                        visibility.force_ordinary = true;
                        render_match_surface();
                        require(
                            match_world_cpu_.rgb == copy_picture.rgb &&
                                bounds_and_picks() == copy_picks &&
                                same_derived(motion.instance, copy_geometry) &&
                                match_draw_read_back().world == copy_world &&
                                match_->simulation().tick == copy_tick &&
                                match_->random_state() == copy_random,
                            "fresh visible copy differs from independently fresh frozen rendering"
                        );
                        visibility.force_ordinary = false;
                        set_presentation_alpha(1);
                    }
                    bool continued_animation{};
                    for (unsigned attempt = 0; attempt < 8 && !continued_animation; ++attempt) {
                        advance_slow_frame(2);
                        render_match_surface();
                        continued_animation = walker_visible() && canonical_plan() &&
                                              models.presentation.units[walker].pieces_moved &&
                                              match_world_cpu_.rgb != whole_ingress.rgb;
                    }
                    require(
                        continued_animation, "the whole-tick canonical walker stopped animating"
                    );
                    place_match_view(outside_view[0], outside_view[1]);
                    render_match_surface();
                    if (lazy_preset) {
                        auto& pending = models.deferred_geometry.units.at(walker);
                        for (unsigned attempt = 0;
                             attempt < maximum_lazy_attempts && !pending.fresh_geometry;
                             ++attempt) {
                            advance_slow_frame(2);
                            render_match_surface();
                        }
                        require(
                            pending.fresh_geometry,
                            "the producer-loss fixture did not actually retain lazy geometry"
                        );
                    }
                    require(
                        walker_omitted() && canonical_plan() &&
                            (visibility.whole_tick_postplan_omitted_count != 0 ||
                             visibility.whole_tick_preplan_omitted_count != 0),
                        "the whole-tick producer-loss fixture has no actual omission"
                    );
                    const auto postplan_tick = uint32_t{match_->simulation().tick};
                    const auto postplan_random = match_->random_state();
                    set_live_models_on_card(false);
                    require(
                        !render_live_match_surface() && live_renderer_failed() &&
                            !live_renderer_active(),
                        "a whole-tick omitted frame lost its producer without requesting replan"
                    );
                    render_match_surface();
                    require(
                        visibility.omitted_count == 0 &&
                            visibility.whole_tick_postplan_omitted_count == 0 &&
                            visibility.whole_tick_preplan_omitted_count == 0 &&
                            visibility.deferred_geometry_count == 0 &&
                            (walker >= models.deferred_geometry.units.size() ||
                             !models.deferred_geometry.units[walker].fresh_geometry ||
                             !find_walker()) &&
                            std::none_of(
                                models.draws.models.begin(),
                                models.draws.models.end(),
                                [](const auto& draw) { return draw.preplan_omitted; }
                            ) &&
                            match_->simulation().tick == postplan_tick &&
                            match_->random_state() == postplan_random &&
                            !match_world_cpu_.rgb.empty() && !match_->fault(),
                        "whole-tick producer loss did not complete the ordinary classic replan"
                    );
                    if (lazy_preset) {
                        // A classic coarse cull may leave an unused actor pending.
                        // Its visible consumer must build current geometry and a
                        // fresh image, independently of invisible image history.
                        const auto expected_classic = current_geometry(canonical, canonical_state);
                        center_camera_on_unit(walker);
                        render_match_surface();
                        const auto* classic_draw = find_walker();
                        require(
                            !live_renderer_active() && classic_draw &&
                                classic_draw->plan.linked.drawn &&
                                !models.deferred_geometry.units.at(walker).fresh_geometry &&
                                !models.deferred_geometry.units.at(walker).fresh_source_images &&
                                same_derived(canonical, expected_classic),
                            "the visible classic consumer did not resolve current actor geometry"
                        );
                        const auto classic_picture = match_world_cpu_;
                        const auto classic_picks = bounds_and_picks();
                        const auto classic_readback = match_draw_read_back();
                        visibility.force_ordinary = true;
                        canonical_state = fresh_image_state(canonical_state);
                        render_match_surface();
                        require(
                            match_world_cpu_.rgb == classic_picture.rgb &&
                                bounds_and_picks() == classic_picks &&
                                match_->simulation().tick == postplan_tick &&
                                match_->random_state() == postplan_random,
                            "visible classic geometry differs from the ordinary frozen redraw"
                        );
                        if (const char* difference =
                                draw_read_back_difference(classic_readback, match_draw_read_back()))
                            throw std::runtime_error(
                                std::string("classic geometry changed ") + difference
                            );
                        visibility.force_ordinary = false;
                    }
                    if (lazy_preset) {
                        // Both actors now walk in the real simulation. The earlier
                        // ARMJAM controls deliberately held its root stationary.
                        set_live_models_on_card(true);
                        require(
                            turn_live_camera(ground_check_yaw, preplan_pitch),
                            "the visible original-debt camera did not restore"
                        );
                        center_camera_on_unit(walker);
                        visibility.force_ordinary = true;
                        bool copy_moved{};
                        for (const auto& direction : walk_directions) {
                            const auto here = match_->world().record.units[walker].position;
                            const int32_t x = here.x / fixed + direction[0];
                            const int32_t z = here.z / fixed + direction[1];
                            if (x < 16 || z < 16 || x >= map_width - 16 || z >= map_height - 16)
                                continue;
                            const auto ground = terrain.height(x * fixed, z * fixed);
                            if (ground < terrain.sea_level())
                                continue;
                            (void)match_->issue_ground_move(
                                walker, {x * fixed, ground * fixed, z * fixed}, false
                            );
                            for (unsigned walk_tick = 0; walk_tick < 120 && !copy_moved;
                                 ++walk_tick) {
                                const auto before = match_->world().record.units[walker].position;
                                step_match_simulation();
                                set_presentation_alpha(0.5F);
                                center_camera_on_unit(walker);
                                render_match_surface();
                                const auto after = match_->world().record.units[walker].position;
                                const auto& motion = models.presentation.units[walker];
                                copy_moved = (before.x != after.x || before.z != after.z) &&
                                             motion.continued && motion.moved &&
                                             motion.pieces_moved && motion.rig_valid &&
                                             !motion.rig_primed && copied_plan() &&
                                             walker_visible();
                            }
                            if (copy_moved)
                                break;
                        }
                        require(copy_moved, "the visible original-debt actor did not really walk");
                        auto& motion = models.presentation.units[walker];
                        auto& pending = models.deferred_geometry.units.at(walker);
                        constexpr auto cached_piece =
                            static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::cached);
                        constexpr auto visible_piece =
                            static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::visible);
                        require(
                            std::any_of(
                                canonical.pieces().begin(),
                                canonical.pieces().end(),
                                [&](const auto& piece) {
                                    return (piece.flags & visible_piece) != 0 &&
                                           ((piece.flags & cached_piece) != 0) != stationary;
                                }
                            ),
                            "the stock visible-copy control lacks its cached or uncached pieces"
                        );
                        const auto independently_built_copy = [&] {
                            std::vector<std::string_view> names;
                            for (const auto& piece : motion.instance.pieces())
                                names.push_back(
                                    motion.instance.model_handle()->objects[piece.object_index].name
                                );
                            auto fresh = oa::sim::model_runtime::make_instance(
                                motion.instance.model_handle(), motion.instance.owner_token(), names
                            );
                            require(
                                fresh.pieces().size() == motion.instance.pieces().size(),
                                "the current-copy reference changed its piece count"
                            );
                            for (std::size_t piece = 0; piece < fresh.pieces().size(); ++piece) {
                                const auto& from = motion.instance.pieces()[piece];
                                auto& to = fresh.pieces()[piece];
                                require(
                                    from.object_index == to.object_index,
                                    "the current-copy reference changed its piece order"
                                );
                                to.translation = from.translation;
                                to.rotation = from.rotation;
                                to.flags = from.flags;
                            }
                            fresh.rebuild_transforms(motion.state.shift, true);
                            return fresh;
                        };
                        const auto visible_current_copy = [&] {
                            const auto* draw = find_walker();
                            return copied_plan() && walker_visible() && draw &&
                                   draw->model.instance == &motion.instance &&
                                   draw->model.state == &motion.state &&
                                   !motion.state.transforms_dirty &&
                                   !motion.instance.transforms_dirty() &&
                                   !pending.fresh_copy_images;
                        };
                        bool source_waited{};
                        bool source_geometry_waited{};
                        bool copy_animated{};
                        constexpr unsigned maximum_visible_attempts = 12;
                        for (unsigned attempt = 0; attempt < maximum_visible_attempts &&
                                                   (!source_geometry_waited || !copy_animated);
                             ++attempt) {
                            step_match_simulation();
                            observe_match_tick(models, *match_, draw_pool_.get());
                            set_presentation_alpha(0.5F);
                            center_camera_on_unit(walker);
                            const auto canonical_before = canonical;
                            const auto canonical_state_before = clone_state(canonical_state);
                            const auto debt_before = pending;
                            const auto copy_before = motion.instance;
                            const auto copy_state_before = clone_state(motion.state);
                            const auto attempt_tick = uint32_t{match_->simulation().tick};
                            const auto random = match_->random_state();
                            const auto save_state = match_world_digest();
                            UnitPose raw_before, raw_after;
                            capture_unit_pose(
                                match_->world().record.units[walker], canonical, raw_before
                            );
                            visibility.force_ordinary = false;
                            render_match_surface();
                            require(
                                visible_current_copy() && !match_->fault(),
                                "the original-debt control did not draw a current visible copy"
                            );
                            if (!pending.fresh_source_images)
                                continue;
                            source_waited = true;
                            source_geometry_waited |= pending.fresh_geometry;
                            require(
                                same_points(canonical, canonical_before) &&
                                    canonical.materialization_revision() ==
                                        canonical_before.materialization_revision() &&
                                    lifecycle(canonical_state, true) ==
                                        lifecycle(canonical_state_before, true) &&
                                    (!pending.fresh_geometry || canonical.transforms_dirty()),
                                "a visible copy advanced original vectors, snapshots or images"
                            );
                            require(
                                same_points(motion.instance, independently_built_copy()),
                                "the visible copy retained stale posed vertices"
                            );
                            const auto optimized_picture = match_world_cpu_;
                            const auto optimized_picks = bounds_and_picks();
                            const auto optimized_copy = motion.instance;
                            const auto optimized_copy_images = lifecycle(motion.state, true);
                            copy_animated |= !same_points(motion.instance, copy_before);
                            capture_unit_pose(
                                match_->world().record.units[walker], canonical, raw_after
                            );
                            require(
                                poses_equal(raw_before, raw_after) &&
                                    match_world_digest() == save_state &&
                                    match_->simulation().tick == attempt_tick &&
                                    match_->random_state() == random,
                                "visible original deferral changed canonical/save state or RNG"
                            );
                            canonical = canonical_before;
                            canonical_state = clone_state(canonical_state_before);
                            pending = debt_before;
                            motion.instance = copy_before;
                            motion.state = clone_state(copy_state_before);
                            visibility.force_ordinary = true;
                            render_match_surface();
                            require(
                                visible_current_copy() && !pending.fresh_source_images &&
                                    !pending.fresh_geometry &&
                                    match_world_cpu_.rgb == optimized_picture.rgb &&
                                    bounds_and_picks() == optimized_picks &&
                                    same_derived(motion.instance, optimized_copy) &&
                                    lifecycle(motion.state, true) == optimized_copy_images &&
                                    match_world_digest() == save_state &&
                                    match_->simulation().tick == attempt_tick &&
                                    match_->random_state() == random,
                                "visible original deferral differs from its eager current-copy draw"
                            );
                        }
                        require(
                            source_waited && source_geometry_waited && copy_animated,
                            "a real visible moving copy never skipped original presentation work"
                        );

                        // Newer SFX vectors discharge only geometry, while its
                        // canonical image remains unconsumed by the visible copy.
                        visibility.force_ordinary = false;
                        for (unsigned attempt = 0;
                             attempt < maximum_visible_attempts && !pending.fresh_geometry;
                             ++attempt) {
                            step_match_simulation();
                            set_presentation_alpha(0.5F);
                            center_camera_on_unit(walker);
                            render_match_surface();
                        }
                        require(
                            visible_current_copy() && pending.fresh_geometry &&
                                pending.fresh_source_images && canonical.transforms_dirty(),
                            "the visible SFX control did not retain dirty original geometry"
                        );
                        auto expected_sfx = canonical;
                        const auto& sfx_record = match_->world().record.units[walker];
                        expected_sfx.rebuild_transforms(
                            {sfx_record.bank,
                             static_cast<int16_t>(sfx_record.heading),
                             sfx_record.pitch}
                        );
                        const auto sfx_tick = uint32_t{match_->simulation().tick};
                        const auto sfx_random = match_->random_state();
                        const auto sfx_save = match_world_digest();
                        constexpr int32_t visible_unhandled_effect = 0x100;
                        offline_effects_.emit_sfx(
                            match_->world().slots[walker],
                            canonical.root_piece(),
                            visible_unhandled_effect
                        );
                        pending.observe_fresh(canonical);
                        require(
                            !pending.fresh_geometry && pending.fresh_source_images &&
                                same_derived(canonical, expected_sfx) &&
                                match_world_digest() == sfx_save &&
                                match_->simulation().tick == sfx_tick &&
                                match_->random_state() == sfx_random,
                            "visible-copy SFX lost image debt or changed canonical/save state"
                        );
                        render_match_surface();
                        require(
                            visible_current_copy() &&
                                same_points(motion.instance, independently_built_copy()),
                            "a visible copy froze its pose after the current SFX refresh"
                        );
                        set_presentation_alpha(1);
                        render_match_surface();
                        require(
                            canonical_plan() && walker_visible() && !pending.fresh_geometry &&
                                !pending.fresh_source_images,
                            "the whole-tick consumer did not resolve visible original debt"
                        );
                        const auto whole_picture = match_world_cpu_;
                        const auto whole_picks = bounds_and_picks();
                        const auto whole_instance = canonical;
                        visibility.force_ordinary = true;
                        // Regenerate only the image: a default ModelState would
                        // also replace the exact root just refreshed by SFX.
                        invalidate_model_images(canonical_state);
                        render_match_surface();
                        require(
                            match_world_cpu_.rgb == whole_picture.rgb &&
                                bounds_and_picks() == whole_picks &&
                                same_derived(canonical, whole_instance) &&
                                canonical.materialization_revision() ==
                                    whole_instance.materialization_revision() &&
                                match_world_digest() == sfx_save &&
                                match_->simulation().tick == sfx_tick &&
                                match_->random_state() == sfx_random,
                            "the whole-tick original differs from its fresh image reference"
                        );

                        // These HELD RENDERER INPUT controls replace only the
                        // copy. Cold and incompatible storage must consume the
                        // original before take_pose copies any retained vectors.
                        set_presentation_alpha(0.5F);
                        const auto check_copy_reentry = [&](unsigned kind) {
                            visibility.force_ordinary = false;
                            render_match_surface();
                            require(
                                visible_current_copy() && pending.fresh_source_images,
                                "the copy-reentry control did not start with original image debt"
                            );
                            const auto tick = uint32_t{match_->simulation().tick};
                            const auto random = match_->random_state();
                            const auto save_state = match_world_digest();
                            if (kind == 0) {
                                motion.instance = {};
                            } else if (kind == 1) {
                                std::vector<std::string_view> names;
                                for (const auto& piece : canonical.pieces())
                                    names.push_back(
                                        canonical.model_handle()->objects[piece.object_index].name
                                    );
                                motion.instance = oa::sim::model_runtime::make_instance(
                                    canonical.model_handle(), canonical.owner_token() ^ 1, names
                                );
                            } else {
                                require(
                                    !motion.instance.pieces().empty(),
                                    "the copy-shape control has no model pieces"
                                );
                                motion.instance.pieces().front().object_index =
                                    std::numeric_limits<uint32_t>::max();
                            }
                            render_match_surface();
                            require(
                                visible_current_copy() && !pending.fresh_source_images &&
                                    !pending.fresh_geometry &&
                                    same_points(motion.instance, independently_built_copy()) &&
                                    match_world_digest() == save_state &&
                                    match_->simulation().tick == tick &&
                                    match_->random_state() == random,
                                "a cold, foreign or incompatible copy skipped current original work"
                            );
                        };
                        for (unsigned kind = 0; kind < 3; ++kind)
                            check_copy_reentry(kind);
                        visibility.force_ordinary = false;
                        render_match_surface();
                        require(
                            visible_current_copy() && pending.fresh_source_images,
                            "the copy did not reenter original-only deferral"
                        );
                        models.unit_plans.snapshot_unlinked_vertices = true;
                        render_match_surface();
                        require(
                            visible_current_copy() && !pending.fresh_source_images &&
                                !pending.fresh_geometry,
                            "a snapshot consumer did not resolve visible original presentation"
                        );
                        models.unit_plans.snapshot_unlinked_vertices = false;
                        render_match_surface();
                        require(
                            visible_current_copy() && pending.fresh_source_images,
                            "the visible producer-loss fixture has no original debt"
                        );
                        const auto fallback_save = match_world_digest();
                        const auto producer_loss_tick = uint32_t{match_->simulation().tick};
                        const auto producer_loss_random = match_->random_state();
                        set_live_models_on_card(false);
                        render_match_surface();
                        require(
                            !pending.fresh_source_images && !pending.fresh_geometry &&
                                !pending.fresh_copy_images && !match_world_cpu_.rgb.empty() &&
                                match_world_digest() == fallback_save &&
                                match_->simulation().tick == producer_loss_tick &&
                                match_->random_state() == producer_loss_random && !match_->fault(),
                            "visible producer loss retained original debt or changed save state"
                        );
                        set_live_models_on_card(true);
                        require(
                            turn_live_camera(ground_check_yaw, preplan_pitch),
                            "the original-debt camera did not reenter GPU presentation"
                        );
                        render_match_surface();
                        render_match_surface();
                        require(
                            visible_current_copy() && pending.fresh_source_images &&
                                same_points(motion.instance, independently_built_copy()),
                            "the actual GPU copy did not reenter current original-only deferral"
                        );
                        set_presentation_alpha(1);
                        std::cout
                            << "live renderer check: visible moving "
                            << (stationary ? "ARMJAM" : "ARMPW")
                            << " copies keep current geometry and exact eager pixels/picks while "
                               "original vectors/images wait; whole ticks, SFX, cold/foreign/shape "
                               "copies, snapshots and producer loss resolve the required debt; "
                               "canonical/save state and RNG unchanged\n";
                    }
                    std::cout
                        << "live renderer check: real 2/3/4-tick normal-rate batches use "
                           "production whole presentation and canonical omission; "
                           "GPU pixels/bounds/picks match; legacy image history stays exact; "
                           "preset-10 invisible images wait and current geometry matches an "
                           "independent copy; raw readback retains pending vectors; ingress and "
                           "classic fallback build fresh current images; "
                           "pass; "
                        << "actor=" << (stationary ? "ARMJAM" : "ARMPW")
                        << " lazy frames=" << lazy_frames
                        << " stock radius bounds=" << far_bound_frames
                        << " stock helper rejections=" << far_rejected_frames << '\n';
                }
            } catch (...) {
                visibility.force_ordinary = false;
                set_live_models_on_card(true);
                set_presentation_alpha(1);
                throw;
            }
            visibility.force_ordinary = false;
            set_live_models_on_card(true);
            set_presentation_alpha(1);
            std::cout << "live renderer check: lighter far units="
                      << (proof.lighter_far_units ? "on" : "off") << " zoom=" << preplan_zoom
                      << " real stock walking and animated canonical units naturally omitted "
                         "with exact frozen pixels, bounds and picks; camera ingress animates; "
                         "held camera mismatch and omitted-only producer loss request genuine "
                         "classic replans\n";
        }
#include "runtime_live_root_prefix_check.inc"
        if (!options_.snapshot.empty()) {
            const auto differing_pixels = [](const renderer::Surface& left,
                                             const renderer::Surface& right) {
                if (left.width != right.width || left.height != right.height ||
                    left.rgb.size() != right.rgb.size())
                    return static_cast<std::size_t>(-1);
                std::size_t count = 0;
                for (std::size_t index = 0; index + 2 < left.rgb.size(); index += 3)
                    if (left.rgb[index] != right.rgb[index] ||
                        left.rgb[index + 1] != right.rgb[index + 1] ||
                        left.rgb[index + 2] != right.rgb[index + 2])
                        ++count;
                return count;
            };
            const auto card_frame = [&](bool lighter) {
                start_ground_match();
                require(live_renderer_active(), "the card switch-over did not draw on the card");
                auto chosen = engine_settings();
                chosen.lighter_far_units = lighter;
                chosen.smooth_motion = true;
                chosen.zoomed_out_units = oa::ui::engine_settings::ZoomedOutUnits::dots;
                chosen.zoomed_out_after = oa::ui::engine_settings::ZoomedOutAfter::one_half;
                apply_engine_settings(chosen);
                set_presentation_alpha(0.0F);
                match_zoom_ = match_zoom_target_ = 0.25F;
                for (int tick_step = 0; tick_step < 30; ++tick_step) {
                    step_match_simulation();
                    render_match_surface();
                }
                require(dots_frame(), "the card switch-over did not draw dots");
                match_zoom_ = match_zoom_target_ = 1.0F;
                set_presentation_alpha(0.5F);
                require(!dots_frame(), "the card switch-over stayed on dots at zoom 1");
                render_match_surface();
                std::size_t primed = 0;
                for (const auto& unit : match_models().presentation.units)
                    if (unit.rig_primed)
                        ++primed;
                std::cout << "live renderer check: root-capture switch-over card"
                          << (lighter ? " option-on" : " option-off") << " primed=" << primed
                          << '\n';
                return match_world_cpu_;
            };
            const auto card_off = card_frame(false);
            const auto card_on = card_frame(true);
            std::cout << "live renderer check: root-capture switch-over card differing_pixels "
                      << differing_pixels(card_off, card_on) << '\n';
        }
        leave_match();
    } catch (...) {
        finish_ground_check();
        throw;
    }
    finish_ground_check();
    std::cout << "live renderer check: " << borrowed_vertex_frames
              << " borrowed-vertex frames match captured pixels, bounds and picks\n";
    reset_live_renderer();
    return_to_skirmish_menu();
    std::cout
        << "live renderer check: actual Skirmish starts in classic view; mouse orbit changes "
           "the battlefield; middle-drag pans; rotated picking, selection and move orders "
           "work; fractional wheel zoom keeps the pointer anchored; Shift queues, contour "
           "overlays, movement interpolation and construction glow render; classic and 3D "
           "weapon, impact, nanolathe and cooling wreck effects obey settings; unlock, "
           "restrict, exact reset and "
           "target resize preserve the frozen frame; live picking and rendering remain fault-free "
           "as the simulation advances, without opening a window\n";
    return 0;
}

} // namespace oa::app
