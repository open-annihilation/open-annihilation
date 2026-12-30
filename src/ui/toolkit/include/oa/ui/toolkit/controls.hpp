// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Control constructors and event handlers over the caller's window records.
#pragma once

#include "oa/ui/toolkit/routing.hpp"

namespace oa::ui::toolkit::ops {

/// Whether tracking a check box stores its old state again when the pointer
/// has not crossed the edge.
enum class CheckTracking { always_store, transitions_only };

/// Carries the key and event codes, sound layout and pointer rules for a control.
/// Fixed text and sound slots must remain readable even when the visual state count shrinks.
struct ControlRules {
    KeyCodes keys{};
    int32_t space{};
    int32_t key_down{};
    uint32_t buttons{};
    int32_t activated{};
    int32_t radio_selected{};
    ControlSlots slots{};
    MoveMiss miss{};
    CheckTracking tracking{};
};

/// State indices and sound slots common to the standard controls.
namespace face {
inline constexpr int32_t disabled = 0;
inline constexpr int32_t pressed = 1;
inline constexpr int32_t unpressed = 2;
inline constexpr int32_t button_count = 3;
inline constexpr int32_t normal = 1;
inline constexpr int32_t unchecked_down = 1;
inline constexpr int32_t checked_down = 2;
inline constexpr int32_t unchecked_up = 3;
inline constexpr int32_t checked_up = 4;
inline constexpr int32_t check_count = 5;
inline constexpr int32_t caption_gap = 6;
inline constexpr int32_t first_stage = 2;
inline constexpr int32_t disabled_sound = 0;
inline constexpr int32_t press_sound = 1;
inline constexpr int32_t activate_sound = 2;
} // namespace face

/// Constructs the base in place before installing this control's handlers.
template <class Record, class Init, class Install>
Record* gadget_create(Record* self, Init init, Install install) {
    init(self);
    install(self);
    return self;
}

/// Constructs a label that cannot take the focus.
template <class Record, class Init, class Install, class Focus>
Record* static_create(Record* self, Init gadget, Install install, Focus set_focusable) {
    gadget_create(self, gadget, install);
    set_focusable(self, 0);
    return self;
}

/// Constructs either a push button or a radio button with its own handlers.
template <class Record, class Init, class Install, class Count, class State>
Record* button_create(Record* self, Init gadget, Install install, Count resize, State select) {
    gadget_create(self, gadget, install);
    resize(self, face::button_count);
    select(self, face::unpressed);
    return self;
}

/// Starts a check box unchecked. Its inset stays clear while the rows are built.
template <class Record, class Init, class Install, class Count, class State, class Gap>
Record* check_box_create(
    Record* self, Init gadget, Install install, Count resize, State select, Gap set_gap
) {
    gadget(self);
    set_gap(self, 0);
    install(self);
    resize(self, face::check_count);
    select(self, face::unchecked_up);
    set_gap(self, face::caption_gap);
    return self;
}

/// Assigns the same caption to the two faces of a label.
template <class Record, class SetText>
void static_set_caption(Record* self, const char* text, int32_t style, SetText set_text) {
    set_text(self, face::disabled, text, style);
    set_text(self, face::normal, text, style);
}

/// Replaces the raised caption before the pressed caption.
template <class Record, class SetText>
void button_set_caption(Record* self, const char* text, int32_t style, SetText set_text) {
    set_text(self, face::unpressed, text, style);
    set_text(self, face::pressed, text, style);
}

/// Replaces every check box caption, including the disabled one.
template <class Record, class SetText>
void check_box_set_caption(Record* self, const char* text, int32_t style, SetText set_text) {
    for (int32_t i = 0; i < face::check_count; ++i) {
        set_text(self, i, text, style);
    }
}

/// Recognises the two keys that operate a focused button.
template <class Msg, class Access>
[[nodiscard]] bool activation_key(const Msg* msg, const ControlRules& rules, const Access& access) {
    const int32_t key = access.message_key(msg);
    return key == rules.keys.enter || key == rules.space;
}

/// Plays the click and tells the parent in the control's order.
template <class Record, class Access>
void control_activate(
    Record* self, ActivateOrder order, const ControlRules& rules, const Access& access
) {
    button_activate(self, face::activate_sound, rules.activated, order, access, rules.slots);
}

/// Activates an enabled button on Enter or Space.
template <class Record, class Msg, class Access>
[[nodiscard]] bool
button_key_down(Record* self, const Msg* msg, const ControlRules& rules, const Access& access) {
    if (!msg)
        return false;
    if (access.state(*self) != face::disabled && activation_key(msg, rules, access)) {
        control_activate(self, ActivateOrder::sound_first, rules, access);
        return true;
    }
    return window_default_key_down(self, msg, rules.keys, access);
}

/// Captures an enabled button once. A stage saves its face just after capture.
template <class Record, class Access, class Save>
bool press_button(Record* self, const ControlRules& rules, const Access& access, Save save) {
    if (access.state(*self) == face::pressed)
        return true;
    if (access.state(*self) == face::disabled) {
        window_play_sound(self, face::disabled_sound, access, rules.slots);
        return true;
    }
    access.capture(self);
    save();
    window_set_state(self, face::pressed, access);
    window_play_sound(self, face::press_sound, access, rules.slots);
    return true;
}

/// Presses a push button or radio button.
template <class Record, class Access>
bool button_left_down(Record* self, const ControlRules& rules, const Access& access) {
    return press_button(self, rules, access, [] {});
}

/// Tests a pointer against the control's own hit area.
template <class Record, class Msg, class Access>
[[nodiscard]] bool control_hit(Record* self, const Msg* msg, const Access& access) {
    return access.contains(self, access.message_x(msg), access.message_y(msg));
}

/// Tests for a held button on the window with capture.
template <class Record, class Msg, class Access>
[[nodiscard]] bool
tracking_pointer(Record* self, const Msg* msg, const ControlRules& rules, const Access& access) {
    return (access.message_buttons(msg) & rules.buttons) != 0 && access.captured() == self;
}

/// Tracks a press until the pointer leaves the button or the button is disabled.
template <class Record, class Msg, class Access>
[[nodiscard]] bool
button_mouse_move(Record* self, const Msg* msg, const ControlRules& rules, const Access& access) {
    if (!msg)
        return false;
    if (tracking_pointer(self, msg, rules, access)) {
        if (access.state(*self) == face::disabled) {
            access.release_capture();
        } else {
            window_set_state(
                self, control_hit(self, msg, access) ? face::pressed : face::unpressed, access
            );
        }
    }
    return window_default_mouse_move(self, msg, access, rules.miss);
}

/// Reports a check only for the raised checked face.
template <class Record, class Access>
void check_box_notify(Record* self, const ControlRules& rules, const Access& access) {
    window_notify_parent(
        self, rules.activated, access.state(*self) == face::checked_up ? 1 : 0, access
    );
}

/// Toggles either pair of faces. Even a disabled box reports an activation key.
template <class Record, class Msg, class Access>
[[nodiscard]] bool
check_box_key_down(Record* self, const Msg* msg, const ControlRules& rules, const Access& access) {
    if (!msg)
        return false;
    if (!activation_key(msg, rules, access))
        return window_default_key_down(self, msg, rules.keys, access);
    const int32_t state = access.state(*self);
    if (state == face::checked_up || state == face::checked_down) {
        window_set_state(self, face::unchecked_up, access);
    } else if (state == face::unchecked_up || state == face::unchecked_down) {
        window_set_state(self, face::checked_up, access);
    }
    check_box_notify(self, rules, access);
    return true;
}

/// Presses the box without changing its check.
template <class Record, class Access>
bool check_box_left_down(Record* self, const ControlRules& rules, const Access& access) {
    const int32_t state = access.state(*self);
    if (state == face::disabled) {
        window_play_sound(self, face::disabled_sound, access, rules.slots);
    } else {
        access.capture(self);
        window_set_state(
            self, state == face::checked_up ? face::checked_down : face::unchecked_down, access
        );
    }
    return true;
}

/// Raises a pressed box, toggling it only on a hit.
template <class Record, class Msg, class Access>
[[nodiscard]] bool
check_box_left_up(Record* self, const Msg* msg, const ControlRules& rules, const Access& access) {
    if (!msg)
        return false;
    const int32_t old = access.state(*self);
    access.release_capture();
    if (access.state(*self) == face::disabled)
        return true;
    const bool hit = control_hit(self, msg, access);
    if (old == face::unchecked_down) {
        window_set_state(self, hit ? face::checked_up : face::unchecked_up, access);
    } else if (old == face::checked_down) {
        window_set_state(self, hit ? face::unchecked_up : face::checked_up, access);
    }
    if (hit)
        check_box_notify(self, rules, access);
    return true;
}

/// Shows the pressed face inside the box and the corresponding raised face outside.
template <class Record, class Msg, class Access>
[[nodiscard]] bool check_box_mouse_move(
    Record* self, const Msg* msg, const ControlRules& rules, const Access& access
) {
    if (!msg)
        return false;
    const int32_t old = access.state(*self);
    if (tracking_pointer(self, msg, rules, access)) {
        int32_t next = old;
        if (control_hit(self, msg, access)) {
            if (old == face::unchecked_up)
                next = face::unchecked_down;
            else if (old == face::checked_up)
                next = face::checked_down;
        } else if (old == face::unchecked_down) {
            next = face::unchecked_up;
        } else if (old == face::checked_down) {
            next = face::checked_up;
        }
        if (next != old || rules.tracking == CheckTracking::always_store)
            window_set_state(self, next, access);
    }
    return window_default_mouse_move(self, msg, access, rules.miss);
}

/// Tells the parent first, then the other children, then plays the sound.
/// A notification can change the list before the next sibling is visited.
template <class Record, class Access>
void radio_select(Record* self, const ControlRules& rules, const Access& access) {
    Record* parent = access.parent(self);
    if (parent != nullptr) {
        access.deliver_notify(parent, self, rules.activated, 0, access.null_message());
        for (int32_t i = 0; i < access.child_count(parent); ++i) {
            Record* sibling = access.child_at(parent, i);
            if (sibling != nullptr && sibling != self) {
                access.deliver_notify(
                    sibling, self, rules.radio_selected, 0, access.null_message()
                );
            }
        }
    }
    window_play_sound(self, face::activate_sound, access, rules.slots);
}

/// Raises a selected radio when another member of its group takes the selection.
template <class Record, class Note, class Access>
void radio_on_notify(
    Record* self, const Note* note, const ControlRules& rules, const Access& access
) {
    if (note && access.notify_code(note) == rules.radio_selected &&
        access.notify_source(note) != self && access.state(*self) == face::pressed) {
        window_set_state(self, face::unpressed, access);
    }
}

/// Selects an enabled, raised radio on Enter or Space.
template <class Record, class Msg, class Access>
[[nodiscard]] bool
radio_key_down(Record* self, const Msg* msg, const ControlRules& rules, const Access& access) {
    if (!msg)
        return false;
    if (access.state(*self) != face::disabled && activation_key(msg, rules, access) &&
        access.state(*self) != face::pressed) {
        window_set_state(self, face::pressed, access);
        radio_select(self, rules, access);
        return true;
    }
    return window_default_key_down(self, msg, rules.keys, access);
}

/// Selects before releasing capture, only for a captured hit on an enabled radio.
template <class Record, class Msg, class Access>
[[nodiscard]] bool
radio_left_up(Record* self, const Msg* msg, const ControlRules& rules, const Access& access) {
    if (!msg)
        return false;
    if (access.state(*self) != face::disabled) {
        if (control_hit(self, msg, access) && access.captured() == self)
            radio_select(self, rules, access);
        access.release_capture();
    }
    return true;
}

/// Advances to the next stage, wrapping after the last, then reports the click.
template <class Record, class Access>
void stage_advance(Record* self, int32_t from, const ControlRules& rules, const Access& access) {
    const auto next = static_cast<int32_t>(static_cast<uint32_t>(from) + 1U);
    const auto last = static_cast<int32_t>(static_cast<uint32_t>(access.state_count(*self)) - 1U);
    window_set_state(self, next > last ? face::first_stage : next, access);
    control_activate(self, ActivateOrder::notify_first, rules, access);
}

/// Advances on an activation key only for a key press message.
template <class Record, class Msg, class Access>
[[nodiscard]] bool
stage_key_down(Record* self, const Msg* msg, const ControlRules& rules, const Access& access) {
    if (!msg)
        return false;
    if (access.message_code(msg) == rules.key_down && activation_key(msg, rules, access)) {
        stage_advance(self, access.state(*self), rules, access);
        return true;
    }
    return window_default_key_down(self, msg, rules.keys, access);
}

/// Saves the current face and caption in the stage record when pressed.
template <class Record, class Access, class Save>
bool stage_left_down(Record* self, const ControlRules& rules, const Access& access, Save save) {
    return press_button(self, rules, access, [&] {
        const int32_t state = access.state(*self);
        const int32_t text =
            rules.slots == ControlSlots::fixed || (state >= 0 && state < access.state_count(*self))
                ? access.text_at(*self, state)
                : access.empty_handle();
        save(state, text);
    });
}

/// Restores the stage from before the press, advancing it on a hit.
template <class Record, class Msg, class Access>
[[nodiscard]] bool stage_left_up(
    Record* self, const Msg* msg, int32_t saved, const ControlRules& rules, const Access& access
) {
    if (!msg)
        return false;
    access.release_capture();
    if (access.state(*self) != face::disabled) {
        window_set_state(self, saved, access);
        if (control_hit(self, msg, access))
            stage_advance(self, saved, rules, access);
    }
    return true;
}

/// Shows the saved stage outside the button. Read it after the hit test.
template <class Record, class Msg, class Access, class Saved>
[[nodiscard]] bool stage_mouse_move(
    Record* self, const Msg* msg, const ControlRules& rules, const Access& access, Saved saved
) {
    if (!msg)
        return false;
    if (tracking_pointer(self, msg, rules, access)) {
        window_set_state(self, control_hit(self, msg, access) ? face::pressed : saved(), access);
    }
    return window_default_mouse_move(self, msg, access, rules.miss);
}
} // namespace oa::ui::toolkit::ops
