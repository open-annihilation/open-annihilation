// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Touch in the menus and the battle: the hands touching the screen, the
// commands a touch issues and the routing of a battle touch.

#include "runtime_calls.hpp"

namespace oa::kingdoms::app {

namespace {

/// Reads the two left-handed preferences once. "1" is on.
void read_touch_hands(Runtime& runtime) {
    if (runtime.touch_hand_read)
        return;
    runtime.touch_hand_read = true;
    if (!runtime.preferences_file)
        return;
    const oa::platform::preferences::Values values =
        oa::platform::preferences::load(*runtime.preferences_file);
    namespace key = oa::ui::engine_settings::key;
    const auto on = [&](std::string_view name) {
        const auto found = values.find(std::string(name));
        return found != values.end() && found->second == "1";
    };
    runtime.touch_left = on(key::touch_left_handed);
    runtime.pad_left = on(key::pad_left_handed);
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
    event.finger = false;
    event.right = false;
    event.primary = false;
    event.shift = false;
    event.released = false;
    return false;
}

bool route_battle_touch(Runtime& runtime, MenuEvent& event) {
    namespace touch = oa::kingdoms::ui::touch;
    if (runtime.battle == nullptr || !runtime.frame)
        return false;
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
    const bool left = runtime.touch_finger ? runtime.touch_left : runtime.pad_left;
    const touch::View view{
        runtime.frame->width(),
        runtime.frame->height(),
        left,
        runtime.touch_finger,
        runtime.touch_pad,
        battle_faction_screen(*runtime.battle)
    };
    touch::refresh(runtime.touch, view);
    touch::set_orders(runtime.touch, battle_order_availability(*runtime.battle));
    touch::Decision decision{};
    const int x = event.kind == MenuEvent::Kind::pad ? runtime.battle_x : event.x;
    const int y = event.kind == MenuEvent::Kind::pad ? runtime.battle_y : event.y;
    if (pad)
        decision = touch::on_pad(runtime.touch, event.key, !event.released, x, y);
    else if (event.kind == MenuEvent::Kind::key || event.kind == MenuEvent::Kind::key_up)
        decision = touch::on_key(runtime.touch, event.key, event.kind == MenuEvent::Kind::key);
    else if (
        event.kind == MenuEvent::Kind::move || event.kind == MenuEvent::Kind::press ||
        event.kind == MenuEvent::Kind::release
    ) {
        const int phase = event.kind == MenuEvent::Kind::move    ? 0
                          : event.kind == MenuEvent::Kind::press ? 1
                                                                 : 2;
        decision = finger ? touch::on_finger(runtime.touch, phase, 0, event.x, event.y)
                          : touch::on_pointer(runtime.touch, phase, event.x, event.y);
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
        runtime.pending.push_back(
            touch::pinch_zooms() ? "Touch pinch zoom on" : "Touch pinch zoom off"
        );
    }
    const bool pass_modifiers = decision.effect != touch::Effect::key;
    const auto& latches = runtime.touch.hud.latches;
    namespace hud = oa::ui::touch_hud;
    const bool queued = latches.active(hud::Latch::queue) || latches.active(hud::Latch::times_five);
    const bool order_shift = pass_modifiers && queued;
    const bool select_shift = pass_modifiers && latches.active(hud::Latch::add);
    const bool control = pass_modifiers && decision.control;
    // With no latch and no FORCE, Shift and Ctrl stay the keyboard's.
    if (order_shift || select_shift || control || runtime.touch_modifiers_held) {
        set_battle_modifiers(*runtime.battle, order_shift, select_shift, control);
        runtime.touch_modifiers_held = order_shift || select_shift || control;
    }
    if (decision.effect == touch::Effect::consume)
        return true;
    if (decision.effect == touch::Effect::key)
        return issue_command(runtime, event, decision.command);
    if (decision.effect == touch::Effect::click) {
        event.kind = decision.down ? MenuEvent::Kind::press : MenuEvent::Kind::release;
        event.right = decision.right;
        event.finger = false;
        event.x = runtime.battle_x;
        event.y = runtime.battle_y;
        return false;
    }
    return false;
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
