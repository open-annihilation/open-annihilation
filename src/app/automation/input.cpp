// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The automation endpoint's input (input.hpp).
#include "input.hpp"

#include "input_events.hpp"
#include "requests.hpp"

#include "oa/app/automation/drive.hpp"

#include "oa/app/shell/frame_coordinates.hpp"
#include "oa/ui/frontend_multiplayer/screens.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app::automation {
namespace {

/// The endpoint's input between frames. The endpoint is one for the process
/// (extension.cpp), and so is this.
struct InputState {
    HeldDevices held;
    /// The frame whose pump pushed the held input request's events; none
    /// while no input request is held.
    std::optional<uint64_t> pushed_frame;
    /// The text the pushed text events point at, kept until a later
    /// frame's pump, by which the game has taken them.
    std::deque<std::string> texts;
    uint64_t texts_frame{}; ///< the frame whose pump pushed them
};

/// Returns the endpoint's input state.
///
/// @return the one state, made on first use
InputState& input_state() {
    static InputState state;
    return state;
}

/// Returns the first touch screen SDL knows of.
///
/// @return its id, a virtual touch screen on the dummy video driver, or 0 without one
SDL_TouchID touch_screen() {
    int count = 0;
    SDL_TouchID* devices = SDL_GetTouchDevices(&count);
    SDL_TouchID found = 0;
    for (int index = 0; devices != nullptr && index < count && found == 0; ++index)
        if (SDL_GetTouchDeviceType(devices[index]) == SDL_TOUCH_DEVICE_DIRECT)
            found = devices[index];
    SDL_free(devices);
    return found == 0 ? virtual_touch_screen() : found;
}

/// Pushes made events onto SDL's event queue, holding what each holds down
/// just before it, as SDL's devices change their state before their event
/// is queued.
///
/// @param automation the automation host, which holds keys and buttons
/// @param frame the frame whose pump this is
/// @param[in,out] texts the text events' characters, kept until a later pump
/// @param[in,out] texts_frame the frame whose pump pushed them
/// @param[in,out] held_now what is held now; replaced by held_after
/// @param[in,out] steps the events
/// @param held_after what is held once they are taken
/// @return the events SDL's queue took; fewer than were pushed when it is full
size_t push_steps(
    const AutomationHost& automation,
    uint64_t frame,
    std::deque<std::string>& texts,
    uint64_t& texts_frame,
    HeldDevices& held_now,
    std::vector<Step>& steps,
    const HeldDevices& held_after
) {
    if (!texts.empty() && texts_frame != frame)
        texts.clear();
    texts_frame = frame;
    size_t taken = 0;
    for (Step& step : steps) {
        if (step.holds_key)
            automation.hold_key(
                automation.context,
                static_cast<uint32_t>(step.event.key.scancode),
                step.event.type == SDL_EVENT_KEY_DOWN
            );
        if (step.holds_buttons) {
            const SDL_MouseButtonFlags mask = SDL_BUTTON_MASK(step.event.button.button);
            const bool down = step.event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            held_now.buttons = down ? held_now.buttons | mask : held_now.buttons & ~mask;
            automation.hold_buttons(automation.context, held_now.buttons);
        }
        if (!step.pushed) {
            ++taken;
            continue;
        }
        if (step.event.type == SDL_EVENT_TEXT_INPUT)
            step.event.text.text = texts.emplace_back(std::move(step.text)).c_str();
        if (SDL_PushEvent(&step.event))
            ++taken;
    }
    held_now = held_after;
    return taken;
}

/// Lets go of every key, button and finger a drive holds, with the events
/// that say so, as a keyboard and mouse unplugged would.
///
/// @param check the check host, for the window
/// @param automation the automation host, which lets the keys go
/// @param[in,out] held what the drive holds
void let_go(const CheckHost& check, const AutomationHost& automation, HeldDevices& held) {
    if (!held.any())
        return;
    const WindowPlacement placement = window_placement(check);
    const uint64_t now = SDL_GetTicksNS();
    for (size_t scancode = 0; scancode < held.keys.size(); ++scancode) {
        if (!held.keys[scancode])
            continue;
        held.keys[scancode] = false;
        automation.hold_key(automation.context, static_cast<uint32_t>(scancode), false);
        SDL_Event up{};
        up.type = SDL_EVENT_KEY_UP;
        up.key.timestamp = now;
        up.key.windowID = placement.window_id;
        up.key.scancode = static_cast<SDL_Scancode>(scancode);
        up.key.key = SDL_GetKeyFromScancode(up.key.scancode, SDL_KMOD_NONE, false);
        up.key.mod = held.modifiers();
        (void)SDL_PushEvent(&up);
    }
    for (const uint8_t button :
         std::array<uint8_t, 3>{SDL_BUTTON_LEFT, SDL_BUTTON_MIDDLE, SDL_BUTTON_RIGHT}) {
        if ((held.buttons & SDL_BUTTON_MASK(button)) == 0)
            continue;
        held.buttons &= ~SDL_BUTTON_MASK(button);
        automation.hold_buttons(automation.context, held.buttons);
        SDL_Event up{};
        up.type = SDL_EVENT_MOUSE_BUTTON_UP;
        up.button.timestamp = now;
        up.button.windowID = placement.window_id;
        up.button.button = button;
        up.button.clicks = 1;
        up.button.x = held.pointer_x;
        up.button.y = held.pointer_y;
        (void)SDL_PushEvent(&up);
    }
    for (bool& down : held.pad) {
        if (!std::exchange(down, false))
            continue;
        const auto button = &down - held.pad.data();
        SDL_Event up{};
        up.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
        up.gbutton.timestamp = now;
        up.gbutton.which = 0;
        up.gbutton.down = false;
        up.gbutton.button = static_cast<uint8_t>(button);
        (void)SDL_PushEvent(&up);
    }
    std::optional<SDL_TouchID> touch;
    for (size_t finger = 0; finger < held.fingers.size(); ++finger) {
        if (!held.fingers[finger])
            continue;
        held.fingers[finger] = false;
        if (!touch)
            touch = touch_screen();
        if (*touch == 0)
            continue;
        SDL_Event up{};
        up.type = SDL_EVENT_FINGER_UP;
        up.tfinger.timestamp = now;
        up.tfinger.touchID = *touch;
        up.tfinger.fingerID = static_cast<SDL_FingerID>(finger) + 1;
        up.tfinger.x = held.finger_x[finger];
        up.tfinger.y = held.finger_y[finger];
        up.tfinger.windowID = placement.window_id;
        (void)SDL_PushEvent(&up);
    }
}

/// Lets go of every key, button and finger the endpoint holds.
///
/// @param endpoint the endpoint, served
/// @param[in,out] state the input state
void let_go(const Endpoint& endpoint, InputState& state) {
    let_go(endpoint.check_host(), endpoint.automation_host(), state.held);
}

} // namespace

WindowPlacement window_placement(const CheckHost& check) {
    WindowPlacement placement;
    placement.window_id = check.window_id(check.context);
    placement.window =
        placement.window_id != 0 ? SDL_GetWindowFromID(placement.window_id) : nullptr;
    placement.renderer = placement.window != nullptr ? SDL_GetRenderer(placement.window) : nullptr;
    if (placement.window != nullptr) {
        const float density = SDL_GetWindowPixelDensity(placement.window);
        if (density > 0.0F)
            placement.density = density;
    }
    return placement;
}

WindowPlacement window_placement(const Endpoint& endpoint) {
    return window_placement(endpoint.check_host());
}

void answer_input(Endpoint& endpoint, const Request& request, Answer& answer) {
    InputError error;
    const std::optional<std::vector<InputEvent>> events =
        decode_input_events(request.fields.find("events"), error);
    if (!events) {
        answer.refuse("bad_request", error.message, error.field);
        return;
    }
    const CheckHost& host = endpoint.check_host();
    if (const Json* expected = request.fields.find("expect_screen");
        expected != nullptr && expected->type() != JsonType::null) {
        if (expected->string() == nullptr) {
            answer.refuse("bad_request", "expect_screen names a screen", "expect_screen");
            return;
        }
        const std::string shown = screen_name(host.screen(host.context));
        if (*expected->string() != shown) {
            answer.refuse(
                "screen_changed", "the screen is " + shown + ", not " + *expected->string()
            );
            return;
        }
    }
    SDL_TouchID touch = 0;
    for (const InputEvent& event : *events)
        if (event.kind == InputKind::finger_down || event.kind == InputKind::finger_move ||
            event.kind == InputKind::finger_up) {
            touch = touch_screen();
            if (touch == 0) {
                answer.refuse("unsupported", "this machine has no touch screen to touch");
                return;
            }
            break;
        }
    const WindowPlacement placement = window_placement(endpoint);
    const bool text_taken = placement.window != nullptr && SDL_TextInputActive(placement.window);
    int32_t cursor_x = 0;
    int32_t cursor_y = 0;
    host.cursor(host.context, &cursor_x, &cursor_y);
    auto& state = input_state();
    StepMaker maker(placement, state.held, cursor_x, cursor_y);
    for (const InputEvent& event : *events) {
        // A multiplayer list's arrows are reported so a program can reach a
        // row that starts off the page. One step of the knob does not bring
        // a new row on, so a click from here moves a whole page. A player's
        // own click never comes through this request, and still steps once.
        const bool press =
            event.kind == InputKind::button_down || event.kind == InputKind::button_up;
        if (press && event.button == PointerButton::left && event.has_point &&
            event.space == PointSpace::game &&
            oa::ui::frontend_multiplayer::multiplayer_list_page_arrow(event.x, event.y)) {
            if (event.kind == InputKind::button_down)
                (void)oa::ui::frontend_multiplayer::multiplayer_scroll_list_page(event.x, event.y);
            continue;
        }
        if (!maker.make(event, touch, text_taken)) {
            answer.refuse(
                "internal", std::string("a point cannot be placed in the window: ") + SDL_GetError()
            );
            return;
        }
    }
    const size_t taken = push_steps(
        endpoint.automation_host(),
        endpoint.frame(),
        state.texts,
        state.texts_frame,
        state.held,
        maker.steps(),
        maker.held()
    );
    if (taken < maker.steps().size()) {
        answer.refuse(
            "internal",
            "SDL's event queue took " + std::to_string(taken) + " of " +
                std::to_string(maker.steps().size()) + " events: " + SDL_GetError()
        );
        return;
    }
    state.pushed_frame = endpoint.frame();
    answer.held = true;
}

void answer_taken_input(Endpoint& endpoint, FrameStage stage) {
    auto& state = input_state();
    if (stage != FrameStage::pump)
        return;
    // By a later frame's pump the main loop's poll has handed the game
    // every event pushed before it.
    if (!state.texts.empty() && endpoint.frame() > state.texts_frame)
        state.texts.clear();
    if (!endpoint.has_client()) {
        state.pushed_frame.reset();
        let_go(endpoint, state);
        state.held.pointer_known = false;
        return;
    }
    const Request* held = endpoint.held_request();
    if (!state.pushed_frame || held == nullptr || held->op != "input" ||
        endpoint.frame() <= *state.pushed_frame)
        return;
    state.pushed_frame.reset();
    Answer answer = endpoint.begin_answer(held->id);
    JsonWriter& json = answer.json;
    json.key("consumed");
    json.begin_object();
    json.key("frame");
    json.integer(static_cast<int64_t>(endpoint.frame()));
    json.key("tick");
    json.integer(endpoint.tick());
    json.end_object();
    endpoint.answer_held(answer);
}

struct DriveInput::State {
    HeldDevices held;
    std::optional<uint64_t> pushed_frame;
    std::deque<std::string> texts;
    uint64_t texts_frame{};
};

DriveInput::DriveInput() : state_(std::make_unique<State>()) {
}

DriveInput::~DriveInput() = default;
DriveInput::DriveInput(DriveInput&&) noexcept = default;
DriveInput& DriveInput::operator=(DriveInput&&) noexcept = default;

std::optional<DriveFailure> DriveInput::push(
    const CheckHost& check,
    const AutomationHost& automation,
    const std::vector<InputEvent>& events,
    std::string_view expect_screen,
    uint64_t frame
) {
    if (state_ == nullptr)
        state_ = std::make_unique<State>();
    if (state_->pushed_frame)
        return DriveFailure{"busy", "the last input has not been taken"};
    if (!expect_screen.empty()) {
        if (check.screen == nullptr)
            return DriveFailure{"internal", "the game is not running"};
        const std::string shown = screen_name(check.screen(check.context));
        if (shown != expect_screen)
            return DriveFailure{
                "screen_changed", "the screen is " + shown + ", not " + std::string(expect_screen)
            };
    }
    SDL_TouchID touch = 0;
    for (const InputEvent& event : events)
        if (event.kind == InputKind::finger_down || event.kind == InputKind::finger_move ||
            event.kind == InputKind::finger_up) {
            touch = touch_screen();
            if (touch == 0)
                return DriveFailure{"unsupported", "this machine has no touch screen to touch"};
            break;
        }
    const WindowPlacement placement = window_placement(check);
    const bool text_taken = placement.window != nullptr && SDL_TextInputActive(placement.window);
    int32_t cursor_x = 0;
    int32_t cursor_y = 0;
    if (check.cursor != nullptr)
        check.cursor(check.context, &cursor_x, &cursor_y);
    StepMaker maker(placement, state_->held, cursor_x, cursor_y);
    for (const InputEvent& event : events) {
        const bool press =
            event.kind == InputKind::button_down || event.kind == InputKind::button_up;
        if (press && event.button == PointerButton::left && event.has_point &&
            event.space == PointSpace::game &&
            oa::ui::frontend_multiplayer::multiplayer_list_page_arrow(event.x, event.y)) {
            if (event.kind == InputKind::button_down)
                (void)oa::ui::frontend_multiplayer::multiplayer_scroll_list_page(event.x, event.y);
            continue;
        }
        if (!maker.make(event, touch, text_taken))
            return DriveFailure{
                "internal", std::string("a point cannot be placed in the window: ") + SDL_GetError()
            };
    }
    const size_t taken = push_steps(
        automation,
        frame,
        state_->texts,
        state_->texts_frame,
        state_->held,
        maker.steps(),
        maker.held()
    );
    if (taken < maker.steps().size())
        return DriveFailure{
            "internal",
            "SDL's event queue took " + std::to_string(taken) + " of " +
                std::to_string(maker.steps().size()) + " events: " + SDL_GetError()
        };
    state_->pushed_frame = frame;
    return std::nullopt;
}

bool DriveInput::pending() const noexcept {
    return state_ != nullptr && state_->pushed_frame.has_value();
}

bool DriveInput::taken(uint64_t frame) const noexcept {
    return state_ != nullptr && state_->pushed_frame.has_value() && frame > *state_->pushed_frame;
}

void DriveInput::finish() noexcept {
    if (state_ != nullptr)
        state_->pushed_frame.reset();
}

void DriveInput::release(const CheckHost& check, const AutomationHost& automation) {
    if (state_ == nullptr)
        return;
    let_go(check, automation, state_->held);
    state_->held.pointer_known = false;
    state_->pushed_frame.reset();
}

} // namespace oa::app::automation
