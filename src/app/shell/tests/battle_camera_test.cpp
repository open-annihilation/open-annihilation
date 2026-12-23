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

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <stdexcept>

namespace oa::app {

namespace {

/// A battle of a made-up game: a battlefield of 800x600 frame pixels on a map
/// of 2000x1500, whose ground rises a pixel for every twenty to the right.
struct SmallGame {
    std::optional<GroundPoint> followed{};
    std::array<int32_t, 2> shake{};
    PlacedView placed{};
    int stops{};
    bool claims{};
    bool owned{}; ///< a panel or text entry owns the input
    bool armed{}; ///< an order waits for the select button's press

    [[nodiscard]] CameraAdapter adapter() {
        CameraAdapter made;
        made.context = this;
        made.play_area = [](void*) { return CameraArea{0, 0, 800, 600}; };
        made.shown_map = [](void*) { return std::array<int32_t, 2>{2000, 1500}; };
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
    static_assert(State::role_count == 14 && State::role_chord_limit == 4);
    const State fresh{};
    OA_CHECK(fresh.roles.chords.size() == 14 && fresh.roles.chords[0].size() == 4);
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

} // namespace
} // namespace oa::app

int main() {
    oa::app::check_state();
    oa::app::check_adapter_members();
    oa::app::check_places();
    oa::app::check_turn();
    oa::app::check_a_press_that_asks_for_a_turn();
    oa::app::check_turned_zoom_without_drawn();
    oa::app::check_stock_chords();
    return oa::test::check_exit_status();
}
