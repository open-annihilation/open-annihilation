// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Input pushed for the MCP server (include/oa/app/automation/drive.hpp).
#include "input.hpp"

#include "device_push.hpp"
#include "input_events.hpp"

#include "oa/app/automation/drive.hpp"
#include "oa/app/automation/screen.hpp"
#include "oa/app/automation_host.hpp"
#include "oa/app/check_host.hpp"

#include "oa/ui/frontend_multiplayer/screens.hpp"

#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::automation {
namespace {

/// Returns how the automation host holds what a drive holds down.
///
/// @param automation the automation host
/// @return its entries
DeviceHolds holds_of(const AutomationHost& automation) {
    return {automation.context, automation.hold_key, automation.hold_buttons};
}

} // namespace

WindowPlacement window_placement(const CheckHost& check) {
    return placement_in(check.window_id(check.context));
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
        holds_of(automation),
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
    let_go(holds_of(automation), check.window_id(check.context), state_->held);
    state_->held.pointer_known = false;
    state_->pushed_frame.reset();
}

} // namespace oa::app::automation
