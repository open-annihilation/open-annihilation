// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's camera input through the game's own runtime and its
// installed data: a skirmish whose events, keys and frames move the view,
// against the places the game showed before the battle camera every game shares
// moved it.
#include "oa/app/runtime.hpp"
#include "oa/app/shell/battle_camera.hpp"
#include "oa/app/shell/battle_camera_state.hpp"
#include "oa/sim/gameplay_input/order_cursor.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_assets.hpp"
#include "oa/ui/engine_settings.hpp"
#include "renderer_live_frame.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string_view>
#include <tuple>
#include <vector>

namespace oa::app {

// The launch window is main()'s, which this program replaces: it opens no
// window, so there is no first frame to note and none to let go.
void note_launch_frame() {
}

void release_launch_window() {
}

namespace {

/// The time one frame of the run stands for: 60 frames a second.
constexpr uint64_t kFrameNs = 1'000'000'000ULL / 60ULL;

/// Where the view stands after one step of the run.
struct Standing {
    std::string_view step{};
    double x{};     ///< the exact map column at the battlefield's left edge
    double z{};     ///< the exact map row at its top edge
    double zoom{};  ///< screen pixels a map pixel covers
    double yaw{};   ///< degrees turned
    double pitch{}; ///< degrees tilted
};

} // namespace

/// Reaches the runtime's own input and camera routines, as its friend.
struct TaCameraTestAccess {
    explicit TaCameraTestAccess(Runtime& runtime) : game(runtime) {}

    Runtime& game;
    std::vector<Standing> seen{};

    /// Opens a skirmish by the menus' own buttons and lays it out at 1024x768.
    [[nodiscard]] bool start() {
        game.exercise_click(menu::resource_name(menu::Button::single_player));
        game.exercise_click(entry::resource_name(entry::Button::skirmish));
        game.exercise_click(skirmish::resource_name(skirmish::Button::start));
        if (game.screen_ != Screen::match || !game.match_ || !game.selected_tnt_)
            return false;
        game.match_layout_ = game.lay_out_match(1024, 768);
        game.match_paused_ = false;
        game.stop_match_tracking();
        // A right-click player, whose settings record still says left.
        game.match_->state().game.interface_type = sim::gameplay_input::interface_right_click;
        game.frame_time_ns_ = kFrameNs;
        game.frame_run_clock_ns_ = kFrameNs;
        std::ignore = game.settle_view_offset(true, false, false);
        return true;
    }

    void note(std::string_view step) {
        const auto place = game.match_view_place();
        const auto angles = game.live_camera_angles();
        seen.push_back({step, place[0], place[1], game.match_zoom(), angles[0], angles[1]});
    }

    /// The classic view at zoom 1 with its corner at a map pixel.
    void classic(int32_t x, int32_t z) {
        game.reset_live_renderer();
        game.view_hold_ = {};
        game.match_zoom_ = game.match_zoom_target_ = 1.0F;
        game.set_camera_position(x, z, 0);
    }

    void frames(int count) {
        for (int frame = 0; frame < count; ++frame) {
            game.frame_time_ns_ += kFrameNs;
            game.step_match_zoom();
            game.pan_match_camera();
        }
    }

    /// Hands an event to the camera's two takers, in the order the game does.
    bool take(SDL_Event event) {
        return game.live_renderer_take_event(event) || game.middle_pan_take(event);
    }

    bool button(bool down, uint8_t which, float x, float y) {
        SDL_Event event{};
        event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        event.button.button = which;
        event.button.down = down;
        event.button.clicks = 1;
        event.button.x = x;
        event.button.y = y;
        return take(event);
    }

    bool motion(float x, float y, float dx, float dy) {
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.x = x;
        event.motion.y = y;
        event.motion.xrel = dx;
        event.motion.yrel = dy;
        game.match_pointer_x_ = x;
        game.match_pointer_y_ = y;
        return take(event);
    }

    bool wheel(float turn, float x, float y) {
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_WHEEL;
        event.wheel.y = turn;
        event.wheel.mouse_x = x;
        event.wheel.mouse_y = y;
        return game.live_renderer_take_event(event);
    }

    /// Gives the turned view the transform a frame drawn from here has.
    void draw() {
        std::size_t vertices = 0;
        OA_CHECK(game.aim_live_view_at_match(false, vertices));
    }

    void run_scrolls() {
        classic(600, 500);
        game.scroll_match_view(1, 0, 7.5);
        note("scroll right");
        game.scroll_match_view(-1, 1, 3.25);
        note("scroll left and down");
        game.match_zoom_ = game.match_zoom_target_ = 1.5F;
        game.scroll_match_view(1, -1, 10.0);
        note("scroll at zoom 1.5");
        classic(600, 500);
        frames(1);
        game.frame_run_scroll_ = 1;
        frames(4);
        game.frame_run_scroll_ = 0;
        note("four frames of a held key");
        game.pan_match_camera_by(12.5F, -30.0F);
        note("a finger's pan");
        classic(-90'000, -90'000);
        note("held at the map's start");
        game.scroll_match_view(-1, -1, 50.0);
        note("a scroll past the start");
        game.centre_view_on(700 * 65536 + 32768, 640 * 65536);
        note("centred on a point");
    }

    void run_zooms() {
        classic(600, 500);
        game.handle_match_zoom(3.0F, 300.0F, 260.0F, true);
        frames(5);
        note("wheel in, five frames");
        frames(120);
        note("wheel in, settled");
        game.handle_match_zoom(-3.0F, 300.0F, 260.0F, false);
        frames(120);
        note("wheel out again");
        OA_CHECK(game.zoom_match_from_key("camera.zoom-out-key"));
        frames(120);
        note("the zoom-out key");
        OA_CHECK(game.zoom_match_from_key("camera.zoom-reset"));
        frames(120);
        note("the zoom reset");
        game.handle_match_zoom(-40.0F, 300.0F, 260.0F, false);
        frames(240);
        note("the furthest zoom");
        classic(600, 500);
        game.zoom_match_about(1.7F, 500.0F, 300.0F);
        note("two fingers");
        classic(20, 20);
        game.zoom_match_about(0.5F, 140.0F, 40.0F);
        note("two fingers at the corner");
        auto off = game.engine_settings();
        off.view_past_map_edge = ui::engine_settings::ViewPastMapEdge::off;
        const auto kept = game.engine_settings();
        game.apply_engine_settings(off);
        classic(20, 20);
        game.scroll_match_view(-1, -1, 50.0);
        note("no view past the edge");
        game.apply_engine_settings(kept);
    }

    void run_middle_pan() {
        classic(600, 500);
        frames(1);
        OA_CHECK(button(true, SDL_BUTTON_MIDDLE, 500, 300));
        OA_CHECK(button(false, SDL_BUTTON_MIDDLE, 501, 300));
        OA_CHECK(!motion(600, 250, 99, -50));
        frames(10);
        note("a middle click's pan");
        SDL_Event key{};
        key.type = SDL_EVENT_KEY_DOWN;
        key.key.scancode = SDL_SCANCODE_A;
        OA_CHECK(game.middle_pan_take(key));
        frames(10);
        note("a key ends it");
        OA_CHECK(button(true, SDL_BUTTON_MIDDLE, 500, 300));
        OA_CHECK(!motion(420, 420, -80, 120));
        frames(10);
        // Another button ends the pan, and its release is taken as well.
        OA_CHECK(button(true, SDL_BUTTON_LEFT, 420, 420));
        OA_CHECK(button(false, SDL_BUTTON_LEFT, 420, 420));
        OA_CHECK(!button(false, SDL_BUTTON_LEFT, 420, 420));
        frames(10);
        note("a middle drag's pan");
    }

    /// The orbit drag, with the renderer able to draw the turned view.
    void run_turns() {
        classic(600, 500);
        draw();
        SDL_SetModState(SDL_KMOD_LALT);
        OA_CHECK(button(true, SDL_BUTTON_LEFT, 500, 300));
        OA_CHECK(motion(560, 280, 60, -20));
        note("an orbit drag");
        OA_CHECK(motion(400, 700, -160, 420));
        note("an orbit drag to the tilt's end");
        OA_CHECK(motion(540, 300, 140, -400));
        OA_CHECK(button(false, SDL_BUTTON_LEFT, 540, 300));
        SDL_SetModState(SDL_KMOD_NONE);
        note("the orbit drag let go");
        // The pointer lies past the map's corner, where there is no ground for
        // the zoom to keep still.
        game.place_match_view(-300.0, -200.0);
        draw();
        const auto& layout = game.match_layout_;
        OA_CHECK(
            wheel(2.0F, static_cast<float>(layout.left + 40), static_cast<float>(layout.top + 30))
        );
        note("the wheel in the turned view");
        game.place_match_view(600.0, 500.0);
        game.scroll_match_view(1, 1, 24.0);
        note("a scroll along the turned ground");
        draw();
        SDL_SetModState(SDL_KMOD_LALT | SDL_KMOD_LSHIFT);
        OA_CHECK(button(true, SDL_BUTTON_LEFT, 500, 300));
        OA_CHECK(motion(530, 340, 30, 40));
        OA_CHECK(button(false, SDL_BUTTON_LEFT, 530, 340));
        SDL_SetModState(SDL_KMOD_NONE);
        note("a camera-pan drag");
        OA_CHECK(button(true, SDL_BUTTON_MIDDLE, 500, 300));
        OA_CHECK(motion(490, 320, -10, 20));
        OA_CHECK(button(false, SDL_BUTTON_MIDDLE, 490, 320));
        note("the pan role's drag of the turned view");
        OA_CHECK(game.answer_live_view_key("camera.classic-view"));
        note("the classic view again");
        // A zoom out about the battlefield's far corner leaves the view past
        // its limits. A turn pulls it in, and the classic view stays there.
        classic(-90'000, -90'000);
        game.zoom_match_about(
            0.5F,
            static_cast<float>(layout.left + layout.battlefield_width() - 20),
            static_cast<float>(layout.top + layout.battlefield_height() - 20)
        );
        note("zoomed out past the limits");
        OA_CHECK(game.turn_live_camera(25.0F, -12.0F));
        note("pulled in by a turn");
        OA_CHECK(game.answer_live_view_key("camera.classic-view"));
        note("kept there by the classic view");
        // Full 3D turned off leaves the view where the turn pulled it.
        OA_CHECK(game.turn_live_camera(25.0F, -12.0F));
        const auto kept = game.engine_settings();
        auto off = kept;
        off.allow_full_3d = false;
        game.apply_engine_settings(off);
        note("Full 3D turned off");
        game.apply_engine_settings(kept);
    }

    /// Tells the camera of the turned frame the renderer would draw from here.
    void draw_frame() {
        auto& state = game.camera_->state();
        const auto& layout = game.match_layout_;
        game.camera_->settle_turn();
        const auto drawn = renderer_live_frame::prepare(
            *game.render_profile().terrain,
            state.pose,
            game.match_view_place(),
            game.match_zoom(),
            static_cast<float>(layout.battlefield_width()),
            static_cast<float>(layout.battlefield_height()),
            game.camera_->turned(),
            state.pivot_held,
            state.view.focus_y
        );
        OA_CHECK(drawn.projected);
        state.pivot_held = game.camera_->turned();
        game.camera_->note_drawn(drawn.view, drawn.projection);
    }

    /// The classic view's corner where the ground under its centre differs
    /// most in height from the ground a scroll down and to the right reaches.
    [[nodiscard]] std::array<int32_t, 2> uneven_corner(int32_t scroll) const {
        const auto& layout = game.match_layout_;
        const auto& terrain = *game.render_profile().terrain;
        constexpr int32_t margin = 400;
        constexpr int32_t stride = 32;
        const auto [width, height] = game.shown_map_size();
        int32_t steepest = -1;
        std::array<int32_t, 2> centre{};
        for (int32_t z = margin; z < height - margin - scroll; z += stride)
            for (int32_t x = margin; x < width - margin - scroll; x += stride) {
                const auto apart = std::abs(
                    static_cast<int32_t>(terrain.height(terrain.context, x, z)) -
                    static_cast<int32_t>(terrain.height(terrain.context, x + scroll, z + scroll))
                );
                if (apart > steepest) {
                    steepest = apart;
                    centre = {x, z};
                }
            }
        return {
            centre[0] - layout.battlefield_width() / 2, centre[1] - layout.battlefield_height() / 2
        };
    }

    /// Reset view keeps the ground in the middle of the view there after a
    /// turn, a tilt, a zoom and a scroll, in every order: over uneven ground,
    /// and with the view scrolled into two corners of the map.
    void check_reset_keeps_the_middle() {
        constexpr int32_t scroll = 200;
        OA_CHECK(uneven_resets(uneven_corner(scroll), 1, scroll) > 0);
        // Held to the map, so that ground lies in the view's middle there.
        const auto kept = game.engine_settings();
        auto held = kept;
        held.view_past_map_edge = oa::ui::engine_settings::ViewPastMapEdge::off;
        game.apply_engine_settings(held);
        constexpr int32_t far = 90'000;
        std::ignore = uneven_resets({far, far}, 1, far);
        std::ignore = uneven_resets({-far, -far}, -1, far);
        game.apply_engine_settings(kept);
    }

    /// Tries Reset view after the four moves in every order.
    ///
    /// @param corner the classic view's corner they start from
    /// @param way which way the scroll goes, on both axes
    /// @param scroll how far, in map pixels
    /// @return how often the ground in the middle lay at another height than
    ///     the one the view turned about
    int uneven_resets(const std::array<int32_t, 2>& corner, int32_t way, int32_t scroll) {
        const auto& layout = game.match_layout_;
        const auto half_width = layout.battlefield_width() / 2.0;
        const auto half_height = layout.battlefield_height() / 2.0;
        const auto middle_x = static_cast<float>(layout.left + half_width);
        const auto middle_y = static_cast<float>(layout.top + half_height);
        int uneven = 0;
        std::array<int, 4> order{0, 1, 2, 3};
        do {
            classic(corner[0], corner[1]);
            draw_frame();
            for (const int step : order) {
                if (step == 0) {
                    game.camera_->turn_by(35.0F, 0.0F);
                } else if (step == 1) {
                    game.camera_->turn_by(0.0F, -15.0F);
                } else if (step == 2) {
                    if (!wheel(2.0F, middle_x + 90.0F, middle_y - 60.0F))
                        game.handle_match_zoom(2.0F, middle_x + 90.0F, middle_y - 60.0F, false);
                    frames(120);
                } else {
                    game.scroll_match_view(
                        way, way, scroll * static_cast<double>(game.match_zoom())
                    );
                }
                draw_frame();
            }
            const auto pivot = static_cast<double>(game.camera_->state().view.focus_y);
            const auto ground = game.camera_->pick(middle_x, middle_y);
            OA_CHECK(ground.has_value() && game.camera_->turned());
            OA_CHECK(game.answer_live_view_key("camera.classic-view"));
            OA_CHECK(!game.camera_->turned());
            if (!ground)
                continue;
            if (std::abs(ground->y / 65536.0 - pivot) > 16.0)
                ++uneven;
            // The classic view lifts a point by half its height.
            const auto place = game.match_view_place();
            const auto zoom = static_cast<double>(game.match_zoom());
            const double column = (ground->x / 65536.0 - place[0]) * zoom;
            const double row = ((ground->z - ground->y / 2.0) / 65536.0 - place[1]) * zoom;
            OA_CHECK(std::abs(column - half_width) < 1.0 && std::abs(row - half_height) < 1.0);
        } while (std::next_permutation(order.begin(), order.end()));
        return uneven;
    }

    /// The view follows a unit on the map, and an aircraft past its left edge.
    /// A unit 84 high on row 842 is drawn on row 800, which stands in the middle.
    void run_follow() {
        classic(600, 500);
        const auto& slots = game.match_->world().slots;
        const auto found = std::find_if(slots.begin(), slots.end(), [](const auto& slot) {
            return slot.unit != nullptr && slot.record.type_index != 0;
        });
        OA_CHECK(found != slots.end());
        if (found == slots.end())
            return;
        auto* unit = found->unit;
        const uint32_t column = unit->position[0];
        const uint32_t height = unit->position[1];
        const uint32_t row = unit->position[2];
        game.match_tracking_ = true;
        game.tracked_match_unit_ = static_cast<uint16_t>(found - slots.begin());
        unit->position[0] = 900U * 65536U;
        unit->position[1] = 84U * 65536U;
        unit->position[2] = 842U * 65536U;
        game.camera_->follow();
        note("following on the map");
        unit->position[0] = static_cast<uint32_t>(-40 * 65536);
        game.camera_->follow();
        note("following left of the map");
        unit->position[0] = column;
        unit->position[1] = height;
        unit->position[2] = row;
        game.stop_match_tracking();
    }

    /// The minimap can aim the return from Whole map without jumping a screen.
    void check_whole_map_press() {
        classic(0, 0);
        auto chosen = game.engine_settings();
        chosen.max_zoom_out = ui::engine_settings::ZoomOutLimit::whole_map;
        game.apply_engine_settings(chosen);
        game.render_match_surface();
        const auto& radar = game.radar_picture_;
        const auto& layout = game.match_layout_;
        const auto [width, height] = game.shown_map_size();
        game.set_camera_position(
            (width - layout.battlefield_width()) / 2, (height - layout.battlefield_height()) / 2, 0
        );
        game.camera_->zoom_by_steps(-50.0F);
        frames(180);
        const auto from = game.match_view_place();
        OA_CHECK(
            game.pan_camera_from_radar(static_cast<float>(radar.x), static_cast<float>(radar.y))
        );
        double largest = 0;
        auto previous = from;
        for (int frame = 0; frame < 180; ++frame) {
            frames(1);
            const auto now = game.match_view_place();
            largest = std::max(largest, std::hypot(now[0] - previous[0], now[1] - previous[1]));
            previous = now;
        }
        const double distance = std::hypot(previous[0] - from[0], previous[1] - from[1]);
        OA_CHECK(distance > 1 && largest <= distance / 10);
    }

    void run_saved_views() {
        classic(612, 344);
        game.store_camera_bookmark(1);
        classic(80, 90);
        game.recall_camera_bookmark(1);
        note("a saved view");
    }

    void check_right_click_chords() {
        OA_CHECK(game.engine_settings().left_click_orders);
        const auto kept = game.camera_->state().roles;
        game.camera_->state().roles = {}; // the stock chords, as before a layout is read
        OA_CHECK(game.match_select_button() == SDL_BUTTON_LEFT);
        OA_CHECK(game.match_command_button() == SDL_BUTTON_RIGHT);
        OA_CHECK(game.minimap_role(SDL_BUTTON_LEFT, 0) != MinimapRole::none);
        OA_CHECK(game.minimap_role(SDL_BUTTON_RIGHT, 0) == MinimapRole::none);
        game.match_->state().game.interface_type = sim::gameplay_input::interface_left_click;
        OA_CHECK(game.minimap_role(SDL_BUTTON_LEFT, 0) == MinimapRole::none);
        OA_CHECK(game.minimap_role(SDL_BUTTON_RIGHT, 0) != MinimapRole::none);
        game.match_->state().game.interface_type = sim::gameplay_input::interface_right_click;
        game.camera_->state().roles = kept;
    }
};

namespace {

/// Where the view stood before the controller moved it. Two rows differ: a
/// unit's place is signed, so past the map's left edge the view stops at the
/// limit "held at the map's start" shows, not at the far one; and the classic
/// view stays where a turn pulled the view in.
constexpr std::array<Standing, 35> kRecorded{{
    {"scroll right", 607.5, 500, 1, 0, 0},
    {"scroll left and down", 604.25, 503.25, 1, 0, 0},
    {"scroll at zoom 1.5", 610.916667, 496.583333, 1.5, 0, 0},
    {"four frames of a held key", 663.999997, 500, 1, 0, 0},
    {"a finger's pan", 676.499997, 470, 1, 0, 0},
    {"held at the map's start", -409, -333, 1, 0, 0},
    {"a scroll past the start", -409.5, -333, 1, 0, 0},
    {"centred on a point", 291, 307, 1, 0, 0},
    {"wheel in, five frames", 622.118284, 548.660225, 1.30348194, 0, 0},
    {"wheel in, settled", 632.535952, 571.579095, 1.52087486, 0, 0},
    {"wheel out again", 600, 500, 1, 0, 0},
    {"the zoom-out key", 538.575017, 450.050014, 0.869565248, 0, 0},
    {"the zoom reset", 600, 500, 1, 0, 0},
    {"the furthest zoom", 505, 291, 0.5, 0, 0},
    {"two fingers", 721.470593, 602.529416, 1.70000005, 0, 0},
    {"two fingers at the corner", 20, 20, 0.5, 0, 0},
    {"no view past the edge", 0, 0, 1, 0, 0},
    {"a middle click's pan", 711.583591, 444.208205, 1, 0, 0},
    {"a key ends it", 711.583591, 444.208205, 1, 0, 0},
    {"a middle drag's pan", 622.831553, 577.336251, 1, 0, 0},
    {"an orbit drag", 600, 500, 1, 15, -5},
    {"an orbit drag to the tilt's end", 600, 500, 1, -25, 20},
    {"the orbit drag let go", 600, 500, 1, 10, -20},
    {"the wheel in the turned view", -305.568542, -197.812454, 1.32249999, 10, -20},
    {"a scroll along the turned ground", 621.971323, 520.098572, 1.32249999, 10, -20},
    {"a camera-pan drag", 592.799013, 485.287922, 1.32249999, 10, -20},
    {"the pan role's drag of the turned view", 596.829263, 464.600021, 1.32249999, 10, -20},
    {"the classic view again", 596.829263, 464.600021, 1.32249999, 0, 0},
    {"zoomed out past the limits", -1208, -979, 0.5, 0, 0},
    {"pulled in by a turn", -819, -666, 0.5, 25, -12},
    {"kept there by the classic view", -819, -666, 0.5, 0, 0},
    {"Full 3D turned off", -819, -666, 0.5, 0, 0},
    {"a saved view", 612, 344, 1, 0, 0},
    {"following on the map", 491, 467, 1, 0, 0},
    {"following left of the map", -409, 467, 1, 0, 0},
}};

bool near(double one, double other) {
    return std::abs(one - other) <= 1.0e-6 * std::max(1.0, std::abs(other));
}

void check_total_annihilation() {
    const auto folder = test::require_game_directory("Total Annihilation's camera input");
    auto assets = test::open_game_assets(folder);
    const auto scratch = std::filesystem::temp_directory_path() / "oa-ta-camera-adapter-test";
    std::filesystem::remove_all(scratch);
    std::filesystem::create_directories(scratch);
    Options options;
    options.game_dir = folder;
    options.preferences_file = scratch / "preferences.conf";
    options.user_folder = scratch / "user";
    options.skip_intro = options.headless_check = options.mute = options.fixed_clock = true;
    options.seed = 1;
    const Extension no_extension{};
    const auto game = std::make_unique<Runtime>(options, assets, no_extension);
    TaCameraTestAccess camera(*game);
    const bool started = camera.start();
    OA_CHECK(started);
    if (!started)
        return;
    camera.run_scrolls();
    camera.run_zooms();
    camera.run_middle_pan();
    camera.run_turns();
    camera.run_saved_views();
    camera.run_follow();
    camera.check_right_click_chords();
    camera.check_reset_keeps_the_middle();
    camera.check_whole_map_press();

    bool same = camera.seen.size() == kRecorded.size();
    for (std::size_t at = 0; same && at < kRecorded.size(); ++at) {
        const Standing& now = camera.seen[at];
        const Standing& then = kRecorded[at];
        same = now.step == then.step && near(now.x, then.x) && near(now.z, then.z) &&
               near(now.zoom, then.zoom) && near(now.yaw, then.yaw) && near(now.pitch, then.pitch);
    }
    OA_CHECK(same);
    if (!same)
        for (const Standing& now : camera.seen)
            std::printf(
                "    {\"%.*s\", %.9g, %.9g, %.9g, %.9g, %.9g},\n",
                static_cast<int>(now.step.size()),
                now.step.data(),
                now.x,
                now.z,
                now.zoom,
                now.yaw,
                now.pitch
            );
}

} // namespace
} // namespace oa::app

int main() {
    oa::app::check_total_annihilation();
    return oa::test::check_exit_status();
}
