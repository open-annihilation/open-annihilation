// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Standard controls: Gadget, Button, NoFocusBtn, SButton, Static, CheckBox,
// RadioButton, StageBtn and Progress.
#include <cstdlib>
#include <iterator>

#include "oa/boneyards/controls.hpp"
#include "oa/boneyards/routing.hpp"
#include "oa/boneyards/toolkit.hpp"
#include "ops_defaults.hpp"

namespace oa::boneyards {
namespace detail {

/// The left press and release slots the forward handlers pass a message to.
struct ForwardAccess {
    bool left_down(Window* self, const Message* msg) const {
        return self->ops->left_down(self, msg);
    }

    bool left_up(Window* self, const Message* msg) const { return self->ops->left_up(self, msg); }
};

bool forward_left_down(Window* self, const Message* msg) {
    return ops::forward_left_down(self, msg, ForwardAccess{});
}

bool forward_left_up(Window* self, const Message* msg) {
    return ops::forward_left_up(self, msg, ForwardAccess{});
}

bool forward_right_down(Window* self, const Message* msg) {
    return self->ops->right_down(self, msg);
}

bool window_is_pressed(const Window* self) {
    struct Pressed {
        int32_t state(const Window& window) const { return window.states.current; }
    };

    return ops::window_is_pressed(self, button_state::pressed, Pressed{});
}

} // namespace detail

namespace {

using detail::forward_left_down;
using detail::forward_left_up;
using detail::forward_right_down;

/// Field and service calls for the button handlers.
struct ControlAccess {
    int32_t state(const Window& self) const { return self.states.current; }

    int32_t state_count(const Window& self) const { return self.states.count; }

    void set_state(Window& self, int32_t value) const { self.states.current = value; }

    int32_t sound_at(const Window& self, int32_t index) const { return self.states.sounds[index]; }

    void play_sound(int32_t handle) const { sound_play(handle); }

    Window* parent(const Window* self) const { return self->parent; }

    void release_capture() const { services_desktop_release_capture(); }

    Window* captured() const { return services_desktop_captured(); }

    bool contains(Window* self, int32_t x, int32_t y) const {
        return self->ops->contains(self, x, y);
    }

    int32_t message_x(const Message* msg) const { return msg->x; }

    int32_t message_y(const Message* msg) const { return msg->y; }

    uint32_t message_buttons(const Message* msg) const { return msg->buttons; }

    int32_t cursor(const Window& self) const { return self.cursor; }

    void apply_cursor(int32_t cursor) const { cursor_set(cursor); }

    const Message* null_message() const { return nullptr; }

    void deliver_notify(
        Window* parent, Window* source, int32_t code, int32_t value, const Message* msg
    ) const {
        Notify notify{static_cast<NotifyCode>(code), source, value, msg};
        parent->ops->on_notify(parent, &notify);
    }

    void capture(Window* self) const { services_desktop_capture(self); }

    int32_t child_count(const Window* self) const { return self->children.count; }

    Window* child_at(const Window* self, int32_t index) const {
        return self->children.items[index];
    }

    int32_t notify_code(const Notify* note) const { return static_cast<int32_t>(note->code); }

    Window* notify_source(const Notify* note) const { return note->source; }

    int32_t message_key(const Message* msg) const { return msg->key; }

    int32_t message_code(const Message* msg) const { return static_cast<int32_t>(msg->code); }

    bool key_is_down(int32_t key) const { return input_key_down(key); }

    bool key_down(Window* self, const Message* msg) const { return self->ops->key_down(self, msg); }

    Window* focus_target(Window* self, Window* from, bool backwards) const {
        return self->ops->focus_target(self, from, backwards);
    }

    void desktop_focus(Window* self) const { services_desktop_focus(self); }

    int32_t text_at(const Window& self, int32_t index) const { return self.states.texts[index]; }

    int32_t empty_handle() const { return k_no_handle; }

    void activate(Window* self) const;
};

constexpr int32_t k_stage_text_inset = 5;
constexpr ops::ControlRules control_rules{
    toolkit_keys(),
    ' ',
    static_cast<int32_t>(MessageCode::key_down),
    button_any,
    static_cast<int32_t>(NotifyCode::activated),
    static_cast<int32_t>(NotifyCode::radio_selected),
    ops::ControlSlots::by_state,
    ops::MoveMiss::pass,
    ops::CheckTracking::always_store
};

const char* const k_button_state_names[] = {"Disabled", "Pressed", "Unpressed"};
const char* const k_check_state_names[] = {
    "Disabled", "Unchecked Down", "Checked Down", "Unchecked Up", "Checked Up"
};
const char* const k_stage_state_names[] = {
    "Disabled",
    "Pressed",
    "First",
    "Stage2",
    "Stage3",
    "Stage4",
    "Stage5",
    "Stage6",
    "Stage7",
    "Stage8",
    "Stage9"
};
const char* const k_progress_state_names[] = {"Disabled", "Left Side", "Center", "Right Side"};

Handle current_state_handle(const Handle* handles, const Window* self) {
    const int32_t state = self->states.current;
    return state >= 0 && state < self->states.count ? handles[state] : k_no_handle;
}

// Image of the current state, or the background colour.
void draw_face(Window* self) {
    const Handle image = current_state_handle(self->states.images, self);
    if (image < 0) {
        color_fill(self->x, self->y, self->width, self->height, self->color);
    } else {
        image_draw(self->x, self->y, self->width, self->height, image);
    }
}

void destroy_record(Window* self) {
    window_release(self);
    std::free(self);
}

template <typename T>
T* allocate_record() {
    auto* record = static_cast<T*>(std::calloc(1, sizeof(T)));
    if (record == nullptr) {
        std::abort();
    }
    return record;
}

template <typename T>
T* allocate(const WindowOps* ops) {
    auto* record = allocate_record<T>();
    window_init(reinterpret_cast<Window*>(record), ops);
    return record;
}

/// Builds the common gadget part in the space owned by a control.
Window* init_gadget(Window* self) {
    return ops::gadget_create(
        self,
        [](Window* w) { window_init(w, &k_window_ops); },
        [](Window* w) { w->ops = &k_gadget_ops; }
    );
}

bool ignore_message(Window*, const Message*) {
    return false;
}

// ---------------------------------------------------------------------------
// Gadget

/// The name exposed by the table and the name accepted by its class test always agree.
template <class Name>
constexpr void set_control_class(WindowOps& table, Name class_name) {
    table.class_name = class_name();
    table.is_class = [](const char* name) { return ops::is_class_named(name, Name{}()); };
}

int32_t gadget_type_code() {
    return 0;
}

constexpr WindowOps make_gadget_ops() {
    WindowOps ops = detail::plain_window_ops();
    set_control_class(ops, [] { return class_name::gadget; });
    ops.destroy = destroy_record;
    ops.type_code = gadget_type_code;
    ops.raise = detail::gadget_raise;
    ops.draw = window_draw_background;
    return ops;
}

// ---------------------------------------------------------------------------
// Button

/// Looks up a button state name ("Disabled", "Pressed", "Unpressed").
///
/// @param self button whose state count bounds the search
/// @param name state name, compared case-sensitively; may be null
/// @return the state index, or -1 for a null or unknown name
int32_t button_state_index(Window* self, const char* name) {
    return ops::window_plain_state_index(
        self, name, k_button_state_names, std::size(k_button_state_names), ControlAccess{}
    );
}

/// Returns the name of a button state.
///
/// @param self button whose state count bounds the lookup
/// @param state state index
/// @return "Disabled", "Pressed" or "Unpressed", or null outside the button's
///     states
const char* button_state_name(Window* self, int32_t state) {
    return ops::window_plain_state_name(
        self, state, k_button_state_names, std::size(k_button_state_names), ControlAccess{}
    );
}

int32_t zero_type_code() {
    return 0;
}

/// Sets the caption shown in the Unpressed and Pressed states.
///
/// @param[in,out] self button whose captions change
/// @param text caption; null or "" clears it
/// @param style text_style bits for the caption
void button_set_caption(Window* self, const char* text, int32_t style) {
    return ops::button_set_caption(self, text, style, window_set_state_text);
}

/// Plays the activate sound and reports NotifyCode::activated to the parent.
///
/// @param self button that was used
void button_activate(Window* self) {
    ops::control_activate(self, ops::ActivateOrder::sound_first, control_rules, ControlAccess{});
}

void ControlAccess::activate(Window* self) const {
    button_activate(self);
}

/// Draws a button: its face, its caption and, while focused, the focus frame.
///
/// The face is the current state's image, or else the background colour. The
/// caption moves one pixel right and down while Pressed. A hidden button draws
/// nothing; children are not drawn.
///
/// @param self button to draw
/// @return true (handled)
bool button_draw(Window* self) {
    if (window_is_shown(self)) {
        draw_face(self);
        const Handle text = current_state_handle(self->states.texts, self);
        if (text >= 0) {
            const int32_t shift = self->states.current == button_state::pressed ? 1 : 0;
            text_draw(
                self->font, self->x + shift, self->y + shift, self->width, self->height, text
            );
        }
        if (self->focused != 0) {
            draw_focus_frame(self->x, self->y, self->width, self->height);
        }
    }
    return detail::window_plain_draw(self);
}

/// Activates an enabled button on Enter or Space; other keys, and any key on
/// a disabled button, take the default key handling.
///
/// @param self button receiving the key
/// @param msg key_down message; null is not handled
/// @return true when the button was activated, else the default key_down
///     result
bool button_key_down(Window* self, const Message* msg) {
    return ops::button_key_down(self, msg, control_rules, ControlAccess{});
}

/// Presses the button: captures the pointer, shows Pressed and plays the press
/// sound.
///
/// A disabled button only plays its disabled click; a button already Pressed
/// is left alone.
///
/// @param[in,out] self button being pressed
/// @param msg pointer message (unused)
/// @return true (handled)
bool button_left_down(Window* self, const Message* /*msg*/) {
    return ops::button_left_down(self, control_rules, ControlAccess{});
}

/// Releases the pointer capture; a Pressed button returns to Unpressed and
/// activates when the pointer is still over it.
///
/// @param[in,out] self button being released
/// @param msg left_up message carrying the pointer position; null is not
///     handled
/// @return true (handled), or false for a null message
bool button_left_up(Window* self, const Message* msg) {
    // A toolkit button has one pressed state and returns to Unpressed.
    static constexpr int32_t pressed[] = {button_state::pressed};
    const PressRule release{pressed, 1, button_state::unpressed};
    return ops::button_left_up(self, msg, release, ControlAccess{});
}

/// Tracks a held pointer the button has captured: Pressed while over the
/// button, Unpressed elsewhere; a disabled button drops the capture.
///
/// The default mouse_move handling runs afterwards in every case.
///
/// @param[in,out] self button receiving the move
/// @param msg mouse_move message with the pointer position and held buttons;
///     null is not handled
/// @return the default mouse_move result
bool button_mouse_move(Window* self, const Message* msg) {
    return ops::button_mouse_move(self, msg, control_rules, ControlAccess{});
}

constexpr WindowOps make_button_ops() {
    WindowOps ops = make_gadget_ops();
    set_control_class(ops, [] { return class_name::button; });
    ops.set_caption = button_set_caption;
    ops.state_index = button_state_index;
    ops.state_name = button_state_name;
    ops.type_code = zero_type_code;
    ops.draw = button_draw;
    ops.key_down = button_key_down;
    ops.left_down = button_left_down;
    ops.left_up = button_left_up;
    ops.left_double = forward_left_down;
    ops.right_down = forward_left_down;
    ops.right_up = forward_left_up;
    ops.right_double = forward_left_down;
    ops.mouse_move = button_mouse_move;
    return ops;
}

// ---------------------------------------------------------------------------
// NoFocusBtn and SButton

/// Passes a focus request on to the parent; the button never takes the focus
/// itself.
///
/// @param self button asked for a focus target
/// @param from window the focus is moving away from; a request that came from
///     the parent is not passed back
/// @param backwards true for Shift+Tab
/// @return the parent's focus target, or null
Window* no_focus_button_focus_target(Window* self, Window* from, bool backwards) {
    Window* parent = self->parent;
    if (parent != nullptr && parent != from) {
        return parent->ops->focus_target(parent, self, backwards);
    }
    return nullptr;
}

constexpr WindowOps make_no_focus_button_ops() {
    WindowOps ops = make_button_ops();
    set_control_class(ops, [] { return class_name::no_focus_button; });
    ops.focus_target = no_focus_button_focus_target;
    return ops;
}

/// Tests whether a class name is "SButton".
///
/// @param name class name to test; may be null
/// @return true when `name` is "SButton"
bool scroll_button_is_class(const char* name) {
    return names_equal(name, class_name::scroll_button);
}

/// Repeats the activation on every pulse while the button is held Pressed.
///
/// @param self scroll button being pulsed
void scroll_button_pulse(Window* self) {
    if (self->states.current == button_state::pressed) {
        button_activate(self);
    }
}

/// Presses the scroll button like a button press and activates it at once.
///
/// A disabled button only plays its disabled click; a button already Pressed
/// is left alone.
///
/// @param[in,out] self scroll button being pressed
/// @param msg pointer message (unused)
/// @return true (handled)
bool scroll_button_left_down(Window* self, const Message* /*msg*/) {
    if (self->states.current == button_state::pressed) {
        return true;
    }
    if (self->states.current == button_state::disabled) {
        window_play_sound(self, 0);
        return true;
    }
    services_desktop_capture(self);
    window_set_state(self, button_state::pressed);
    window_play_sound(self, 1);
    button_activate(self);
    return true;
}

/// Releases the pointer capture, reports NotifyCode::scroll_released to the
/// parent and returns a Pressed button to Unpressed.
///
/// @param[in,out] self scroll button being released
/// @param msg left_up message; null is not handled
/// @return true (handled), or false for a null message
bool scroll_button_left_up(Window* self, const Message* msg) {
    return ops::scroll_button_left_up(
        self,
        msg,
        button_state::pressed,
        button_state::unpressed,
        static_cast<int32_t>(NotifyCode::scroll_released),
        ControlAccess{}
    );
}

/// Tracks a held pointer the button has captured and reports each move to the
/// parent as a drag.
///
/// The button shows Pressed while the pointer is over it and Unpressed
/// elsewhere, and the parent's on_notify receives NotifyCode::dragged with
/// the message. A disabled button drops the capture and takes the default
/// mouse_move handling instead.
///
/// @param[in,out] self scroll button receiving the move
/// @param msg mouse_move message with the pointer position and held buttons;
///     null is not handled
/// @return true; for a disabled button the default mouse_move result; false
///     for a null message
bool scroll_button_mouse_move(Window* self, const Message* msg) {
    return ops::scroll_button_mouse_move(
        self,
        msg,
        button_state::disabled,
        button_state::pressed,
        button_state::unpressed,
        static_cast<int32_t>(NotifyCode::dragged),
        button_any,
        ControlAccess{}
    );
}

constexpr WindowOps make_scroll_button_ops() {
    WindowOps ops = make_no_focus_button_ops();
    ops.class_name = class_name::scroll_button;
    ops.is_class = scroll_button_is_class;
    ops.pulse = scroll_button_pulse;
    ops.left_down = scroll_button_left_down;
    ops.left_up = scroll_button_left_up;
    ops.mouse_move = scroll_button_mouse_move;
    return ops;
}

// ---------------------------------------------------------------------------
// Static

/// Sets the caption of the Disabled and Normal states.
///
/// @param[in,out] self label whose captions change
/// @param text caption; null or "" clears it
/// @param style text_style bits for the caption
void static_set_caption(Window* self, const char* text, int32_t style) {
    return ops::static_set_caption(self, text, style, window_set_state_text);
}

/// Draws a label: the current state's image and caption, with no background
/// fill and no focus frame.
///
/// A hidden label draws nothing; children are not drawn.
///
/// @param self label to draw
/// @return true (handled)
bool static_draw(Window* self) {
    if (window_is_shown(self)) {
        const Handle image = current_state_handle(self->states.images, self);
        const Handle text = current_state_handle(self->states.texts, self);
        if (image >= 0) {
            image_draw(self->x, self->y, self->width, self->height, image);
        }
        if (text >= 0 && !modern_chat_paint_window(self, text_get(text))) {
            text_draw(self->font, self->x, self->y, self->width, self->height, text);
        }
    }
    return true;
}

/// Reports a press on the label to the parent as NotifyCode::activated.
///
/// @param self label pressed
/// @param msg pointer message (unused)
/// @return true (handled)
bool static_left_down(Window* self, const Message* /*msg*/) {
    window_notify_parent(self, NotifyCode::activated, 0);
    return true;
}

/// Reports a double click on the label to the parent as NotifyCode::changed.
///
/// @param self label double-clicked
/// @param msg pointer message (unused)
/// @return true (handled)
bool static_left_double(Window* self, const Message* /*msg*/) {
    window_notify_parent(self, NotifyCode::changed, 0);
    return true;
}

constexpr WindowOps make_static_ops() {
    WindowOps ops = make_gadget_ops();
    set_control_class(ops, [] { return class_name::static_text; });
    ops.set_caption = static_set_caption;
    ops.type_code = zero_type_code;
    ops.draw = static_draw;
    ops.left_down = static_left_down;
    ops.left_double = static_left_double;
    ops.right_down = forward_left_down;
    ops.right_double = ignore_message;
    return ops;
}

// ---------------------------------------------------------------------------
// CheckBox

/// Looks up a check box state name ("Disabled", "Unchecked Down", "Checked
/// Down", "Unchecked Up", "Checked Up").
///
/// @param self check box whose state count bounds the search
/// @param name state name, compared case-sensitively; may be null
/// @return the state index, or -1 for a null or unknown name
int32_t check_box_state_index(Window* self, const char* name) {
    return ops::window_plain_state_index(
        self, name, k_check_state_names, std::size(k_check_state_names), ControlAccess{}
    );
}

/// Returns the name of a check box state.
///
/// @param self check box whose state count bounds the lookup
/// @param state state index
/// @return the state's name, or null outside the box's states
const char* check_box_state_name(Window* self, int32_t state) {
    return ops::window_plain_state_name(
        self, state, k_check_state_names, std::size(k_check_state_names), ControlAccess{}
    );
}

/// Sets the caption of all five check box states.
///
/// @param[in,out] self check box whose captions change
/// @param text caption; null or "" clears it
/// @param style text_style bits for the caption
void check_box_set_caption(Window* self, const char* text, int32_t style) {
    return ops::check_box_set_caption(self, text, style, window_set_state_text);
}

/// Draws a check box: the box image vertically centred at the left edge, the
/// caption `label_gap` pixels after it and, while focused, the focus frame.
///
/// A hidden check box draws nothing; children are not drawn.
///
/// @param self check box (a CheckBox record) to draw
/// @return true (handled)
bool check_box_draw(Window* self) {
    if (window_is_shown(self)) {
        auto* box = reinterpret_cast<CheckBox*>(self);
        const Handle image = current_state_handle(self->states.images, self);
        const Handle text = current_state_handle(self->states.texts, self);
        int32_t image_w = 0;
        int32_t image_h = 0;
        if (image >= 0) {
            image_size(image, &image_w, &image_h);
            image_draw(self->x, (self->height - image_h) / 2 + self->y, image_w, image_h, image);
        }
        if (text >= 0) {
            text_draw(
                self->font,
                box->label_gap + image_w + self->x,
                self->y,
                (self->width - box->label_gap) - image_w,
                self->height,
                text
            );
        }
        if (self->focused != 0) {
            draw_focus_frame(self->x, self->y, self->width, self->height);
        }
    }
    return true;
}

/// Toggles the box on Enter or Space and reports the toggle; other keys take
/// the default key handling.
///
/// A checked box (up or down) becomes Unchecked Up and an unchecked one
/// becomes Checked Up. A disabled box keeps its state but still reports.
///
/// @param[in,out] self check box receiving the key
/// @param msg key_down message; null is not handled
/// @return true for Enter or Space, else the default key_down result
bool check_box_key_down(Window* self, const Message* msg) {
    return ops::check_box_key_down(self, msg, control_rules, ControlAccess{});
}

/// Presses the box: captures the pointer and shows Checked Down when the box
/// was Checked Up, Unchecked Down otherwise.
///
/// A disabled box only plays its disabled click.
///
/// @param[in,out] self check box being pressed
/// @param msg pointer message (unused)
/// @return true (handled)
bool check_box_left_down(Window* self, const Message* /*msg*/) {
    return ops::check_box_left_down(self, control_rules, ControlAccess{});
}

/// Releases the pointer capture and toggles the box when released over it.
///
/// Over the box, Unchecked Down becomes Checked Up and Checked Down becomes
/// Unchecked Up, and the toggle is reported. Elsewhere a down state returns
/// to its up state unchanged. A disabled box only drops the capture.
///
/// @param[in,out] self check box being released
/// @param msg left_up message carrying the pointer position; null is not
///     handled
/// @return true (handled), or false for a null message
bool check_box_left_up(Window* self, const Message* msg) {
    return ops::check_box_left_up(self, msg, control_rules, ControlAccess{});
}

/// Tracks a held pointer the box has captured: the down state of the current
/// check while over the box, the up state elsewhere.
///
/// The default mouse_move handling runs afterwards in every case.
///
/// @param[in,out] self check box receiving the move
/// @param msg mouse_move message with the pointer position and held buttons;
///     null is not handled
/// @return the default mouse_move result
bool check_box_mouse_move(Window* self, const Message* msg) {
    return ops::check_box_mouse_move(self, msg, control_rules, ControlAccess{});
}

void check_box_destroy(Window* self) {
    destroy_record(self);
}

constexpr WindowOps make_check_box_ops() {
    WindowOps ops = make_gadget_ops();
    set_control_class(ops, [] { return class_name::check_box; });
    ops.destroy = check_box_destroy;
    ops.set_caption = check_box_set_caption;
    ops.state_index = check_box_state_index;
    ops.state_name = check_box_state_name;
    ops.type_code = zero_type_code;
    ops.draw = check_box_draw;
    ops.key_down = check_box_key_down;
    ops.left_down = check_box_left_down;
    ops.left_up = check_box_left_up;
    ops.left_double = forward_left_down;
    ops.right_down = forward_left_down;
    ops.right_up = forward_left_up;
    ops.right_double = forward_right_down;
    ops.mouse_move = check_box_mouse_move;
    return ops;
}

// ---------------------------------------------------------------------------
// RadioButton

/// Looks up a radio button state name (the button names "Disabled",
/// "Pressed", "Unpressed").
///
/// @param self radio button whose state count bounds the search
/// @param name state name, compared case-sensitively; may be null
/// @return the state index, or -1 for a null or unknown name
int32_t radio_state_index(Window* self, const char* name) {
    return ops::window_plain_state_index(
        self, name, k_button_state_names, std::size(k_button_state_names), ControlAccess{}
    );
}

/// Returns the name of a radio button state.
///
/// @param self radio button whose state count bounds the lookup
/// @param state state index
/// @return "Disabled", "Pressed" or "Unpressed", or null outside the radio's
///     states
const char* radio_state_name(Window* self, int32_t state) {
    return ops::window_plain_state_name(
        self, state, k_button_state_names, std::size(k_button_state_names), ControlAccess{}
    );
}

/// Deselects the radio (Pressed to Unpressed) when another radio of its group
/// reports NotifyCode::radio_selected.
///
/// @param[in,out] self radio button receiving the event
/// @param notify event from a sibling; null or any other event is ignored
void radio_on_notify(Window* self, const Notify* notify) {
    ops::radio_on_notify(self, notify, control_rules, ControlAccess{});
}

/// Selects an enabled, unselected radio button on Enter or Space; other keys
/// take the default key handling.
///
/// @param[in,out] self radio button receiving the key
/// @param msg key_down message; null is not handled
/// @return true when the radio was selected, else the default key_down result
bool radio_key_down(Window* self, const Message* msg) {
    return ops::radio_key_down(self, msg, control_rules, ControlAccess{});
}

/// Selects the radio when released over it while it holds the pointer
/// capture, then releases the capture.
///
/// A disabled radio does nothing.
///
/// @param self radio button being released
/// @param msg left_up message carrying the pointer position; null is not
///     handled
/// @return true (handled), or false for a null message
bool radio_left_up(Window* self, const Message* msg) {
    return ops::radio_left_up(self, msg, control_rules, ControlAccess{});
}

constexpr WindowOps make_radio_ops() {
    WindowOps ops = make_gadget_ops();
    set_control_class(ops, [] { return class_name::radio_button; });
    ops.set_caption = button_set_caption;
    ops.state_index = radio_state_index;
    ops.state_name = radio_state_name;
    ops.type_code = zero_type_code;
    ops.on_notify = radio_on_notify;
    ops.draw = button_draw;
    ops.key_down = radio_key_down;
    ops.left_down = button_left_down;
    ops.left_up = radio_left_up;
    ops.right_down = forward_left_down;
    ops.right_up = forward_left_up;
    ops.mouse_move = button_mouse_move;
    return ops;
}

// ---------------------------------------------------------------------------
// StageBtn

int32_t stage_type_code() {
    return 0;
}

int32_t stage_state_index(Window* self, const char* name) {
    return ops::window_plain_state_index(
        self, name, k_stage_state_names, std::size(k_stage_state_names), ControlAccess{}
    );
}

const char* stage_state_name(Window* self, int32_t state) {
    return ops::window_plain_state_name(
        self, state, k_stage_state_names, std::size(k_stage_state_names), ControlAccess{}
    );
}

/// Draws a stage button: its face, its caption inset 5 pixels and, while
/// focused, the focus frame.
///
/// When the current state has no caption, the caption saved at the press
/// (the stage being left) is drawn. The caption moves one pixel right and
/// down while Pressed. A hidden button draws nothing; children are not drawn.
///
/// @param self stage button (a StageButton record) to draw
/// @return true (handled)
bool stage_draw(Window* self) {
    if (window_is_shown(self)) {
        auto* stage = reinterpret_cast<StageButton*>(self);
        draw_face(self);
        Handle text = current_state_handle(self->states.texts, self);
        bool skip = false;
        if (text == -1) {
            text = stage->saved_text;
            skip = text == -1;
        }
        if (!skip && text > -2) {
            const bool pressed = detail::window_is_pressed(self);
            text_draw(
                self->font,
                self->x + k_stage_text_inset + (pressed ? 1 : 0),
                self->y + (pressed ? 1 : 0),
                self->width,
                self->height,
                text
            );
        }
        if (self->focused != 0) {
            draw_focus_frame(self->x, self->y, self->width, self->height);
        }
    }
    return true;
}

/// Advances the stage on Enter or Space; other keys take the default key
/// handling.
///
/// @param[in,out] self stage button receiving the key
/// @param msg key message; null is not handled
/// @return true when the stage advanced, else the default key_down result
bool stage_key_down(Window* self, const Message* msg) {
    return ops::stage_key_down(self, msg, control_rules, ControlAccess{});
}

/// Presses the stage button: captures the pointer, saves the current stage
/// and its caption, shows Pressed and plays the press sound.
///
/// A disabled button only plays its disabled click; a button already Pressed
/// is left alone.
///
/// @param[in,out] self stage button (a StageButton record) being pressed
/// @param msg pointer message (unused)
/// @return true (handled)
bool stage_left_down(Window* self, const Message* /*msg*/) {
    return ops::stage_left_down(
        self, control_rules, ControlAccess{}, [self](int32_t state, int32_t text) {
            auto* stage = reinterpret_cast<StageButton*>(self);
            stage->saved_state = state;
            stage->saved_text = text;
        }
    );
}

/// Releases the pointer capture and restores the saved stage, advancing from
/// it when released over the button.
///
/// A disabled button only drops the capture.
///
/// @param[in,out] self stage button (a StageButton record) being released
/// @param msg left_up message carrying the pointer position; null is not
///     handled
/// @return true (handled), or false for a null message
bool stage_left_up(Window* self, const Message* msg) {
    return ops::stage_left_up(
        self, msg, reinterpret_cast<StageButton*>(self)->saved_state, control_rules, ControlAccess{}
    );
}

/// Tracks a held pointer the button has captured: Pressed while over the
/// button, the saved stage elsewhere.
///
/// The default mouse_move handling runs afterwards in every case.
///
/// @param[in,out] self stage button (a StageButton record) receiving the move
/// @param msg mouse_move message with the pointer position and held buttons;
///     null is not handled
/// @return the default mouse_move result
bool stage_mouse_move(Window* self, const Message* msg) {
    return ops::stage_mouse_move(self, msg, control_rules, ControlAccess{}, [self] {
        return reinterpret_cast<StageButton*>(self)->saved_state;
    });
}

constexpr WindowOps make_stage_ops() {
    WindowOps ops = make_gadget_ops();
    set_control_class(ops, [] { return class_name::stage_button; });
    ops.state_index = stage_state_index;
    ops.state_name = stage_state_name;
    ops.type_code = stage_type_code;
    ops.draw = stage_draw;
    ops.key_down = stage_key_down;
    ops.left_down = stage_left_down;
    ops.left_up = stage_left_up;
    ops.left_double = forward_left_down;
    ops.right_down = forward_left_down;
    ops.right_up = forward_left_up;
    ops.right_double = forward_left_down;
    ops.mouse_move = stage_mouse_move;
    return ops;
}

// ---------------------------------------------------------------------------
// Progress

int32_t progress_type_code() {
    return 0;
}

int32_t progress_state_index(Window* self, const char* name) {
    return ops::window_plain_state_index(
        self, name, k_progress_state_names, std::size(k_progress_state_names), ControlAccess{}
    );
}

const char* progress_state_name(Window* self, int32_t state) {
    return ops::window_plain_state_name(
        self, state, k_progress_state_names, std::size(k_progress_state_names), ControlAccess{}
    );
}

/// Fills value / range of the bar's long axis with the background colour.
///
/// A bar wider than tall fills from the left edge (the right edge when
/// `reverse` is set); otherwise it fills from the bottom edge. The fill is
/// clamped to the bar's length. Nothing is drawn while the bar is hidden or
/// its value or range is zero.
///
/// @param self progress bar (a Progress record) to draw
/// @return true (handled)
/// @quirk A reversed vertical bar is drawn one fill length higher, so its band
///     ends `fill` pixels above the bottom edge instead of starting at the
///     top edge.
bool progress_draw(Window* self) {
    auto* bar = reinterpret_cast<Progress*>(self);
    if (!window_is_shown(self) || bar->value == 0 || bar->range == 0) {
        return true;
    }
    const int32_t w = self->width;
    const int32_t h = self->height;
    int32_t x = self->x;
    int32_t y = self->y;
    if (h < w) {
        int32_t fill = static_cast<int32_t>(static_cast<double>(bar->value * w) / bar->range);
        if (w < fill) {
            fill = w;
        }
        if (bar->reverse != 0) {
            x = (x - fill) + w;
        }
        color_fill(x, y, fill, h, self->color);
        return true;
    }
    int32_t fill = static_cast<int32_t>(static_cast<double>(bar->value * h) / bar->range);
    if (h < fill) {
        fill = h;
    }
    if (bar->reverse != 0) {
        y -= fill;
    }
    color_fill(x, (y + h) - fill, w, fill, self->color);
    return true;
}

constexpr WindowOps make_progress_ops() {
    WindowOps ops = make_gadget_ops();
    set_control_class(ops, [] { return class_name::progress; });
    ops.state_index = progress_state_index;
    ops.state_name = progress_state_name;
    ops.type_code = progress_type_code;
    ops.draw = progress_draw;
    return ops;
}

} // namespace

constinit const WindowOps k_gadget_ops = make_gadget_ops();
constinit const WindowOps k_button_ops = make_button_ops();
constinit const WindowOps k_no_focus_button_ops = make_no_focus_button_ops();
constinit const WindowOps k_scroll_button_ops = make_scroll_button_ops();
constinit const WindowOps k_static_ops = make_static_ops();
constinit const WindowOps k_check_box_ops = make_check_box_ops();
constinit const WindowOps k_radio_button_ops = make_radio_ops();
constinit const WindowOps k_stage_button_ops = make_stage_ops();
constinit const WindowOps k_progress_ops = make_progress_ops();

Window* gadget_create() {
    return init_gadget(allocate_record<Window>());
}

Window* button_create() {
    return ops::button_create(
        allocate_record<Window>(),
        init_gadget,
        [](Window* w) { w->ops = &k_button_ops; },
        window_set_state_count,
        window_set_state
    );
}

Window* no_focus_button_create() {
    Window* w = button_create();
    w->ops = &k_no_focus_button_ops;
    return w;
}

Window* scroll_button_create() {
    Window* w = button_create();
    w->ops = &k_scroll_button_ops;
    return w;
}

Window* static_create() {
    return ops::static_create(
        allocate_record<Window>(),
        init_gadget,
        [](Window* w) { w->ops = &k_static_ops; },
        [](Window* w, uint8_t value) { w->focusable = value; }
    );
}

CheckBox* check_box_create() {
    auto* box = allocate_record<CheckBox>();
    ops::check_box_create(
        &box->base,
        init_gadget,
        [](Window* w) { w->ops = &k_check_box_ops; },
        window_set_state_count,
        window_set_state,
        [box](Window*, int32_t value) { box->label_gap = value; }
    );
    return box;
}

Window* radio_button_create() {
    return ops::button_create(
        allocate_record<Window>(),
        init_gadget,
        [](Window* w) { w->ops = &k_radio_button_ops; },
        window_set_state_count,
        window_set_state
    );
}

StageButton* stage_button_create() {
    auto* stage = allocate<StageButton>(&k_stage_button_ops);
    stage->saved_text = k_no_handle;
    return stage;
}

Progress* progress_create() {
    return allocate<Progress>(&k_progress_ops);
}

bool check_box_checked(const CheckBox* box) {
    const int32_t state = box->base.states.current;
    return state == check_state::checked_up || state == check_state::checked_down;
}

void progress_set(Progress* progress, int32_t value, int32_t range) {
    progress->value = value;
    progress->range = range;
}

} // namespace oa::boneyards
