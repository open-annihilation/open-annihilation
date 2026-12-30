// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The stick, the trackpad and a held direction in Kingdoms' menus. The numbers
// are the menu rules: a step at once, again at 400 ms, then every 120 ms; a
// faster pointer setting travels further than a slower one; a click lands on
// the control the pointer moved onto.

#include "runtime.hpp"
#include "runtime_calls.hpp"
#include "game_sound.hpp"
#include "oa_screens_probe.hpp"
#include "stand_in_menu.hpp"

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/test/check.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/pad_controls.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

oa::test::QuietGameServices quiet{};

namespace app = oa::kingdoms::app;
namespace calls = oa::kingdoms::app::runtime_calls;
namespace gui = oa::formats::gui;
namespace pads = oa::ui::pad_controls;
using app::MenuInput;

gui::TextSpan span(std::string_view text) {
    gui::TextSpan made;
    made.length = static_cast<int32_t>(text.size());
    made.text = std::string(text);
    return made;
}

gui::Widget control(
    gui::Kind kind,
    std::string_view name,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    std::string_view help
) {
    gui::Widget made;
    made.kind = kind;
    made.x = x;
    made.y = y;
    made.width = width;
    made.height = height;
    made.enabled = 1;
    made.name = span(name);
    made.state = 1;
    made.state_count = 2;
    made.help.kind = 2;
    made.help.text = span(help);
    return made;
}

/// Two controls, one under the other, so a downward stick walks them in order.
gui::Widget two_stops() {
    gui::Widget root = control(gui::Kind::window, "Page", 0, 0, 640, 480, "");
    root.hittable = 1;
    root.children = {
        control(gui::Kind::button, "Wide", 40, 80, 160, 48, "One"),
        control(gui::Kind::button, "OK", 40, 200, 160, 48, "Ready"),
    };
    return root;
}

/// A button on the right, clear of the pointer's starting place.
gui::Widget right_button() {
    gui::Widget root = control(gui::Kind::window, "Page", 0, 0, 640, 480, "");
    root.hittable = 1;
    root.children = {control(gui::Kind::button, "OK", 400, 40, 240, 400, "Ready")};
    return root;
}

/// One control whose centre the stick cursor can be pulled onto.
gui::Widget magnet_button() {
    gui::Widget root = control(gui::Kind::window, "Page", 0, 0, 640, 480, "");
    root.hittable = 1;
    // Centre 320, 240: the pointer starts at the middle of the menu.
    root.children = {control(gui::Kind::button, "OK", 300, 220, 40, 40, "Ready")};
    return root;
}

struct Run {
    app::Runtime runtime{quiet};
    gui::Widget widget{};

    explicit Run(gui::Widget page) : widget(std::move(page)) {
        runtime.root = widget;
        runtime.menu = std::make_shared<MenuInput>(runtime.root);
    }

    void reset() {
        runtime.pad_motion = {};
        runtime.pad_focus.reset();
        runtime.pending.clear();
        runtime.pad_rumble.reset();
        runtime.pad_menu_click.reset();
        runtime.pad_sample = {};
        runtime.pad_sample_set = false;
        runtime.pad_settings = {};
        runtime.repeat_delay_ms = 0;
        runtime.repeat_rate = 0;
    }

    void give(app::pad_menus::Sample sample) {
        runtime.pad_sample = sample;
        runtime.pad_sample_set = true;
        calls::advance_pad_menus(runtime);
    }

    /// The menu's pointer starts at the origin. The pad's own pointer starts at
    /// the middle, and a row that does not move it must leave that place.
    void at_centre() { runtime.menu->point(320, 240); }
};

app::pad_menus::Sample stick(float x, float y, uint64_t now_ms) {
    app::pad_menus::Sample sample{};
    sample.left = {x, y};
    sample.now_ms = now_ms;
    return sample;
}

int focus_count(const Run& run) {
    int count = 0;
    for (const auto& line : run.runtime.pending)
        if (line.starts_with("Pad focus "))
            ++count;
    return count;
}

std::string last_focus(const Run& run) {
    std::string name;
    for (const auto& line : run.runtime.pending)
        if (line.starts_with("Pad focus "))
            name = line.substr(std::string("Pad focus ").size());
    return name;
}

/// The left stick walks the focus, and a hold repeats at 400 ms, not before.
void the_stick_walks_and_repeats() {
    Run run(two_stops());
    run.give(stick(0.0f, 1.0f, 0));
    OA_CHECK(last_focus(run) == "Wide");
    run.give(stick(0.0f, 1.0f, 399));
    OA_CHECK(focus_count(run) == 1);
    run.give(stick(0.0f, 1.0f, 400));
    OA_CHECK(last_focus(run) == "OK");
    run.give(stick(0.0f, 0.0f, 900));
    OA_CHECK(focus_count(run) == 2);
}

/// A key repeat the player set replaces the 400 ms menu delay.
void a_set_repeat_is_sooner_than_the_menu_delay() {
    Run run(two_stops());
    run.runtime.repeat_delay_ms = 200;
    run.give(stick(0.0f, 1.0f, 0));
    OA_CHECK(last_focus(run) == "Wide");
    run.give(stick(0.0f, 1.0f, 200));
    OA_CHECK(last_focus(run) == "OK");
}

/// A scripted D-pad press steps once. Holding it, as a pad reports the button
/// still down, steps again at 400 ms. A press with no pad behind it does not.
void a_held_dpad_repeats_and_a_scripted_press_does_not() {
    Run run(two_stops());
    app::MenuEvent event{};
    event.kind = app::MenuEvent::Kind::pad;
    event.key = pads::gamepad_dpad_down;
    OA_CHECK(calls::take_menu_input(run.runtime, event));
    OA_CHECK(focus_count(run) == 1);
    app::pad_menus::Sample held{};
    held.dpad_y = 1;
    held.now_ms = 0;
    run.give(held);
    OA_CHECK(focus_count(run) == 1);
    held.now_ms = 400;
    run.give(held);
    OA_CHECK(focus_count(run) == 2);

    run.reset();
    OA_CHECK(calls::take_menu_input(run.runtime, event));
    run.give(app::pad_menus::Sample{});
    app::pad_menus::Sample later{};
    later.now_ms = 400;
    run.give(later);
    OA_CHECK(focus_count(run) == 1);
}

/// Left-handed play steps the focus from the right stick.
void the_left_hand_uses_the_other_stick() {
    Run run(two_stops());
    run.runtime.pad_settings.left_handed = true;
    run.runtime.pad_settings.right_stick = pads::RightStick::nothing;
    run.give(stick(0.0f, 1.0f, 0));
    OA_CHECK(focus_count(run) == 0);
    app::pad_menus::Sample other{};
    other.right = {0.0f, 1.0f};
    other.now_ms = 0;
    run.give(other);
    OA_CHECK(last_focus(run) == "Wide");
}

/// How far one trackpad stroke moves the pointer.
float stroke(Run& run, uint32_t speed, pads::Acceleration acceleration, uint64_t gap_ms) {
    run.reset();
    // The pad continues from the menu's pointer. Put that pointer back at the
    // middle so this stroke is measured from there, as the pad's own start is.
    run.at_centre();
    run.runtime.pad_settings.pointer_speed = speed;
    run.runtime.pad_settings.acceleration = acceleration;
    run.runtime.pad_settings.right_trackpad = pads::RightTrackpad::relative;
    run.runtime.pad_settings.haptics = pads::Haptics::off;
    app::pad_menus::Sample down{};
    down.trackpad = true;
    down.pad_point = {0.20f, 0.50f};
    down.now_ms = 1000;
    run.give(down);
    app::pad_menus::Sample moved = down;
    moved.pad_point = {0.45f, 0.50f};
    moved.now_ms = 1000 + gap_ms;
    run.give(moved);
    return run.runtime.menu->pointer_x() - 320.0f;
}

/// A faster pointer setting travels further, and fast motion travels further
/// with acceleration than without it.
void speed_and_acceleration_change_the_pointer() {
    Run run(two_stops());
    const float slow = stroke(run, 50, pads::Acceleration::off, 80);
    const float fast = stroke(run, 300, pads::Acceleration::off, 80);
    OA_CHECK(slow > 0.0f);
    OA_CHECK(fast > slow);
    const float quick = stroke(run, 100, pads::Acceleration::high, 1);
    const float unhurried = stroke(run, 100, pads::Acceleration::high, 400);
    const float plain = stroke(run, 100, pads::Acceleration::off, 1);
    OA_CHECK(quick > plain);
    OA_CHECK(quick > unhurried);
}

/// Absolute mode lands on the pad's point, whatever the speed.
void an_absolute_pad_ignores_the_speed() {
    Run run(two_stops());
    auto land = [&](uint32_t speed) {
        run.reset();
        run.runtime.pad_settings.pointer_speed = speed;
        run.runtime.pad_settings.right_trackpad = pads::RightTrackpad::absolute;
        run.runtime.pad_settings.acceleration = pads::Acceleration::off;
        app::pad_menus::Sample sample{};
        sample.trackpad = true;
        sample.pad_point = {0.15f, 0.50f};
        sample.now_ms = 1000;
        run.give(sample);
        sample.now_ms = 1020;
        run.give(sample);
        return run.runtime.menu->pointer_x();
    };
    const int32_t slow = land(50);
    const int32_t fast = land(300);
    OA_CHECK(slow == fast);
    OA_CHECK(slow < 200);
}

/// Glide keeps moving after the thumb lifts. Without it the pointer stops.
void glide_coasts_after_the_thumb_lifts() {
    auto coast = [](bool glide) {
        Run run(two_stops());
        run.runtime.pad_settings.glide = glide;
        run.runtime.pad_settings.acceleration = pads::Acceleration::off;
        run.runtime.pad_settings.haptics = pads::Haptics::off;
        run.runtime.pad_settings.pointer_speed = 100;
        app::pad_menus::Sample sample{};
        sample.trackpad = true;
        sample.now_ms = 1000;
        sample.pad_point = {0.40f, 0.50f};
        run.give(sample);
        sample.now_ms = 1030;
        sample.pad_point = {0.50f, 0.50f};
        run.give(sample);
        sample.now_ms = 1060;
        sample.pad_point = {0.60f, 0.50f};
        run.give(sample);
        const int32_t lifted = run.runtime.menu->pointer_x();
        sample.trackpad = false;
        sample.now_ms = 1060;
        run.give(sample);
        sample.now_ms = 1160;
        run.give(sample);
        return run.runtime.menu->pointer_x() - lifted;
    };
    OA_CHECK(coast(true) > 0);
    OA_CHECK(coast(false) == 0);
}

/// Right stick: Nothing leaves the pointer, Pointer moves it, and the default
/// wheel does not.
void the_right_stick_row_moves_the_pointer_or_does_not() {
    auto push = [](pads::RightStick row, pads::Scheme scheme) {
        Run run(two_stops());
        run.at_centre();
        run.runtime.pad_settings.right_stick = row;
        run.runtime.pad_settings.scheme = scheme;
        run.runtime.pad_settings.magnetism = false;
        app::pad_menus::Sample sample{};
        sample.right = {0.9f, 0.0f};
        sample.now_ms = 1000;
        run.give(sample);
        sample.now_ms = 1100;
        run.give(sample);
        return run.runtime.menu->pointer_x();
    };
    const int32_t nothing = push(pads::RightStick::nothing, pads::Scheme::trackpads);
    const int32_t wheel = push(pads::RightStick::zoom_and_pages, pads::Scheme::trackpads);
    const int32_t pointer = push(pads::RightStick::pointer, pads::Scheme::trackpads);
    const int32_t sticks = push(pads::RightStick::zoom_and_pages, pads::Scheme::sticks);
    OA_CHECK(nothing == 320);
    OA_CHECK(wheel == 320);
    OA_CHECK(pointer > 320);
    OA_CHECK(sticks > 320);
}

/// Magnetism eases the pointer onto the control when the stick comes to rest.
void magnetism_eases_onto_the_control() {
    auto rest = [](bool on) {
        Run run(magnet_button());
        run.runtime.pad_settings.right_stick = pads::RightStick::pointer;
        run.runtime.pad_settings.magnetism = on;
        run.runtime.pad_motion.x = 320.0f;
        run.runtime.pad_motion.y = 228.0f;
        app::pad_menus::Sample sample{};
        sample.right = {0.0f, 0.35f};
        sample.now_ms = 1000;
        run.give(sample);
        sample.now_ms = 1030;
        run.give(sample);
        sample.right = {};
        sample.now_ms = 1060;
        run.give(sample);
        sample.now_ms = 1160;
        run.give(sample);
        const float dy = run.runtime.menu->pointer_y() - 240.0f;
        return dy < 0.0f ? -dy : dy;
    };
    OA_CHECK(rest(true) < rest(false));
}

/// Gyro pointer Always moves the pointer. Off does not. A leftward turn goes left.
void the_gyro_moves_when_it_is_on() {
    auto turn = [](pads::Gyro gyro) {
        Run run(two_stops());
        run.at_centre();
        run.runtime.pad_settings.gyro = gyro;
        run.runtime.pad_settings.gyro_speed = 100;
        app::pad_menus::Sample sample{};
        sample.gyro = true;
        sample.yaw = 1.0f;
        sample.now_ms = 1000;
        run.give(sample);
        sample.now_ms = 1100;
        run.give(sample);
        return run.runtime.menu->pointer_x();
    };
    OA_CHECK(turn(pads::Gyro::off) == 320);
    OA_CHECK(turn(pads::Gyro::always) < 320);
}

/// A long pointer travel asks for a rumble when Haptics is Light, and for none when Off.
void haptics_tick_when_they_are_on() {
    auto travel = [](pads::Haptics haptics) {
        Run run(two_stops());
        run.runtime.pad_settings.haptics = haptics;
        run.runtime.pad_settings.pointer_speed = 300;
        run.runtime.pad_settings.acceleration = pads::Acceleration::off;
        app::pad_menus::Sample sample{};
        sample.trackpad = true;
        sample.pad_point = {0.10f, 0.50f};
        sample.now_ms = 1000;
        run.give(sample);
        sample.pad_point = {0.55f, 0.50f};
        sample.now_ms = 1080;
        run.give(sample);
        return run.runtime.pad_rumble.has_value();
    };
    OA_CHECK(travel(pads::Haptics::light));
    OA_CHECK(!travel(pads::Haptics::off));
}

/// The trackpad click presses the control the pointer moved onto.
void the_trackpad_presses_the_control_it_moved_onto() {
    Run run(right_button());
    run.runtime.pad_settings.pointer_speed = 300;
    run.runtime.pad_settings.acceleration = pads::Acceleration::off;
    run.runtime.pad_settings.haptics = pads::Haptics::off;
    app::pad_menus::Sample sample{};
    sample.trackpad = true;
    sample.pad_point = {0.40f, 0.50f};
    sample.now_ms = 1000;
    run.give(sample);
    sample.pad_point = {0.55f, 0.50f};
    sample.now_ms = 1080;
    run.give(sample);
    OA_CHECK(run.runtime.menu->pointer_x() >= 400);
    OA_CHECK(run.runtime.menu->pointed_name() == "OK");
    sample.click = true;
    sample.now_ms = 1090;
    run.give(sample);
    OA_CHECK(run.runtime.pad_menu_click.has_value());
    const auto [x, y] = *run.runtime.pad_menu_click;
    OA_CHECK(x >= 400 && x < 640);
    OA_CHECK(y >= 40 && y < 440);
}

/// The colour left in the picture when this frame did not draw the menu.
constexpr uint16_t untouched = 0x8000;
/// The ground the menu is drawn over, so a drawn frame is not `untouched`.
constexpr uint16_t ground = 0x001f;

void write_bytes(const std::filesystem::path& path, const std::vector<uint8_t>& bytes) {
    std::ofstream file(path, std::ios::binary);
    file.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
    OA_CHECK(file.good());
}

/// Names a one-pixel picture for every face the control can show.
void give_faces(gui::Widget& page) {
    gui::Frame picture;
    picture.gaf = span("face.gaf");
    picture.sequence = span("Face");
    for (auto& child : page.children) {
        const int32_t count = std::max(child.state + 1, child.state_count);
        child.frames.assign(static_cast<std::size_t>(count), picture);
        child.hittable = 1;
    }
}

/// A ready box around the pad's starting point, raised and not checked.
gui::Widget one_box() {
    gui::Widget root = control(gui::Kind::window, "Page", 0, 0, 640, 480, "");
    root.hittable = 1;
    gui::Widget box = control(gui::Kind::check_box, "PlayerReady", 280, 200, 80, 80, "Ready");
    box.state = 3;
    box.state_count = 5;
    root.children = {box};
    return root;
}

/// A menu the frame can draw, and a picture filled so a missed redraw stays visible.
struct Picture {
    std::filesystem::path folder;
    std::unique_ptr<app::Runtime> held;
    gui::Widget widget{};

    explicit Picture(gui::Widget page, const char* name)
        : folder(oa::test::make_scratch_directory(name)),
          held(std::make_unique<app::Runtime>(quiet)), widget(std::move(page)) {
        namespace surface = oa::kingdoms::present::surface;
        std::filesystem::create_directories(folder / "anims");
        write_bytes(
            folder / "anims/face.pcx", app::stand_in::palette_picture({{1, 248, 248, 248}})
        );
        write_bytes(
            folder / "anims/face.gaf", app::stand_in::gaf_file("Face", {{1, 1, 0, 0, 0, {1}}})
        );
        give_faces(widget);
        app::Runtime& runtime = *held;
        runtime.headless = true;
        // The menu picture is what these checks read. The cursor is a separate
        // picture, and this folder does not carry it.
        runtime.display.visible = false;
        runtime.store = std::make_unique<oa::AssetStore>(folder);
        runtime.sound = std::make_unique<app::GameSound>();
        runtime.root = widget;
        runtime.menu = std::make_shared<MenuInput>(runtime.root);
        surface::Frame back(640, 480);
        std::fill(back.pixels(), back.pixels() + back.pixel_count(), ground);
        runtime.background_frame = std::move(back);
        mark();
    }

    ~Picture() {
        held.reset();
        std::error_code ignored;
        std::filesystem::remove_all(folder, ignored);
    }

    Picture(const Picture&) = delete;
    Picture& operator=(const Picture&) = delete;

    app::Runtime& runtime() { return *held; }

    void mark() {
        namespace surface = oa::kingdoms::present::surface;
        surface::Frame frame(640, 480);
        std::fill(frame.pixels(), frame.pixels() + frame.pixel_count(), untouched);
        held->composed = std::move(frame);
    }

    [[nodiscard]] uint16_t pixel(int32_t x, int32_t y) const {
        const auto& frame = *held->composed;
        return frame.pixels()
            [static_cast<std::size_t>(y) * static_cast<std::size_t>(frame.stride()) +
             static_cast<std::size_t>(x)];
    }

    void give(app::pad_menus::Sample sample) {
        held->pad_sample = sample;
        held->pad_sample_set = true;
        mark();
        OA_CHECK(calls::receive_input(held.get()));
        OA_CHECK(held->problem.empty());
    }
};

/// A list row the stick steps is in the picture the frame draws next.
void a_stick_step_is_in_the_next_picture() {
    Picture run(two_stops(), "pad-menu-stick-picture");
    run.give(stick(0.0f, 1.0f, 0));
    std::string name;
    for (const auto& line : run.runtime().pending)
        if (line.starts_with("Pad focus "))
            name = line.substr(std::string("Pad focus ").size());
    OA_CHECK(name == "Wide");
    OA_CHECK(run.pixel(40, 80) != untouched);
}

/// A trackpad click on a check box is in the picture the frame draws next.
void a_checkbox_click_is_in_the_next_picture() {
    Picture run(one_box(), "pad-menu-box-picture");
    app::pad_menus::Sample sample{};
    sample.click = true;
    sample.now_ms = 1000;
    run.give(sample);
    OA_CHECK(run.runtime().menu->state(0) == 4);
    OA_CHECK(run.pixel(280, 200) != untouched);
}

/// A trackpad step after a mouse move goes on from the mouse, not from the middle.
void a_trackpad_step_goes_on_from_the_mouse() {
    Picture run(two_stops(), "pad-menu-from-mouse");
    app::MenuEvent move{};
    move.kind = app::MenuEvent::Kind::move;
    move.x = 100;
    move.y = 80;
    run.runtime().loading_input.push_back(move);
    run.mark();
    OA_CHECK(calls::receive_input(&run.runtime()));
    OA_CHECK(run.runtime().menu->pointer_x() == 100);
    OA_CHECK(run.runtime().menu->pointer_y() == 80);
    run.runtime().pad_settings.pointer_speed = 50;
    run.runtime().pad_settings.acceleration = pads::Acceleration::off;
    run.runtime().pad_settings.right_trackpad = pads::RightTrackpad::relative;
    run.runtime().pad_settings.haptics = pads::Haptics::off;
    run.runtime().pad_settings.glide = false;
    app::pad_menus::Sample down{};
    down.trackpad = true;
    down.pad_point = {0.20f, 0.50f};
    down.now_ms = 1000;
    run.give(down);
    app::pad_menus::Sample moved = down;
    moved.pad_point = {0.28f, 0.50f};
    moved.now_ms = 1080;
    run.give(moved);
    const int32_t x = run.runtime().menu->pointer_x();
    OA_CHECK(x > 100);
    OA_CHECK(x < 220);
}

/// The stick walks Settings, and that page is in the picture the frame draws next.
void the_stick_walks_the_settings_page() {
    Picture run(control(gui::Kind::window, "Page", 0, 0, 640, 480, ""), "pad-menu-settings");
    run.runtime().screen.width = 640;
    run.runtime().screen.height = 480;
    run.runtime().oa_screens->open_menu("mainmenu1");
    OA_CHECK(run.runtime().oa_screens->open_settings());
    OA_CHECK(run.runtime().oa_screens->modal());
    app::OaScreensProbe probe{*run.runtime().oa_screens};
    const auto* top = probe.layer().top();
    OA_CHECK(top != nullptr);
    const auto before = top->interaction().focused;
    const bool ring = top->interaction().focus_shown;
    run.give(stick(0.0f, 1.0f, 0));
    const auto after = probe.layer().top()->interaction();
    OA_CHECK(after.focused != before || after.focus_shown != ring);
    OA_CHECK(run.pixel(0, 0) != untouched);
}

/// With the system pointer, a pad move places it, and that mouse move is not the player's.
void the_system_pointer_move_is_not_the_players() {
    Picture run(two_stops(), "pad-menu-system-pointer");
    run.runtime().system_pointer = true;
    run.runtime().pad_settings.right_trackpad = pads::RightTrackpad::absolute;
    run.runtime().pad_settings.acceleration = pads::Acceleration::off;
    run.runtime().pad_settings.haptics = pads::Haptics::off;
    app::pad_menus::Sample sample{};
    sample.trackpad = true;
    sample.pad_point = {0.50f, 0.50f};
    sample.now_ms = 1000;
    run.give(sample);
    sample.now_ms = 1040;
    run.give(sample);
    OA_CHECK(run.runtime().pad_warp_pending);
    const int32_t x = run.runtime().menu->pointer_x();
    const int32_t y = run.runtime().menu->pointer_y();
    OA_CHECK(run.runtime().pad_warp_x == x);
    OA_CHECK(run.runtime().pad_warp_y == y);
    OA_CHECK(x != 12 && y != 12);
    app::MenuEvent echo{};
    echo.kind = app::MenuEvent::Kind::move;
    echo.x = x;
    echo.y = y;
    run.runtime().loading_input.push_back(echo);
    run.mark();
    OA_CHECK(calls::receive_input(&run.runtime()));
    OA_CHECK(run.runtime().pad_warp_ignored == 1);
    OA_CHECK(!run.runtime().pointer_from_player);
    OA_CHECK(run.runtime().menu->pointer_x() == x);
    OA_CHECK(run.runtime().menu->pointer_y() == y);
    app::MenuEvent player{};
    player.kind = app::MenuEvent::Kind::move;
    player.x = 12;
    player.y = 12;
    run.runtime().loading_input.push_back(player);
    run.mark();
    OA_CHECK(calls::receive_input(&run.runtime()));
    OA_CHECK(run.runtime().pointer_from_player);
    OA_CHECK(run.runtime().menu->pointer_x() == 12);
    OA_CHECK(run.runtime().menu->pointer_y() == 12);
}

} // namespace

int main() {
    the_stick_walks_and_repeats();
    a_set_repeat_is_sooner_than_the_menu_delay();
    a_held_dpad_repeats_and_a_scripted_press_does_not();
    the_left_hand_uses_the_other_stick();
    speed_and_acceleration_change_the_pointer();
    an_absolute_pad_ignores_the_speed();
    glide_coasts_after_the_thumb_lifts();
    the_right_stick_row_moves_the_pointer_or_does_not();
    magnetism_eases_onto_the_control();
    the_gyro_moves_when_it_is_on();
    haptics_tick_when_they_are_on();
    the_trackpad_presses_the_control_it_moved_onto();
    a_stick_step_is_in_the_next_picture();
    a_checkbox_click_is_in_the_next_picture();
    a_trackpad_step_goes_on_from_the_mouse();
    the_stick_walks_the_settings_page();
    the_system_pointer_move_is_not_the_players();
    return oa::test::check_exit_status();
}
