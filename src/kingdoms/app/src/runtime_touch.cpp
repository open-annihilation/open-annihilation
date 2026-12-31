// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Touch in the menus and the battle: the hands touching the screen, the
// commands a touch issues and the routing of a battle touch.

#include "runtime_calls.hpp"

#include "match_setup.hpp"

#include "oa/ui/settings/profile.hpp"

namespace oa::kingdoms::app {

namespace {

/// Reads the two left-handed preferences and the hold delay once.
void read_touch_hands(Runtime& runtime) {
    if (runtime.touch_hand_read)
        return;
    runtime.touch_hand_read = true;
    if (!runtime.preferences_file)
        return;
    const auto values = oa::platform::preferences::load(*runtime.preferences_file);
    const auto chosen = oa::ui::settings::read_profile_settings(values, {}).current;
    runtime.touch_left = chosen.touch_left_handed;
    runtime.pad_left = chosen.pad_left_handed;
    runtime.touch_hold_ms = chosen.touch_hold_ms;
    runtime.touch_drag = chosen.touch_drag;
    runtime.touch_haptics = chosen.touch_haptics;
    runtime.touch_latch_one_action =
        chosen.touch_latches == oa::ui::engine_settings::TouchLatches::one_action;
    runtime.touch_control_scale =
        oa::ui::engine_settings::control_size_scale(chosen.touch_control_size);
    apply_pad_settings(runtime, chosen);
    runtime.pad_settings.left_handed = chosen.pad_left_handed;
}

/// Says what the overlay is laid out on and what is under a point of it.
///
/// @param runtime the run, in a battle with a frame
/// @param x a column of the frame
/// @param y a row of the frame
/// @return the view
ui::touch::View touch_view(const Runtime& runtime, int x, int y) {
    namespace hud = oa::ui::touch_hud;
    const BattleTouch under = battle_touch_at(*runtime.battle, x, y);
    // The window says whether this is a phone. Its battle's frame is larger than it.
    const oa::platform::display_modes::Size shown =
        runtime.window
            ? runtime.window->size()
            : oa::platform::display_modes::Size{runtime.frame->width(), runtime.frame->height()};
    const bool phone = hud::classify_device(shown.width, shown.height) == hud::DeviceClass::phone;
    using Drag = oa::ui::engine_settings::TouchDrag;
    return {
        .width = runtime.frame->width(),
        .height = runtime.frame->height(),
        .left_handed =
            hud::layout_left_handed(runtime.touch_finger, runtime.touch_left, runtime.pad_left),
        .finger = runtime.touch_finger,
        .pad = runtime.touch_pad,
        .faction = battle_faction_screen(*runtime.battle),
        .phone = phone,
        .floor = under.floor,
        .panel_left = under.panel_left,
        .now_ms = runtime.now,
        .hold_ms = runtime.touch_hold_ms,
        .on_panel = under.on_panel,
        .placing = under.placing,
        .drag_scrolls =
            runtime.touch_drag == Drag::scroll || (runtime.touch_drag == Drag::automatic && phone),
        .control_scale = runtime.touch_control_scale,
        .latch_one_action = runtime.touch_latch_one_action,
        .prompts = runtime.pad_settings.prompts,
        .pad_type = runtime.pad_type,
        .scheme = runtime.pad_settings.scheme
    };
}

/// Shows the overlay the battle as it is now.
///
/// @param[in,out] runtime the run, in a battle with a frame
void show_battle(Runtime& runtime) {
    namespace touch = ui::touch;
    touch::set_orders(runtime.touch, battle_order_availability(*runtime.battle));
    touch::set_groups(runtime.touch, battle_groups(*runtime.battle));
    touch::set_build(runtime.touch, battle_build_menu(*runtime.battle));
}

/// Holds Shift and Ctrl in the battle for the event or the step that follows.
///
/// With no latch, no FORCE and no queued step, Shift and Ctrl stay the keyboard's.
/// @param[in,out] runtime the run, in a battle
/// @param decision the overlay's answer, which knows whether FORCE is held
/// @param command a command follows, which comes with no Shift or Ctrl of the overlay's
void hold_touch_modifiers(Runtime& runtime, const ui::touch::Decision& decision, bool command) {
    namespace hud = oa::ui::touch_hud;
    const bool pass = !command;
    const auto& latches = runtime.touch.hud.latches;
    const bool queued = decision.queue || latches.active(hud::Latch::queue) ||
                        latches.active(hud::Latch::times_five);
    const bool order_shift = pass && queued;
    const bool select_shift = pass && (latches.active(hud::Latch::add) || decision.five);
    const bool control = pass && decision.control;
    if (order_shift || select_shift || control || runtime.touch_modifiers_held) {
        set_battle_modifiers(*runtime.battle, order_shift, select_shift, control);
        runtime.touch_modifiers_held = order_shift || select_shift || control;
    }
}

/// Does a gesture's steps in the battle, in order.
///
/// @param[in,out] runtime the run, in a battle
/// @param decision the overlay's answer, with its steps
/// @param event the finger's or the mouse's event
void take_touch_steps(
    Runtime& runtime, const ui::touch::Decision& decision, const MenuEvent& event
) {
    using Kind = ui::touch::Step::Kind;
    runtime_calls::ready_battle_input(runtime);
    for (std::size_t index = 0; index < decision.step_count; ++index) {
        const ui::touch::Step& step = decision.steps[index];
        MenuEvent made;
        made.focused = event.focused;
        made.made = true;
        if (step.kind == Kind::pan) {
            drag_battle_view(*runtime.battle, step.dx, step.dy);
            continue;
        }
        if (step.kind == Kind::zoom) {
            pinch_battle_view(
                *runtime.battle, step.factor, static_cast<float>(step.x), static_cast<float>(step.y)
            );
            continue;
        }
        if (step.kind == Kind::command) {
            if (runtime_calls::issue_command(runtime, made, step.command))
                return;
        } else {
            made.kind = step.kind == Kind::move    ? MenuEvent::Kind::move
                        : step.kind == Kind::press ? MenuEvent::Kind::press
                                                   : MenuEvent::Kind::release;
            made.x = runtime.battle_x = step.x;
            made.y = runtime.battle_y = step.y;
            made.double_click = step.double_click;
            made.right = step.right;
        }
        // An order armed by one step takes QUEUE's Shift on the next.
        hold_touch_modifiers(runtime, decision, step.kind == Kind::command);
        (void)battle_input(*runtime.battle, made, runtime.pending);
    }
}

} // namespace

namespace runtime_calls {

bool issue_command(Runtime& runtime, MenuEvent& event, const char* command) {
    if (command == nullptr || runtime.battle == nullptr)
        return true;
    const int32_t code = installed_key_for_command(*runtime.battle, command);
    if (code == 0)
        return true;
    event.kind = MenuEvent::Kind::key;
    event.key = code;
    event.table_key = true;
    event.finger = false;
    event.right = false;
    event.primary = false;
    event.shift = false;
    event.released = false;
    return false;
}

/// Holds a mouse button until it is a click, a drag or the order wheel.
///
/// @param[in,out] runtime the run, in a battle with a frame
/// @param[in,out] event the pointer event; a passed click or drag is left for the battle
/// @return 1 when the wheel kept the event, 2 when it rewrote the event into a
///     key the battle should take now, 0 when the battle's own handling continues
int take_order_wheel(Runtime& runtime, MenuEvent& event) {
    namespace touch = oa::kingdoms::ui::touch;
    auto* state = runtime.battle->state.get();
    if (state == nullptr)
        return 0;
    auto& keys = state->battle_keys;
    if (keys.wheel_button() == 0 && !keys.wheel_open())
        return 0;
    using Kind = MenuEvent::Kind;
    if (event.kind != Kind::move && event.kind != Kind::press && event.kind != Kind::release)
        return 0;
    const int phase = event.kind == Kind::move ? 0 : event.kind == Kind::press ? 1 : 2;
    int button = event.middle ? 2 : event.right ? 3 : 1;
    if (phase == 0)
        button = keys.wheel_button() != 0 ? keys.wheel_button() : button;
    const auto notice = keys.note_wheel(button, phase, event.x, event.y);
    const auto lay = [&](int x, int y) {
        read_touch_hands(runtime);
        show_battle(runtime);
        touch::refresh(runtime.touch, touch_view(runtime, x, y));
    };
    if (notice.open) {
        lay(notice.x, notice.y);
        touch::open_order(runtime.touch, notice.x, notice.y, true);
        touch::refresh(runtime.touch, touch_view(runtime, notice.x, notice.y));
        return 1;
    }
    if (notice.aim) {
        lay(event.x, event.y);
        (void)touch::on_pointer(runtime.touch, 0, event.x, event.y, false);
        return 1;
    }
    if (notice.give) {
        lay(event.x, event.y);
        (void)touch::on_pointer(runtime.touch, 0, event.x, event.y, false);
        const touch::Decision decision = touch::give_order(runtime.touch);
        if (decision.effect == touch::Effect::key)
            return issue_command(runtime, event, decision.command) ? 1 : 2;
        return 1;
    }
    if (notice.pass_click || notice.pass_drag) {
        MenuEvent down;
        down.kind = Kind::press;
        down.x = notice.x;
        down.y = notice.y;
        down.focused = event.focused;
        down.right = keys.wheel_button() == 3;
        down.middle = keys.wheel_button() == 2;
        (void)battle_input(*runtime.battle, down, runtime.pending);
        if (phase == 2)
            keys.wheel_passed();
        return 0;
    }
    if (notice.swallow)
        return 1;
    if (phase == 2)
        keys.wheel_passed();
    return 0;
}

bool route_battle_touch(Runtime& runtime, MenuEvent& event) {
    namespace touch = oa::kingdoms::ui::touch;
    if (runtime.battle == nullptr || !runtime.frame)
        return false;
    if (const int wheel = take_order_wheel(runtime, event))
        return wheel == 1;
    const bool finger = event.finger;
    const bool pad = event.kind == MenuEvent::Kind::pad;
    if (finger)
        runtime.touch_finger = true;
    // A grip key does not open the pad HUD. F13–F16 are grips only once a pad is open.
    if (pad)
        runtime.touch_pad = true;
    if (!runtime.touch_finger && !runtime.touch_pad)
        return false;
    read_touch_hands(runtime);
    touch::Decision decision{};
    const int x = event.kind == MenuEvent::Kind::pad ? runtime.battle_x : event.x;
    const int y = event.kind == MenuEvent::Kind::pad ? runtime.battle_y : event.y;
    const touch::View view = touch_view(runtime, x, y);
    touch::refresh(runtime.touch, view);
    show_battle(runtime);
    if (pad) {
        // A screen over the battle has the button first. Its release is still the overlay's.
        const auto action = touch::pad_action(
            runtime.touch, event.key, !event.released, runtime.now, runtime.touch_hold_ms
        );
        const bool taken =
            (action == oa::ui::pad_controls::Action::photo_mode && runtime.photo->enter()) ||
            runtime.oa_screens->take_pad_action(action);
        if (!taken || event.released)
            decision = touch::on_pad(runtime.touch, event.key, !event.released, x, y);
        if (taken)
            decision.effect = touch::Effect::consume;
    } else if (event.kind == MenuEvent::Kind::key || event.kind == MenuEvent::Kind::key_up)
        decision = touch::on_key(runtime.touch, event.key, event.kind == MenuEvent::Kind::key);
    else if (
        event.kind == MenuEvent::Kind::move || event.kind == MenuEvent::Kind::press ||
        event.kind == MenuEvent::Kind::release
    ) {
        const int phase = event.kind == MenuEvent::Kind::move    ? 0
                          : event.kind == MenuEvent::Kind::press ? 1
                                                                 : 2;
        decision = finger
                       ? touch::on_finger(runtime.touch, phase, event.finger_id, event.x, event.y)
                       : touch::on_pointer(runtime.touch, phase, event.x, event.y, event.right);
    }
    touch::refresh(runtime.touch, view);
    if (runtime.touch.screen != nullptr && runtime.touch.screen[0] == 'o' &&
        (runtime.touch_screen != runtime.touch.screen ||
         runtime.touch_scale != runtime.touch.scale_milli)) {
        runtime.touch_screen = runtime.touch.screen;
        runtime.touch_scale = runtime.touch.scale_milli;
        runtime.pending.push_back(
            std::string("OA screen ") + runtime.touch.screen + " scale " +
            std::to_string(runtime.touch.scale_milli)
        );
    }
    if (runtime.touch.haptic_pulse != 0 && runtime.touch_haptics) {
        const oa::app::PlatformHooks& hooks = oa::app::platform_hooks();
        if (hooks.haptic != nullptr) {
            const oa::app::Haptic kind = runtime.touch.haptic_pulse == 1
                                             ? oa::app::Haptic::hold_started
                                             : oa::app::Haptic::box_started;
            hooks.haptic(hooks.context, kind);
        }
    }
    runtime.touch.haptic_pulse = 0;
    if (decision.sound && runtime.sound)
        runtime.sound->button("menubutton.wav");
    hold_touch_modifiers(runtime, decision, decision.effect == touch::Effect::key);
    if (decision.effect == touch::Effect::consume)
        return true;
    if (decision.effect == touch::Effect::steps) {
        take_touch_steps(runtime, decision, event);
        return true;
    }
    if (decision.effect == touch::Effect::key)
        return issue_command(runtime, event, decision.command);
    if (decision.effect == touch::Effect::photo) {
        (void)runtime.photo->enter();
        return true;
    }
    if (decision.effect == touch::Effect::chat) {
        // Enter opens the line, and would send what an open one holds.
        if (battle_console_open(*runtime.battle))
            return true;
        event = MenuEvent{.kind = MenuEvent::Kind::key, .key = menu_keys::enter, .made = true};
        return false;
    }
    if (decision.effect == touch::Effect::click) {
        event.kind = decision.down ? MenuEvent::Kind::press : MenuEvent::Kind::release;
        event.right = decision.right;
        event.middle = false;
        event.made = true;
        event.finger = false;
        event.x = runtime.battle_x;
        event.y = runtime.battle_y;
        return false;
    }
    return false;
}

void lay_out_battle_touch(Runtime& runtime) {
    ui::touch::refresh(runtime.touch, touch_view(runtime, runtime.battle_x, runtime.battle_y));
    show_battle(runtime);
    // The rows of groups and the rings are laid out for what the battle has now.
    ui::touch::refresh(runtime.touch, touch_view(runtime, runtime.battle_x, runtime.battle_y));
}

void step_battle_touch(Runtime& runtime) {
    lay_out_battle_touch(runtime);
    const ui::touch::Decision decision = ui::touch::tick(runtime.touch);
    if (decision.step_count != 0)
        take_touch_steps(runtime, decision, MenuEvent{.focused = true});
}

bool order_wheel_shown(const Runtime& runtime) {
    return runtime.battle && runtime.battle->state &&
           runtime.battle->state->battle_keys.wheel_open();
}

void step_order_wheel(Runtime& runtime) {
    namespace touch = oa::kingdoms::ui::touch;
    if (runtime.battle == nullptr || runtime.battle->state == nullptr || !runtime.frame)
        return;
    if (battle_menu_open(*runtime.battle))
        return;
    auto& keys = runtime.battle->state->battle_keys;
    if (keys.wheel_button() == 0)
        return;
    const WheelNotice notice = keys.tick_wheel();
    if (!notice.open)
        return;
    read_touch_hands(runtime);
    show_battle(runtime);
    touch::refresh(runtime.touch, touch_view(runtime, notice.x, notice.y));
    touch::open_order(runtime.touch, notice.x, notice.y, true);
    touch::refresh(runtime.touch, touch_view(runtime, notice.x, notice.y));
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
