// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle camera every game shares, through a small game made up here: what
// the camera remembers and its defaults, the members an adapter must supply,
// and what it does where a game leaves a member out. Total Annihilation's
// camera input is src/totala/app/ta_camera_adapter_test.cpp's.
#include "oa/app/shell/battle_camera.hpp"

#include "oa/app/shell/battle_camera_state.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/layout.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace oa::app {

namespace {

/// A battle of a made-up game: a battlefield of 800x600 frame pixels on a map
/// of 2000x1500, whose ground rises a pixel for every twenty to the right.
struct SmallGame {
    std::optional<GroundPoint> followed{};
    std::array<int32_t, 2> shake{};
    PlacedView placed{};
    /// The transform of the picture an adapter's ground_hit answers for.
    std::optional<renderer_live_camera::Matrix> pictured{};
    CameraArea area{0, 0, 800, 600};
    std::array<int32_t, 2> map{2000, 1500};
    int stops{};
    bool claims{};
    bool owned{}; ///< a panel or text entry owns the input
    bool armed{}; ///< an order waits for the select button's press

    [[nodiscard]] CameraAdapter adapter() {
        CameraAdapter made;
        made.context = this;
        made.play_area = [](void* context) { return static_cast<SmallGame*>(context)->area; };
        made.shown_map = [](void* context) { return static_cast<SmallGame*>(context)->map; };
        made.height_at = [](void*, int32_t map_x, int32_t) {
            return static_cast<float>(map_x) / 20.0F;
        };
        made.scroll_distance = [](void*, uint64_t elapsed_ns) {
            return static_cast<double>(elapsed_ns) / 1.0e6;
        };
        made.start_view = [](void*) { return std::optional<std::array<int32_t, 2>>{{300, 200}}; };
        made.view_placed = [](void* context, const PlacedView& view) {
            static_cast<SmallGame*>(context)->placed = view;
        };
        made.shake_offset = [](void* context) { return static_cast<SmallGame*>(context)->shake; };
        made.followed_point = [](void* context) {
            return static_cast<SmallGame*>(context)->followed;
        };
        made.follow_stopped = [](void* context) { ++static_cast<SmallGame*>(context)->stops; };
        made.game_key_claims = [](void* context, const ui::key_bindings::InputEvent&) {
            return static_cast<SmallGame*>(context)->claims;
        };
        made.input_owned = [](void* context) { return static_cast<SmallGame*>(context)->owned; };
        made.order_armed = [](void* context) { return static_cast<SmallGame*>(context)->armed; };
        return made;
    }
};

bool refuses(const CameraAdapter& adapter) {
    try {
        const BattleCamera camera(adapter);
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

ui::key_bindings::InputEvent press(uint8_t button, bool down, uint8_t modifiers) {
    ui::key_bindings::InputEvent event;
    event.kind = ui::key_bindings::InputKind::button;
    event.button = button;
    event.down = down;
    event.modifiers = modifiers;
    return event;
}

void check_state() {
    using State = BattleCamera::State;
    namespace choices = ui::engine_settings;
    static_assert(State::role_count == 16 && State::role_chord_limit == 4);
    const State fresh{};
    OA_CHECK(fresh.roles.chords.size() == 16 && fresh.roles.chords[0].size() == 4);
    OA_CHECK(!fresh.roles.ready && fresh.saved.size() == 4 && !fresh.saved[3].held);
    OA_CHECK(fresh.zoom == 1.0F && fresh.zoom_target == 1.0F);
    const State::Settings& chosen = fresh.settings;
    OA_CHECK(chosen.edge_scroll && chosen.middle_click_pan && chosen.wheel_zoom);
    OA_CHECK(chosen.allow_full_3d && !chosen.unlocked_camera && chosen.left_click_orders);
    OA_CHECK(!chosen.invert_pan && !chosen.invert_rotation && !chosen.invert_zoom);
    OA_CHECK(chosen.max_zoom_in == choices::ZoomInLimit::four_times);
    OA_CHECK(chosen.max_zoom_out == choices::ZoomOutLimit::automatic);
    OA_CHECK(chosen.past_map_edge == choices::ViewPastMapEdge::one_half);
}

void check_adapter_members() {
    SmallGame game;
    OA_CHECK(!refuses(game.adapter()));
    const auto without = [&](auto CameraAdapter::* member) {
        CameraAdapter lacking = game.adapter();
        lacking.*member = nullptr;
        return refuses(lacking);
    };
    OA_CHECK(without(&CameraAdapter::play_area));
    OA_CHECK(without(&CameraAdapter::shown_map));
    OA_CHECK(without(&CameraAdapter::height_at));
    OA_CHECK(without(&CameraAdapter::scroll_distance));
    OA_CHECK(without(&CameraAdapter::start_view));
    CameraAdapter half = game.adapter();
    half.store_view = [](void*, int32_t, int32_t, int32_t) {};
    OA_CHECK(refuses(half));
}

void check_places() {
    SmallGame game;
    BattleCamera camera(game.adapter());
    camera.start_battle();
    OA_CHECK(camera.view_camera() == (std::array<int32_t, 2>{300, 200}));

    // A shake moves the view drawn and leaves the place alone.
    game.shake = {3, -2};
    camera.set_position(400, 250, 7);
    OA_CHECK(camera.view_camera() == (std::array<int32_t, 2>{403, 248}));
    OA_CHECK(game.placed.x == 403 && game.placed.z == 248 && game.placed.flags == 7);
    OA_CHECK(camera.view_place() == (std::array<double, 2>{400.0, 250.0}));
    game.shake = {};

    // With no record of the game's own, the controller keeps the saved views.
    OA_CHECK(camera.take_action("camera.bookmark-set-4", nullptr));
    camera.set_position(10, 20, 0);
    OA_CHECK(camera.take_action("camera.bookmark-go-3", nullptr));
    OA_CHECK(camera.view_camera() == (std::array<int32_t, 2>{10, 20}));
    OA_CHECK(camera.take_action("camera.bookmark-go-4", nullptr));
    OA_CHECK(camera.view_camera() == (std::array<int32_t, 2>{400, 250}));
    OA_CHECK(!camera.take_action("camera.next-report", nullptr));

    // A key the game's own table binds stays the game's.
    ui::key_bindings::InputEvent key;
    key.down = true;
    game.claims = true;
    OA_CHECK(!camera.take_action("camera.bookmark-go-4", &key));
    game.claims = false;

    // The view follows the game's point, and a scroll ends that.
    game.followed = GroundPoint{1000 * 65536 + 32768, 0, 700 * 65536};
    camera.follow();
    OA_CHECK(camera.view_camera() == (std::array<int32_t, 2>{600, 400}) && game.placed.followed);
    const int stops = game.stops;
    CameraFrame frame;
    frame.time_ns = 1'000'000;
    OA_CHECK(!camera.scroll(frame) && game.stops == stops);
    frame.time_ns += 5'000'000;
    frame.pan_x = 1;
    OA_CHECK(camera.scroll(frame) && game.stops == stops + 1 && !game.placed.followed);
    OA_CHECK(camera.view_place() == (std::array<double, 2>{605.0, 400.0}));
    game.followed.reset();

    // The wheel zooms about the pointer: the map point under it stays there.
    camera.set_position(300, 200, 0);
    ui::key_bindings::InputEvent wheel;
    wheel.kind = ui::key_bindings::InputKind::wheel;
    OA_CHECK(camera.take_wheel(wheel, {.x = 200.0F, .y = 150.0F, .wheel = 2.0F}));
    for (int step = 0; step < 240; ++step) {
        frame.time_ns += 16'000'000;
        camera.ease_zoom(frame);
    }
    OA_CHECK(std::abs(camera.zoom() - 1.3225F) < 1.0e-5F);
    const auto zoomed = camera.view_place();
    OA_CHECK(std::abs(zoomed[0] + 200.0 / 1.3225 - 500.0) < 1.0e-2);
    OA_CHECK(std::abs(zoomed[1] + 150.0 / 1.3225 - 350.0) < 1.0e-2);
}

/// Start over one army and watch the map's middle in screen pixels. One
/// burst of notches must not put the whole journey into the first frame.
void check_whole_map() {
    namespace choices = ui::engine_settings;
    choices::EngineSettings settings;
    settings.max_zoom_out = choices::ZoomOutLimit::whole_map;
    // The Pass, Metal Heck, Town & Country, Canal Crossing, Troubled Waters
    // and Three Jewels. The last two leave room for the Kingdoms panels.
    constexpr std::array<std::array<int, 2>, 6> maps{
        {{3552, 1504}, {4160, 4064}, {8608, 8512}, {8192, 8704}, {2528, 1920}, {10208, 10112}}
    };
    constexpr std::array<std::array<int, 2>, 3> windows{{{640, 480}, {1920, 1080}, {2560, 1080}}};
    for (const auto& map : maps) {
        for (const auto& size : windows) {
            SmallGame game;
            game.map = map;
            const bool kingdoms = map == maps[4] || map == maps[5];
            const int panel = kingdoms || size[0] == 640 ? 128 : 256;
            const int bars = kingdoms ? 48 : panel / 2;
            game.area = {kingdoms ? 0 : panel, 0, size[0] - panel, size[1] - bars};
            BattleCamera camera(game.adapter());
            settings.view_past_map_edge =
                kingdoms ? choices::ViewPastMapEdge::off : choices::ViewPastMapEdge::one_half;
            camera.configure(settings);
            camera.start_battle();
            const double x = game.area.width / 2.0;
            const double y = game.area.height / 2.0;
            camera.set_position(
                map[0] / 5 - game.area.width / 2, map[1] / 4 - game.area.height / 2, 0
            );
            const auto middle = [&] {
                // Kingdoms draws the limited corner sent to the adapter. TA
                // can also draw the fraction of a pixel kept by the camera.
                const auto place =
                    kingdoms ? std::array<double, 2>{double(game.placed.x), double(game.placed.z)}
                             : camera.view_place();
                return std::array{
                    (map[0] / 2.0 - place[0]) * camera.zoom() - x,
                    (map[1] / 2.0 - place[1]) * camera.zoom() - y
                };
            };
            const auto moved = [&](std::array<double, 2> from = {}) {
                const auto to = middle();
                return std::hypot(to[0] - from[0], to[1] - from[1]);
            };
            CameraFrame frame;
            camera.ease_zoom(frame);
            const auto distance = moved();
            camera.zoom_by_steps(-50.0F);
            double largest = 0;
            for (int step = 0; step < 180; ++step) {
                const auto before = middle();
                frame.time_ns += 33'333'333;
                camera.ease_zoom(frame);
                largest = std::max(largest, moved(before));
            }
            const double outward = largest;
            const double residual = moved();
            OA_CHECK(largest <= distance / 10);
            OA_CHECK(moved() < 1);
            OA_CHECK(double(map[0]) * camera.zoom() <= game.area.width + 1);
            OA_CHECK(double(map[1]) * camera.zoom() <= game.area.height + 1);
            // On the way back the player aims at a unit away from the middle.
            camera.zoom_by_steps(
                50.0F,
                static_cast<float>(game.area.left + x * 0.9),
                static_cast<float>(y * 0.9),
                true
            );
            largest = 0;
            for (int step = 0; step < 180; ++step) {
                const auto before = middle();
                frame.time_ns += 33'333'333;
                camera.ease_zoom(frame);
                largest = std::max(largest, moved(before));
            }
            std::printf(
                "Map %dx%d at %dx%d: out %.3f/%.3f, centred within %.3f px, in %.3f/%.3f\n",
                map[0],
                map[1],
                size[0],
                size[1],
                outward,
                distance,
                residual,
                largest,
                moved()
            );
            OA_CHECK(moved() > 1 && largest <= moved() / 10);
        }
    }
}

void check_turn() {
    SmallGame game;
    BattleCamera camera(game.adapter());
    camera.start_battle();
    const auto down = press(1, true, ui::key_bindings::alt);
    const CameraPointer at{.x = 400.0F, .y = 300.0F};
    // The renderer has drawn no turned view yet, so no drag starts.
    OA_CHECK(!camera.take_drag(&down, at));
    camera.use_renderer({.turned_drawable = true, .furthest_zoom = 0.5F});
    OA_CHECK(!camera.pick(400.0F, 300.0F).has_value());
    OA_CHECK(camera.take_drag(&down, at));
    OA_CHECK(camera.take_drag(nullptr, {.x = 440.0F, .y = 280.0F, .dx = 40.0F, .moved = true}));
    OA_CHECK(camera.turned() && camera.pose().yaw_degrees == 10.0F);
    const auto up = press(1, false, 0);
    OA_CHECK(camera.take_drag(&up, at) && !camera.take_drag(&up, at));

    // No ground was drawn: the pick steps down the game's heights. The ground
    // under the battlefield's middle is at column 700, 35 high, which the
    // classic picture lifts by half its height.
    const auto middle = camera.pick(400.0F, 300.0F);
    OA_CHECK(middle.has_value());
    if (middle) {
        OA_CHECK(std::abs(middle->x / 65536.0 - 700.0) < 0.5);
        OA_CHECK(std::abs(middle->y / 65536.0 - 35.0) < 0.1);
        OA_CHECK(std::abs(middle->z / 65536.0 - 517.5) < 0.5);
    }
    const auto aside = camera.pick(520.0F, 210.0F);
    const auto drawn = camera.projection();
    OA_CHECK(aside.has_value() && drawn.has_value());
    if (aside && drawn) {
        const auto shown = renderer_live_camera::screen_point(
            *drawn,
            static_cast<float>(aside->x) / 65536.0F,
            static_cast<float>(aside->y) / 65536.0F,
            static_cast<float>(aside->z) / 65536.0F
        );
        OA_CHECK(std::abs(shown[0] - 520.0F) < 0.1F && std::abs(shown[1] - 210.0F) < 0.1F);
    }

    camera.use_renderer({});
    OA_CHECK(!camera.pick(400.0F, 300.0F).has_value());
}

/// A turned view zoomed while the picture shakes goes where it goes without the
/// shake, but for the pixel the ground's slope under the pointer makes.
void check_a_shaken_turn() {
    const auto place_after = [](std::array<int32_t, 2> shake) {
        SmallGame game;
        BattleCamera camera(game.adapter());
        camera.start_battle();
        camera.use_renderer({.turned_drawable = true, .furthest_zoom = 0.5F});
        camera.turn_by(20.0F, 0.0F);
        // The renderer draws the turned frame from the shaken view.
        const auto place = camera.view_place();
        const renderer_live_camera::View view{
            static_cast<float>(place[0]) + 400.0F + static_cast<float>(shake[0]),
            0.0F,
            static_cast<float>(place[1]) + 300.0F + static_cast<float>(shake[1]),
            400.0F,
            300.0F,
            1.0F
        };
        renderer_live_camera::Matrix matrix{};
        OA_CHECK(renderer_live_camera::projection(camera.pose(), view, matrix));
        camera.note_drawn(view, matrix);
        game.shake = shake;
        ui::key_bindings::InputEvent wheel;
        wheel.kind = ui::key_bindings::InputKind::wheel;
        OA_CHECK(camera.take_drag(&wheel, {.x = 520.0F, .y = 210.0F, .wheel = 1.0F}));
        OA_CHECK(camera.zoom() > 1.0F);
        return camera.view_place();
    };
    const auto still = place_after({});
    const auto shaken = place_after({12, -9});
    OA_CHECK(std::abs(still[0] - shaken[0]) < 1 && std::abs(still[1] - shaken[1]) < 1);
}

/// A renderer that cannot turn the view still hears the press that asks for
/// a turn, so that it can tell the player why nothing turned.
void check_a_press_that_asks_for_a_turn() {
    SmallGame game;
    BattleCamera camera(game.adapter());
    camera.start_battle();
    const auto down = press(1, true, ui::key_bindings::alt);
    const CameraPointer at{.x = 400.0F, .y = 300.0F};
    // No turned view is drawable: no drag starts, and the press still asks.
    OA_CHECK(!camera.take_drag(&down, at));
    OA_CHECK(camera.asks_orbit(down, at));
    OA_CHECK(!camera.turned());
    // Asking changes nothing: the same press asks again.
    OA_CHECK(camera.asks_orbit(down, at));
    // A release, a press with no chord of the orbit's, the pan's button and
    // a key ask for none; nor does a press off the battlefield.
    OA_CHECK(!camera.asks_orbit(press(1, false, ui::key_bindings::alt), at));
    OA_CHECK(!camera.asks_orbit(press(1, true, 0), at));
    OA_CHECK(!camera.asks_orbit(press(3, true, 0), at));
    ui::key_bindings::InputEvent key;
    key.kind = ui::key_bindings::InputKind::key;
    key.down = true;
    key.modifiers = ui::key_bindings::alt;
    OA_CHECK(!camera.asks_orbit(key, at));
    OA_CHECK(!camera.asks_orbit(down, {.x = 900.0F, .y = 300.0F}));
    OA_CHECK(!camera.asks_orbit(down, {.x = 400.0F, .y = 700.0F}));
    // A panel that owns the input takes the press.
    game.owned = true;
    OA_CHECK(!camera.asks_orbit(down, at));
    game.owned = false;
    // The select button places an armed order; it turns nothing.
    game.armed = true;
    OA_CHECK(!camera.asks_orbit(down, at));
    game.armed = false;
    OA_CHECK(camera.asks_orbit(down, at));
    // 3D camera off: nothing asks.
    ui::engine_settings::EngineSettings chosen;
    chosen.allow_full_3d = false;
    camera.configure(chosen);
    OA_CHECK(!camera.asks_orbit(down, at));
    chosen.allow_full_3d = true;
    camera.configure(chosen);
    OA_CHECK(camera.asks_orbit(down, at));
    // Where the view can turn, the same press begins the drag it asks for.
    camera.use_renderer({.turned_drawable = true, .furthest_zoom = 0.5F});
    OA_CHECK(camera.asks_orbit(down, at) && camera.take_drag(&down, at));
}

void check_turned_zoom_without_drawn() {
    SmallGame game;
    BattleCamera camera(game.adapter());
    camera.start_battle();
    camera.use_renderer({.turned_drawable = true, .furthest_zoom = 0.5F});
    OA_CHECK(camera.turn_to(10.0F, 4.0F));
    const auto before = camera.pick(520.0F, 210.0F);
    OA_CHECK(before.has_value());
    ui::key_bindings::InputEvent wheel;
    wheel.kind = ui::key_bindings::InputKind::wheel;
    OA_CHECK(camera.take_drag(&wheel, {.x = 520.0F, .y = 210.0F, .wheel = 1.0F}));
    OA_CHECK(!camera.state().drawn);
    const auto after = camera.pick(520.0F, 210.0F);
    OA_CHECK(after.has_value());
    if (before && after) {
        OA_CHECK(std::abs(after->x - before->x) < 65536);
        OA_CHECK(std::abs(after->z - before->z) < 65536);
    }
}

/// Tells the camera of a turned frame drawn from where it stands, as a game's
/// renderer does: the first is about the ground's height at the view's
/// centre, and the later ones keep that height until the view is straight.
void draw_turned(BattleCamera& camera, const CameraAdapter& game) {
    auto& state = camera.state();
    camera.settle_turn();
    if (!camera.turned())
        return;
    const auto place = camera.view_place();
    const float zoom = camera.zoom();
    const float column = static_cast<float>(place[0]) + 400.0F / zoom;
    const float row = static_cast<float>(place[1]) + 300.0F / zoom;
    const float height =
        state.pivot_held
            ? state.view.focus_y
            : game.height_at(game.context, static_cast<int32_t>(column), static_cast<int32_t>(row));
    const renderer_live_camera::View view{
        column, height, row + height / 2.0F, 400.0F, 300.0F, zoom
    };
    renderer_live_camera::Matrix matrix{};
    OA_CHECK(renderer_live_camera::projection(camera.pose(), view, matrix));
    state.pivot_held = true;
    camera.note_drawn(view, matrix);
}

/// Whether a map point is drawn at the battlefield's middle in the classic
/// view, within a frame pixel: height lifts a point by half of it.
bool in_classic_middle(const BattleCamera& camera, const GroundPoint& ground) {
    const auto place = camera.view_place();
    const auto zoom = static_cast<double>(camera.zoom());
    const double column = (ground.x / 65536.0 - place[0]) * zoom;
    const double row = ((ground.z - ground.y / 2.0) / 65536.0 - place[1]) * zoom;
    return std::abs(column - 400.0) < 1.0 && std::abs(row - 300.0) < 1.0;
}

/// Reset view straightens the view and keeps its middle, whatever moved the
/// view before it and in whichever order.
void check_reset_keeps_the_middle() {
    std::array<int, 4> order{0, 1, 2, 3};
    do {
        for (const bool drawn : {true, false}) {
            SmallGame game;
            const CameraAdapter adapter = game.adapter();
            BattleCamera camera(adapter);
            camera.start_battle();
            camera.use_renderer({.turned_drawable = true, .furthest_zoom = 0.5F});
            CameraFrame frame;
            frame.time_ns = 1'000'000;
            std::ignore = camera.scroll(frame);
            for (const int step : order) {
                if (step == 0) {
                    camera.turn_by(35.0F, 0.0F);
                } else if (step == 1) {
                    camera.turn_by(0.0F, -15.0F);
                } else if (step == 2) {
                    ui::key_bindings::InputEvent wheel;
                    wheel.kind = ui::key_bindings::InputKind::wheel;
                    const CameraPointer at{.x = 520.0F, .y = 210.0F, .wheel = 2.0F};
                    if (!camera.take_drag(&wheel, at))
                        OA_CHECK(camera.take_wheel(wheel, at));
                    for (int eased = 0; eased < 240; ++eased) {
                        frame.time_ns += 16'000'000;
                        camera.ease_zoom(frame);
                    }
                    std::ignore = camera.scroll(frame);
                } else {
                    frame.time_ns += 300'000'000;
                    frame.pan_x = 1;
                    OA_CHECK(camera.scroll(frame));
                    frame.pan_x = 0;
                }
                draw_turned(camera, adapter);
            }
            // A scroll no frame has shown yet counts too.
            if (!drawn) {
                frame.time_ns += 100'000'000;
                frame.pan_x = 1;
                OA_CHECK(camera.scroll(frame));
            }
            BattleCamera::State before = camera.state();
            draw_turned(camera, adapter);
            const auto middle = camera.pick(400.0F, 300.0F);
            camera.state() = before;
            OA_CHECK(middle.has_value());
            OA_CHECK(camera.take_action("camera.classic-view", nullptr));
            OA_CHECK(!camera.turned() && middle && in_classic_middle(camera, *middle));
            // The next frames leave the view there.
            camera.settle_turn();
            frame.time_ns += 16'000'000;
            camera.ease_zoom(frame);
            OA_CHECK(middle && in_classic_middle(camera, *middle));
        }
    } while (std::next_permutation(order.begin(), order.end()));
}

/// At the map's corners too: a view turned all the way round, tilted, zoomed
/// and scrolled as far as it goes keeps its middle at Reset view, on ground
/// that slopes, with the view held to the map and with half of it let past.
void check_reset_keeps_the_middle_at_the_edge() {
    namespace choices = ui::engine_settings;
    constexpr std::array<std::array<int32_t, 2>, 4> corners{{{-1, -1}, {1, -1}, {-1, 1}, {1, 1}}};
    for (const auto past : {choices::ViewPastMapEdge::off, choices::ViewPastMapEdge::one_half})
        for (const auto& corner : corners)
            for (const float tilt : {-35.0F, 18.0F}) {
                std::array<int, 4> order{0, 1, 2, 3};
                do {
                    SmallGame game;
                    const CameraAdapter adapter = game.adapter();
                    BattleCamera camera(adapter);
                    choices::EngineSettings chosen;
                    chosen.unlocked_camera = true;
                    chosen.view_past_map_edge = past;
                    camera.configure(chosen);
                    camera.start_battle();
                    camera.use_renderer({.turned_drawable = true, .furthest_zoom = 0.5F});
                    camera.turn_by(0.0F, tilt / 5.0F);
                    draw_turned(camera, adapter);
                    CameraFrame frame;
                    frame.time_ns = 1'000'000;
                    std::ignore = camera.scroll(frame);
                    for (const int step : order) {
                        if (step == 0) {
                            for (int part = 0; part < 9; ++part) {
                                camera.turn_by(45.0F, 0.0F);
                                draw_turned(camera, adapter);
                            }
                        } else if (step == 1) {
                            camera.turn_by(0.0F, tilt);
                        } else if (step == 2) {
                            ui::key_bindings::InputEvent wheel;
                            wheel.kind = ui::key_bindings::InputKind::wheel;
                            OA_CHECK(
                                camera.take_drag(&wheel, {.x = 520.0F, .y = 210.0F, .wheel = 4.0F})
                            );
                        } else {
                            for (int part = 0; part < 60; ++part) {
                                frame.time_ns += 100'000'000;
                                frame.pan_x = corner[0];
                                frame.pan_z = corner[1];
                                OA_CHECK(camera.scroll(frame));
                                draw_turned(camera, adapter);
                            }
                            // Let past the edge, the middle is the very corner of
                            // the map, which has no ground: a little back.
                            if (past == choices::ViewPastMapEdge::one_half) {
                                frame.time_ns += 250'000'000;
                                frame.pan_x = -corner[0];
                                frame.pan_z = -corner[1];
                                OA_CHECK(camera.scroll(frame));
                            }
                        }
                        draw_turned(camera, adapter);
                    }
                    // A view at rest stays at rest.
                    const auto rests = camera.view_place();
                    draw_turned(camera, adapter);
                    OA_CHECK(camera.view_place() == rests);
                    const auto middle = camera.pick(400.0F, 300.0F);
                    OA_CHECK(middle.has_value() && camera.turned());
                    OA_CHECK(camera.take_action("camera.classic-view", nullptr));
                    OA_CHECK(middle && in_classic_middle(camera, *middle));
                } while (std::next_permutation(order.begin(), order.end()));
            }
}

/// A game told the view again gets the one it has, with the shake, and
/// whether a follow holds it.
void check_the_view_told_again() {
    SmallGame game;
    BattleCamera camera(game.adapter());
    camera.start_battle();
    camera.set_position(400, 250, 7);
    game.placed = {};
    game.shake = {3, -2};
    camera.tell_view();
    OA_CHECK(game.placed.x == 403 && game.placed.z == 248 && game.placed.flags == 7);
    OA_CHECK(!game.placed.followed);
    game.followed = GroundPoint{1000 * 65536, 0, 700 * 65536};
    camera.tell_view();
    OA_CHECK(game.placed.x == 403 && game.placed.followed);
    OA_CHECK(camera.view_place() == (std::array<double, 2>{400.0, 250.0}));
}

/// The ground the picture drew decides what the middle is, where a game tells
/// it; a view past its limits, which a turn pulls in, stays where it was
/// pulled; and a classic view is left as it is.
void check_reset_takes_the_drawn_ground() {
    SmallGame game;
    CameraAdapter adapter = game.adapter();
    adapter.ground_hit = [](void*, float x, float y) -> std::optional<GroundPoint> {
        if (x != 400.0F || y != 300.0F)
            return std::nullopt;
        return GroundPoint{900 * 65536, 80 * 65536, 700 * 65536};
    };
    adapter.ground_projection = [](void* context) {
        return static_cast<SmallGame*>(context)->pictured;
    };
    BattleCamera camera(adapter);
    camera.start_battle();
    camera.use_renderer({.turned_drawable = true, .furthest_zoom = 0.5F});
    camera.turn_by(20.0F, 0.0F);
    draw_turned(camera, adapter);
    game.pictured = camera.state().projection;
    OA_CHECK(camera.take_action("camera.classic-view", nullptr));
    OA_CHECK(camera.view_place() == (std::array<double, 2>{500.0, 360.0}));
    OA_CHECK(camera.take_action("camera.classic-view", nullptr));
    OA_CHECK(camera.view_place() == (std::array<double, 2>{500.0, 360.0}));

    // Zoomed out about the far corner, the view's centre is past the map.
    SmallGame plain;
    const CameraAdapter stepped = plain.adapter();
    BattleCamera past(stepped);
    past.start_battle();
    past.use_renderer({.turned_drawable = true, .furthest_zoom = 0.5F});
    past.set_position(-10'000, -10'000, 0);
    past.zoom_about(0.5F, 790.0F, 590.0F);
    const auto classic = past.view_place();
    past.turn_by(20.0F, -10.0F);
    draw_turned(past, stepped);
    const auto pulled = past.view_place();
    OA_CHECK(pulled[0] > classic[0] + 100.0 && pulled[1] > classic[1] + 100.0);
    const auto middle = past.pick(400.0F, 300.0F);
    OA_CHECK(past.take_action("camera.classic-view", nullptr));
    OA_CHECK(middle && in_classic_middle(past, *middle));
}

/// A battle over steep hills whose pictures say what ground they show, drawn
/// as a game's renderer draws them.
struct HillyGame {
    SmallGame facts{};
    /// The transform the last picture was drawn through, or nothing before one.
    std::optional<renderer_live_camera::Matrix> pictured{};

    /// The ground's height in map pixels: ridges a hundred high.
    static float height(float x, float z) {
        return 100.0F + 50.0F * std::sin(x / 23.0F) + 50.0F * std::sin(z / 31.0F);
    }

    /// The first ground the picture's ray meets from above.
    static std::optional<GroundPoint> hit(void* context, float x, float y) {
        const auto& game = *static_cast<const HillyGame*>(context);
        if (!game.pictured)
            return std::nullopt;
        for (float level = 200.0F; level >= 0.0F; level -= 0.25F) {
            float map_x{};
            float map_z{};
            if (!renderer_live_camera::world_at_height(*game.pictured, x, y, level, map_x, map_z))
                return std::nullopt;
            if (height(map_x, map_z) >= level)
                return GroundPoint{
                    static_cast<int32_t>(map_x * 65536.0F),
                    static_cast<int32_t>(level * 65536.0F),
                    static_cast<int32_t>(map_z * 65536.0F)
                };
        }
        return std::nullopt;
    }

    [[nodiscard]] CameraAdapter adapter() {
        CameraAdapter made;
        made.context = this;
        made.play_area = [](void* context) { return static_cast<HillyGame*>(context)->facts.area; };
        made.shown_map = [](void* context) { return static_cast<HillyGame*>(context)->facts.map; };
        made.height_at = [](void*, int32_t map_x, int32_t map_z) {
            return height(static_cast<float>(map_x), static_cast<float>(map_z));
        };
        made.scroll_distance = [](void*, uint64_t) { return 0.0; };
        made.start_view = [](void*) { return std::optional<std::array<int32_t, 2>>{{300, 200}}; };
        made.ground_hit = hit;
        made.ground_projection = [](void* context) {
            return static_cast<HillyGame*>(context)->pictured;
        };
        return made;
    }

    /// Aims the turned view as a frame does before its picture is drawn.
    void aim(BattleCamera& camera) const {
        camera.settle_turn();
        auto& state = camera.state();
        const auto place = camera.view_place();
        const float half_width = static_cast<float>(facts.area.width) / 2.0F;
        const float half_height = static_cast<float>(facts.area.height) / 2.0F;
        const float column = static_cast<float>(place[0]) + half_width / camera.zoom();
        const float row = static_cast<float>(place[1]) + half_height / camera.zoom();
        const float about = state.pivot_held ? state.view.focus_y : height(column, row);
        const renderer_live_camera::View view{
            column, about, row + about / 2.0F, half_width, half_height, camera.zoom()
        };
        renderer_live_camera::Matrix matrix{};
        OA_CHECK(renderer_live_camera::projection(camera.pose(), view, matrix));
        state.pivot_held = true;
        camera.note_drawn(view, matrix);
    }
};

/// Zoomed out to the whole map, a turned view comes to rest over the middle of
/// the map and stays there, on any ground, whether a game aims the view once
/// or twice for each picture.
void check_a_turned_whole_map_holds_still() {
    namespace choices = ui::engine_settings;
    choices::EngineSettings settings;
    settings.max_zoom_out = choices::ZoomOutLimit::whole_map;
    // Wider than the battlefield, as high as it is wide, and higher.
    constexpr std::array<std::array<int32_t, 2>, 3> maps{
        {{3552, 1504}, {3552, 3456}, {2528, 5120}}
    };
    constexpr std::array<std::array<int32_t, 2>, 2> fields{{{512, 432}, {1792, 1032}}};
    constexpr std::array<std::array<float, 2>, 4> looks{
        {{0, -10}, {0, 17}, {35, -20}, {-150, -38}}
    };
    for (const auto& map : maps)
        for (const auto& field : fields)
            for (const auto& look : looks)
                for (const int aims : {1, 2})
                    for (const auto past :
                         {choices::ViewPastMapEdge::off, choices::ViewPastMapEdge::one_half}) {
                        HillyGame game;
                        game.facts.map = map;
                        game.facts.area = {0, 0, field[0], field[1]};
                        BattleCamera camera(game.adapter());
                        settings.view_past_map_edge = past;
                        settings.unlocked_camera = true;
                        camera.configure(settings);
                        camera.start_battle();
                        camera.use_renderer({.turned_drawable = true, .furthest_zoom = 0.5F});
                        camera.turn_by(look[0], look[1]);
                        CameraFrame frame;
                        const auto draw = [&] {
                            frame.time_ns += 33'333'333;
                            camera.ease_zoom(frame);
                            for (int aim = 0; aim < aims; ++aim)
                                game.aim(camera);
                            game.pictured = camera.state().projection;
                        };
                        draw();
                        camera.zoom_by_steps(-60.0F);
                        for (int eased = 0; eased < 180; ++eased)
                            draw();
                        OA_CHECK(camera.zoom() == camera.zoom_limits()[0]);
                        const auto rests = game.pictured;
                        bool still = true;
                        for (int rested = 0; rested < 60; ++rested) {
                            draw();
                            still = still && game.pictured == rests;
                        }
                        OA_CHECK(still);
                    }
}

/// A turned view at rest at the map's right edge comes back within the limits
/// of a wider battlefield, however little it was last moved.
void check_a_turned_view_at_rest_meets_new_limits() {
    namespace choices = ui::engine_settings;
    constexpr std::array<std::array<float, 2>, 3> looks{{{35, -20}, {90, -30}, {20, 15}}};
    for (const auto& look : looks) {
        HillyGame game;
        game.facts.map = {3552, 3456};
        BattleCamera camera(game.adapter());
        choices::EngineSettings settings;
        settings.unlocked_camera = true;
        settings.view_past_map_edge = choices::ViewPastMapEdge::off;
        camera.configure(settings);
        camera.start_battle();
        camera.use_renderer({.turned_drawable = true, .furthest_zoom = 0.5F});
        camera.turn_by(look[0], look[1]);
        const auto rest = [&] {
            for (int frame = 0; frame < 30; ++frame) {
                game.aim(camera);
                game.pictured = camera.state().projection;
            }
        };
        rest();
        camera.place_as_given(3552.0 - 800.0 + 30.0, 1200.0);
        rest();
        game.facts.area.width = 1600;
        rest();
        const auto middle = HillyGame::hit(&game, 800.0F, 300.0F);
        // The ridges leave the last step undecided by less than their width.
        OA_CHECK(middle && middle->x / 65536.0 < 3552.0 - 800.0 + 64.0);
    }
}

/// What a player does with the view while its zoom still eases.
enum class Act : uint8_t { turn, tilt, scroll, zoom };

/// A battle whose view is moved frame by frame, each move measured on the picture.
struct EasingView {
    SmallGame facts{.map = {8000, 6000}};
    CameraAdapter adapter{facts.adapter()};
    BattleCamera camera{adapter};
    CameraFrame frame{};
    bool classic_noted{}; ///< the game tells of the classic frames it draws too

    /// The picture the view would give now, turned or not.
    struct Picture {
        renderer_live_camera::View view{};
        renderer_live_camera::Matrix through{};
    };

    [[nodiscard]] Picture picture() {
        const auto& state = camera.state();
        const auto place = camera.view_place();
        const float column = static_cast<float>(place[0]) + 400.0F / camera.zoom();
        const float row = static_cast<float>(place[1]) + 300.0F / camera.zoom();
        const float height =
            state.pivot_held
                ? state.view.focus_y
                : adapter.height_at(
                      adapter.context, static_cast<int32_t>(column), static_cast<int32_t>(row)
                  );
        Picture shown{{column, height, row + height / 2.0F, 400.0F, 300.0F, camera.zoom()}, {}};
        OA_CHECK(renderer_live_camera::projection(camera.pose(), shown.view, shown.through));
        return shown;
    }

    /// How far the ground one picture shows at a point lies from another point in the next.
    static float apart(
        const Picture& before,
        std::array<float, 2> at,
        const Picture& after,
        std::array<float, 2> to
    ) {
        float x{};
        float z{};
        const float y = before.view.focus_y;
        OA_CHECK(renderer_live_camera::world_at_height(before.through, at[0], at[1], y, x, z));
        const auto& by = after.through;
        return std::hypot(
            by[0] * x + by[1] * y + by[2] * z + by[3] - to[0],
            by[4] * x + by[5] * y + by[6] * z + by[7] - to[1]
        );
    }

    void draw() {
        draw_turned(camera, adapter);
        if (classic_noted && !camera.turned()) {
            const auto shown = picture();
            camera.note_drawn(shown.view, shown.through);
        }
    }

    void ease() {
        frame.time_ns += 33'333'333;
        camera.ease_zoom(frame);
    }

    void turn_the_wheel(float steps, std::array<float, 2> at) {
        ui::key_bindings::InputEvent wheel;
        wheel.kind = ui::key_bindings::InputKind::wheel;
        const CameraPointer pointer{.x = at[0], .y = at[1], .wheel = steps};
        OA_CHECK(camera.take_drag(&wheel, pointer) || camera.take_wheel(wheel, pointer));
    }
};

/// Turned, tilted, scrolled or zoomed again while the zoom still eases, the view stays where the
/// player looks: a turn keeps the ground in the middle, a scroll moves it as far as asked, and
/// the zoom keeps the ground under the pointer. A turned view drawn elsewhere before does not
/// bring the view back there, and a jump on the small map is not lost.
void check_moves_while_the_zoom_eases() {
    namespace choices = ui::engine_settings;
    constexpr std::array<float, 2> middle{400.0F, 300.0F};
    constexpr float near = 2.0F; // frame pixels
    const auto play = [&](EasingView& game, std::array<float, 2> pointer, Act act, bool jumps) {
        auto& camera = game.camera;
        camera.start_battle();
        camera.use_renderer({.turned_drawable = true, .furthest_zoom = 0.5F});
        // An earlier look round in another part of the map, put straight again.
        camera.set_position(900, 700, 0);
        camera.turn_by(30.0F, -12.0F);
        game.draw();
        OA_CHECK(camera.take_action("camera.classic-view", nullptr));
        game.draw();
        camera.set_position(5000, 3500, 0);
        game.draw();
        game.turn_the_wheel(6.0F, pointer);
        for (int eased = 0; eased < 2; ++eased) {
            game.ease();
            game.draw();
        }
        if (act == Act::zoom || act == Act::scroll) {
            camera.turn_by(70.0F, -10.0F);
            game.ease();
            game.draw();
        }
        if (act == Act::zoom)
            game.turn_the_wheel(3.0F, pointer);
        if (jumps) {
            camera.move_from_minimap(2500, 4200, 0);
            OA_CHECK(camera.view_place() == (std::array<double, 2>{2500.0, 4200.0}));
        }
        float furthest = 0.0F;
        int eased = 0;
        for (int step = 0; step < 6; ++step) {
            const auto before = game.picture();
            auto to = middle;
            if (act == Act::turn)
                camera.turn_by(9.0F, 0.0F);
            else if (act == Act::tilt)
                camera.turn_by(0.0F, -3.0F);
            else if (act == Act::scroll) {
                camera.scroll_by(30.0, -20.0);
                to = {middle[0] - 30.0F, middle[1] + 20.0F};
            }
            const auto moved = game.picture();
            furthest = std::max(furthest, EasingView::apart(before, middle, moved, to));
            const float zoom = camera.zoom();
            game.ease();
            eased += camera.zoom() != zoom ? 1 : 0;
            furthest =
                std::max(furthest, EasingView::apart(moved, pointer, game.picture(), pointer));
            game.draw();
        }
        // A wheel turned over a turned view zooms at once unless the whole map can show.
        OA_CHECK(
            eased == 6 || (act == Act::zoom &&
                           camera.state().settings.max_zoom_out != choices::ZoomOutLimit::whole_map)
        );
        return furthest;
    };
    for (const auto limit : {choices::ZoomOutLimit::automatic, choices::ZoomOutLimit::whole_map})
        for (const bool classic_noted : {false, true})
            for (const std::array<float, 2> pointer : {middle, std::array{650.0F, 130.0F}})
                for (const Act act : {Act::turn, Act::tilt, Act::scroll, Act::zoom})
                    for (const bool jumps : {false, true}) {
                        EasingView game;
                        game.classic_noted = classic_noted;
                        choices::EngineSettings settings;
                        settings.max_zoom_out = limit;
                        settings.view_past_map_edge = choices::ViewPastMapEdge::off;
                        game.camera.configure(settings);
                        const float furthest = play(game, pointer, act, jumps);
                        OA_CHECK(furthest < near);
                        if (!(furthest < near))
                            std::printf(
                                "whole map %d, classic frames told %d, pointer %.0f, act %d, jump "
                                "%d: %.1f pixels\n",
                                limit == choices::ZoomOutLimit::whole_map,
                                classic_noted,
                                static_cast<double>(pointer[0]),
                                static_cast<int>(act),
                                jumps,
                                static_cast<double>(furthest)
                            );
                    }
}

void check_stock_chords() {
    SmallGame game;
    BattleCamera camera(game.adapter());
    ui::engine_settings::EngineSettings chosen;
    chosen.left_click_orders = false;
    camera.configure(chosen);
    OA_CHECK(camera.role_button("pointer.select") == 1);
    OA_CHECK(camera.role_button("pointer.command") == 2);
    OA_CHECK(camera.role_button("pointer.pan") == 3);
    OA_CHECK(camera.role_button("pointer.unknown") == 0);
    OA_CHECK(camera.minimap_role(1, 0) == MinimapRole::scroll);
    OA_CHECK(camera.minimap_role(2, 0) == MinimapRole::none);
    chosen.left_click_orders = true;
    camera.configure(chosen);
    OA_CHECK(camera.role_button("pointer.command") == 1);
    OA_CHECK(camera.minimap_role(1, 0) == MinimapRole::none);
    OA_CHECK(camera.minimap_role(2, 0) == MinimapRole::scroll);
}

/// A press is asked about a role by the chords the layout gives it: the fullest
/// chord's modifiers are counted, more may be held, and a role with no chord
/// answers no press.
void check_role_presses() {
    namespace keys = ui::key_bindings;
    SmallGame game;
    BattleCamera camera(game.adapter());
    constexpr auto both = static_cast<uint8_t>(keys::ctrl | keys::shift);
    // Before any layout, the scheme's own chords.
    OA_CHECK(camera.role_press("build.add", 1, 0, 1) == 0);
    OA_CHECK(camera.role_press("build.add", 1, both, 1) == 0);
    OA_CHECK(camera.role_press("build.add", 2, 0, 1) == -1);
    OA_CHECK(camera.role_press("pointer.mouse-look", 2, keys::ctrl, 1) == 1);
    OA_CHECK(camera.role_press("pointer.mouse-look", 2, 0, 1) == -1);
    OA_CHECK(camera.role_press("pointer.select-type", 1, 0, 1) == -1);
    OA_CHECK(camera.role_press("pointer.select-type", 1, 0, 2) == 0);
    OA_CHECK(camera.role_press("megamap.jump", 1, 0, 2) == -1);
    OA_CHECK(camera.role_press("pointer.unknown", 1, 0, 1) == -1);

    keys::Resolved layout;
    const auto bind = [&](const char* id, std::initializer_list<const char*> chords) {
        keys::Bound bound;
        bound.id = id;
        for (const char* text : chords) {
            keys::ChordError error;
            const auto chord = keys::parse_chord(text, error);
            OA_CHECK(chord.has_value());
            keys::BoundChord item;
            item.chord = chord.value_or(keys::Chord{});
            bound.chords.push_back(item);
        }
        layout.actions.push_back(std::move(bound));
    };
    bind("build.add", {"MouseBack", "Shift+MouseForward"});
    bind("build.remove", {});
    bind("pointer.pan", {});
    bind("megamap.jump", {"MouseBack:double"});
    camera.use_layout(layout, {});
    OA_CHECK(camera.role_press("build.add", 4, 0, 1) == 0);
    OA_CHECK(camera.role_press("build.add", 5, 0, 1) == -1);
    OA_CHECK(camera.role_press("build.add", 5, both, 1) == 1);
    OA_CHECK(camera.role_press("build.add", 1, 0, 1) == -1);
    OA_CHECK(camera.role_press("build.remove", 2, 0, 1) == -1);
    const auto middle = press(3, true, 0);
    OA_CHECK(!camera.take_middle_pan(&middle, {}, true));
    OA_CHECK(camera.role_button("pointer.pan") == 0);
    OA_CHECK(camera.role_press("megamap.jump", 4, 0, 1) == -1);
    OA_CHECK(camera.role_press("megamap.jump", 4, 0, 2) == 0);
}

} // namespace
} // namespace oa::app

int main() {
    oa::app::check_state();
    oa::app::check_adapter_members();
    oa::app::check_places();
    oa::app::check_whole_map();
    oa::app::check_turn();
    oa::app::check_a_shaken_turn();
    oa::app::check_a_press_that_asks_for_a_turn();
    oa::app::check_turned_zoom_without_drawn();
    oa::app::check_reset_keeps_the_middle();
    oa::app::check_reset_keeps_the_middle_at_the_edge();
    oa::app::check_the_view_told_again();
    oa::app::check_reset_takes_the_drawn_ground();
    oa::app::check_a_turned_whole_map_holds_still();
    oa::app::check_a_turned_view_at_rest_meets_new_limits();
    oa::app::check_moves_while_the_zoom_eases();
    oa::app::check_stock_chords();
    oa::app::check_role_presses();
    return oa::test::check_exit_status();
}
