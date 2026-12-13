// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window base class: construction, the parent/child tree, geometry, per-state
// resources, message dispatch and the default slot bodies.
#include <cstdlib>
#include <cstring>

#include "list.hpp"
#include "ops_defaults.hpp"
#include "oa/boneyards/operations.hpp"
#include "oa/boneyards/routing.hpp"
#include "oa/boneyards/toolkit.hpp"

namespace oa::boneyards {
namespace {

/// Reads and writes a toolkit window, and calls the toolkit services. The
/// shared operations call these instead of taking a pointer to a member.
struct WindowAccess {
    int32_t x(const Window& self) const { return self.x; }

    int32_t y(const Window& self) const { return self.y; }

    int32_t width(const Window& self) const { return self.width; }

    int32_t height(const Window& self) const { return self.height; }

    void set_x(Window& self, int32_t value) const { self.x = value; }

    void set_y(Window& self, int32_t value) const { self.y = value; }

    void set_width(Window& self, int32_t value) const { self.width = value; }

    void set_height(Window& self, int32_t value) const { self.height = value; }

    Window* parent(const Window* self) const { return self->parent; }

    void set_parent(Window& self, Window* parent) const { self.parent = parent; }

    uint8_t shown(const Window* self) const { return self->visible; }

    void set_shown(Window& self, uint8_t value) const { self.visible = value; }

    char* name(const Window& self) const { return self.name; }

    void set_name(Window& self, char* value) const { self.name = value; }

    int32_t state(const Window& self) const { return self.states.current; }

    int32_t state(const WindowStates& self) const { return self.current; }

    int32_t state_count(const Window& self) const { return self.states.count; }

    int32_t state_count(const WindowStates& self) const { return self.count; }

    void set_state(Window& self, int32_t value) const { self.states.current = value; }

    void set_state(WindowStates& self, int32_t value) const { self.current = value; }

    void set_state_count(Window& self, int32_t value) const { self.states.count = value; }

    uint8_t focusable(const Window& self) const { return self.focusable; }

    void set_focusable(Window& self, uint8_t value) const { self.focusable = value; }

    uint8_t focused(const Window& self) const { return self.focused; }

    uint8_t keep_place(const Window& self) const { return self.keep_place; }

    void set_keep_place(Window& self, uint8_t value) const { self.keep_place = value; }

    int32_t cursor(const Window& self) const { return self.cursor; }

    void set_cursor_id(Window& self, int32_t value) const { self.cursor = value; }

    int32_t color(const Window& self) const { return self.color; }

    void set_color(Window& self, int32_t value) const { self.color = value; }

    int32_t font(const Window& self) const { return self.font; }

    void set_font(Window& self, int32_t value) const { self.font = value; }

    int32_t text_handle(const Window& self) const { return self.text_handle; }

    void set_text_handle(Window& self, int32_t value) const { self.text_handle = value; }

    uint8_t reserved(const Window& self) const { return self.reserved_after_text_handle; }

    void set_reserved(Window& self, uint8_t value) const {
        self.reserved_after_text_handle = value;
    }

    uint32_t created(const Window& self) const { return self.created; }

    void set_created(Window& self, uint32_t value) const { self.created = value; }

    void clear(Window& self) const { self = Window{}; }

    void set_ops(Window& self, const WindowOps* ops) const { self.ops = ops; }

    int32_t empty_handle() const { return k_no_handle; }

    int32_t child_count(const Window* self) const { return self->children.count; }

    Window* child_at(const Window* self, int32_t index) const {
        return self->children.items[index];
    }

    void remove_child_at(Window* self, int32_t index) const {
        list_remove_at(&self->children, index);
    }

    bool remove_child(Window* parent, Window* child) const {
        return list_remove(&parent->children, child);
    }

    void insert_child(Window* parent, Window* child, int32_t position) const {
        list_insert_unique(&parent->children, child, position);
    }

    void add_child(Window* parent, Window* child) const {
        list_add_unique(&parent->children, child);
    }

    void free_children(Window* self) const { list_free(&self->children); }

    int32_t image_at(const Window& self, int32_t index) const { return self.states.images[index]; }

    void set_image_at(Window& self, int32_t index, int32_t value) const {
        self.states.images[index] = value;
    }

    int32_t text_at(const Window& self, int32_t index) const { return self.states.texts[index]; }

    void set_text_at(Window& self, int32_t index, int32_t value) const {
        self.states.texts[index] = value;
    }

    int32_t sound_at(const Window& self, int32_t index) const { return self.states.sounds[index]; }

    void set_sound_at(Window& self, int32_t index, int32_t value) const {
        self.states.sounds[index] = value;
    }

    void release_image(int32_t handle) const { image_release(handle); }

    void add_image(int32_t handle) const { image_add_ref(handle); }

    void draw_image(int32_t x, int32_t y, int32_t width, int32_t height, int32_t image) const {
        image_draw(x, y, width, height, image);
    }

    void release_text(int32_t handle) const { text_release(handle); }

    int32_t create_text(const char* text, int32_t style) const { return text_create(text, style); }

    void release_sound(int32_t handle) const { sound_release(handle); }

    void play_sound(int32_t handle) const { sound_play(handle); }

    void resize_images(Window& self, int32_t old_count, int32_t count) const {
        self.states.images =
            ops::resize_handle_row(self.states.images, old_count, count, k_no_handle);
    }

    void resize_texts(Window& self, int32_t old_count, int32_t count) const {
        self.states.texts =
            ops::resize_handle_row(self.states.texts, old_count, count, k_no_handle);
    }

    void resize_sounds(Window& self, int32_t old_count, int32_t count) const {
        self.states.sounds =
            ops::resize_handle_row(self.states.sounds, old_count, count, k_no_handle);
    }

    void free_images(Window& self) const { std::free(self.states.images); }

    void free_texts(Window& self) const { std::free(self.states.texts); }

    void free_sounds(Window& self) const { std::free(self.states.sounds); }

    void clear_states(Window& self) const { self.states = WindowStates{}; }

    void release_color(int32_t handle) const { color_release(handle); }

    int32_t create_color(uint8_t r, uint8_t g, uint8_t b, uint8_t a) const {
        return color_create(r, g, b, a);
    }

    void fill_color(int32_t x, int32_t y, int32_t width, int32_t height, int32_t color) const {
        color_fill(x, y, width, height, color);
    }

    void release_font(int32_t handle) const { font_release(handle); }

    void add_font(int32_t handle) const { font_add_ref(handle); }

    int32_t load_font(const char* name) const { return font_load(name); }

    int32_t desktop_width() const { return services_desktop_width(); }

    int32_t desktop_height() const { return services_desktop_height(); }

    void desktop_add(Window* self) const { services_desktop_add(self); }

    void desktop_remove(Window* self) const { services_desktop_remove(self); }

    void desktop_raise(Window* self) const { services_desktop_raise(self); }

    void desktop_focus(Window* self) const { services_desktop_focus(self); }

    Window* captured() const { return services_desktop_captured(); }

    void release_capture() const { services_desktop_release_capture(); }

    void capture(Window* self) const { services_desktop_capture(self); }

    Window* hover() const { return services_desktop_hover(); }

    void set_hover(Window* self) const { services_desktop_set_hover(self); }

    bool key_is_down(int32_t key) const { return input_key_down(key); }

    void apply_cursor(int32_t cursor) const { cursor_set(cursor); }

    uint32_t next_serial() const;

    void refresh(Window* self) const { self->ops->refresh(self); }

    bool contains(Window* self, int32_t x, int32_t y) const {
        return self->ops->contains(self, x, y);
    }

    bool draw(Window* self) const { return self->ops->draw(self); }

    void on_bounds(Window* self) const { self->ops->on_bounds(self); }

    void on_destroy(Window* self) const { self->ops->on_destroy(self); }

    void destroy_slot(Window* self) const { self->ops->destroy(self); }

    Window* focus_target(Window* self, Window* from, bool backwards) const {
        return self->ops->focus_target(self, from, backwards);
    }

    void raise(Window* self) const { self->ops->raise(self); }

    bool is_class(Window* self, const char* name) const { return self->ops->is_class(name); }

    Window* child_hit(Window* self, int32_t x, int32_t y) const {
        return self->ops->child_at(self, x, y);
    }

    bool key_down(Window* self, const Message* msg) const { return self->ops->key_down(self, msg); }

    bool key_up(Window* self, const Message* msg) const { return self->ops->key_up(self, msg); }

    bool mouse_move(Window* self, const Message* msg) const {
        return self->ops->mouse_move(self, msg);
    }

    void pulse(Window* self) const { self->ops->pulse(self); }

    bool on_reserved_2(Window* self) const { return self->ops->on_reserved_2(self); }

    bool on_reserved_3(Window* self) const { return self->ops->on_reserved_3(self); }

    bool focus_gained(Window* self) const { return self->ops->focus_gained(self); }

    bool focus_lost(Window* self) const { return self->ops->focus_lost(self); }

    bool left_down(Window* self, const Message* msg) const {
        return self->ops->left_down(self, msg);
    }

    bool left_up(Window* self, const Message* msg) const { return self->ops->left_up(self, msg); }

    bool left_double(Window* self, const Message* msg) const {
        return self->ops->left_double(self, msg);
    }

    bool right_down(Window* self, const Message* msg) const {
        return self->ops->right_down(self, msg);
    }

    bool right_up(Window* self, const Message* msg) const { return self->ops->right_up(self, msg); }

    bool right_double(Window* self, const Message* msg) const {
        return self->ops->right_double(self, msg);
    }

    bool middle_down(Window* self, const Message* msg) const {
        return self->ops->middle_down(self, msg);
    }

    bool middle_up(Window* self, const Message* msg) const {
        return self->ops->middle_up(self, msg);
    }

    bool middle_double(Window* self, const Message* msg) const {
        return self->ops->middle_double(self, msg);
    }

    bool wheel(Window* self, const Message* msg) const { return self->ops->wheel(self, msg); }

    int32_t message_code(const Message* msg) const { return static_cast<int32_t>(msg->code); }

    int32_t message_key(const Message* msg) const { return msg->key; }

    int32_t message_x(const Message* msg) const { return msg->x; }

    int32_t message_y(const Message* msg) const { return msg->y; }

    uint32_t message_buttons(const Message* msg) const { return msg->buttons; }

    Message blank_message(int32_t code) const {
        Message msg{};
        msg.code = static_cast<MessageCode>(code);
        return msg;
    }

    const Message* null_message() const { return nullptr; }

    void deliver_notify(
        Window* parent, Window* source, int32_t code, int32_t value, const Message* msg
    ) const {
        Notify notify{static_cast<NotifyCode>(code), source, value, msg};
        parent->ops->on_notify(parent, &notify);
    }
};

constexpr int32_t k_default_state_count = 2;
constexpr int32_t k_state_normal = 1;

// Base state names ("Disabled", "Normal").
const char* const k_base_state_names[] = {"Disabled", "Normal"};

bool state_in_range(const Window* self, int32_t state) {
    return state >= 0 && state < self->states.count;
}

} // namespace

bool names_equal(const char* a, const char* b) {
    return ops::names_equal(a, b);
}

namespace detail {

// Destroy-time teardown shared by the plain Window's destroy handler.
void window_plain_destroy(Window* self) {
    window_release(self);
    std::free(self);
}

const char* window_plain_state_text(Window* self, int32_t state) {
    if (state == -1) {
        state = self->states.current;
    }
    // A state outside the window's states reads as "".
    if (!state_in_range(self, state)) {
        return "";
    }
    return text_get(self->states.texts[state]);
}

int32_t window_plain_state_index(Window* self, const char* state_name) {
    return ops::window_plain_state_index(self, state_name, k_base_state_names, 2, WindowAccess{});
}

const char* window_plain_state_name(Window* self, int32_t state) {
    return ops::window_plain_state_name(self, state, k_base_state_names, 2, WindowAccess{});
}

bool window_plain_is_class(const char* name) {
    return ops::is_class_named(name, class_name::window);
}

int32_t window_plain_bind_images(
    Window* self, const char* file, const char* sequence, int32_t first, int32_t key
) {
    WindowStates& s = self->states;
    if (file == nullptr || file[0] == '\0') {
        for (int32_t i = 0; i < s.count; ++i) {
            if (s.images[i] >= 0) {
                image_release(s.images[i]);
            }
            s.images[i] = k_no_handle;
        }
        return first;
    }
    if (sequence == nullptr) {
        return first;
    }
    for (int32_t i = 0; i < s.count; ++i) {
        if (s.images[i] >= 0) {
            image_release(s.images[i]);
        }
        s.images[i] = image_load(file, sequence, first, key);
        ++first;
    }
    return first;
}

int32_t window_plain_type_code() {
    return 0;
}

void noop_window(Window*) {
}

void noop_notify(Window*, const Notify*) {
}

bool false_window(Window*) {
    return false;
}

bool window_plain_draw(Window* self) {
    return ops::window_plain_draw(self);
}

bool false_message(Window*, const Message*) {
    return false;
}

void noop_caption(Window*, const char*, int32_t) {
}

void gadget_raise(Window* self) {
    if (self->parent != nullptr) {
        self->parent->ops->raise(self->parent);
        return;
    }
    services_desktop_raise(self);
}

bool window_plain_focus_gained(Window* self) {
    self->focused = 1;
    self->ops->raise(self);
    return true;
}

bool window_plain_focus_lost(Window* self) {
    self->focused = 0;
    return true;
}

// Unnumbered Tab stops sort by this. A raise moves a window in its parent's
// list and does not change the number; window_move_child_last does. 0 is
// unused, including after the counter wraps.
uint32_t next_window_serial() {
    static uint32_t serial = 0;
    ++serial;
    if (serial == 0)
        ++serial;
    return serial;
}

} // namespace detail

namespace {

uint32_t WindowAccess::next_serial() const {
    return detail::next_window_serial();
}

ops::DispatchCodes toolkit_dispatch_codes() {
    return {
        static_cast<int32_t>(MessageCode::draw),
        static_cast<int32_t>(MessageCode::reserved_2),
        static_cast<int32_t>(MessageCode::reserved_3),
        static_cast<int32_t>(MessageCode::focus_gained),
        static_cast<int32_t>(MessageCode::focus_lost),
        static_cast<int32_t>(MessageCode::key_down),
        static_cast<int32_t>(MessageCode::key_up),
        static_cast<int32_t>(MessageCode::mouse_move),
        static_cast<int32_t>(MessageCode::left_down),
        static_cast<int32_t>(MessageCode::left_up),
        static_cast<int32_t>(MessageCode::left_double),
        static_cast<int32_t>(MessageCode::right_down),
        static_cast<int32_t>(MessageCode::right_up),
        static_cast<int32_t>(MessageCode::right_double),
        static_cast<int32_t>(MessageCode::middle_down),
        static_cast<int32_t>(MessageCode::middle_up),
        static_cast<int32_t>(MessageCode::middle_double),
        static_cast<int32_t>(MessageCode::wheel),
    };
}

} // namespace

constinit const WindowOps k_window_ops = detail::plain_window_ops();

void window_init(Window* self, const WindowOps* ops) {
    ops::window_init(self, ops, k_default_state_count, k_state_normal, WindowAccess{});
}

void window_release(Window* self) {
    ops::window_release(self, WindowAccess{});
}

Window* window_create_plain() {
    auto* window = static_cast<Window*>(std::malloc(sizeof(Window)));
    if (window == nullptr) {
        std::abort();
    }
    window_init(window, &k_window_ops);
    return window;
}

void window_destroy(Window* self) {
    ops::window_destroy(self, WindowAccess{});
}

void window_create(
    Window* self,
    const char* name,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    Window* parent,
    bool visible
) {
    ops::window_create(self, name, x, y, width, height, parent, visible, WindowAccess{});
}

void window_set_bounds(
    Window* self, int32_t x, int32_t y, int32_t width, int32_t height, Window* parent, bool visible
) {
    ops::window_set_bounds(self, x, y, width, height, parent, visible, WindowAccess{});
}

void window_set_width(Window* self, int32_t width) {
    ops::window_set_width(self, width, WindowAccess{});
}

void window_set_height(Window* self, int32_t height) {
    ops::window_set_height(self, height, WindowAccess{});
}

void window_set_size(Window* self, int32_t width, int32_t height) {
    ops::window_set_size(self, width, height, WindowAccess{});
}

void window_set_rect(Window* self, const Rect32& rect) {
    ops::window_set_rect(
        self, rect.x1, rect.y1, rect.x2, rect.y2, toolkit_rect_span, WindowAccess{}
    );
}

void window_set_name(Window* self, const char* name) {
    ops::window_set_name(self, name, WindowAccess{});
}

void window_set_parent(Window* self, Window* parent, int32_t position) {
    ops::window_set_parent(self, parent, position, WindowAccess{});
}

void window_set_state(Window* self, int32_t state) {
    ops::window_set_state(self, state, WindowAccess{});
}

void window_set_state_count(Window* self, int32_t count) {
    ops::window_set_state_count(self, count, WindowAccess{});
}

void window_set_state_image(Window* self, int32_t state, Handle image) {
    ops::window_set_state_image(self, state, image, WindowAccess{});
}

void window_set_state_text(Window* self, int32_t state, const char* text, int32_t style) {
    ops::window_set_state_text(self, state, text, style, WindowAccess{});
}

void window_set_state_sound(Window* self, int32_t state, Handle sound) {
    ops::window_set_state_sound(self, state, sound, WindowAccess{});
}

void window_set_font_handle(Window* self, Handle font) {
    ops::window_set_font_handle(self, font, WindowAccess{});
}

void window_set_font(Window* self, const char* name) {
    ops::window_set_font(self, name, WindowAccess{});
}

void window_set_color(Window* self, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    ops::window_set_color(self, r, g, b, a, WindowAccess{});
}

void window_move_to(Window* self, int32_t x, int32_t y) {
    ops::window_move_to(self, x, y, toolkit_desktop_margin, WindowAccess{});
}

void window_move_by(Window* self, int32_t dx, int32_t dy) {
    ops::window_move_by(self, dx, dy, toolkit_desktop_margin, WindowAccess{});
}

bool window_is_shown(const Window* self) {
    return ops::window_is_shown(self, WindowAccess{});
}

bool window_is_named(const Window* self, const char* name) {
    return ops::window_is_named(self, name, WindowAccess{});
}

Window* window_find_named(Window* self, const char* name, const char* class_filter) {
    return ops::window_find_named(self, name, class_filter, WindowAccess{});
}

Window* window_hit_test(Window* self, int32_t x, int32_t y) {
    return ops::window_hit_test(self, x, y, WindowAccess{});
}

bool window_dispatch(Window* self, const Message* msg) {
    return ops::window_dispatch(self, msg, toolkit_dispatch_codes(), WindowAccess{});
}

bool window_send(Window* self, MessageCode code) {
    return ops::window_send(
        self, static_cast<int32_t>(code), toolkit_dispatch_codes(), WindowAccess{}
    );
}

void window_draw_children(Window* self) {
    ops::window_draw_children(self, toolkit_dispatch_codes(), WindowAccess{});
}

bool window_draw_background(Window* self) {
    return ops::window_draw_background(self, toolkit_dispatch_codes(), WindowAccess{});
}

Window* window_default_focus_target(Window* self, Window* from, bool backwards) {
    return ops::window_default_focus_target(
        self, from, backwards, ops::ParentAsk::same_direction, WindowAccess{}
    );
}

void window_keep_place(Window* window) {
    ops::window_keep_place(window, WindowAccess{});
}

void window_move_child_last(Window* parent, Window* child) {
    ops::window_move_child_last(parent, child, WindowAccess{});
}

void window_default_raise(Window* self) {
    ops::window_default_raise(self, WindowAccess{});
}

bool window_default_contains(Window* self, int32_t x, int32_t y) {
    return ops::window_default_contains(self, x, y, WindowAccess{});
}

Window* window_default_child_at(Window* self, int32_t x, int32_t y) {
    return ops::window_default_child_at(self, x, y, WindowAccess{});
}

bool window_default_key_down(Window* self, const Message* msg) {
    return ops::window_default_key_down(self, msg, toolkit_keys(), WindowAccess{});
}

bool window_default_key_up(Window* self, const Message* msg) {
    return ops::window_default_key_up(self, msg, WindowAccess{});
}

bool window_default_mouse_move(Window* self, const Message* msg) {
    return ops::window_default_mouse_move(self, msg, WindowAccess{});
}

void window_play_sound(Window* self, int32_t index) {
    ops::window_play_sound(self, index, WindowAccess{});
}

void window_pulse_tree(Window* self) {
    ops::window_pulse_tree(self, WindowAccess{});
}

void window_notify_parent(Window* self, NotifyCode code, int32_t value) {
    ops::window_notify_parent(self, static_cast<int32_t>(code), value, WindowAccess{});
}

} // namespace oa::boneyards
