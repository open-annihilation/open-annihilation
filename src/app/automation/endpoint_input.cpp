// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The automation endpoint's input (endpoint_input.hpp).
#include "endpoint_input.hpp"

#include "device_push.hpp"
#include "input_events.hpp"

#include <cstdint>
#include <deque>
#include <optional>
#include <string>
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

/// Returns how the running game holds what the endpoint holds down.
///
/// @param game the game
/// @return its entries
DeviceHolds holds_of(const ServedGameHooks& game) {
    return {game.context, game.hold_key, game.hold_buttons};
}

/// Lets go of every key, button and finger the endpoint holds.
///
/// @param endpoint the endpoint, served
/// @param[in,out] state the input state
void let_go(const Endpoint& endpoint, InputState& state) {
    const ServedGameHooks& game = endpoint.game();
    let_go(holds_of(game), game.window(game.context), state.held);
}

} // namespace

void answer_input(Endpoint& endpoint, const Request& request, Answer& answer) {
    InputError error;
    const std::optional<std::vector<InputEvent>> events =
        decode_input_events(request.fields.find("events"), error);
    if (!events) {
        answer.refuse("bad_request", error.message, error.field);
        return;
    }
    const ServedGameHooks& game = endpoint.game();
    if (const Json* expected = request.fields.find("expect_screen");
        expected != nullptr && expected->type() != JsonType::null) {
        if (expected->string() == nullptr) {
            answer.refuse("bad_request", "expect_screen names a screen", "expect_screen");
            return;
        }
        const std::string shown = game.screen(game.context);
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
    const WindowPlacement placement = placement_in(game.window(game.context));
    const bool text_taken = placement.window != nullptr && SDL_TextInputActive(placement.window);
    int32_t cursor_x = 0;
    int32_t cursor_y = 0;
    game.pointer(game.context, &cursor_x, &cursor_y);
    auto& state = input_state();
    StepMaker maker(placement, state.held, cursor_x, cursor_y);
    for (const InputEvent& event : *events) {
        // The game may answer a press itself (ServedGameHooks::take_press).
        const bool press =
            event.kind == InputKind::button_down || event.kind == InputKind::button_up;
        if (press && event.button == PointerButton::left && event.has_point &&
            event.space == PointSpace::game && game.take_press != nullptr &&
            game.take_press(game.context, event.x, event.y, event.kind == InputKind::button_down))
            continue;
        if (!maker.make(event, touch, text_taken)) {
            answer.refuse(
                "internal", std::string("a point cannot be placed in the window: ") + SDL_GetError()
            );
            return;
        }
    }
    const size_t taken = push_steps(
        holds_of(game),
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

} // namespace oa::app::automation
