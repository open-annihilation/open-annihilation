// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Slider (scroll bar with "decbutton", "incbutton" and "sbutton" thumb
// children) and ListBox (vertical item list driven by a child "slider").
#include <cstdlib>
#include <cstring>

#include "draw_access.hpp"
#include "list.hpp"
#include "oa/boneyards/scroll.hpp"
#include "oa/boneyards/toolkit.hpp"
#include "ops_defaults.hpp"

namespace oa::boneyards {
namespace {

constexpr int32_t k_slider_default_range = 100;
constexpr int32_t k_slider_default_index = 50;

void destroy_record(Window* self) {
    window_release(self);
    std::free(self);
}

Slider* as_slider(Window* w) {
    return reinterpret_cast<Slider*>(w);
}

/// Native windows, their slider and row fields, and the desktop services.
struct ScrollAccess : detail::DrawAccess {
    static constexpr ops::ScrollRules scroll_rules{
        ops::SliderRange::count,
        ops::ListPage::visible_rows,
        true,
        true,
        false,
        button_any,
        static_cast<int32_t>(NotifyCode::activated),
        static_cast<int32_t>(NotifyCode::changed),
        static_cast<int32_t>(NotifyCode::dragged),
        static_cast<int32_t>(NotifyCode::scroll_released)
    };

    const char* name(const Window& w) const { return w.name; }

    bool is_class(Window* w, const char* name) const { return w->ops->is_class(name); }

    void set_state(Window& w, int32_t i) const { w.states.current = i; }

    void set_x(Window& w, int32_t x) const { w.x = x; }

    void set_y(Window& w, int32_t y) const { w.y = y; }

    void set_shown(Window& w, uint8_t value) const { w.visible = value; }

    void capture(Window* w) const { services_desktop_capture(w); }

    Window* captured() const { return services_desktop_captured(); }

    void release_capture() const { services_desktop_release_capture(); }

    bool track_pressed(Window* w) const { return detail::window_is_pressed(w); }

    bool contains(Window* w, int32_t x, int32_t y) const { return w->ops->contains(w, x, y); }

    int32_t message_x(const Message* msg) const { return msg->x; }

    int32_t message_y(const Message* msg) const { return msg->y; }

    uint32_t message_buttons(const Message* msg) const { return msg->buttons; }

    const Message* drag_message(const Notify* n) const { return n->message; }

    const Message* null_message() const { return nullptr; }

    int32_t notify_code(const Notify* n) const { return static_cast<int32_t>(n->code); }

    Window* notify_source(const Notify* n) const { return n->source; }

    void deliver_notify(
        Window* parent, Window* source, int32_t code, int32_t value, const Message* msg
    ) const {
        Notify note{static_cast<NotifyCode>(code), source, value, msg};
        parent->ops->on_notify(parent, &note);
    }

    Slider* as_slider(Window* w) const { return boneyards::as_slider(w); }

    int32_t slider_range(const Slider* s) const { return s->range; }

    int32_t slider_index(const Slider* s) const { return s->index; }

    void set_index(Slider& s, int32_t i) const { s.index = i; }

    int32_t page_step(Slider* s) const { return s->page_step; }

    void set_page_step(Slider& s, int32_t i) const { s.page_step = i; }

    int32_t repeat_count(Slider* s) const { return s->repeat_count; }

    int32_t repeat_delay(Slider* s) const { return s->repeat_delay; }

    void set_repeat_count(Slider* s, int32_t i) const { s->repeat_count = i; }

    int32_t press_x(Slider* s) const { return s->press_x; }

    int32_t press_y(Slider* s) const { return s->press_y; }

    void set_press(Slider* s, int32_t x, int32_t y) const {
        s->press_x = x;
        s->press_y = y;
    }

    void set_list_range(Slider* s, int32_t count) const { slider_set_range(s, count, false); }

    void init_list(ListBox* list, const WindowOps* table) const { window_init(&list->base, table); }

    void prepare_list_release(ListBox*) const {}

    void release_list(ListBox* list) const { destroy_record(&list->base); }

    void release_color(Handle h) const { color_release(h); }

    Handle create_color(uint8_t r, uint8_t g, uint8_t b, uint8_t a) const {
        return color_create(r, g, b, a);
    }

    void set_highlight(ListBox* list, Handle h) const { list->highlight = h; }

    void set_focused_highlight(ListBox* list, Handle h) const { list->focused_highlight = h; }

    int32_t list_limit(ListBox* list) const { return list->capacity; }

    int32_t list_count(ListBox* list) const { return list->count; }

    void set_list_limit(ListBox* list, int32_t i) const { list->capacity = i; }

    void set_list_count(ListBox* list, int32_t i) const { list->count = i; }

    void set_list_page(ListBox* list, int32_t i) const { list->page = i; }

    void set_list_top(ListBox* list, int32_t i) const { list->top = i; }

    void set_list_last(ListBox* list, int32_t i) const { list->last = i; }

    void set_list_selected(ListBox* list, int32_t i) const { list->selected = i; }

    void list_select(ListBox* list, int32_t i) const { list_box_select(list, i); }

    bool bottom_align(ListBox* list) const { return list->bottom_align != 0; }

    bool hide_slider(ListBox* list) const { return list->keep_slider != 0; }

    bool can_select(ListBox* list) const { return list->log_mode == 0; }

    void move_item(Window* w, int32_t x, int32_t y) const { window_move_to(w, x, y); }

    void attach_item(Window* w, Window* parent, int32_t position) const {
        window_set_parent(w, parent, position);
    }

    void set_parent(Window& w, Window* parent) const { w.parent = parent; }

    void remove_child_at(Window* w, int32_t i) const { list_remove_at(&w->children, i); }

    void destroy_window(Window* w) const { window_destroy(w); }
};

} // namespace

void slider_enable(Window* self) {
    ops::slider_enable(self, ScrollAccess{});
}

void slider_disable(Window* self) {
    ops::slider_disable(self, ScrollAccess{});
}

namespace {

/// Handles events from the slider's own buttons.
///
/// An activated "decbutton" or "incbutton" steps the index by -1 or +1: once
/// at the press, then again on every activation after the auto-repeat delay.
/// A dragged "sbutton" sets the index from the pointer's place along the
/// track. A released scroll button resets the auto-repeat count. Every change
/// is reported to the parent. A disabled slider ignores all of it.
///
/// @param[in,out] self slider (a Slider record) receiving the event
/// @param notify event from a child; null is ignored
void slider_on_notify(Window* self, const Notify* notify) {
    ops::slider_on_notify(as_slider(self), notify, ScrollAccess{});
}

/// Draws a slider: its state image or background colour, the focus frame
/// while focused, then its buttons.
///
/// A hidden slider draws nothing.
///
/// @param self slider to draw
/// @return true (handled)
bool slider_draw(Window* self) {
    return ops::slider_draw(self, detail::DrawAccess{});
}

/// Moves the slider from the keyboard: Page Up and Page Down by the page
/// step, Up and Right by +1, Left and Down by -1; each change is reported to
/// the parent.
///
/// Other keys take the default key handling.
///
/// @param[in,out] self slider (a Slider record) receiving the key
/// @param msg key message; null, a code other than key_down, or a disabled
///     slider is not handled
/// @return true for the keys above, otherwise the default key_down result
struct SliderKeyAccess {
    int32_t state(const Window& self) const { return self.states.current; }

    int32_t message_code(const Message* msg) const { return static_cast<int32_t>(msg->code); }

    int32_t message_key(const Message* msg) const { return msg->key; }

    int32_t slider_index(Window* self) const {
        return oa::boneyards::slider_index(as_slider(self));
    }

    int32_t page_step(Window* self) const { return as_slider(self)->page_step; }

    void set_slider_value(Window* self, int32_t value) const {
        slider_set_value(as_slider(self), value);
    }

    bool key_is_down(int32_t key) const { return input_key_down(key); }

    Window* parent(const Window* self) const { return self->parent; }

    Window* focus_target(Window* self, Window* from, bool backwards) const {
        return self->ops->focus_target(self, from, backwards);
    }

    void desktop_focus(Window* self) const { services_desktop_focus(self); }

    bool key_down(Window* self, const Message* msg) const { return self->ops->key_down(self, msg); }
};

bool slider_key_down(Window* self, const Message* msg) {
    return ops::slider_key_down(
        self,
        msg,
        toolkit_keys(),
        button_state::disabled,
        static_cast<int32_t>(MessageCode::key_down),
        SliderKeyAccess{}
    );
}

/// Presses the track: records the press point and, unless the track is
/// already Pressed, captures the pointer, shows Pressed and pages once
/// towards the press.
///
/// Holding the press pages again through slider_pulse.
///
/// @param[in,out] self slider (a Slider record) being pressed
/// @param msg left_down message with the pointer position; null is not
///     handled
/// @return true, or false for a null message or a disabled slider
bool slider_left_down(Window* self, const Message* msg) {
    return ops::slider_left_down(as_slider(self), msg, ScrollAccess{});
}

/// Releases the track: drops the pointer capture, shows Unpressed and resets
/// the auto-repeat count.
///
/// @param[in,out] self slider (a Slider record) being released
/// @param msg pointer message (unused)
/// @return true, or false for a disabled slider
bool slider_left_up(Window* self, const Message* /*msg*/) {
    return ops::slider_left_up(as_slider(self), ScrollAccess{});
}

/// Tracks a held pointer the slider has captured: over the slider it records
/// the new press point and shows Pressed, elsewhere it shows Unpressed.
///
/// @param[in,out] self slider (a Slider record) receiving the move
/// @param msg mouse_move message with the pointer position and held buttons;
///     null is not handled
/// @return true, or false for a null message
bool slider_mouse_move(Window* self, const Message* msg) {
    return ops::slider_mouse_move(as_slider(self), msg, ScrollAccess{});
}

/// Repeats track paging while the track stays Pressed, once the auto-repeat
/// delay has passed.
///
/// @param[in,out] self slider (a Slider record) being pulsed; its repeat
///     count advances
void slider_pulse(Window* self) {
    ops::slider_pulse(as_slider(self), ScrollAccess{});
}

/// Tests whether a class name is "Slider".
///
/// @param name class name to test; may be null
/// @return true when `name` is "Slider"
bool slider_is_class(const char* name) {
    return ops::is_class_named(name, class_name::slider);
}

int32_t zero_type_code() {
    return 0;
}

constexpr WindowOps make_slider_ops() {
    WindowOps ops = detail::plain_window_ops();
    ops.class_name = class_name::slider;
    ops.destroy = destroy_record;
    ops.is_class = slider_is_class;
    ops.type_code = zero_type_code;
    ops.pulse = slider_pulse;
    ops.on_notify = slider_on_notify;
    ops.draw = slider_draw;
    ops.key_down = slider_key_down;
    ops.left_down = slider_left_down;
    ops.left_up = slider_left_up;
    ops.mouse_move = slider_mouse_move;
    return ops;
}

// ---------------------------------------------------------------------------
// ListBox

ListBox* as_list(Window* w) {
    return reinterpret_cast<ListBox*>(w);
}

Slider* list_slider(Window* self) {
    return ops::list_slider(self, ScrollAccess{});
}

/// Lays the list out from its top item and updates its slider.
///
/// Items stack downwards from the list's top-left corner from the top item
/// on; items before it, and items that no longer fit the list's height, are
/// hidden. While items are hidden and the item before the top would still
/// fit, the top moves back one and the layout repeats. With bottom_align the
/// shown items move down against the bottom edge. The slider's range becomes
/// the hidden count + 1 and its index follows the top; with nothing hidden
/// the slider is hidden (keep_slider) or disabled. The page size and the
/// slider's page step become the number of items from the top to the last
/// shown item, or 0 when those are the same item. Nothing is placed without
/// a child named "slider".
///
/// @param[in,out] self list (a ListBox record) to lay out
void list_layout(Window* self) {
    ops::list_layout(as_list(self), ScrollAccess{});
}

/// Scrolls the selected item into view and lays the list out again.
///
/// Does nothing in log mode.
///
/// @param[in,out] self list (a ListBox record) to scroll
void list_reveal_selection(Window* self) {
    ListBox* list = as_list(self);
    if (list->log_mode != 0) {
        return;
    }
    const int32_t selected = list->selected;
    if (selected < list->top) {
        list->top = selected;
    } else if (list->last < selected) {
        list->top = (list->top - list->last) + selected;
    }
    list_layout(self);
}

/// Handles events from the list's slider and items.
///
/// An activated "slider" sets the top item from its index. An activated or
/// changed item becomes the selection when it is visible (not in log mode);
/// a changed item is also reported to the list's parent as
/// NotifyCode::changed.
///
/// @param[in,out] self list (a ListBox record) receiving the event
/// @param notify event from a child; null is ignored
void list_on_notify(Window* self, const Notify* notify) {
    ops::list_on_notify(as_list(self), notify, ScrollAccess{});
}

/// Draws a list: its state image or background colour, the selection colour
/// behind the selected item (the focused colour while the list has the
/// focus), then its children.
///
/// No highlight is drawn with no_highlight set, while the selected item is
/// out of view, or when the unfocused colour is unset. A hidden list draws
/// nothing.
///
/// @param self list (a ListBox record) to draw
/// @return true (handled)
bool list_draw(Window* self) {
    return ops::list_draw(as_list(self), detail::DrawAccess{});
}

/// Lays the list out again after a geometry change (the refresh slot),
/// keeping the selection in view outside log mode.
///
/// @param[in,out] self list (a ListBox record) to lay out
/// @return true (handled)
bool list_refresh(Window* self) {
    if (as_list(self)->log_mode != 0) {
        list_layout(self);
    } else {
        list_reveal_selection(self);
    }
    return true;
}

/// Finds the first child, in child order, whose child_at slot reports a hit.
///
/// With no child hit the result is null, never the list itself.
///
/// @param self list to search
/// @param x pointer x in screen pixels
/// @param y pointer y in screen pixels
/// @return the child's hit, or null when the list is hidden, missed or no
///     child is hit
Window* list_child_at(Window* self, int32_t x, int32_t y) {
    return child_at_over(
        self,
        x,
        y,
        [](Window* window, int32_t px, int32_t py) {
            return window->ops->contains(window, px, py) && window_is_shown(window);
        },
        ChildMiss::null,
        HitOrder::first,
        [](const Window* window) { return window->children.count; },
        [](Window* window, int32_t index) { return window->children.items[index]; },
        [](Window* child, int32_t px, int32_t py) { return child->ops->child_at(child, px, py); }
    );
}

/// Moves the selection from the keyboard, or scrolls in log mode.
///
/// Home and End go to the first and last item, Page Up and Page Down move by
/// a page, and Up and Down by one item. Other keys take the default key
/// handling.
///
/// @param[in,out] self list (a ListBox record) receiving the key
/// @param msg key message; null is not handled
/// @return true for the keys above (also when nothing moves), otherwise the
///     default key_down result
struct ListKeyAccess {
    int32_t message_code(const Message* msg) const { return static_cast<int32_t>(msg->code); }

    int32_t message_key(const Message* msg) const { return msg->key; }

    int32_t log_mode(Window* self) const { return as_list(self)->log_mode; }

    int32_t list_top(Window* self) const { return as_list(self)->top; }

    int32_t list_selected(Window* self) const { return as_list(self)->selected; }

    int32_t list_count(Window* self) const { return as_list(self)->count; }

    int32_t list_last(Window* self) const { return as_list(self)->last; }

    int32_t list_page(Window* self) const { return as_list(self)->page; }

    void list_scroll(Window* self, int32_t delta) const { list_box_scroll(as_list(self), delta); }

    void list_scroll_to_end(Window* self) const { list_box_scroll_to_end(as_list(self)); }

    void list_select(Window* self, int32_t index) const { list_box_select(as_list(self), index); }

    bool key_is_down(int32_t key) const { return input_key_down(key); }

    Window* parent(const Window* self) const { return self->parent; }

    Window* focus_target(Window* self, Window* from, bool backwards) const {
        return self->ops->focus_target(self, from, backwards);
    }

    void desktop_focus(Window* self) const { services_desktop_focus(self); }

    bool key_down(Window* self, const Message* msg) const { return self->ops->key_down(self, msg); }
};

bool list_key_down(Window* self, const Message* msg) {
    return ops::list_key_down(
        self, msg, toolkit_keys(), static_cast<int32_t>(MessageCode::key_down), ListKeyAccess{}
    );
}

/// Frees a ListBox: releases the selection colours that are set, runs the
/// base teardown and frees the record.
///
/// The Boneyards console list's destroy handler adds nothing of its own.
///
/// @param self list (a ListBox record) to free
void list_destroy(Window* self) {
    ops::list_destroy(as_list(self), ScrollAccess{});
}

/// Tests whether a class name is "ListBox".
///
/// @param name class name to test; may be null
/// @return true when `name` is "ListBox"
bool list_is_class(const char* name) {
    return ops::is_class_named(name, class_name::list_box);
}

constexpr WindowOps make_list_ops() {
    WindowOps ops = detail::plain_window_ops();
    ops.class_name = class_name::list_box;
    ops.destroy = list_destroy;
    ops.is_class = list_is_class;
    ops.type_code = zero_type_code;
    ops.child_at = list_child_at;
    ops.on_notify = list_on_notify;
    ops.draw = list_draw;
    ops.refresh = list_refresh;
    ops.key_down = list_key_down;
    return ops;
}

} // namespace

constinit const WindowOps k_slider_ops = make_slider_ops();
constinit const WindowOps k_list_box_ops = make_list_ops();

struct SliderInitAccess {
    void init_window(Slider* self, const WindowOps* ops) const { window_init(&self->base, ops); }

    void set_range(Slider& self, int32_t value) const { self.range = value; }

    void set_index(Slider& self, int32_t value) const { self.index = value; }

    void set_page_step(Slider& self, int32_t value) const { self.page_step = value; }

    void set_repeat_delay(Slider& self, int32_t pulses) const { self.repeat_delay = pulses; }

    int32_t state_count(const Slider& self) const { return self.base.states.count; }

    void set_state_count(Slider& self, int32_t value) const { self.base.states.count = value; }

    void set_state(Slider& self, int32_t value) const { self.base.states.current = value; }

    int32_t empty_handle() const { return k_no_handle; }

    int32_t image_at(const Slider& self, int32_t index) const {
        return self.base.states.images[index];
    }

    void set_image_at(Slider& self, int32_t index, int32_t value) const {
        self.base.states.images[index] = value;
    }

    int32_t text_at(const Slider& self, int32_t index) const {
        return self.base.states.texts[index];
    }

    void set_text_at(Slider& self, int32_t index, int32_t value) const {
        self.base.states.texts[index] = value;
    }

    int32_t sound_at(const Slider& self, int32_t index) const {
        return self.base.states.sounds[index];
    }

    void set_sound_at(Slider& self, int32_t index, int32_t value) const {
        self.base.states.sounds[index] = value;
    }

    void release_image(int32_t handle) const { image_release(handle); }

    void release_text(int32_t handle) const { text_release(handle); }

    void release_sound(int32_t handle) const { sound_release(handle); }

    void resize_images(Slider& self, int32_t old_count, int32_t count) const {
        self.base.states.images =
            ops::resize_handle_row(self.base.states.images, old_count, count, k_no_handle);
    }

    void resize_texts(Slider& self, int32_t old_count, int32_t count) const {
        self.base.states.texts =
            ops::resize_handle_row(self.base.states.texts, old_count, count, k_no_handle);
    }

    void resize_sounds(Slider& self, int32_t old_count, int32_t count) const {
        self.base.states.sounds =
            ops::resize_handle_row(self.base.states.sounds, old_count, count, k_no_handle);
    }
};

void slider_init(Slider* slider, const WindowOps* ops) {
    ops::slider_init(
        slider,
        ops,
        k_slider_default_range,
        k_slider_default_index,
        1,
        toolkit_slider_repeat_delay,
        3,
        button_state::unpressed,
        SliderInitAccess{}
    );
}

Slider* slider_create() {
    auto* s = static_cast<Slider*>(std::calloc(1, sizeof(Slider)));
    if (s == nullptr) {
        std::abort();
    }
    slider_init(s, &k_slider_ops);
    return s;
}

int32_t slider_range(const Slider* slider) {
    return ops::slider_range(slider, ScrollAccess{});
}

int32_t slider_index(const Slider* slider) {
    return ops::slider_index(slider, ScrollAccess{});
}

void slider_set_range(Slider* slider, int32_t range, bool keep_position) {
    if (range < 1) {
        range = 1;
    }
    const int32_t old_steps = slider->range - 1;
    slider->range = range;
    if (!keep_position) {
        return;
    }
    if (old_steps == 0) {
        const ScrollAccess access{};
        const bool reversed = ops::slider_reversed(&slider->base, access);
        slider_set_index(slider, reversed ? ops::slider_maximum(slider, access) : 0);
        return;
    }
    slider_set_index(slider, (old_steps / 2 + slider->index * (range - 1)) / old_steps);
}

void slider_set_index(Slider* slider, int32_t index) {
    ops::slider_set_index(slider, index, ScrollAccess{});
}

void slider_set_value(Slider* slider, int32_t index) {
    ops::slider_set_value(slider, index, ScrollAccess{});
}

void list_box_init(ListBox* list, const WindowOps* ops) {
    ops::list_box_init(list, ops, ScrollAccess{});
}

void list_box_set_highlight(ListBox* list, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (list->highlight > k_no_handle) {
        color_release(list->highlight);
    }
    list->highlight = color_create(r, g, b, a);
}

void list_box_set_focused_highlight(ListBox* list, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (list->focused_highlight > k_no_handle) {
        color_release(list->focused_highlight);
    }
    list->focused_highlight = color_create(r, g, b, a);
}

ListBox* list_box_create() {
    auto* list = static_cast<ListBox*>(std::calloc(1, sizeof(ListBox)));
    if (list == nullptr) {
        std::abort();
    }
    list_box_init(list, &k_list_box_ops);
    return list;
}

void list_box_add(ListBox* list, Window* item) {
    list_box_insert(list, item, -1);
}

void list_box_insert(ListBox* list, Window* item, int32_t position) {
    ops::list_box_insert(list, item, position, ScrollAccess{});
}

void list_box_remove(ListBox* list, Window* item) {
    ops::list_box_remove(list, item, ScrollAccess{});
}

void list_box_clear(ListBox* list) {
    ops::list_box_clear(list, ScrollAccess{});
}

void list_box_select(ListBox* list, int32_t index) {
    ops::list_box_select(list, index, ScrollAccess{});
}

int32_t list_box_selected(const ListBox* list) {
    return list->log_mode != 0 ? 0 : list->selected;
}

Window* list_box_item(ListBox* list, int32_t index) {
    return ops::list_box_item(list, index, ScrollAccess{});
}

int32_t list_box_index_of(ListBox* list, const Window* item) {
    Window* self = &list->base;
    const int32_t first = list_slider(self) != nullptr ? 1 : 0;
    for (int32_t i = first; i < self->children.count; ++i) {
        if (self->children.items[i] == item) {
            return i - first;
        }
    }
    return -1;
}

Window* list_box_find_text(ListBox* list, const char* text) {
    Window* self = &list->base;
    for (int32_t i = 0; i < self->children.count; ++i) {
        Window* child = self->children.items[i];
        if (child->ops->is_class(class_name::slider)) {
            continue;
        }
        const char* caption = child->ops->state_text(child, -1);
        if (caption != nullptr && text != nullptr && std::strcmp(text, caption) == 0) {
            return child;
        }
    }
    return nullptr;
}

void list_box_scroll(ListBox* list, int32_t delta) {
    if (delta == 0) {
        return;
    }
    list->top += delta;
    if (list->top < 0) {
        list->top = 0;
    }
    if (list->count < list->top + list->page) {
        list->top = list->count - list->page;
    }
    list_layout(&list->base);
}

void list_box_scroll_to_end(ListBox* list) {
    if (list->last != list->count - 1) {
        list_box_scroll(list, (list->count - list->page) - list->top);
    }
}

} // namespace oa::boneyards
