// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The device events of the automation endpoint's input requests: each kind
// read with its fields and their defaults, as a client sends a click, a
// typed character and a held key; and the events that cannot be read,
// each refused with what is wrong and the field it is in.
#ifdef OA_TEST_DEVICE_EVENTS
#include "device_events.hpp"
#endif
#include "input_events.hpp"
#include "input_steps.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace automation = oa::app::automation;
using automation::InputKind;

/// Reads the events of a request's JSON.
///
/// @param request the request object, as JSON text
/// @param[out] error what is wrong, when they cannot be read
/// @return the events, or nothing
std::optional<std::vector<automation::InputEvent>>
decode(std::string_view request, automation::InputError& error) {
    automation::JsonError json_error;
    const auto parsed = automation::parse_json(request, json_error);
    OA_CHECK(parsed.has_value());
    if (!parsed)
        return std::nullopt;
    return automation::decode_input_events(parsed->find("events"), error);
}

/// Tells whether a request's events are refused, naming the events field
/// and a message that holds a phrase.
///
/// @param request the request object, as JSON text
/// @param phrase a phrase the message holds
/// @return true when they are refused so
bool refused(std::string_view request, std::string_view phrase) {
    automation::InputError error;
    const auto events = decode(request, error);
    return !events && error.field == "events" && error.message.find(phrase) != std::string::npos;
}

/// A click as a client sends it, a key pressed and released with the text
/// it types, a wheel turn and a finger read with their fields.
void check_read() {
    automation::InputError error;
    const auto click = decode(
        R"({"events":[{"kind":"pointer_move","x":160,"y":220,"space":"game"},)"
        R"({"kind":"button_down","x":160,"y":220,"space":"game","button":"left","clicks":1},)"
        R"({"kind":"button_up","button":"right","clicks":2}]})",
        error
    );
    OA_CHECK(click && click->size() == 3);
    if (click && click->size() == 3) {
        const auto& move = (*click)[0];
        OA_CHECK(move.kind == InputKind::pointer_move && move.has_point);
        OA_CHECK(move.x == 160 && move.y == 220 && move.space == automation::PointSpace::game);
        OA_CHECK((*click)[1].kind == InputKind::button_down);
        OA_CHECK((*click)[1].button == automation::PointerButton::left);
        OA_CHECK((*click)[1].clicks == 1 && (*click)[1].has_point);
        const auto& up = (*click)[2];
        OA_CHECK(up.kind == InputKind::button_up && !up.has_point);
        OA_CHECK(up.button == automation::PointerButton::right && up.clicks == 2);
    }

    const auto typed = decode(
        R"({"events":[{"kind":"key_down","key":"a","scancode":4,"keycode":97},)"
        R"({"kind":"text","text":"aé"},{"kind":"key_up","key":"a","scancode":4}]})",
        error
    );
    OA_CHECK(typed && typed->size() == 3);
    if (typed && typed->size() == 3) {
        OA_CHECK((*typed)[0].kind == InputKind::key_down);
        OA_CHECK((*typed)[0].scancode == 4 && (*typed)[0].keycode == 97);
        OA_CHECK((*typed)[1].kind == InputKind::text && (*typed)[1].text == "a\xc3\xa9");
        // Without a key code, the one its scancode has is taken as it is pushed.
        OA_CHECK((*typed)[2].kind == InputKind::key_up && (*typed)[2].keycode == 0);
    }

    const auto others = decode(
        R"({"events":[{"kind":"wheel","dy":-2},)"
        R"({"kind":"button_down"},)"
        R"({"kind":"finger_down","x":1200,"y":40,"space":"window","finger":3},)"
        R"({"kind":"finger_up","x":1200,"y":40}]})",
        error
    );
    OA_CHECK(others && others->size() == 4);
    if (others && others->size() == 4) {
        OA_CHECK((*others)[0].kind == InputKind::wheel && (*others)[0].wheel_y == -2);
        OA_CHECK((*others)[0].wheel_x == 0 && !(*others)[0].has_point);
        OA_CHECK((*others)[1].button == automation::PointerButton::left);
        OA_CHECK((*others)[1].clicks == 1);
        OA_CHECK((*others)[2].kind == InputKind::finger_down && (*others)[2].finger == 3);
        OA_CHECK((*others)[2].space == automation::PointSpace::window);
        OA_CHECK((*others)[3].finger == 0 && (*others)[3].space == automation::PointSpace::game);
    }

    using automation::PadButton;
    const auto pad = decode(
        R"({"events":[{"kind":"pad_down","button":"a"},{"kind":"pad_up","button":"b"},)"
        R"({"kind":"pad_down","button":"left"},{"kind":"pad_up","button":"right"},)"
        R"({"kind":"pad_down","button":"up"},{"kind":"pad_up","button":"down"},)"
        R"({"kind":"pad_down","button":"lb"},{"kind":"pad_up","button":"rb"},)"
        R"({"kind":"pad_down","button":"start"},)"
        R"({"kind":"pad_down","button":"y"},{"kind":"pad_up","button":"back"}]})",
        error
    );
    OA_CHECK(pad && pad->size() == 11);
    if (pad && pad->size() == 11) {
        OA_CHECK((*pad)[0].kind == InputKind::pad_down && (*pad)[0].pad == PadButton::a);
        OA_CHECK((*pad)[1].kind == InputKind::pad_up && (*pad)[1].pad == PadButton::b);
        OA_CHECK((*pad)[2].pad == PadButton::left);
        OA_CHECK((*pad)[3].pad == PadButton::right);
        OA_CHECK((*pad)[4].pad == PadButton::up);
        OA_CHECK((*pad)[5].pad == PadButton::down);
        OA_CHECK((*pad)[6].pad == PadButton::lb);
        OA_CHECK((*pad)[7].pad == PadButton::rb);
        OA_CHECK((*pad)[8].pad == PadButton::start);
        OA_CHECK((*pad)[9].pad == PadButton::y && (*pad)[9].pad == PadButton{3});
        OA_CHECK((*pad)[10].pad == PadButton::back && (*pad)[10].pad == PadButton{4});
    }
    OA_CHECK(refused(R"({"events":[{"kind":"pad_down"}]})", "no gamepad button"));
    OA_CHECK(refused(R"({"events":[{"kind":"pad_up","button":"f"}]})", "unknown gamepad button"));

    const auto none = decode(R"({"events":[]})", error);
    OA_CHECK(none && none->empty());
}

/// Events that cannot be read are refused, with what is wrong.
void check_refused() {
    OA_CHECK(refused(R"({})", "list of device events"));
    OA_CHECK(refused(R"({"events":{"kind":"text"}})", "list of device events"));
    OA_CHECK(refused(R"({"events":[7]})", "event 0 is not an object"));
    OA_CHECK(refused(R"({"events":[{"x":1}]})", "event 0 has no kind"));
    OA_CHECK(refused(R"({"events":[{"kind":"dance"}]})", "kind the endpoint does not know"));
    OA_CHECK(refused(R"({"events":[{"kind":"key_down"}]})", "has no scancode"));
    OA_CHECK(refused(R"({"events":[{"kind":"key_down","scancode":0}]})", "scancode"));
    OA_CHECK(refused(R"({"events":[{"kind":"key_up","scancode":512}]})", "scancode"));
    OA_CHECK(refused(R"({"events":[{"kind":"key_up","scancode":"4"}]})", "scancode"));
    OA_CHECK(refused(R"({"events":[{"kind":"key_up","scancode":4,"keycode":-1}]})", "keycode"));
    OA_CHECK(refused(R"({"events":[{"kind":"text"}]})", "has no text"));
    OA_CHECK(refused(R"({"events":[{"kind":"text","text":"a\u0000b"}]})", "zero character"));
    OA_CHECK(refused(R"({"events":[{"kind":"pointer_move"}]})", "has no x and y"));
    OA_CHECK(refused(R"({"events":[{"kind":"pointer_move","x":3}]})", "without the other"));
    OA_CHECK(refused(R"({"events":[{"kind":"pointer_move","x":1.5,"y":2}]})", "has x outside"));
    OA_CHECK(
        refused(R"({"events":[{"kind":"pointer_move","x":1,"y":4294967296}]})", "has y outside")
    );
    OA_CHECK(refused(R"({"events":[{"kind":"pointer_move","x":1,"y":2,"space":"map"}]})", "space"));
    OA_CHECK(refused(R"({"events":[{"kind":"wheel","x":1,"y":2,"space":3}]})", "space"));
    OA_CHECK(refused(R"({"events":[{"kind":"button_up","button":"fourth"}]})", "button"));
    OA_CHECK(refused(R"({"events":[{"kind":"button_up","clicks":0}]})", "clicks"));
    OA_CHECK(refused(R"({"events":[{"kind":"button_up","clicks":256}]})", "clicks"));
    OA_CHECK(refused(R"({"events":[{"kind":"wheel","dy":1001}]})", "dy"));
    OA_CHECK(refused(R"({"events":[{"kind":"finger_up","x":1,"y":1,"finger":256}]})", "finger"));
    // The first event that cannot be read is the one named.
    OA_CHECK(refused(R"({"events":[{"kind":"wheel"},{"kind":"text"}]})", "event 1 has no text"));

    std::string long_text(automation::max_input_text_bytes + 1, 'a');
    OA_CHECK(
        refused(R"({"events":[{"kind":"text","text":")" + long_text + R"("}]})", "bytes of text")
    );
    std::string many = R"({"events":[)";
    for (size_t index = 0; index <= automation::max_input_events; ++index)
        many += index == 0 ? R"({"kind":"wheel"})" : R"(,{"kind":"wheel"})";
    many += "]}";
    OA_CHECK(refused(many, "more than"));
}

/// The steps of a file whose member `steps` holds this text, or the problem
/// that keeps the file from being read.
automation::InputSteps steps_of(const std::string& steps) {
    std::string problem;
    const auto file = automation::open_input_file("{\"steps\":" + steps + "}", problem);
    if (!file)
        return {{}, problem};
    return automation::read_input_steps(*file);
}

/// A file's steps are read with their frames and events; a file that is not
/// JSON or has no list, frames that do not rise and events that cannot be
/// read are refused, naming the step.
void check_steps() {
    const auto read = steps_of(
        R"([{"frame":2,"events":[{"kind":"wheel","dy":1}]},)"
        R"({"frame":7,"events":[{"kind":"button_down"},{"kind":"button_up"}]}])"
    );
    OA_CHECK(read.problem.empty() && read.steps.size() == 2);
    if (read.steps.size() == 2) {
        OA_CHECK(read.steps[0].frame == 2 && read.steps[0].events.size() == 1);
        OA_CHECK(read.steps[0].events[0].wheel_y == 1);
        OA_CHECK(read.steps[1].frame == 7 && read.steps[1].events.size() == 2);
    }
    OA_CHECK(steps_of("[]").problem.empty());
    OA_CHECK(steps_of("3").problem == "The input file has no list of steps.");
    OA_CHECK(steps_of("[").problem.starts_with("The input file is not JSON: "));
    const std::string first = R"([{"frame":3,"events":[]},)";
    constexpr std::string_view order =
        "Step 2 of the input file needs a frame from 1, after the step before it.";
    OA_CHECK(steps_of(first + R"({"frame":3,"events":[]}])").problem == order);
    OA_CHECK(steps_of(first + R"({"events":[]}])").problem == order);
    OA_CHECK(
        steps_of(R"([{"frame":0,"events":[]}])").problem ==
        "Step 1 of the input file needs a frame from 1, after the step before it."
    );
    const auto unread = steps_of(first + R"({"frame":4,"events":[{"kind":"shake"}]}])");
    OA_CHECK(unread.problem.starts_with("Step 2 of the input file: ") && unread.steps.empty());
}

#ifdef OA_TEST_DEVICE_EVENTS
/// A step's events reach SDL's queue in order, and what one step holds down
/// is still held in the next.
void check_scripted_devices() {
    SDL_Window* window = SDL_CreateWindow("steps", 64, 48, SDL_WINDOW_HIDDEN);
    OA_CHECK(window != nullptr);
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    automation::ScriptedDevices devices;
    const auto file = steps_of(
        R"([{"frame":1,"events":[{"kind":"key_down","scancode":225},)"
        R"({"kind":"pointer_move","x":10,"y":12,"space":"window"}]},)"
        R"({"frame":2,"events":[{"kind":"key_down","scancode":4,"keycode":97},)"
        R"({"kind":"button_down"},{"kind":"button_up"},{"kind":"wheel","dy":-1}]}])"
    );
    OA_CHECK(file.steps.size() == 2);
    for (const auto& step : file.steps)
        OA_CHECK(devices.push(window, nullptr, step.events).empty());
    std::vector<SDL_Event> taken;
    for (SDL_Event event; SDL_PollEvent(&event);)
        if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_MOUSE_MOTION ||
            event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP ||
            event.type == SDL_EVENT_MOUSE_WHEEL)
            taken.push_back(event);
    OA_CHECK(taken.size() == 6);
    if (taken.size() == 6) {
        OA_CHECK(taken[0].type == SDL_EVENT_KEY_DOWN);
        OA_CHECK(taken[0].key.which == 0);
        OA_CHECK(taken[0].key.scancode == SDL_SCANCODE_LSHIFT);
        OA_CHECK(taken[1].type == SDL_EVENT_MOUSE_MOTION);
        OA_CHECK(taken[1].motion.which == 0);
        OA_CHECK(taken[1].motion.x == 10.0F && taken[1].motion.y == 12.0F);
        OA_CHECK(taken[2].type == SDL_EVENT_KEY_DOWN);
        OA_CHECK(taken[2].key.which == 0);
        OA_CHECK(taken[2].key.key == SDLK_A && (taken[2].key.mod & SDL_KMOD_LSHIFT) != 0);
        OA_CHECK(taken[3].type == SDL_EVENT_MOUSE_BUTTON_DOWN);
        OA_CHECK(taken[3].button.which == 0);
        OA_CHECK(taken[4].type == SDL_EVENT_MOUSE_BUTTON_UP);
        OA_CHECK(taken[4].button.which == 0);
        OA_CHECK(taken[5].type == SDL_EVENT_MOUSE_WHEEL);
        OA_CHECK(taken[5].wheel.which == 0);
    }
    SDL_DestroyWindow(window);
}

/// A held pad button keeps input active until its own release.
void check_pad_steps() {
    const automation::WindowPlacement placement{};
    automation::StepMaker maker(placement, {}, 0, 0);
    automation::InputEvent press;
    press.kind = InputKind::pad_down;
    press.pad = automation::PadButton::start;
    OA_CHECK(!maker.held().any());
    const auto before = SDL_GetTicksNS();
    OA_CHECK(maker.make(press, 0, false));
    OA_CHECK(maker.held().any());
    OA_CHECK(maker.held().pad[SDL_GAMEPAD_BUTTON_START]);
    press.kind = InputKind::pad_up;
    OA_CHECK(maker.make(press, 0, false));
    OA_CHECK(!maker.held().any());
    const auto& steps = maker.steps();
    OA_CHECK(steps.size() == 2);
    if (steps.size() == 2) {
        OA_CHECK(steps[0].event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN);
        const auto pressed = steps[0].event.gbutton.timestamp;
        const auto released = steps[1].event.gbutton.timestamp;
        OA_CHECK(before <= pressed && pressed <= released && released <= SDL_GetTicksNS());
        OA_CHECK(steps[0].event.gbutton.which == 0);
        OA_CHECK(steps[0].event.gbutton.button == SDL_GAMEPAD_BUTTON_START);
        OA_CHECK(steps[0].event.gbutton.down);
        OA_CHECK(steps[1].event.type == SDL_EVENT_GAMEPAD_BUTTON_UP);
        OA_CHECK(steps[1].event.gbutton.which == 0);
        OA_CHECK(steps[1].event.gbutton.button == SDL_GAMEPAD_BUTTON_START);
        OA_CHECK(!steps[1].event.gbutton.down);
    }
}
#endif

} // namespace

int main() {
    check_read();
    check_refused();
    check_steps();
#ifdef OA_TEST_DEVICE_EVENTS
    OA_CHECK(automation::virtual_touch_screen() == 0);
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    OA_CHECK(SDL_Init(SDL_INIT_VIDEO));
    OA_CHECK(automation::virtual_touch_screen() == 1);
    check_pad_steps();
    check_scripted_devices();
    SDL_Quit();
    // A headless driver that can supply real devices must not invent one.
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
    if (SDL_Init(SDL_INIT_VIDEO)) {
        OA_CHECK(automation::virtual_touch_screen() == 0);
        SDL_Quit();
    }
#endif
    return oa::test::check_exit_status();
}
