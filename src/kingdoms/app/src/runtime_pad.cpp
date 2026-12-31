// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A gamepad in the menus: the stops the pad moves between, its keys and the
// pad's own menu.

#include "runtime_calls.hpp"

#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/pad_controls.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

namespace pads = oa::ui::pad_controls;

namespace {

/// Adds the buttons Open Annihilation puts over the menu that takes input now.
void add_marks(Runtime& runtime, std::vector<pad_menus::Stop>& stops) {
    const bool marks = !setup_visible(runtime) && !runtime.in_setup && !runtime.in_multiplayer &&
                       runtime.destination == menu::Destination::none && !runtime.story &&
                       !runtime.opponents;
    if (marks)
        for (const auto& mark : runtime.oa_screens->marks.buttons().controls)
            stops.push_back(
                {"oa." + mark.name,
                 mark.rect.x,
                 mark.rect.y,
                 mark.rect.width,
                 mark.rect.height,
                 formats::gui::Kind::button}
            );
    std::ranges::copy(setup_buttons(runtime), std::back_inserter(stops));
}

/// The controls the gamepad's focus walks on the screen that takes input now:
/// its panel's, then the marks Open Annihilation adds over the menu.
std::vector<pad_menus::Stop> pad_stops(Runtime& runtime) {
    std::vector<pad_menus::Stop> stops;
    const auto shown = shown_panels(runtime);
    for (const auto& panel : shown.panels)
        pad_menus::add_stops(panel, stops);
    if (!shown.over)
        add_marks(runtime, stops);
    return stops;
}

/// Returns whether a network battle room takes the keys: its panel is up with nothing over it.
bool network_room(const Runtime& runtime) {
    return runtime.room_open() && !runtime.oa_screens->modal() && !shown_panels(runtime).over &&
           runtime.menu->chatting();
}

/// Returns whether Space and Enter press a control.
bool takes_press(formats::gui::Kind kind) {
    using formats::gui::Kind;
    return kind == Kind::button || kind == Kind::check_box || kind == Kind::plain_button ||
           kind == Kind::scroll_button || kind == Kind::radio_button || kind == Kind::stage_button;
}

/// Gives the focus to the control under a pointer press, or takes it away over none.
void focus_pressed(Runtime& runtime, int32_t x, int32_t y) {
    const auto under = [&](const pad_menus::Stop& stop) {
        return x >= stop.x && x < stop.x + stop.width && y >= stop.y && y < stop.y + stop.height;
    };
    if (runtime.pad_focus && under(*runtime.pad_focus))
        return;
    const auto stops = pad_stops(runtime);
    const auto found = std::ranges::find_if(stops, under);
    runtime.pad_focus = found == stops.end() ? std::nullopt : std::optional(*found);
}

/// The menu canvas the pointer moves on, in menu pixels.
constexpr float menu_width = 640.0f;
/// The menu canvas the pointer moves on, in menu pixels.
constexpr float menu_height = 480.0f;
/// Nanoseconds in one millisecond.
constexpr uint64_t ns_per_ms = 1'000'000;

/// Gives one event to the menu. While the pad is polling, the frame's after-event
/// work runs for that event. A poll already inside an event, or a click the
/// cinema is delivering, leaves that work to the caller.
bool feed(Runtime& runtime, const MenuEvent& event) {
    if (!runtime.pad_poll.on || runtime.pad_poll.in_event)
        return take_menu_input(runtime, event);
    if (runtime.pad_poll.stop || runtime.pad_poll.done)
        return false;
    runtime.pad_poll.in_event = true;
    bool changed = false;
    const MenuAftermath after = deliver_menu_event(runtime, event, changed);
    runtime.pad_poll.in_event = false;
    runtime.pad_poll.changed = changed || runtime.pad_poll.changed;
    runtime.pad_poll.stop = after.stop || runtime.pad_poll.stop;
    runtime.pad_poll.done = after.done || runtime.pad_poll.done;
    return changed;
}

/// Gives a menu a key as the keyboard does: pressed, then let go.
bool pad_key(Runtime& runtime, int32_t key) {
    MenuEvent press{};
    press.kind = MenuEvent::Kind::key;
    press.key = key;
    press.made = true;
    const bool changed = feed(runtime, press);
    MenuEvent release = press;
    release.kind = MenuEvent::Kind::key_up;
    return feed(runtime, release) || changed;
}

/// Takes the menu's pointer when a mouse, a finger or the focus has moved it.
/// A menu that has never had a pointer keeps the place the pad already holds.
void sync_pointer(Runtime& runtime) {
    if (runtime.menu == nullptr)
        return;
    auto& motion = runtime.pad_motion;
    const float x = static_cast<float>(runtime.menu->pointer_x());
    const float y = static_cast<float>(runtime.menu->pointer_y());
    // The menu's pointer stays at the origin until something moves it. That is
    // not a move to the corner, so the pad keeps the place it already holds.
    const bool unset = x == 0.0f && y == 0.0f;
    constexpr float adopt = 0.5f;
    const bool drifted = std::fabs(x - motion.x) > adopt || std::fabs(y - motion.y) > adopt;
    if (!motion.pointer_known) {
        if (!unset) {
            motion.x = x;
            motion.y = y;
        }
        motion.pointer_known = true;
    } else if (drifted && (!unset || motion.menu_placed)) {
        motion.x = x;
        motion.y = y;
    }
    if (!unset)
        motion.menu_placed = true;
    motion.x = std::clamp(motion.x, 0.0f, menu_width - 1.0f);
    motion.y = std::clamp(motion.y, 0.0f, menu_height - 1.0f);
}

/// Moves the system pointer to the pad's point, and remembers it so the mouse
/// move that placement makes is not taken as the player's.
void place_seen_pointer(Runtime& runtime, int32_t x, int32_t y) {
    if (!runtime.system_pointer)
        return;
    runtime.pad_warp_x = x;
    runtime.pad_warp_y = y;
    runtime.pad_warp_pending = true;
    if (runtime.window != nullptr)
        runtime.window->place_system_pointer(x, y);
}

/// Whether a focus move is a D-pad direction, which a hold repeats.
bool direction_move(pad_menus::Move move) noexcept {
    using pad_menus::Move;
    return move == Move::up || move == Move::down || move == Move::left || move == Move::right;
}

/// The focus move of a stick or D-pad direction.
pad_menus::Move move_of_focus(pads::Action action) noexcept {
    using pad_menus::Move;
    switch (pads::focus_step(action)) {
    case pads::FocusStep::up:
        return Move::up;
    case pads::FocusStep::down:
        return Move::down;
    case pads::FocusStep::left:
        return Move::left;
    case pads::FocusStep::right:
        return Move::right;
    case pads::FocusStep::previous:
        return Move::previous;
    case pads::FocusStep::next:
        return Move::next;
    case pads::FocusStep::press:
        return Move::press;
    default:
        return Move::none;
    }
}

/// Does one menu move: a list's row, a slider's step, or the next control.
bool act(Runtime& runtime, pad_menus::Move chosen) {
    using pad_menus::Move;
    const auto stops = pad_stops(runtime);
    // A mark the keys or the pointer focused is where the pad goes on from.
    const auto& marks = runtime.oa_screens->marks.menu();
    if (marks.focus >= 0 && marks.focus < marks.control_count &&
        (!runtime.pad_focus || runtime.pad_focus->name.starts_with("oa."))) {
        const std::string name = std::string("oa.") + marks.controls[marks.focus].id;
        for (const auto& stop : stops)
            if (stop.name == name)
                runtime.pad_focus = stop;
    }
    const pad_menus::Stop* focused = nullptr;
    if (runtime.pad_focus)
        for (const auto& stop : stops)
            if (stop.name == runtime.pad_focus->name && stop.x == runtime.pad_focus->x &&
                stop.y == runtime.pad_focus->y)
                focused = &stop;
    if (!focused)
        runtime.pad_focus.reset();
    const auto kind = focused ? focused->kind : formats::gui::Kind::window;
    const bool list = kind == formats::gui::Kind::list_box;
    const bool slider = kind == formats::gui::Kind::slider;
    switch (chosen) {
    case Move::back:
        return pad_key(runtime, menu_keys::escape);
    case Move::default_button: {
        // The room's Enter would press the control in focus.
        std::optional<pad_menus::Stop> kept;
        if (network_room(runtime))
            kept = std::exchange(runtime.pad_focus, {});
        const bool changed = pad_key(runtime, menu_keys::enter);
        if (kept && runtime.room_open())
            runtime.pad_focus = std::move(kept);
        return changed;
    }
    case Move::press: {
        if (!focused)
            break;
        const int32_t x = focused->x + focused->width / 2;
        const int32_t y = focused->y + focused->height / 2;
        MenuEvent click{};
        click.kind = MenuEvent::Kind::press;
        click.x = x;
        click.y = y;
        click.made = true;
        bool changed = feed(runtime, click);
        click.kind = MenuEvent::Kind::release;
        changed = feed(runtime, click) || changed;
        return changed;
    }
    case Move::up:
    case Move::down:
        if (list)
            return pad_key(runtime, chosen == Move::up ? menu_keys::up : menu_keys::down);
        break;
    case Move::left:
    case Move::right:
        if (slider)
            return pad_key(runtime, chosen == Move::left ? menu_keys::left : menu_keys::right);
        break;
    default:
        break;
    }
    const bool backwards = chosen == Move::up || chosen == Move::left || chosen == Move::previous;
    const auto next = pad_menus::step(stops, runtime.pad_focus, backwards);
    if (!next)
        return false;
    const auto& stop = stops[*next];
    runtime.pad_focus = stop;
    // The menu's own control takes the focus from a mark.
    if (!stop.name.starts_with("oa."))
        runtime.oa_screens->marks.leave();
    runtime.pending.push_back("Pad focus " + stop.name);
    MenuEvent point{};
    point.kind = MenuEvent::Kind::move;
    point.x = stop.x + stop.width / 2;
    point.y = stop.y + stop.height / 2;
    (void)feed(runtime, point);
    return true;
}

/// Gives a held direction the player's key repeat, or the menu defaults while both are unset.
void arm_repeat(pads::MenuRepeat& repeat, const Runtime& runtime) noexcept {
    uint32_t delay = pads::menu_repeat_delay_ms;
    uint32_t interval = pads::menu_repeat_interval_ms;
    if (runtime.repeat_delay_ms != 0 || runtime.repeat_rate != 0) {
        // The same stand-ins the key repeat uses when one of the two is left unset.
        delay = runtime.repeat_delay_ms == 0 ? 500 : runtime.repeat_delay_ms;
        const uint32_t rate = runtime.repeat_rate == 0 ? 10 : runtime.repeat_rate;
        interval = std::max(1u, 1000u / rate);
    }
    repeat.use(delay, interval);
}

/// The D-pad button a focus direction presses on an Open Annihilation page.
int32_t direction_key(pads::MenuWay way) noexcept {
    switch (pads::focus_step(pads::menu_focus_action(way))) {
    case pads::FocusStep::up:
        return pads::gamepad_dpad_up;
    case pads::FocusStep::down:
        return pads::gamepad_dpad_down;
    case pads::FocusStep::left:
        return pads::gamepad_dpad_left;
    case pads::FocusStep::right:
        return pads::gamepad_dpad_right;
    default:
        return 0;
    }
}

/// One press of a direction on the open page. The page presses the key and lets it go.
void step_page(Runtime& runtime, pads::MenuWay way, uint32_t steps) {
    const int32_t key = direction_key(way);
    if (key == 0)
        return;
    for (; steps > 0; --steps) {
        if (runtime.pad_poll.stop || runtime.pad_poll.done)
            return;
        MenuEvent event{};
        event.kind = MenuEvent::Kind::pad;
        event.key = key;
        (void)feed(runtime, event);
    }
}

/// Steps the focus for each step a held direction is due.
void step_focus(Runtime& runtime, pads::MenuWay way, uint32_t steps) {
    if (steps == 0 || (way.x == 0 && way.y == 0))
        return;
    if (runtime.oa_screens != nullptr && runtime.oa_screens->modal()) {
        step_page(runtime, way, steps);
        return;
    }
    const pad_menus::Move chosen = move_of_focus(pads::menu_focus_action(way));
    for (; steps > 0; --steps) {
        if (runtime.pad_poll.stop || runtime.pad_poll.done)
            return;
        if (act(runtime, chosen))
            runtime.pad_poll.changed = true;
    }
}

/// Sends a pointer step to the menu and asks for a tick's rumble.
void move_pointer(Runtime& runtime, const pads::PointerStep& step) {
    if (!step.place && step.move.x == 0.0f && step.move.y == 0.0f && step.ticks == 0)
        return;
    sync_pointer(runtime);
    auto& motion = runtime.pad_motion;
    if (step.place) {
        motion.x = step.place->x;
        motion.y = step.place->y;
    } else {
        motion.x += step.move.x;
        motion.y += step.move.y;
    }
    motion.x = std::clamp(motion.x, 0.0f, menu_width - 1.0f);
    motion.y = std::clamp(motion.y, 0.0f, menu_height - 1.0f);
    MenuEvent event{};
    event.kind = MenuEvent::Kind::move;
    event.x = static_cast<int32_t>(std::lround(motion.x));
    event.y = static_cast<int32_t>(std::lround(motion.y));
    (void)feed(runtime, event);
    runtime.pad_motion.menu_placed = true;
    place_seen_pointer(runtime, event.x, event.y);
    if (step.ticks == 0)
        return;
    const auto rumble = pads::rumble_for(pads::Feel::pointer_tick, runtime.pad_settings.haptics);
    if (!rumble)
        return;
    runtime.pad_rumble = *rumble;
    if (!SDL_WasInit(SDL_INIT_GAMEPAD))
        return;
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (ids == nullptr)
        return;
    for (int index = 0; index < count; ++index) {
        if (SDL_Gamepad* pad = SDL_GetGamepadFromID(ids[index]); pad != nullptr) {
            (void)SDL_RumbleGamepad(pad, rumble->low, rumble->high, rumble->ms);
            break;
        }
    }
    SDL_free(ids);
}

/// The family SDL reports, with a Deck's own controls recognised by their USB numbers.
pads::PadType type_of(SDL_Gamepad* pad) noexcept {
    pads::PadType reported = pads::PadType::standard;
    switch (SDL_GetGamepadType(pad)) {
    case SDL_GAMEPAD_TYPE_XBOX360:
    case SDL_GAMEPAD_TYPE_XBOXONE:
        reported = pads::PadType::xbox;
        break;
    case SDL_GAMEPAD_TYPE_PS3:
    case SDL_GAMEPAD_TYPE_PS4:
    case SDL_GAMEPAD_TYPE_PS5:
        reported = pads::PadType::playstation;
        break;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
        reported = pads::PadType::nintendo;
        break;
    default:
        break;
    }
    return pads::pad_type_of(SDL_GetGamepadVendor(pad), SDL_GetGamepadProduct(pad), reported);
}

/// One stick axis as -1..1.
float stick_axis(SDL_Gamepad* pad, SDL_GamepadAxis axis) noexcept {
    const float value = static_cast<float>(SDL_GetGamepadAxis(pad, axis)) / 32767.0f;
    return std::clamp(value, -1.0f, 1.0f);
}

/// One D-pad axis. Opposed buttons cancel.
int8_t dpad_axis(bool negative, bool positive) noexcept {
    if (negative == positive)
        return 0;
    return negative ? static_cast<int8_t>(-1) : static_cast<int8_t>(1);
}

/// The first pad the window has open, or an empty sample when SDL has none.
pad_menus::Sample sample_from_pad(Runtime& runtime) {
    pad_menus::Sample sample{};
    if (runtime.window == nullptr || !SDL_WasInit(SDL_INIT_GAMEPAD))
        return sample;
    sample.now_ms = SDL_GetTicks();
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (ids == nullptr)
        return sample;
    SDL_Gamepad* pad = nullptr;
    for (int index = 0; index < count && pad == nullptr; ++index)
        pad = SDL_GetGamepadFromID(ids[index]);
    SDL_free(ids);
    if (pad == nullptr)
        return sample;
    runtime.pad_type = type_of(pad);
    sample.left = {
        stick_axis(pad, SDL_GAMEPAD_AXIS_LEFTX), stick_axis(pad, SDL_GAMEPAD_AXIS_LEFTY)
    };
    sample.right = {
        stick_axis(pad, SDL_GAMEPAD_AXIS_RIGHTX), stick_axis(pad, SDL_GAMEPAD_AXIS_RIGHTY)
    };
    const bool swapped = runtime.pad_settings.left_handed;
    const int trackpad = swapped ? 0 : 1;
    if (SDL_GetNumGamepadTouchpads(pad) > trackpad) {
        bool down = false;
        float x = 0.0f;
        float y = 0.0f;
        float pressure = 0.0f;
        if (SDL_GetGamepadTouchpadFinger(pad, trackpad, 0, &down, &x, &y, &pressure) && down) {
            sample.trackpad = true;
            sample.pad_point = {x, y};
        }
    }
    const auto click = static_cast<SDL_GamepadButton>(
        trackpad == 0 || runtime.pad_type != pads::PadType::steam_deck ? pads::gamepad_touchpad
                                                                       : pads::gamepad_misc2
    );
    sample.click = SDL_GetGamepadButton(pad, click);
    if (runtime.pad_type == pads::PadType::steam_deck)
        sample.right_stick_touch =
            SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(pads::gamepad_misc4));
    sample.dpad_x = dpad_axis(
        SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT),
        SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT)
    );
    sample.dpad_y = dpad_axis(
        SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP),
        SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN)
    );
    const bool gyro_on = runtime.pad_settings.gyro != pads::Gyro::off;
    (void)SDL_SetGamepadSensorEnabled(pad, SDL_SENSOR_GYRO, gyro_on);
    float data[3]{};
    if (gyro_on && SDL_GetGamepadSensorData(pad, SDL_SENSOR_GYRO, data, 3)) {
        sample.gyro = true;
        sample.pitch = data[0];
        sample.yaw = data[1];
    }
    return sample;
}

/// The right trackpad, then its click, at the pointer the move left behind.
void take_trackpad(Runtime& runtime, const pad_menus::Sample& sample, uint64_t now_ns) {
    sync_pointer(runtime);
    auto& motion = runtime.pad_motion;
    if (sample.trackpad && !motion.touching)
        motion.pointer.touch_down(sample.pad_point, now_ns);
    if (sample.trackpad)
        move_pointer(runtime, motion.pointer.touch_move(sample.pad_point, now_ns));
    else if (motion.touching)
        motion.pointer.touch_up(now_ns);
    motion.touching = sample.trackpad;
    move_pointer(runtime, motion.pointer.advance(now_ns));
    if (sample.click == motion.clicking)
        return;
    motion.clicking = sample.click;
    if (sample.click)
        motion.pointer.press(now_ns);
    else
        motion.pointer.release(now_ns);
    if (!sample.click)
        return;
    MenuEvent event{};
    event.x = static_cast<int32_t>(std::lround(motion.x));
    event.y = static_cast<int32_t>(std::lround(motion.y));
    event.made = true;
    event.kind = MenuEvent::Kind::press;
    (void)feed(runtime, event);
    event.kind = MenuEvent::Kind::release;
    (void)feed(runtime, event);
    runtime.pad_menu_click = {event.x, event.y};
}

/// The pointing stick is a cursor, a wheel, or nothing, as the Controller rows say.
void take_point_stick(Runtime& runtime, pads::Vec2 stick, uint64_t now_ns, uint64_t now_ms) {
    sync_pointer(runtime);
    const auto& settings = runtime.pad_settings;
    auto& motion = runtime.pad_motion;
    const bool cursor = settings.scheme == pads::Scheme::sticks ||
                        settings.right_stick == pads::RightStick::pointer;
    if (cursor) {
        const auto stops = pad_stops(runtime);
        std::vector<pads::Vec2> targets;
        targets.reserve(stops.size());
        for (const auto& stop : stops)
            targets.push_back(
                {static_cast<float>(stop.x + stop.width / 2),
                 static_cast<float>(stop.y + stop.height / 2)}
            );
        move_pointer(
            runtime, motion.cursor.advance(stick, {motion.x, motion.y}, targets, false, now_ns)
        );
        return;
    }
    if (settings.right_stick == pads::RightStick::nothing) {
        motion.wheel.release();
        motion.wheel_x = 0;
        motion.wheel_y = 0;
        return;
    }
    const int8_t wheel_way = stick.y < -pads::menu_step_deflection  ? static_cast<int8_t>(-1)
                             : stick.y > pads::menu_step_deflection ? static_cast<int8_t>(1)
                                                                    : static_cast<int8_t>(0);
    arm_repeat(motion.wheel, runtime);
    const uint32_t steps = pads::menu_repeat_steps(
        motion.wheel_x, motion.wheel_y, motion.wheel, pads::MenuWay{0, wheel_way}, now_ms
    );
    for (uint32_t left = steps; left > 0; --left) {
        if (runtime.pad_poll.stop || runtime.pad_poll.done)
            return;
        // Positive notches go towards the top of the menu.
        const float notches = wheel_way < 0 ? 1.0f : -1.0f;
        if (runtime.oa_screens->modal()) {
            const std::string before = runtime.oa_screens->screen_id();
            if (runtime.oa_screens->take_pad_stick(notches)) {
                const MenuAftermath after = settle_menu_event(runtime, before);
                runtime.pad_poll.changed = true;
                runtime.pad_poll.stop = after.stop || runtime.pad_poll.stop;
                runtime.pad_poll.done = after.done || runtime.pad_poll.done;
                continue;
            }
        }
        MenuEvent event{};
        event.kind = MenuEvent::Kind::wheel;
        event.x = static_cast<int32_t>(std::lround(motion.x));
        event.y = static_cast<int32_t>(std::lround(motion.y));
        event.notches = notches;
        (void)feed(runtime, event);
    }
}

/// The gyro, while its row's touch is held, or always when that row says so.
void take_gyro(Runtime& runtime, const pad_menus::Sample& sample, uint64_t now_ns) {
    const auto gyro = runtime.pad_settings.gyro;
    if (gyro == pads::Gyro::off)
        return;
    bool gate = false;
    switch (gyro) {
    case pads::Gyro::off:
        return;
    case pads::Gyro::always:
        gate = true;
        break;
    case pads::Gyro::right_pad_touched:
        gate = sample.trackpad;
        break;
    case pads::Gyro::right_stick_touched:
        gate = sample.right_stick_touch;
        break;
    }
    move_pointer(
        runtime,
        runtime.pad_motion.gyro.advance(sample.pitch, sample.yaw, gate && sample.gyro, now_ns)
    );
}

/// A held D-pad repeats. The button's own press already stepped, so that frame only arms it.
void take_dpad(Runtime& runtime, const pad_menus::Sample& sample, bool stick_held) {
    auto& motion = runtime.pad_motion;
    arm_repeat(motion.dpad, runtime);
    if ((sample.dpad_x == 0 && sample.dpad_y == 0) || stick_held) {
        motion.dpad.release();
        motion.dpad_x = 0;
        motion.dpad_y = 0;
        if (sample.dpad_x == 0 && sample.dpad_y == 0)
            motion.button_direction = false;
        return;
    }
    if (motion.button_direction) {
        motion.dpad_x = sample.dpad_x;
        motion.dpad_y = sample.dpad_y;
        (void)motion.dpad.press(sample.now_ms);
        motion.button_direction = false;
        return;
    }
    const pads::MenuWay way{sample.dpad_x, sample.dpad_y};
    step_focus(
        runtime,
        way,
        pads::menu_repeat_steps(motion.dpad_x, motion.dpad_y, motion.dpad, way, sample.now_ms)
    );
}

} // namespace

namespace runtime_calls {

ShownPanels shown_panels(const Runtime& runtime) {
    if (runtime.requester && runtime.behind_dialog)
        return {{runtime.message_box.root}, true, true};
    if (runtime.match)
        return {{runtime.match->view()}, true, false};
    if (runtime.chooser)
        return {{runtime.chooser->panel()}, true, true};
    if (runtime.options_dialog)
        return {{shown_options(runtime)}, true, true};
    if (runtime.skirmish && !runtime.paused)
        return {{runtime.skirmish->panel()}, false, runtime.skirmish->page() != setup::Page::room};
    if (runtime.caller && !runtime.paused)
        return {{*runtime.caller}};
    if (runtime.story)
        return {{runtime.story->journal.root}};
    if (runtime.destination != menu::Destination::none && runtime.panels && runtime.panels->root)
        return {{*runtime.panels->root}};
    if (runtime.opponents) {
        const auto panels = runtime.opponents->panels();
        return {{panels.begin(), panels.end()}};
    }
    if (runtime.paused)
        return {{runtime.panel_root}, false, true};
    return {{runtime.covered_menu ? runtime.panel_root : runtime.root}};
}

bool button_at(Runtime& runtime, int32_t x, int32_t y) {
    auto shown = shown_panels(runtime);
    std::vector<pad_menus::Stop> marks;
    if (!shown.over)
        add_marks(runtime, marks);
    if (std::ranges::any_of(marks, [&](const auto& mark) {
            return x >= mark.x && x < mark.x + mark.width && y >= mark.y &&
                   y < mark.y + mark.height;
        }))
        return true;
    if (shown.panels.empty())
        return false;
    // Labels and groups take no press and hide no control under them. The panel's own
    // place and state do not count: Options stands away from its own and has none.
    auto& panel = shown.panels.back();
    ui::gui::panel::flatten(panel);
    std::erase_if(panel.children, [](const auto& child) {
        using formats::gui::Kind;
        return child.kind == Kind::static_widget || child.kind == Kind::group_box ||
               child.kind == Kind::panel || child.kind == Kind::window;
    });
    panel.enabled = 1;
    panel.x = panel.y = 0;
    panel.width = x + 1;
    panel.height = y + 1;
    const auto* control = ui::gui::panel::control_at(panel, x, y);
    return control != nullptr && takes_press(control->kind);
}

std::optional<bool> take_pad_menu(Runtime& runtime, const MenuEvent& event) {
    using pad_menus::Move;
    if (event.kind != MenuEvent::Kind::pad || runtime.oa_screens->modal() ||
        (runtime.showing_battle && !runtime.chooser && !runtime.options_dialog))
        return std::nullopt;
    // Y on the map list opens the picture browser, as it does on the other game's map list.
    if (!event.released && pad_menus::action_of(event.key, {}) == pads::Action::library_search &&
        runtime.skirmish && runtime.in_setup &&
        runtime.skirmish->page() == setup::Page::choose_map &&
        (!runtime.in_room || (runtime.lan && runtime.lan->may_choose_map()))) {
        runtime.oa_screens->open_map_browser();
        return true;
    }
    const Move chosen = pad_menus::move_of(event.key);
    if (chosen == Move::none)
        return std::nullopt;
    if (event.released) {
        if (direction_move(chosen)) {
            runtime.pad_motion.button_direction = false;
            runtime.pad_motion.dpad.release();
            runtime.pad_motion.dpad_x = 0;
            runtime.pad_motion.dpad_y = 0;
        }
        return false;
    }
    const bool changed = act(runtime, chosen);
    // The press already moved. A poll of the same hold must not move again this frame.
    if (direction_move(chosen))
        runtime.pad_motion.button_direction = true;
    return changed;
}

void apply_pad_settings(Runtime& runtime, const oa::ui::engine_settings::EngineSettings& chosen) {
    namespace settings = oa::ui::engine_settings;
    pads::PadSettings result{};
    result.scheme = chosen.pad_scheme;
    result.right_trackpad = chosen.pad_right_trackpad;
    result.pointer_speed = std::clamp(
        chosen.pad_pointer_speed, pads::lowest_pointer_speed, pads::highest_pointer_speed
    );
    result.acceleration = chosen.pad_acceleration;
    result.glide = chosen.pad_glide;
    result.right_stick = chosen.pad_right_stick;
    result.magnetism = chosen.pad_magnetism;
    result.gyro = chosen.pad_gyro;
    result.gyro_speed =
        std::clamp(chosen.pad_gyro_speed, pads::lowest_gyro_speed, pads::highest_gyro_speed);
    result.haptics = chosen.pad_haptics;
    result.prompts = chosen.pad_prompts;
    // The hand stays until OK. Looking at the row must not swap the pads.
    result.left_handed = runtime.pad_settings.left_handed;
    result.hold_ms = std::clamp(
        chosen.touch_hold_ms, settings::lowest_touch_hold_ms, settings::highest_touch_hold_ms
    );
    runtime.pad_settings = result;
    runtime.repeat_delay_ms = chosen.repeat_delay_ms;
    runtime.repeat_rate = chosen.repeat_rate;
}

PadMenusStep advance_pad_menus(Runtime& runtime) {
    const bool injected = std::exchange(runtime.pad_sample_set, false);
    if (runtime.menu == nullptr || runtime.oa_screens == nullptr)
        return {};
    if (runtime.showing_battle && !runtime.chooser && !runtime.options_dialog) {
        // Photo mode reads the sticks here. The battle's menus do not, and a
        // stick has no menu event of its own.
        if (runtime.photo && runtime.photo->open()) {
            const pad_menus::Sample sample =
                injected ? runtime.pad_sample : sample_from_pad(runtime);
            runtime.photo->move_sticks(sample.left, sample.right, sample.now_ms);
        }
        return {};
    }
    runtime.pad_poll = {};
    runtime.pad_poll.on = true;
    const pad_menus::Sample sample = injected ? runtime.pad_sample : sample_from_pad(runtime);
    const uint64_t now_ns = sample.now_ms * ns_per_ms;
    auto& motion = runtime.pad_motion;
    const pads::Vec2 canvas{menu_width, menu_height};
    motion.pointer.configure(runtime.pad_settings, canvas, {0.0f, 0.0f, menu_width, menu_height});
    motion.cursor.configure(runtime.pad_settings, 1.0f);
    motion.gyro.configure(runtime.pad_settings, canvas);
    const bool swapped = runtime.pad_settings.left_handed;
    const pads::Vec2 focus_stick = swapped ? sample.right : sample.left;
    const pads::Vec2 point_stick = swapped ? sample.left : sample.right;
    const pads::MenuWay way = pads::menu_way(focus_stick);
    arm_repeat(motion.stick, runtime);
    step_focus(
        runtime,
        way,
        pads::menu_repeat_steps(motion.stick_x, motion.stick_y, motion.stick, way, sample.now_ms)
    );
    take_dpad(runtime, sample, way.x != 0 || way.y != 0);
    take_trackpad(runtime, sample, now_ns);
    take_point_stick(runtime, point_stick, now_ns, sample.now_ms);
    take_gyro(runtime, sample, now_ns);
    PadMenusStep step;
    step.changed = runtime.pad_poll.changed;
    step.stop = runtime.pad_poll.stop;
    runtime.pad_poll.on = false;
    runtime.pad_poll.in_event = false;
    return step;
}

BattleRoom drawn_room(const Runtime& runtime) {
    if (runtime.showing_battle || runtime.match || runtime.paused || runtime.story ||
        runtime.behind_dialog || runtime.requester || runtime.opponents)
        return BattleRoom::none;
    if (runtime.skirmish)
        return runtime.in_setup && runtime.skirmish->page() == setup::Page::room
                   ? BattleRoom::skirmish
                   : BattleRoom::none;
    // A battle the War Room launched has its mutators from the launch.
    if (runtime.in_room && runtime.lan && !runtime.lan_background &&
        !runtime.war_room_launch_active && runtime.lan->stage() < LanStage::starting)
        return BattleRoom::network;
    return BattleRoom::none;
}

BattleRoom shown_room(const Runtime& runtime) {
    return runtime.options_dialog || runtime.chooser ? BattleRoom::none : drawn_room(runtime);
}

std::span<const pad_menus::Stop> setup_buttons(const Runtime& runtime) {
    if (shown_room(runtime) == BattleRoom::none)
        return {};
    return runtime.setup_stops;
}

std::optional<bool> take_setup_button_key(Runtime& runtime, const MenuEvent& event) {
    const bool network = network_room(runtime);
    const auto on_button = [&] {
        return runtime.pad_focus &&
               std::ranges::any_of(setup_buttons(runtime), [&](const auto& stop) {
                   return stop.name == runtime.pad_focus->name;
               });
    };
    if (event.kind == MenuEvent::Kind::press) {
        // A press on another control takes the focus from a button, and Enter with it.
        if (network)
            focus_pressed(runtime, event.x, event.y);
        else if (on_button())
            runtime.pad_focus.reset();
    }
    if (event.kind != MenuEvent::Kind::key || (!network && setup_buttons(runtime).empty()) ||
        (runtime.menu && runtime.menu->chatting() && !network))
        return std::nullopt;
    MenuEvent move{};
    move.kind = MenuEvent::Kind::pad;
    if (event.key == menu_keys::tab) {
        constexpr int32_t shift = 0x198;
        move.key = runtime.keyboard.held(shift) ? pads::gamepad_left_shoulder
                                                : pads::gamepad_right_shoulder;
        // A slider the pointer chose lets go of the arrow keys, as its own Tab does.
        if (runtime.skirmish)
            (void)runtime.skirmish->key(event.key);
    } else if (network && !runtime.menu->edit_text().empty()) {
        // A line takes the keys from the control last used. The Enter that sends it, pressed
        // once too often, then changes no setting.
        runtime.pad_focus.reset();
        return std::nullopt;
    } else if (
        network ? (event.key == menu_keys::enter || event.key == ' ') && runtime.pad_focus &&
                      takes_press(runtime.pad_focus->kind)
                : (event.key == menu_keys::enter || event.key == ' ') && on_button()
    ) {
        if (network && event.repeat)
            return false;
        move.key = pads::gamepad_south;
    } else {
        return std::nullopt;
    }
    return take_pad_menu(runtime, move);
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
