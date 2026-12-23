// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Instantiates the shared operations over packed records. Parent, name and
// children are 32-bit slots. Integers past the window are not aligned. The
// navigation key codes are one above the toolkit's, Backspace is 8 and Tab is
// 9, the rectangle span is 0, the slider repeat delay is 30, pressed states
// are {1, 3} with release state 4, and a typed character is stored as one
// byte. The edit box, the button activation and the focus fallback are
// checked against reference cases.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <type_traits>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "oa/test/check.hpp"
#include "oa/boneyards/controls.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "control_cases.hpp"
#include "draw_cases.hpp"
#include "edit_cases.hpp"
#include "scroll_cases.hpp"
#include "oa/kingdoms/core/ui.hpp"

using namespace oa::boneyards;
using namespace oa::kingdoms;

namespace {

void check(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++oa::test::failed_checks();
    }
}

// What the fake access was asked to do, in order.
enum class Ev : uint8_t {
    slot,
    release_image,
    add_image,
    draw_image,
    release_text,
    release_sound,
    play_sound,
    release_font,
    add_font,
    release_color,
    fill_color,
    notify,
    beep,
    insert_key,
    insert_char,
    delete_char,
    measure,
    focus,
    cursor,
    release_capture,
    capture,
    desktop_focus,
    raise,
    activate,
    move_end,
    move_home,
    move_left,
    move_right,
    move_word_left,
    move_word_right,
    erase_selection,
    erase_char,
    notify_changed,
    composing,
};

// Slot numbers logged by Ev::slot, in the order of ops::DispatchCodes.
constexpr int32_t k_slot_draw = 0;
constexpr int32_t k_slot_key_down = 5;
constexpr int32_t k_slot_key_up = 6;
constexpr int32_t k_slot_mouse_move = 7;
constexpr int32_t k_slot_wheel = 17;

struct Event {
    Ev kind{};
    int32_t a{};
    int32_t b{};
    int32_t c{};
};

Event g_log[96];
int32_t g_log_count = 0;

void log_event(Ev kind, int32_t a = 0, int32_t b = 0, int32_t c = 0) {
    if (g_log_count < 96) {
        g_log[g_log_count++] = Event{kind, a, b, c};
    }
}

void clear_log() {
    g_log_count = 0;
}

int32_t count_of(Ev kind) {
    int32_t count = 0;
    for (int32_t i = 0; i < g_log_count; ++i) {
        if (g_log[i].kind == kind) {
            ++count;
        }
    }
    return count;
}

// The first logged event of a kind, or an event of kind slot with a = -1.
Event first_of(Ev kind) {
    for (int32_t i = 0; i < g_log_count; ++i) {
        if (g_log[i].kind == kind) {
            return g_log[i];
        }
    }
    return Event{Ev::slot, -1, 0, 0};
}

bool slot_logged(int32_t slot) {
    for (int32_t i = 0; i < g_log_count; ++i) {
        if (g_log[i].kind == Ev::slot && g_log[i].a == slot) {
            return true;
        }
    }
    return false;
}

struct Bag {
    const KingdomsWindow* key = nullptr;
    uint32_t id = 0;
    char* name = nullptr;
    int32_t* images = nullptr;
    int32_t* texts = nullptr;
    int32_t* sounds = nullptr;
    KingdomsWindow* children[8] = {};
    int32_t child_count = 0;
};

Bag g_bags[32];
uint32_t g_next_id = 1;

// Forgets every record: stack records of an earlier check may share an address.
void reset_bags() {
    for (Bag& bag : g_bags) {
        std::free(bag.name);
        std::free(bag.images);
        std::free(bag.texts);
        std::free(bag.sounds);
        bag = Bag{};
    }
}

Bag& bag_of(const KingdomsWindow* window) {
    for (Bag& bag : g_bags) {
        if (bag.key == window) {
            return bag;
        }
    }
    for (Bag& bag : g_bags) {
        if (bag.key == nullptr) {
            bag.key = window;
            bag.id = g_next_id++;
            return bag;
        }
    }
    std::abort();
}

template <class R>
auto& window_of(R& self) {
    using T = std::remove_cv_t<R>;
    if constexpr (std::is_same_v<T, KingdomsWindow>) {
        return self;
    } else if constexpr (std::is_same_v<T, KingdomsIWnd>) {
        return self.window.window;
    } else {
        return self.window;
    }
}

template <class R>
int32_t id_of(const R* self) {
    return self == nullptr ? 0 : static_cast<int32_t>(bag_of(&window_of(*self)).id);
}

// Gives a record a state row of `count` handles, each slot as given.
template <class R>
void give_rows(R& self, int32_t count, int32_t image, int32_t text, int32_t sound) {
    Bag& bag = bag_of(&window_of(self));
    bag.images = ops::resize_handle_row(bag.images, 0, count, image);
    bag.texts = ops::resize_handle_row(bag.texts, 0, count, text);
    bag.sounds = ops::resize_handle_row(bag.sounds, 0, count, sound);
    window_of(self).state_count = count;
}

// Links a child under a parent without the operations, for a fixture.
template <class R, class P>
void link(R& child, P& parent) {
    Bag& bag = bag_of(&window_of(parent));
    bag.children[bag.child_count++] = &window_of(child);
    window_of(child).parent = bag.id;
}

struct KgMessage {
    int32_t code = 0;
    int32_t key = 0;
    int32_t x = 0;
    int32_t y = 0;
    uint32_t buttons = 0;
};

// Behaviour of the fake access that a check sets.
void* g_captured = nullptr;
void* g_focus_answer = nullptr;
int32_t g_keys_down[2] = {-1, -1};
int32_t g_key_queries = 0;
bool g_slot_answer = true;
char g_box_text[128];
bool g_delete_widens = false;

// A record whose colour is this answers a focus request with itself.
constexpr int32_t k_takes_focus = 99;

struct KgAccess {
    template <class R>
    int32_t x(const R& self) const {
        return window_of(self).left;
    }

    template <class R>
    int32_t y(const R& self) const {
        return window_of(self).top;
    }

    template <class R>
    int32_t width(const R& self) const {
        return window_of(self).width;
    }

    template <class R>
    int32_t height(const R& self) const {
        return window_of(self).height;
    }

    template <class R>
    void set_x(R& self, int32_t value) const {
        window_of(self).left = value;
    }

    template <class R>
    void set_y(R& self, int32_t value) const {
        window_of(self).top = value;
    }

    template <class R>
    void set_width(R& self, int32_t value) const {
        window_of(self).width = value;
    }

    template <class R>
    void set_height(R& self, int32_t value) const {
        window_of(self).height = value;
    }

    template <class R>
    R* parent(const R* self) const {
        const uint32_t id = window_of(*self).parent;
        if (id == 0) {
            return nullptr;
        }
        for (Bag& bag : g_bags) {
            if (bag.id == id) {
                return reinterpret_cast<R*>(const_cast<KingdomsWindow*>(bag.key));
            }
        }
        return nullptr;
    }

    template <class R>
    void set_parent(R& self, R* parent) const {
        window_of(self).parent = parent == nullptr ? 0 : bag_of(&window_of(*parent)).id;
    }

    template <class R>
    uint8_t shown(const R* self) const {
        return window_of(*self).enabled;
    }

    template <class R>
    void set_shown(R& self, uint8_t value) const {
        window_of(self).enabled = value;
    }

    template <class R>
    char* name(const R& self) const {
        const uint32_t id = window_of(self).name;
        if (id == 0) {
            return nullptr;
        }
        for (const Bag& bag : g_bags) {
            if (bag.id == id) {
                return bag.name;
            }
        }
        return nullptr;
    }

    template <class R>
    void set_name(R& self, char* value) const {
        Bag& bag = bag_of(&window_of(self));
        bag.name = value;
        window_of(self).name = value == nullptr ? 0 : bag.id;
    }

    template <class R>
    int32_t state(const R& self) const {
        return window_of(self).state_index;
    }

    template <class R>
    int32_t state_count(const R& self) const {
        return window_of(self).state_count;
    }

    template <class R>
    void set_state(R& self, int32_t value) const {
        window_of(self).state_index = value;
    }

    template <class R>
    void set_state_count(R& self, int32_t value) const {
        window_of(self).state_count = value;
    }

    // The focus fallback reads the hit byte.
    template <class R>
    uint8_t focusable(const R& self) const {
        return window_of(self).hittable;
    }

    template <class R>
    void set_focusable(R& self, uint8_t value) const {
        window_of(self).hittable = value;
    }

    template <class R>
    uint8_t focused(const R& self) const {
        return window_of(self).active;
    }

    template <class R>
    uint8_t keep_place(const R& self) const {
        return window_of(self).close;
    }

    template <class R>
    void set_keep_place(R& self, uint8_t value) const {
        window_of(self).close = value;
    }

    template <class R>
    int32_t cursor(const R& self) const {
        return window_of(self).cursor_id;
    }

    template <class R>
    void set_cursor_id(R& self, int32_t value) const {
        window_of(self).cursor_id = value;
    }

    template <class R>
    int32_t color(const R& self) const {
        return window_of(self).brush_id;
    }

    template <class R>
    void set_color(R& self, int32_t value) const {
        window_of(self).brush_id = value;
    }

    template <class R>
    int32_t font(const R& self) const {
        return window_of(self).font_id;
    }

    template <class R>
    void set_font(R& self, int32_t value) const {
        window_of(self).font_id = value;
    }

    template <class R>
    int32_t text_handle(const R& self) const {
        return window_of(self).help_text;
    }

    template <class R>
    void set_text_handle(R& self, int32_t value) const {
        window_of(self).help_text = value;
    }

    template <class R>
    uint8_t reserved(const R& self) const {
        return window_of(self).write_children;
    }

    template <class R>
    void set_reserved(R& self, uint8_t value) const {
        window_of(self).write_children = value;
    }

    template <class R>
    uint32_t created(const R& self) const {
        return window_of(self).calls;
    }

    template <class R>
    void set_created(R& self, uint32_t value) const {
        window_of(self).calls = value;
    }

    template <class R>
    void clear(R& self) const {
        std::memset(&self, 0, sizeof(R));
    }

    template <class R, class Ops>
    void set_ops(R&, const Ops*) const {}

    int32_t empty_handle() const { return -1; }

    uint32_t next_serial() const { return 1; }

    template <class R>
    int32_t child_count(const R* self) const {
        return bag_of(&window_of(*self)).child_count;
    }

    template <class R>
    R* child_at(const R* self, int32_t index) const {
        return reinterpret_cast<R*>(bag_of(&window_of(*self)).children[index]);
    }

    template <class R>
    void remove_child_at(R* self, int32_t index) const {
        Bag& bag = bag_of(&window_of(*self));
        if (index < 0 || index >= bag.child_count) {
            return;
        }
        for (int32_t i = index; i < bag.child_count - 1; ++i) {
            bag.children[i] = bag.children[i + 1];
        }
        --bag.child_count;
    }

    template <class R>
    bool remove_child(R* parent, R* child) const {
        Bag& bag = bag_of(&window_of(*parent));
        for (int32_t i = 0; i < bag.child_count; ++i) {
            if (bag.children[i] == &window_of(*child)) {
                remove_child_at(parent, i);
                return true;
            }
        }
        return false;
    }

    template <class R>
    void insert_child(R* parent, R* child, int32_t position) const {
        Bag& bag = bag_of(&window_of(*parent));
        if (bag.child_count >= 8) {
            return;
        }
        if (position < 0 || position > bag.child_count) {
            position = bag.child_count;
        }
        for (int32_t i = bag.child_count; i > position; --i) {
            bag.children[i] = bag.children[i - 1];
        }
        bag.children[position] = &window_of(*child);
        ++bag.child_count;
        window_of(*parent).children_begin = bag.id;
    }

    template <class R>
    void add_child(R* parent, R* child) const {
        insert_child(parent, child, bag_of(&window_of(*parent)).child_count);
    }

    template <class R>
    void free_children(R* self) const {
        bag_of(&window_of(*self)).child_count = 0;
    }

    template <class R>
    int32_t image_at(const R& self, int32_t index) const {
        int32_t* row = bag_of(&window_of(self)).images;
        return row == nullptr ? -1 : row[index];
    }

    template <class R>
    void set_image_at(R& self, int32_t index, int32_t value) const {
        bag_of(&window_of(self)).images[index] = value;
    }

    template <class R>
    int32_t text_at(const R& self, int32_t index) const {
        int32_t* row = bag_of(&window_of(self)).texts;
        return row == nullptr ? -1 : row[index];
    }

    template <class R>
    void set_text_at(R& self, int32_t index, int32_t value) const {
        bag_of(&window_of(self)).texts[index] = value;
    }

    template <class R>
    int32_t sound_at(const R& self, int32_t index) const {
        int32_t* row = bag_of(&window_of(self)).sounds;
        return row == nullptr ? -1 : row[index];
    }

    template <class R>
    void set_sound_at(R& self, int32_t index, int32_t value) const {
        bag_of(&window_of(self)).sounds[index] = value;
    }

    void release_image(int32_t handle) const { log_event(Ev::release_image, handle); }

    void add_image(int32_t handle) const { log_event(Ev::add_image, handle); }

    void draw_image(int32_t x, int32_t, int32_t, int32_t, int32_t image) const {
        log_event(Ev::draw_image, x, image);
    }

    void release_text(int32_t handle) const { log_event(Ev::release_text, handle); }

    int32_t create_text(const char*, int32_t) const { return 8; }

    void release_sound(int32_t handle) const { log_event(Ev::release_sound, handle); }

    void play_sound(int32_t handle) const { log_event(Ev::play_sound, handle); }

    template <class R>
    void resize_images(R& self, int32_t old_count, int32_t count) const {
        Bag& bag = bag_of(&window_of(self));
        bag.images = ops::resize_handle_row(bag.images, old_count, count, -1);
        window_of(self).frame_begin = bag.id;
    }

    template <class R>
    void resize_texts(R& self, int32_t old_count, int32_t count) const {
        Bag& bag = bag_of(&window_of(self));
        bag.texts = ops::resize_handle_row(bag.texts, old_count, count, -1);
        window_of(self).text_begin = bag.id;
    }

    template <class R>
    void resize_sounds(R& self, int32_t old_count, int32_t count) const {
        Bag& bag = bag_of(&window_of(self));
        bag.sounds = ops::resize_handle_row(bag.sounds, old_count, count, -1);
        window_of(self).sound_begin = bag.id;
    }

    template <class R>
    void free_images(R& self) const {
        Bag& bag = bag_of(&window_of(self));
        std::free(bag.images);
        bag.images = nullptr;
    }

    template <class R>
    void free_texts(R& self) const {
        Bag& bag = bag_of(&window_of(self));
        std::free(bag.texts);
        bag.texts = nullptr;
    }

    template <class R>
    void free_sounds(R& self) const {
        Bag& bag = bag_of(&window_of(self));
        std::free(bag.sounds);
        bag.sounds = nullptr;
    }

    template <class R>
    void clear_states(R& self) const {
        window_of(self).state_index = 0;
        window_of(self).state_count = 0;
    }

    void release_color(int32_t handle) const { log_event(Ev::release_color, handle); }

    int32_t create_color(uint8_t, uint8_t, uint8_t, uint8_t) const { return 4; }

    void fill_color(int32_t x, int32_t, int32_t, int32_t, int32_t color) const {
        log_event(Ev::fill_color, x, color);
    }

    void release_font(int32_t handle) const { log_event(Ev::release_font, handle); }

    void add_font(int32_t handle) const { log_event(Ev::add_font, handle); }

    int32_t load_font(const char*) const { return 6; }

    int32_t desktop_width() const { return 640; }

    int32_t desktop_height() const { return 480; }

    template <class R>
    void desktop_add(R*) const {}

    template <class R>
    void desktop_remove(R*) const {}

    template <class R>
    void desktop_raise(R*) const {}

    template <class R>
    void desktop_focus(R* self) const {
        log_event(Ev::desktop_focus, id_of(self));
    }

    // A null argument does not name a record type, so it cannot use the template.
    void desktop_focus(std::nullptr_t) const { log_event(Ev::desktop_focus, 0); }

    // Compared with every record pointer the operations destroy.
    void* captured() const { return g_captured; }

    void release_capture() const { log_event(Ev::release_capture); }

    template <class R>
    void capture(R* self) const {
        log_event(Ev::capture, id_of(self));
    }

    void* hover() const { return nullptr; }

    template <class R>
    void set_hover(R*) const {}

    void set_hover(std::nullptr_t) const {}

    bool key_is_down(int32_t key) const {
        ++g_key_queries;
        return key == g_keys_down[0] || key == g_keys_down[1];
    }

    void apply_cursor(int32_t cursor) const { log_event(Ev::cursor, cursor); }

    template <class R>
    void refresh(R*) const {}

    template <class R>
    bool contains(R* self, int32_t px, int32_t py) const {
        return contains_rect(*self, px, py, *this);
    }

    template <class R>
    bool draw(R* self) const {
        log_event(Ev::slot, k_slot_draw, id_of(self));
        return g_slot_answer;
    }

    template <class R>
    void on_bounds(R*) const {}

    template <class R>
    void on_destroy(R*) const {}

    template <class R>
    void destroy_slot(R* self) const {
        ops::window_release(self, *this);
    }

    template <class R>
    R* focus_target(R* self, R* from, bool backwards) const {
        log_event(Ev::focus, id_of(self), id_of(from), backwards ? 1 : 0);
        if (window_of(*self).brush_id == k_takes_focus) {
            return self;
        }
        return static_cast<R*>(g_focus_answer);
    }

    template <class R>
    void raise(R* self) const {
        log_event(Ev::raise, id_of(self));
    }

    template <class R>
    bool is_class(R*, const char* name) const {
        return std::strcmp(name, "Window") == 0;
    }

    template <class R>
    R* child_hit(R*, int32_t, int32_t) const {
        return nullptr;
    }

    template <class R, class Msg>
    bool key_down(R* self, const Msg*) const {
        log_event(Ev::slot, k_slot_key_down, id_of(self));
        return g_slot_answer;
    }

    template <class R, class Msg>
    bool key_up(R* self, const Msg*) const {
        log_event(Ev::slot, k_slot_key_up, id_of(self));
        return g_slot_answer;
    }

    template <class R, class Msg>
    bool mouse_move(R* self, const Msg*) const {
        log_event(Ev::slot, k_slot_mouse_move, id_of(self));
        return g_slot_answer;
    }

    template <class R>
    void pulse(R*) const {}

    template <class R>
    bool on_reserved_2(R*) const {
        log_event(Ev::slot, 1);
        return g_slot_answer;
    }

    template <class R>
    bool on_reserved_3(R*) const {
        log_event(Ev::slot, 2);
        return g_slot_answer;
    }

    template <class R>
    bool focus_gained(R*) const {
        log_event(Ev::slot, 3);
        return g_slot_answer;
    }

    template <class R>
    bool focus_lost(R*) const {
        log_event(Ev::slot, 4);
        return g_slot_answer;
    }

    template <class R, class Msg>
    bool left_down(R*, const Msg*) const {
        log_event(Ev::slot, 8);
        return g_slot_answer;
    }

    template <class R, class Msg>
    bool left_up(R*, const Msg*) const {
        log_event(Ev::slot, 9);
        return g_slot_answer;
    }

    template <class R, class Msg>
    bool left_double(R*, const Msg*) const {
        log_event(Ev::slot, 10);
        return g_slot_answer;
    }

    template <class R, class Msg>
    bool right_down(R*, const Msg*) const {
        log_event(Ev::slot, 11);
        return g_slot_answer;
    }

    template <class R, class Msg>
    bool right_up(R*, const Msg*) const {
        log_event(Ev::slot, 12);
        return g_slot_answer;
    }

    template <class R, class Msg>
    bool right_double(R*, const Msg*) const {
        log_event(Ev::slot, 13);
        return g_slot_answer;
    }

    template <class R, class Msg>
    bool middle_down(R*, const Msg*) const {
        log_event(Ev::slot, 14);
        return g_slot_answer;
    }

    template <class R, class Msg>
    bool middle_up(R*, const Msg*) const {
        log_event(Ev::slot, 15);
        return g_slot_answer;
    }

    template <class R, class Msg>
    bool middle_double(R*, const Msg*) const {
        log_event(Ev::slot, 16);
        return g_slot_answer;
    }

    template <class R, class Msg>
    bool wheel(R*, const Msg*) const {
        log_event(Ev::slot, k_slot_wheel);
        return g_slot_answer;
    }

    template <class Msg>
    int32_t message_code(const Msg* msg) const {
        return msg->code;
    }

    template <class Msg>
    int32_t message_key(const Msg* msg) const {
        return msg->key;
    }

    template <class Msg>
    int32_t message_x(const Msg* msg) const {
        return msg->x;
    }

    template <class Msg>
    int32_t message_y(const Msg* msg) const {
        return msg->y;
    }

    template <class Msg>
    uint32_t message_buttons(const Msg* msg) const {
        return msg->buttons;
    }

    KgMessage blank_message(int32_t code) const {
        KgMessage msg;
        msg.code = code;
        return msg;
    }

    const KgMessage* null_message() const { return nullptr; }

    template <class R, class Msg>
    void deliver_notify(R* parent, R*, int32_t code, int32_t value, const Msg*) const {
        log_event(Ev::notify, id_of(parent), code, value);
    }

    template <class R>
    void activate(R* self) const {
        log_event(Ev::activate, id_of(self));
    }

    template <class Ops>
    void init_window(KingdomsSlider* self, const Ops* ops) const {
        ops::window_init(&self->window, ops, 2, 1, *this);
    }

    void set_range(KingdomsSlider& self, int32_t value) const { self.maximum = value; }

    void set_index(KingdomsSlider& self, int32_t value) const { self.value = value; }

    void set_page_step(KingdomsSlider& self, int32_t value) const { self.step = value; }

    void set_repeat_delay(KingdomsSlider& self, int32_t value) const { self.repeat_delay = value; }

    int32_t slider_index(KingdomsSlider* self) const { return self->value; }

    int32_t page_step(KingdomsSlider* self) const { return self->step; }

    void set_slider_value(KingdomsSlider* self, int32_t value) const { self->value = value; }

    int32_t log_mode(KingdomsListBox* self) const { return self->rows_at_bottom; }

    int32_t list_top(KingdomsListBox* self) const { return self->first_visible; }

    int32_t list_selected(KingdomsListBox* self) const { return self->selection; }

    int32_t list_count(KingdomsListBox* self) const { return self->item_count; }

    int32_t list_last(KingdomsListBox* self) const { return self->last_visible; }

    int32_t list_page(KingdomsListBox* self) const { return self->item_limit; }

    void list_scroll(KingdomsListBox* self, int32_t delta) const { self->first_visible += delta; }

    void list_scroll_to_end(KingdomsListBox* self) const { self->first_visible = 100; }

    void list_select(KingdomsListBox* self, int32_t index) const { self->selection = index; }

    // The single edit's rules here hold no composition, so this is never asked.
    bool is_composing(KingdomsSingleEdit*) const {
        log_event(Ev::composing);
        return false;
    }

    bool is_composing(KingdomsEditBox*) const { return false; }

    // A typed character is a code from 0x20 through 0x100.
    bool character_taken(int32_t key) const { return key > 0x1f && key < 0x101; }

    bool selected(KingdomsSingleEdit* self) const {
        return self->selection_start != self->selection_end;
    }

    void erase_selection(KingdomsSingleEdit* self) const {
        log_event(Ev::erase_selection);
        self->selection_start = self->selection_end;
    }

    void insert_char(KingdomsSingleEdit* self, int32_t key) const {
        const EncodedKey encoded = encode_key_byte(key);
        log_event(Ev::insert_char, encoded.count, static_cast<uint8_t>(encoded.bytes[0]));
        self->text_length += encoded.count;
        self->caret += 1;
    }

    bool wants_change(KingdomsSingleEdit* self) const { return self->notifies_typing != 0; }

    void notify_changed(KingdomsSingleEdit*) const { log_event(Ev::notify_changed); }

    void move_end(KingdomsSingleEdit*, bool extend) const { log_event(Ev::move_end, extend); }

    void erase_char(KingdomsSingleEdit*, bool forward) const { log_event(Ev::erase_char, forward); }

    void move_home(KingdomsSingleEdit*, bool extend) const { log_event(Ev::move_home, extend); }

    void move_word_left(KingdomsSingleEdit*, bool extend) const {
        log_event(Ev::move_word_left, extend);
    }

    void move_left(KingdomsSingleEdit*, bool extend) const { log_event(Ev::move_left, extend); }

    void move_word_right(KingdomsSingleEdit*, bool extend) const {
        log_event(Ev::move_word_right, extend);
    }

    void move_right(KingdomsSingleEdit*, bool extend) const { log_event(Ev::move_right, extend); }

    void set_composition(KingdomsEditBox*, const char*) const {}

    // The edit box counts bytes.
    ops::TextMeasure measure_text(const char* text, int32_t, int32_t) const {
        const auto length = static_cast<int32_t>(std::strlen(text));
        return {length, length};
    }

    // The copy keeps at most 128 bytes.
    void copy_text(KingdomsEditBox*, const char* text, int32_t) const {
        std::size_t i = 0;
        for (; i < sizeof g_box_text && text[i] != '\0'; ++i) {
            g_box_text[i] = text[i];
        }
        for (; i < sizeof g_box_text; ++i) {
            g_box_text[i] = '\0';
        }
    }

    // An empty text clears the first byte; any other ends the buffer.
    void terminate_text(KingdomsEditBox*, int32_t bytes) const {
        g_box_text[bytes == 0 ? 0 : sizeof g_box_text - 1] = '\0';
    }

    void set_text_length(KingdomsEditBox* self, int32_t chars) const { self->limit_index = chars; }

    void set_caret(KingdomsEditBox* self, int32_t caret) const { self->moving_index = caret; }

    int32_t caret(KingdomsEditBox* self) const { return self->moving_index; }

    int32_t text_length(KingdomsEditBox* self) const { return self->limit_index; }

    int32_t usable_width(KingdomsEditBox* self) const {
        return self->window.width - 2 * self->inset;
    }

    // Every measure of the text is 100 pixels wide.
    int32_t shown_width(KingdomsEditBox*) const {
        log_event(Ev::measure);
        return 100;
    }

    // In the caption cases, a deletion widens the box to 1000.
    void delete_char(KingdomsEditBox* self, bool forward) const {
        log_event(Ev::delete_char, forward ? 1 : 0);
        if (g_delete_widens) {
            self->window.width = 1000;
        }
    }

    void insert_key(KingdomsEditBox*, int32_t key) const { log_event(Ev::insert_key, key); }

    void beep() const { log_event(Ev::beep); }

    uint8_t minimized(KingdomsIWnd* self) const { return self->window.filled; }

    void capture(KingdomsIWnd* self) const { log_event(Ev::capture, id_of(self)); }

    void set_dragging(KingdomsIWnd* self, uint8_t value) const { self->dragging = value; }

    void set_drag_point(KingdomsIWnd* self, int32_t x, int32_t y) const {
        self->anchor_x = x;
        self->anchor_y = y;
    }

    uint8_t dragging(KingdomsIWnd* self) const { return self->dragging; }

    int32_t drag_x(KingdomsIWnd* self) const { return self->anchor_x; }

    int32_t drag_y(KingdomsIWnd* self) const { return self->anchor_y; }

    int32_t rows(const KingdomsGridBox& self) const { return self.row_count; }

    int32_t columns(const KingdomsGridBox& self) const { return self.column_count; }

    int32_t cell_width(const KingdomsGridBox& self) const { return self.cell_width; }

    int32_t cell_height(const KingdomsGridBox& self) const { return self.cell_height; }
};

// Navigation codes one above the toolkit's; Backspace, Tab, Enter and Escape
// are the character codes.
KeyCodes kingdoms_keys() {
    KeyCodes keys = toolkit_keys();
    keys.del += 1;
    keys.home += 1;
    keys.end += 1;
    keys.page_up += 1;
    keys.page_down += 1;
    keys.left += 1;
    keys.up += 1;
    keys.right += 1;
    keys.down += 1;
    keys.f6 += 1;
    keys.shift += 1;
    keys.control += 1;
    keys.alt += 1;
    keys.system += 1;
    return keys;
}

ops::DispatchCodes kingdoms_codes() {
    ops::DispatchCodes codes;
    codes.draw = 101;
    codes.reserved_2 = 102;
    codes.reserved_3 = 103;
    codes.focus_gained = 104;
    codes.focus_lost = 105;
    codes.key_down = 106;
    codes.key_up = 107;
    codes.mouse_move = 108;
    codes.left_down = 109;
    codes.left_up = 110;
    codes.left_double = 111;
    codes.right_down = 112;
    codes.right_up = 113;
    codes.right_double = 114;
    codes.middle_down = 115;
    codes.middle_up = 116;
    codes.middle_double = 117;
    codes.wheel = 118;
    return codes;
}

const int32_t g_pressed[] = {1, 3};

// A plain window at a place, shown, with the given colour.
void place(KingdomsWindow& window, int32_t x, int32_t y, int32_t w, int32_t h) {
    window.left = x;
    window.top = y;
    window.width = w;
    window.height = h;
    window.enabled = 1;
    window.font_id = -1;
    window.help_text = -1;
}

// Reference cases, generated: set stzztzsyrn, 20 cases. Do not edit by hand.
enum EditBoxOnKeyBuffer : int8_t { edit_box_on_key_box, edit_box_on_key_msg };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditBoxOnKeyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditBoxOnKeyCase {
    const char* name{};
    EditBoxOnKeyRef self{};
    EditBoxOnKeyRef msg_ref{};
    int32_t box_width{};
    EditBoxOnKeyRef box_text{};
    int32_t box_length{};
    int32_t box_caret{};
    int32_t box_inset{};
    int32_t msg_code{};
    int32_t msg_key{};
    uint8_t result{};
    /// Index into edit_box_on_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_box_on_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditBoxOnKeyCase edit_box_on_key_cases[] = {
    {"byte e9",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     233,
     1u,
     0,
     0,
     0,
     1},
    {"letter A",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     65,
     1u,
     0,
     0,
     1,
     1},
    {"space",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     32,
     1u,
     0,
     0,
     2,
     1},
    {"below space",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     31,
     7u,
     0,
     0,
     3,
     1},
    {"top byte",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     256,
     1u,
     0,
     0,
     4,
     1},
    {"above byte",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     257,
     7u,
     0,
     0,
     5,
     1},
    {"delete",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     398,
     1u,
     0,
     0,
     6,
     1},
    {"backspace",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     8,
     1u,
     0,
     0,
     7,
     1},
    {"left",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     403,
     1u,
     0,
     1,
     8,
     0},
    {"left at start",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     0,
     0,
     0,
     403,
     1u,
     1,
     0,
     8,
     1},
    {"right",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     405,
     1u,
     1,
     1,
     9,
     0},
    {"right at end",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     4,
     0,
     0,
     405,
     1u,
     2,
     0,
     9,
     1},
    {"home",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     399,
     7u,
     2,
     1,
     10,
     1},
    {"home at start",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     0,
     0,
     0,
     399,
     7u,
     3,
     0,
     11,
     2},
    {"end",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     400,
     7u,
     3,
     1,
     13,
     1},
    {"end at end",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     4,
     0,
     0,
     400,
     7u,
     4,
     0,
     14,
     2},
    {"first nav code below the span",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     397,
     7u,
     4,
     0,
     16,
     1},
    {"one below left",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     402,
     7u,
     4,
     0,
     17,
     1},
    {"one below right",
     {edit_box_on_key_box, 0},
     {edit_box_on_key_msg, 0},
     0,
     {-1, 0},
     4,
     2,
     0,
     0,
     404,
     7u,
     4,
     0,
     18,
     1},
    {"null message", {edit_box_on_key_box, 0}, {-1, 0}, 0, {-1, 0}, 0, 0, 0, 0, 0, 0u, 4, 0, 19, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditBoxOnKeyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditBoxOnKeyChange edit_box_on_key_changes[] = {
    {edit_box_on_key_box, 129, 0x01},
    {edit_box_on_key_box, 129, 0x03},
    {edit_box_on_key_box, 129, 0x00},
    {edit_box_on_key_box, 129, 0x04},
};

enum EditBoxOnKeyCalled : uint8_t {
    edit_box_on_key_calls_insert_key,
    edit_box_on_key_calls_delete_char,
    edit_box_on_key_calls_beep,
    edit_box_on_key_calls_default_key
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditBoxOnKeyCall {
    EditBoxOnKeyCalled called{};
    uint8_t argument_count{};
    EditBoxOnKeyRef arguments[2]{};
    EditBoxOnKeyRef result{};
};

inline constexpr EditBoxOnKeyCall edit_box_on_key_calls[] = {
    {edit_box_on_key_calls_insert_key, 2, {{edit_box_on_key_box, 0}, {-1, 233}}, {-1, 0}},
    {edit_box_on_key_calls_insert_key, 2, {{edit_box_on_key_box, 0}, {-1, 65}}, {-1, 0}},
    {edit_box_on_key_calls_insert_key, 2, {{edit_box_on_key_box, 0}, {-1, 32}}, {-1, 0}},
    {edit_box_on_key_calls_default_key,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_msg, 0}},
     {-1, 7}},
    {edit_box_on_key_calls_insert_key, 2, {{edit_box_on_key_box, 0}, {-1, 256}}, {-1, 0}},
    {edit_box_on_key_calls_default_key,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_msg, 0}},
     {-1, 7}},
    {edit_box_on_key_calls_delete_char, 2, {{edit_box_on_key_box, 0}, {-1, 1}}, {-1, 0}},
    {edit_box_on_key_calls_delete_char, 2, {{edit_box_on_key_box, 0}, {-1, 0}}, {-1, 0}},
    {edit_box_on_key_calls_beep, 0, {}, {-1, 0}},
    {edit_box_on_key_calls_beep, 0, {}, {-1, 0}},
    {edit_box_on_key_calls_default_key,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_msg, 0}},
     {-1, 7}},
    {edit_box_on_key_calls_beep, 0, {}, {-1, 0}},
    {edit_box_on_key_calls_default_key,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_msg, 0}},
     {-1, 7}},
    {edit_box_on_key_calls_default_key,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_msg, 0}},
     {-1, 7}},
    {edit_box_on_key_calls_beep, 0, {}, {-1, 0}},
    {edit_box_on_key_calls_default_key,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_msg, 0}},
     {-1, 7}},
    {edit_box_on_key_calls_default_key,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_msg, 0}},
     {-1, 7}},
    {edit_box_on_key_calls_default_key,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_msg, 0}},
     {-1, 7}},
    {edit_box_on_key_calls_default_key,
     2,
     {{edit_box_on_key_box, 0}, {edit_box_on_key_msg, 0}},
     {-1, 7}},
};
// End of reference cases stzztzsyrn.

// Reference cases, generated: set gphprprttr, 6 cases. Do not edit by hand.
enum EditBoxSetTextBuffer : int8_t {
    edit_box_set_text_box,
    edit_box_set_text_src,
    edit_box_set_text_dst
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditBoxSetTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditBoxSetTextCase {
    const char* name{};
    EditBoxSetTextRef self{};
    EditBoxSetTextRef text{};
    int32_t box_width{};
    EditBoxSetTextRef box_text{};
    int32_t box_length{};
    int32_t box_caret{};
    int32_t box_inset{};
    /// Index into edit_box_set_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_box_set_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditBoxSetTextCase edit_box_set_text_cases[] = {
    {"two-byte character then x",
     {edit_box_set_text_box, 0},
     {edit_box_set_text_src, 0},
     200,
     {edit_box_set_text_dst, 0},
     0,
     0,
     0,
     0,
     130,
     0,
     1},
    {"empty text that does not fit",
     {edit_box_set_text_box, 0},
     {edit_box_set_text_src, 0},
     50,
     {edit_box_set_text_dst, 0},
     0,
     0,
     0,
     130,
     3,
     1,
     3},
    {"fits",
     {edit_box_set_text_box, 0},
     {edit_box_set_text_src, 0},
     200,
     {edit_box_set_text_dst, 0},
     0,
     0,
     0,
     133,
     130,
     4,
     1},
    {"too wide with inset",
     {edit_box_set_text_box, 0},
     {edit_box_set_text_src, 0},
     150,
     {edit_box_set_text_dst, 0},
     0,
     0,
     30,
     263,
     132,
     5,
     3},
    {"200 bytes",
     {edit_box_set_text_box, 0},
     {edit_box_set_text_src, 0},
     200,
     {edit_box_set_text_dst, 0},
     0,
     0,
     0,
     395,
     130,
     8,
     1},
    {"null text",
     {edit_box_set_text_box, 0},
     {-1, 0},
     200,
     {edit_box_set_text_dst, 0},
     0,
     0,
     0,
     525,
     0,
     9,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditBoxSetTextChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditBoxSetTextChange edit_box_set_text_changes[] = {
    {edit_box_set_text_box, 125, 0x03}, {edit_box_set_text_box, 129, 0x03},
    {edit_box_set_text_dst, 0, 0xc3},   {edit_box_set_text_dst, 1, 0xa9},
    {edit_box_set_text_dst, 2, 0x78},   {edit_box_set_text_dst, 3, 0x00},
    {edit_box_set_text_dst, 4, 0x00},   {edit_box_set_text_dst, 5, 0x00},
    {edit_box_set_text_dst, 6, 0x00},   {edit_box_set_text_dst, 7, 0x00},
    {edit_box_set_text_dst, 8, 0x00},   {edit_box_set_text_dst, 9, 0x00},
    {edit_box_set_text_dst, 10, 0x00},  {edit_box_set_text_dst, 11, 0x00},
    {edit_box_set_text_dst, 12, 0x00},  {edit_box_set_text_dst, 13, 0x00},
    {edit_box_set_text_dst, 14, 0x00},  {edit_box_set_text_dst, 15, 0x00},
    {edit_box_set_text_dst, 16, 0x00},  {edit_box_set_text_dst, 17, 0x00},
    {edit_box_set_text_dst, 18, 0x00},  {edit_box_set_text_dst, 19, 0x00},
    {edit_box_set_text_dst, 20, 0x00},  {edit_box_set_text_dst, 21, 0x00},
    {edit_box_set_text_dst, 22, 0x00},  {edit_box_set_text_dst, 23, 0x00},
    {edit_box_set_text_dst, 24, 0x00},  {edit_box_set_text_dst, 25, 0x00},
    {edit_box_set_text_dst, 26, 0x00},  {edit_box_set_text_dst, 27, 0x00},
    {edit_box_set_text_dst, 28, 0x00},  {edit_box_set_text_dst, 29, 0x00},
    {edit_box_set_text_dst, 30, 0x00},  {edit_box_set_text_dst, 31, 0x00},
    {edit_box_set_text_dst, 32, 0x00},  {edit_box_set_text_dst, 33, 0x00},
    {edit_box_set_text_dst, 34, 0x00},  {edit_box_set_text_dst, 35, 0x00},
    {edit_box_set_text_dst, 36, 0x00},  {edit_box_set_text_dst, 37, 0x00},
    {edit_box_set_text_dst, 38, 0x00},  {edit_box_set_text_dst, 39, 0x00},
    {edit_box_set_text_dst, 40, 0x00},  {edit_box_set_text_dst, 41, 0x00},
    {edit_box_set_text_dst, 42, 0x00},  {edit_box_set_text_dst, 43, 0x00},
    {edit_box_set_text_dst, 44, 0x00},  {edit_box_set_text_dst, 45, 0x00},
    {edit_box_set_text_dst, 46, 0x00},  {edit_box_set_text_dst, 47, 0x00},
    {edit_box_set_text_dst, 48, 0x00},  {edit_box_set_text_dst, 49, 0x00},
    {edit_box_set_text_dst, 50, 0x00},  {edit_box_set_text_dst, 51, 0x00},
    {edit_box_set_text_dst, 52, 0x00},  {edit_box_set_text_dst, 53, 0x00},
    {edit_box_set_text_dst, 54, 0x00},  {edit_box_set_text_dst, 55, 0x00},
    {edit_box_set_text_dst, 56, 0x00},  {edit_box_set_text_dst, 57, 0x00},
    {edit_box_set_text_dst, 58, 0x00},  {edit_box_set_text_dst, 59, 0x00},
    {edit_box_set_text_dst, 60, 0x00},  {edit_box_set_text_dst, 61, 0x00},
    {edit_box_set_text_dst, 62, 0x00},  {edit_box_set_text_dst, 63, 0x00},
    {edit_box_set_text_dst, 64, 0x00},  {edit_box_set_text_dst, 65, 0x00},
    {edit_box_set_text_dst, 66, 0x00},  {edit_box_set_text_dst, 67, 0x00},
    {edit_box_set_text_dst, 68, 0x00},  {edit_box_set_text_dst, 69, 0x00},
    {edit_box_set_text_dst, 70, 0x00},  {edit_box_set_text_dst, 71, 0x00},
    {edit_box_set_text_dst, 72, 0x00},  {edit_box_set_text_dst, 73, 0x00},
    {edit_box_set_text_dst, 74, 0x00},  {edit_box_set_text_dst, 75, 0x00},
    {edit_box_set_text_dst, 76, 0x00},  {edit_box_set_text_dst, 77, 0x00},
    {edit_box_set_text_dst, 78, 0x00},  {edit_box_set_text_dst, 79, 0x00},
    {edit_box_set_text_dst, 80, 0x00},  {edit_box_set_text_dst, 81, 0x00},
    {edit_box_set_text_dst, 82, 0x00},  {edit_box_set_text_dst, 83, 0x00},
    {edit_box_set_text_dst, 84, 0x00},  {edit_box_set_text_dst, 85, 0x00},
    {edit_box_set_text_dst, 86, 0x00},  {edit_box_set_text_dst, 87, 0x00},
    {edit_box_set_text_dst, 88, 0x00},  {edit_box_set_text_dst, 89, 0x00},
    {edit_box_set_text_dst, 90, 0x00},  {edit_box_set_text_dst, 91, 0x00},
    {edit_box_set_text_dst, 92, 0x00},  {edit_box_set_text_dst, 93, 0x00},
    {edit_box_set_text_dst, 94, 0x00},  {edit_box_set_text_dst, 95, 0x00},
    {edit_box_set_text_dst, 96, 0x00},  {edit_box_set_text_dst, 97, 0x00},
    {edit_box_set_text_dst, 98, 0x00},  {edit_box_set_text_dst, 99, 0x00},
    {edit_box_set_text_dst, 100, 0x00}, {edit_box_set_text_dst, 101, 0x00},
    {edit_box_set_text_dst, 102, 0x00}, {edit_box_set_text_dst, 103, 0x00},
    {edit_box_set_text_dst, 104, 0x00}, {edit_box_set_text_dst, 105, 0x00},
    {edit_box_set_text_dst, 106, 0x00}, {edit_box_set_text_dst, 107, 0x00},
    {edit_box_set_text_dst, 108, 0x00}, {edit_box_set_text_dst, 109, 0x00},
    {edit_box_set_text_dst, 110, 0x00}, {edit_box_set_text_dst, 111, 0x00},
    {edit_box_set_text_dst, 112, 0x00}, {edit_box_set_text_dst, 113, 0x00},
    {edit_box_set_text_dst, 114, 0x00}, {edit_box_set_text_dst, 115, 0x00},
    {edit_box_set_text_dst, 116, 0x00}, {edit_box_set_text_dst, 117, 0x00},
    {edit_box_set_text_dst, 118, 0x00}, {edit_box_set_text_dst, 119, 0x00},
    {edit_box_set_text_dst, 120, 0x00}, {edit_box_set_text_dst, 121, 0x00},
    {edit_box_set_text_dst, 122, 0x00}, {edit_box_set_text_dst, 123, 0x00},
    {edit_box_set_text_dst, 124, 0x00}, {edit_box_set_text_dst, 125, 0x00},
    {edit_box_set_text_dst, 126, 0x00}, {edit_box_set_text_dst, 127, 0x00},
    {edit_box_set_text_box, 12, 0xe8},  {edit_box_set_text_box, 13, 0x03},
    {edit_box_set_text_dst, 0, 0x00},   {edit_box_set_text_box, 125, 0x04},
    {edit_box_set_text_box, 129, 0x04}, {edit_box_set_text_dst, 0, 0x61},
    {edit_box_set_text_dst, 1, 0x62},   {edit_box_set_text_dst, 2, 0x63},
    {edit_box_set_text_dst, 3, 0x64},   {edit_box_set_text_dst, 4, 0x00},
    {edit_box_set_text_dst, 5, 0x00},   {edit_box_set_text_dst, 6, 0x00},
    {edit_box_set_text_dst, 7, 0x00},   {edit_box_set_text_dst, 8, 0x00},
    {edit_box_set_text_dst, 9, 0x00},   {edit_box_set_text_dst, 10, 0x00},
    {edit_box_set_text_dst, 11, 0x00},  {edit_box_set_text_dst, 12, 0x00},
    {edit_box_set_text_dst, 13, 0x00},  {edit_box_set_text_dst, 14, 0x00},
    {edit_box_set_text_dst, 15, 0x00},  {edit_box_set_text_dst, 16, 0x00},
    {edit_box_set_text_dst, 17, 0x00},  {edit_box_set_text_dst, 18, 0x00},
    {edit_box_set_text_dst, 19, 0x00},  {edit_box_set_text_dst, 20, 0x00},
    {edit_box_set_text_dst, 21, 0x00},  {edit_box_set_text_dst, 22, 0x00},
    {edit_box_set_text_dst, 23, 0x00},  {edit_box_set_text_dst, 24, 0x00},
    {edit_box_set_text_dst, 25, 0x00},  {edit_box_set_text_dst, 26, 0x00},
    {edit_box_set_text_dst, 27, 0x00},  {edit_box_set_text_dst, 28, 0x00},
    {edit_box_set_text_dst, 29, 0x00},  {edit_box_set_text_dst, 30, 0x00},
    {edit_box_set_text_dst, 31, 0x00},  {edit_box_set_text_dst, 32, 0x00},
    {edit_box_set_text_dst, 33, 0x00},  {edit_box_set_text_dst, 34, 0x00},
    {edit_box_set_text_dst, 35, 0x00},  {edit_box_set_text_dst, 36, 0x00},
    {edit_box_set_text_dst, 37, 0x00},  {edit_box_set_text_dst, 38, 0x00},
    {edit_box_set_text_dst, 39, 0x00},  {edit_box_set_text_dst, 40, 0x00},
    {edit_box_set_text_dst, 41, 0x00},  {edit_box_set_text_dst, 42, 0x00},
    {edit_box_set_text_dst, 43, 0x00},  {edit_box_set_text_dst, 44, 0x00},
    {edit_box_set_text_dst, 45, 0x00},  {edit_box_set_text_dst, 46, 0x00},
    {edit_box_set_text_dst, 47, 0x00},  {edit_box_set_text_dst, 48, 0x00},
    {edit_box_set_text_dst, 49, 0x00},  {edit_box_set_text_dst, 50, 0x00},
    {edit_box_set_text_dst, 51, 0x00},  {edit_box_set_text_dst, 52, 0x00},
    {edit_box_set_text_dst, 53, 0x00},  {edit_box_set_text_dst, 54, 0x00},
    {edit_box_set_text_dst, 55, 0x00},  {edit_box_set_text_dst, 56, 0x00},
    {edit_box_set_text_dst, 57, 0x00},  {edit_box_set_text_dst, 58, 0x00},
    {edit_box_set_text_dst, 59, 0x00},  {edit_box_set_text_dst, 60, 0x00},
    {edit_box_set_text_dst, 61, 0x00},  {edit_box_set_text_dst, 62, 0x00},
    {edit_box_set_text_dst, 63, 0x00},  {edit_box_set_text_dst, 64, 0x00},
    {edit_box_set_text_dst, 65, 0x00},  {edit_box_set_text_dst, 66, 0x00},
    {edit_box_set_text_dst, 67, 0x00},  {edit_box_set_text_dst, 68, 0x00},
    {edit_box_set_text_dst, 69, 0x00},  {edit_box_set_text_dst, 70, 0x00},
    {edit_box_set_text_dst, 71, 0x00},  {edit_box_set_text_dst, 72, 0x00},
    {edit_box_set_text_dst, 73, 0x00},  {edit_box_set_text_dst, 74, 0x00},
    {edit_box_set_text_dst, 75, 0x00},  {edit_box_set_text_dst, 76, 0x00},
    {edit_box_set_text_dst, 77, 0x00},  {edit_box_set_text_dst, 78, 0x00},
    {edit_box_set_text_dst, 79, 0x00},  {edit_box_set_text_dst, 80, 0x00},
    {edit_box_set_text_dst, 81, 0x00},  {edit_box_set_text_dst, 82, 0x00},
    {edit_box_set_text_dst, 83, 0x00},  {edit_box_set_text_dst, 84, 0x00},
    {edit_box_set_text_dst, 85, 0x00},  {edit_box_set_text_dst, 86, 0x00},
    {edit_box_set_text_dst, 87, 0x00},  {edit_box_set_text_dst, 88, 0x00},
    {edit_box_set_text_dst, 89, 0x00},  {edit_box_set_text_dst, 90, 0x00},
    {edit_box_set_text_dst, 91, 0x00},  {edit_box_set_text_dst, 92, 0x00},
    {edit_box_set_text_dst, 93, 0x00},  {edit_box_set_text_dst, 94, 0x00},
    {edit_box_set_text_dst, 95, 0x00},  {edit_box_set_text_dst, 96, 0x00},
    {edit_box_set_text_dst, 97, 0x00},  {edit_box_set_text_dst, 98, 0x00},
    {edit_box_set_text_dst, 99, 0x00},  {edit_box_set_text_dst, 100, 0x00},
    {edit_box_set_text_dst, 101, 0x00}, {edit_box_set_text_dst, 102, 0x00},
    {edit_box_set_text_dst, 103, 0x00}, {edit_box_set_text_dst, 104, 0x00},
    {edit_box_set_text_dst, 105, 0x00}, {edit_box_set_text_dst, 106, 0x00},
    {edit_box_set_text_dst, 107, 0x00}, {edit_box_set_text_dst, 108, 0x00},
    {edit_box_set_text_dst, 109, 0x00}, {edit_box_set_text_dst, 110, 0x00},
    {edit_box_set_text_dst, 111, 0x00}, {edit_box_set_text_dst, 112, 0x00},
    {edit_box_set_text_dst, 113, 0x00}, {edit_box_set_text_dst, 114, 0x00},
    {edit_box_set_text_dst, 115, 0x00}, {edit_box_set_text_dst, 116, 0x00},
    {edit_box_set_text_dst, 117, 0x00}, {edit_box_set_text_dst, 118, 0x00},
    {edit_box_set_text_dst, 119, 0x00}, {edit_box_set_text_dst, 120, 0x00},
    {edit_box_set_text_dst, 121, 0x00}, {edit_box_set_text_dst, 122, 0x00},
    {edit_box_set_text_dst, 123, 0x00}, {edit_box_set_text_dst, 124, 0x00},
    {edit_box_set_text_dst, 125, 0x00}, {edit_box_set_text_dst, 126, 0x00},
    {edit_box_set_text_dst, 127, 0x00}, {edit_box_set_text_box, 12, 0xe8},
    {edit_box_set_text_box, 13, 0x03},  {edit_box_set_text_box, 125, 0x04},
    {edit_box_set_text_box, 129, 0x04}, {edit_box_set_text_dst, 0, 0x61},
    {edit_box_set_text_dst, 1, 0x62},   {edit_box_set_text_dst, 2, 0x63},
    {edit_box_set_text_dst, 3, 0x64},   {edit_box_set_text_dst, 4, 0x00},
    {edit_box_set_text_dst, 5, 0x00},   {edit_box_set_text_dst, 6, 0x00},
    {edit_box_set_text_dst, 7, 0x00},   {edit_box_set_text_dst, 8, 0x00},
    {edit_box_set_text_dst, 9, 0x00},   {edit_box_set_text_dst, 10, 0x00},
    {edit_box_set_text_dst, 11, 0x00},  {edit_box_set_text_dst, 12, 0x00},
    {edit_box_set_text_dst, 13, 0x00},  {edit_box_set_text_dst, 14, 0x00},
    {edit_box_set_text_dst, 15, 0x00},  {edit_box_set_text_dst, 16, 0x00},
    {edit_box_set_text_dst, 17, 0x00},  {edit_box_set_text_dst, 18, 0x00},
    {edit_box_set_text_dst, 19, 0x00},  {edit_box_set_text_dst, 20, 0x00},
    {edit_box_set_text_dst, 21, 0x00},  {edit_box_set_text_dst, 22, 0x00},
    {edit_box_set_text_dst, 23, 0x00},  {edit_box_set_text_dst, 24, 0x00},
    {edit_box_set_text_dst, 25, 0x00},  {edit_box_set_text_dst, 26, 0x00},
    {edit_box_set_text_dst, 27, 0x00},  {edit_box_set_text_dst, 28, 0x00},
    {edit_box_set_text_dst, 29, 0x00},  {edit_box_set_text_dst, 30, 0x00},
    {edit_box_set_text_dst, 31, 0x00},  {edit_box_set_text_dst, 32, 0x00},
    {edit_box_set_text_dst, 33, 0x00},  {edit_box_set_text_dst, 34, 0x00},
    {edit_box_set_text_dst, 35, 0x00},  {edit_box_set_text_dst, 36, 0x00},
    {edit_box_set_text_dst, 37, 0x00},  {edit_box_set_text_dst, 38, 0x00},
    {edit_box_set_text_dst, 39, 0x00},  {edit_box_set_text_dst, 40, 0x00},
    {edit_box_set_text_dst, 41, 0x00},  {edit_box_set_text_dst, 42, 0x00},
    {edit_box_set_text_dst, 43, 0x00},  {edit_box_set_text_dst, 44, 0x00},
    {edit_box_set_text_dst, 45, 0x00},  {edit_box_set_text_dst, 46, 0x00},
    {edit_box_set_text_dst, 47, 0x00},  {edit_box_set_text_dst, 48, 0x00},
    {edit_box_set_text_dst, 49, 0x00},  {edit_box_set_text_dst, 50, 0x00},
    {edit_box_set_text_dst, 51, 0x00},  {edit_box_set_text_dst, 52, 0x00},
    {edit_box_set_text_dst, 53, 0x00},  {edit_box_set_text_dst, 54, 0x00},
    {edit_box_set_text_dst, 55, 0x00},  {edit_box_set_text_dst, 56, 0x00},
    {edit_box_set_text_dst, 57, 0x00},  {edit_box_set_text_dst, 58, 0x00},
    {edit_box_set_text_dst, 59, 0x00},  {edit_box_set_text_dst, 60, 0x00},
    {edit_box_set_text_dst, 61, 0x00},  {edit_box_set_text_dst, 62, 0x00},
    {edit_box_set_text_dst, 63, 0x00},  {edit_box_set_text_dst, 64, 0x00},
    {edit_box_set_text_dst, 65, 0x00},  {edit_box_set_text_dst, 66, 0x00},
    {edit_box_set_text_dst, 67, 0x00},  {edit_box_set_text_dst, 68, 0x00},
    {edit_box_set_text_dst, 69, 0x00},  {edit_box_set_text_dst, 70, 0x00},
    {edit_box_set_text_dst, 71, 0x00},  {edit_box_set_text_dst, 72, 0x00},
    {edit_box_set_text_dst, 73, 0x00},  {edit_box_set_text_dst, 74, 0x00},
    {edit_box_set_text_dst, 75, 0x00},  {edit_box_set_text_dst, 76, 0x00},
    {edit_box_set_text_dst, 77, 0x00},  {edit_box_set_text_dst, 78, 0x00},
    {edit_box_set_text_dst, 79, 0x00},  {edit_box_set_text_dst, 80, 0x00},
    {edit_box_set_text_dst, 81, 0x00},  {edit_box_set_text_dst, 82, 0x00},
    {edit_box_set_text_dst, 83, 0x00},  {edit_box_set_text_dst, 84, 0x00},
    {edit_box_set_text_dst, 85, 0x00},  {edit_box_set_text_dst, 86, 0x00},
    {edit_box_set_text_dst, 87, 0x00},  {edit_box_set_text_dst, 88, 0x00},
    {edit_box_set_text_dst, 89, 0x00},  {edit_box_set_text_dst, 90, 0x00},
    {edit_box_set_text_dst, 91, 0x00},  {edit_box_set_text_dst, 92, 0x00},
    {edit_box_set_text_dst, 93, 0x00},  {edit_box_set_text_dst, 94, 0x00},
    {edit_box_set_text_dst, 95, 0x00},  {edit_box_set_text_dst, 96, 0x00},
    {edit_box_set_text_dst, 97, 0x00},  {edit_box_set_text_dst, 98, 0x00},
    {edit_box_set_text_dst, 99, 0x00},  {edit_box_set_text_dst, 100, 0x00},
    {edit_box_set_text_dst, 101, 0x00}, {edit_box_set_text_dst, 102, 0x00},
    {edit_box_set_text_dst, 103, 0x00}, {edit_box_set_text_dst, 104, 0x00},
    {edit_box_set_text_dst, 105, 0x00}, {edit_box_set_text_dst, 106, 0x00},
    {edit_box_set_text_dst, 107, 0x00}, {edit_box_set_text_dst, 108, 0x00},
    {edit_box_set_text_dst, 109, 0x00}, {edit_box_set_text_dst, 110, 0x00},
    {edit_box_set_text_dst, 111, 0x00}, {edit_box_set_text_dst, 112, 0x00},
    {edit_box_set_text_dst, 113, 0x00}, {edit_box_set_text_dst, 114, 0x00},
    {edit_box_set_text_dst, 115, 0x00}, {edit_box_set_text_dst, 116, 0x00},
    {edit_box_set_text_dst, 117, 0x00}, {edit_box_set_text_dst, 118, 0x00},
    {edit_box_set_text_dst, 119, 0x00}, {edit_box_set_text_dst, 120, 0x00},
    {edit_box_set_text_dst, 121, 0x00}, {edit_box_set_text_dst, 122, 0x00},
    {edit_box_set_text_dst, 123, 0x00}, {edit_box_set_text_dst, 124, 0x00},
    {edit_box_set_text_dst, 125, 0x00}, {edit_box_set_text_dst, 126, 0x00},
    {edit_box_set_text_dst, 127, 0x00}, {edit_box_set_text_box, 125, 0xc8},
    {edit_box_set_text_box, 129, 0xc8}, {edit_box_set_text_dst, 0, 0x61},
    {edit_box_set_text_dst, 1, 0x61},   {edit_box_set_text_dst, 2, 0x61},
    {edit_box_set_text_dst, 3, 0x61},   {edit_box_set_text_dst, 4, 0x61},
    {edit_box_set_text_dst, 5, 0x61},   {edit_box_set_text_dst, 6, 0x61},
    {edit_box_set_text_dst, 7, 0x61},   {edit_box_set_text_dst, 8, 0x61},
    {edit_box_set_text_dst, 9, 0x61},   {edit_box_set_text_dst, 10, 0x61},
    {edit_box_set_text_dst, 11, 0x61},  {edit_box_set_text_dst, 12, 0x61},
    {edit_box_set_text_dst, 13, 0x61},  {edit_box_set_text_dst, 14, 0x61},
    {edit_box_set_text_dst, 15, 0x61},  {edit_box_set_text_dst, 16, 0x61},
    {edit_box_set_text_dst, 17, 0x61},  {edit_box_set_text_dst, 18, 0x61},
    {edit_box_set_text_dst, 19, 0x61},  {edit_box_set_text_dst, 20, 0x61},
    {edit_box_set_text_dst, 21, 0x61},  {edit_box_set_text_dst, 22, 0x61},
    {edit_box_set_text_dst, 23, 0x61},  {edit_box_set_text_dst, 24, 0x61},
    {edit_box_set_text_dst, 25, 0x61},  {edit_box_set_text_dst, 26, 0x61},
    {edit_box_set_text_dst, 27, 0x61},  {edit_box_set_text_dst, 28, 0x61},
    {edit_box_set_text_dst, 29, 0x61},  {edit_box_set_text_dst, 30, 0x61},
    {edit_box_set_text_dst, 31, 0x61},  {edit_box_set_text_dst, 32, 0x61},
    {edit_box_set_text_dst, 33, 0x61},  {edit_box_set_text_dst, 34, 0x61},
    {edit_box_set_text_dst, 35, 0x61},  {edit_box_set_text_dst, 36, 0x61},
    {edit_box_set_text_dst, 37, 0x61},  {edit_box_set_text_dst, 38, 0x61},
    {edit_box_set_text_dst, 39, 0x61},  {edit_box_set_text_dst, 40, 0x61},
    {edit_box_set_text_dst, 41, 0x61},  {edit_box_set_text_dst, 42, 0x61},
    {edit_box_set_text_dst, 43, 0x61},  {edit_box_set_text_dst, 44, 0x61},
    {edit_box_set_text_dst, 45, 0x61},  {edit_box_set_text_dst, 46, 0x61},
    {edit_box_set_text_dst, 47, 0x61},  {edit_box_set_text_dst, 48, 0x61},
    {edit_box_set_text_dst, 49, 0x61},  {edit_box_set_text_dst, 50, 0x61},
    {edit_box_set_text_dst, 51, 0x61},  {edit_box_set_text_dst, 52, 0x61},
    {edit_box_set_text_dst, 53, 0x61},  {edit_box_set_text_dst, 54, 0x61},
    {edit_box_set_text_dst, 55, 0x61},  {edit_box_set_text_dst, 56, 0x61},
    {edit_box_set_text_dst, 57, 0x61},  {edit_box_set_text_dst, 58, 0x61},
    {edit_box_set_text_dst, 59, 0x61},  {edit_box_set_text_dst, 60, 0x61},
    {edit_box_set_text_dst, 61, 0x61},  {edit_box_set_text_dst, 62, 0x61},
    {edit_box_set_text_dst, 63, 0x61},  {edit_box_set_text_dst, 64, 0x61},
    {edit_box_set_text_dst, 65, 0x61},  {edit_box_set_text_dst, 66, 0x61},
    {edit_box_set_text_dst, 67, 0x61},  {edit_box_set_text_dst, 68, 0x61},
    {edit_box_set_text_dst, 69, 0x61},  {edit_box_set_text_dst, 70, 0x61},
    {edit_box_set_text_dst, 71, 0x61},  {edit_box_set_text_dst, 72, 0x61},
    {edit_box_set_text_dst, 73, 0x61},  {edit_box_set_text_dst, 74, 0x61},
    {edit_box_set_text_dst, 75, 0x61},  {edit_box_set_text_dst, 76, 0x61},
    {edit_box_set_text_dst, 77, 0x61},  {edit_box_set_text_dst, 78, 0x61},
    {edit_box_set_text_dst, 79, 0x61},  {edit_box_set_text_dst, 80, 0x61},
    {edit_box_set_text_dst, 81, 0x61},  {edit_box_set_text_dst, 82, 0x61},
    {edit_box_set_text_dst, 83, 0x61},  {edit_box_set_text_dst, 84, 0x61},
    {edit_box_set_text_dst, 85, 0x61},  {edit_box_set_text_dst, 86, 0x61},
    {edit_box_set_text_dst, 87, 0x61},  {edit_box_set_text_dst, 88, 0x61},
    {edit_box_set_text_dst, 89, 0x61},  {edit_box_set_text_dst, 90, 0x61},
    {edit_box_set_text_dst, 91, 0x61},  {edit_box_set_text_dst, 92, 0x61},
    {edit_box_set_text_dst, 93, 0x61},  {edit_box_set_text_dst, 94, 0x61},
    {edit_box_set_text_dst, 95, 0x61},  {edit_box_set_text_dst, 96, 0x61},
    {edit_box_set_text_dst, 97, 0x61},  {edit_box_set_text_dst, 98, 0x61},
    {edit_box_set_text_dst, 99, 0x61},  {edit_box_set_text_dst, 100, 0x61},
    {edit_box_set_text_dst, 101, 0x61}, {edit_box_set_text_dst, 102, 0x61},
    {edit_box_set_text_dst, 103, 0x61}, {edit_box_set_text_dst, 104, 0x61},
    {edit_box_set_text_dst, 105, 0x61}, {edit_box_set_text_dst, 106, 0x61},
    {edit_box_set_text_dst, 107, 0x61}, {edit_box_set_text_dst, 108, 0x61},
    {edit_box_set_text_dst, 109, 0x61}, {edit_box_set_text_dst, 110, 0x61},
    {edit_box_set_text_dst, 111, 0x61}, {edit_box_set_text_dst, 112, 0x61},
    {edit_box_set_text_dst, 113, 0x61}, {edit_box_set_text_dst, 114, 0x61},
    {edit_box_set_text_dst, 115, 0x61}, {edit_box_set_text_dst, 116, 0x61},
    {edit_box_set_text_dst, 117, 0x61}, {edit_box_set_text_dst, 118, 0x61},
    {edit_box_set_text_dst, 119, 0x61}, {edit_box_set_text_dst, 120, 0x61},
    {edit_box_set_text_dst, 121, 0x61}, {edit_box_set_text_dst, 122, 0x61},
    {edit_box_set_text_dst, 123, 0x61}, {edit_box_set_text_dst, 124, 0x61},
    {edit_box_set_text_dst, 125, 0x61}, {edit_box_set_text_dst, 126, 0x61},
    {edit_box_set_text_dst, 127, 0x00},
};

enum EditBoxSetTextCalled : uint8_t {
    edit_box_set_text_calls_measure,
    edit_box_set_text_calls_delete_char
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditBoxSetTextCall {
    EditBoxSetTextCalled called{};
    uint8_t argument_count{};
    EditBoxSetTextRef arguments[4]{};
    EditBoxSetTextRef result{};
};

inline constexpr EditBoxSetTextCall edit_box_set_text_calls[] = {
    {edit_box_set_text_calls_measure,
     4,
     {{-1, 0}, {-2, 0}, {-2, 0}, {edit_box_set_text_dst, 0}},
     {-1, 0}},
    {edit_box_set_text_calls_measure,
     4,
     {{-1, 0}, {-2, 0}, {-2, 0}, {edit_box_set_text_dst, 0}},
     {-1, 0}},
    {edit_box_set_text_calls_delete_char, 2, {{edit_box_set_text_box, 0}, {-1, 0}}, {-1, 0}},
    {edit_box_set_text_calls_measure,
     4,
     {{-1, 0}, {-2, 0}, {-2, 0}, {edit_box_set_text_dst, 0}},
     {-1, 0}},
    {edit_box_set_text_calls_measure,
     4,
     {{-1, 0}, {-2, 0}, {-2, 0}, {edit_box_set_text_dst, 0}},
     {-1, 0}},
    {edit_box_set_text_calls_measure,
     4,
     {{-1, 0}, {-2, 0}, {-2, 0}, {edit_box_set_text_dst, 0}},
     {-1, 0}},
    {edit_box_set_text_calls_delete_char, 2, {{edit_box_set_text_box, 0}, {-1, 0}}, {-1, 0}},
    {edit_box_set_text_calls_measure,
     4,
     {{-1, 0}, {-2, 0}, {-2, 0}, {edit_box_set_text_dst, 0}},
     {-1, 0}},
    {edit_box_set_text_calls_measure,
     4,
     {{-1, 0}, {-2, 0}, {-2, 0}, {edit_box_set_text_dst, 0}},
     {-1, 0}},
};
// End of reference cases gphprprttr.

// Reference cases, generated: set pmhqgvrmkv, 2 cases. Do not edit by hand.
enum ButtonActivateNotifyFirstBuffer : int8_t {
    button_activate_notify_first_button,
    button_activate_notify_first_parent,
    button_activate_notify_first_table,
    button_activate_notify_first_sounds
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonActivateNotifyFirstRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonActivateNotifyFirstCase {
    const char* name{};
    ButtonActivateNotifyFirstRef self{};
    ButtonActivateNotifyFirstRef button_parent{};
    ButtonActivateNotifyFirstRef button_sounds{};
    ButtonActivateNotifyFirstRef parent_table{};
    uint32_t table_notify{};
    int32_t sounds_handles[4]{};
    /// Index into button_activate_notify_first_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonActivateNotifyFirstCase button_activate_notify_first_cases[] = {
    {"with a parent",
     {button_activate_notify_first_button, 0},
     {button_activate_notify_first_parent, 0},
     {button_activate_notify_first_sounds, 0},
     {button_activate_notify_first_table, 0},
     11103760u,
     {70, 71, 72, 73},
     0,
     2},
    {"no parent",
     {button_activate_notify_first_button, 0},
     {-1, 0},
     {button_activate_notify_first_sounds, 0},
     {button_activate_notify_first_table, 0},
     11103760u,
     {70, 71, 72, 73},
     2,
     1},
};

enum ButtonActivateNotifyFirstCalled : uint8_t {
    button_activate_notify_first_calls_play_sound,
    button_activate_notify_first_calls_parent_notify
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonActivateNotifyFirstCall {
    ButtonActivateNotifyFirstCalled called{};
    uint8_t argument_count{};
    ButtonActivateNotifyFirstRef arguments[2]{};
    ButtonActivateNotifyFirstRef result{};
};

inline constexpr ButtonActivateNotifyFirstCall button_activate_notify_first_calls[] = {
    {button_activate_notify_first_calls_parent_notify,
     2,
     {{button_activate_notify_first_parent, 0}, {-2, 0}},
     {-1, 1}},
    {button_activate_notify_first_calls_play_sound, 1, {{-1, 72}}, {-1, 0}},
    {button_activate_notify_first_calls_play_sound, 1, {{-1, 72}}, {-1, 0}},
};
// End of reference cases pmhqgvrmkv.

// Reference cases, generated: set xvytsptkgv, 2 cases. Do not edit by hand.
enum ButtonActivateSoundFirstBuffer : int8_t {
    button_activate_sound_first_button,
    button_activate_sound_first_parent,
    button_activate_sound_first_table,
    button_activate_sound_first_sounds
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonActivateSoundFirstRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonActivateSoundFirstCase {
    const char* name{};
    ButtonActivateSoundFirstRef self{};
    ButtonActivateSoundFirstRef button_parent{};
    ButtonActivateSoundFirstRef button_sounds{};
    ButtonActivateSoundFirstRef parent_table{};
    uint32_t table_notify{};
    int32_t sounds_handles[4]{};
    /// Index into button_activate_sound_first_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonActivateSoundFirstCase button_activate_sound_first_cases[] = {
    {"with a parent",
     {button_activate_sound_first_button, 0},
     {button_activate_sound_first_parent, 0},
     {button_activate_sound_first_sounds, 0},
     {button_activate_sound_first_table, 0},
     11103760u,
     {70, 71, 72, 73},
     0,
     2},
    {"no parent",
     {button_activate_sound_first_button, 0},
     {-1, 0},
     {button_activate_sound_first_sounds, 0},
     {button_activate_sound_first_table, 0},
     11103760u,
     {70, 71, 72, 73},
     2,
     1},
};

enum ButtonActivateSoundFirstCalled : uint8_t {
    button_activate_sound_first_calls_play_sound,
    button_activate_sound_first_calls_parent_notify
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonActivateSoundFirstCall {
    ButtonActivateSoundFirstCalled called{};
    uint8_t argument_count{};
    ButtonActivateSoundFirstRef arguments[2]{};
    ButtonActivateSoundFirstRef result{};
};

inline constexpr ButtonActivateSoundFirstCall button_activate_sound_first_calls[] = {
    {button_activate_sound_first_calls_play_sound, 1, {{-1, 72}}, {-1, 0}},
    {button_activate_sound_first_calls_parent_notify,
     2,
     {{button_activate_sound_first_parent, 0}, {-2, 0}},
     {-1, 1}},
    {button_activate_sound_first_calls_play_sound, 1, {{-1, 72}}, {-1, 0}},
};
// End of reference cases xvytsptkgv.

// Reference cases, generated: set jshrnrqzms, 5 cases. Do not edit by hand.
enum WindowFocusFallbackBuffer : int8_t {
    window_focus_fallback_win,
    window_focus_fallback_parent,
    window_focus_fallback_table,
    window_focus_fallback_other
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WindowFocusFallbackRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WindowFocusFallbackCase {
    const char* name{};
    WindowFocusFallbackRef self{};
    WindowFocusFallbackRef from{};
    uint32_t backwards{};
    uint8_t win_hittable{};
    WindowFocusFallbackRef win_parent{};
    WindowFocusFallbackRef parent_table{};
    uint32_t table_focus{};
    WindowFocusFallbackRef result{};
    /// Index into window_focus_fallback_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WindowFocusFallbackCase window_focus_fallback_cases[] = {
    {"shown and hittable",
     {window_focus_fallback_win, 0},
     {-1, 0},
     1u,
     1u,
     {window_focus_fallback_parent, 0},
     {window_focus_fallback_table, 0},
     9805072u,
     {window_focus_fallback_win, 0},
     0,
     1},
    {"hidden asked backwards",
     {window_focus_fallback_win, 0},
     {-1, 0},
     1u,
     1u,
     {window_focus_fallback_parent, 0},
     {window_focus_fallback_table, 0},
     9805072u,
     {window_focus_fallback_other, 0},
     1,
     2},
    {"not hittable asked forwards",
     {window_focus_fallback_win, 0},
     {-1, 0},
     0u,
     0u,
     {window_focus_fallback_parent, 0},
     {window_focus_fallback_table, 0},
     9805072u,
     {window_focus_fallback_other, 0},
     3,
     2},
    {"hidden, asked by the parent",
     {window_focus_fallback_win, 0},
     {window_focus_fallback_parent, 0},
     1u,
     1u,
     {window_focus_fallback_parent, 0},
     {window_focus_fallback_table, 0},
     9805072u,
     {-1, 0},
     5,
     1},
    {"hidden, no parent",
     {window_focus_fallback_win, 0},
     {-1, 0},
     1u,
     1u,
     {-1, 0},
     {window_focus_fallback_table, 0},
     9805072u,
     {-1, 0},
     6,
     1},
};

enum WindowFocusFallbackCalled : uint8_t {
    window_focus_fallback_calls_shown,
    window_focus_fallback_calls_parent_focus
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WindowFocusFallbackCall {
    WindowFocusFallbackCalled called{};
    uint8_t argument_count{};
    WindowFocusFallbackRef arguments[3]{};
    WindowFocusFallbackRef result{};
};

inline constexpr WindowFocusFallbackCall window_focus_fallback_calls[] = {
    {window_focus_fallback_calls_shown, 1, {{window_focus_fallback_win, 0}}, {-1, 1}},
    {window_focus_fallback_calls_shown, 1, {{window_focus_fallback_win, 0}}, {-1, 0}},
    {window_focus_fallback_calls_parent_focus,
     3,
     {{window_focus_fallback_parent, 0}, {window_focus_fallback_win, 0}, {-1, 0}},
     {window_focus_fallback_other, 0}},
    {window_focus_fallback_calls_shown, 1, {{window_focus_fallback_win, 0}}, {-1, 1}},
    {window_focus_fallback_calls_parent_focus,
     3,
     {{window_focus_fallback_parent, 0}, {window_focus_fallback_win, 0}, {-1, 0}},
     {window_focus_fallback_other, 0}},
    {window_focus_fallback_calls_shown, 1, {{window_focus_fallback_win, 0}}, {-1, 0}},
    {window_focus_fallback_calls_shown, 1, {{window_focus_fallback_win, 0}}, {-1, 0}},
};
// End of reference cases jshrnrqzms.

int32_t read_i32(const uint8_t* bytes, int32_t offset) {
    int32_t value = 0;
    std::memcpy(&value, bytes + offset, sizeof value);
    return value;
}

void write_i32(uint8_t* bytes, int32_t offset, int32_t value) {
    std::memcpy(bytes + offset, &value, sizeof value);
}

// The edit box buffer of a reference case before the call: width, length,
// caret and inset at the record's offsets, every other byte 0.
constexpr int32_t k_box_bytes = 160;
constexpr int32_t k_box_width = 12;
constexpr int32_t k_box_length = 0x7d;
constexpr int32_t k_box_caret = 0x81;
constexpr int32_t k_box_inset = 0x89;

void box_image(uint8_t* image, int32_t width, int32_t length, int32_t caret, int32_t inset) {
    std::memset(image, 0, k_box_bytes);
    write_i32(image, k_box_width, width);
    write_i32(image, k_box_length, length);
    write_i32(image, k_box_caret, caret);
    write_i32(image, k_box_inset, inset);
}

// The edit box's key handler over every reference key: a typed key reaches the
// caller as the one code, Delete and Backspace delete, the caret keys move or
// beep, and every other key, the toolkit's codes among them, takes the
// default handling, which asks the parent.
void test_reference_edit_box_keys(const KgAccess& access) {
    const KeyCodes keys = kingdoms_keys();
    for (const EditBoxOnKeyCase& c : edit_box_on_key_cases) {
        reset_bags();
        clear_log();
        KingdomsEditBox parent{};
        KingdomsEditBox box{};
        place(parent.window, 0, 0, 300, 300);
        place(box.window, 0, 0, c.box_width, 10);
        box.limit_index = c.box_length;
        box.moving_index = c.box_caret;
        box.inset = c.box_inset;
        link(box, parent);
        KgMessage msg;
        msg.code = c.msg_code;
        msg.key = c.msg_key;
        const KgMessage* sent = c.msg_ref.buffer == -1 ? nullptr : &msg;
        const bool handled = ops::edit_box_key_down(&box, sent, keys, access);
        check(handled == (c.result != 0), c.name);
        uint8_t image[k_box_bytes];
        box_image(image, c.box_width, c.box_length, c.box_caret, c.box_inset);
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const EditBoxOnKeyChange& change = edit_box_on_key_changes[i];
            if (change.buffer == edit_box_on_key_box) {
                image[change.offset] = change.value;
            }
        }
        check(box.limit_index == read_i32(image, k_box_length), c.name);
        check(box.moving_index == read_i32(image, k_box_caret), c.name);
        check(g_log_count == static_cast<int32_t>(c.call_count), c.name);
        for (uint32_t k = 0; k < c.call_count && k < static_cast<uint32_t>(g_log_count); ++k) {
            const EditBoxOnKeyCall& call = edit_box_on_key_calls[c.first_call + k];
            const Event& event = g_log[k];
            bool same = false;
            switch (call.called) {
            case edit_box_on_key_calls_insert_key:
                same = event.kind == Ev::insert_key && event.a == call.arguments[1].offset;
                break;
            case edit_box_on_key_calls_delete_char:
                same = event.kind == Ev::delete_char && event.a == call.arguments[1].offset;
                break;
            case edit_box_on_key_calls_beep:
                same = event.kind == Ev::beep;
                break;
            case edit_box_on_key_calls_default_key:
                same = event.kind == Ev::slot && event.a == k_slot_key_down &&
                       event.b == id_of(&parent);
                break;
            }
            check(same, c.name);
        }
    }
}

// The reference caption cases: the length and the caret are the byte length
// of the whole text, the copy keeps 128 bytes and ends the buffer, and the
// trim loop deletes while the measure is wider than the box less twice its
// inset, an empty text included.
void test_reference_edit_box_text(const KgAccess& access) {
    static char long_text[201];
    std::memset(long_text, 'a', 200);
    long_text[200] = '\0';
    const char* const sources[] = {"\xc3\xa9x", "", "abcd", "abcd", long_text, nullptr};
    constexpr std::size_t case_count =
        sizeof edit_box_set_text_cases / sizeof edit_box_set_text_cases[0];
    static_assert(case_count == sizeof sources / sizeof sources[0]);
    for (std::size_t n = 0; n < case_count; ++n) {
        const EditBoxSetTextCase& c = edit_box_set_text_cases[n];
        reset_bags();
        clear_log();
        KingdomsEditBox box{};
        place(box.window, 0, 0, c.box_width, 10);
        box.limit_index = c.box_length;
        box.moving_index = c.box_caret;
        box.inset = c.box_inset;
        std::memset(g_box_text, 0xee, sizeof g_box_text);
        g_delete_widens = true;
        const char* text = c.text.buffer == -1 ? nullptr : sources[n];
        ops::edit_box_set_caption(&box, text, 128, 127, ops::TrimStop::never, access);
        g_delete_widens = false;
        uint8_t image[k_box_bytes];
        box_image(image, c.box_width, c.box_length, c.box_caret, c.box_inset);
        uint8_t text_after[128];
        std::memset(text_after, 0xee, sizeof text_after);
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const EditBoxSetTextChange& change = edit_box_set_text_changes[i];
            if (change.buffer == edit_box_set_text_box) {
                image[change.offset] = change.value;
            } else if (change.buffer == edit_box_set_text_dst) {
                text_after[change.offset] = change.value;
            }
        }
        check(box.window.width == read_i32(image, k_box_width), c.name);
        check(box.limit_index == read_i32(image, k_box_length), c.name);
        check(box.moving_index == read_i32(image, k_box_caret), c.name);
        check(std::memcmp(text_after, g_box_text, sizeof text_after) == 0, c.name);
        check(g_log_count == static_cast<int32_t>(c.call_count), c.name);
        for (uint32_t k = 0; k < c.call_count && k < static_cast<uint32_t>(g_log_count); ++k) {
            const EditBoxSetTextCall& call = edit_box_set_text_calls[c.first_call + k];
            const Event& event = g_log[k];
            const bool same =
                call.called == edit_box_set_text_calls_measure
                    ? event.kind == Ev::measure
                    : event.kind == Ev::delete_char && event.a == call.arguments[1].offset;
            check(same, c.name);
        }
    }
    // The bytes c3 a9 78 are three, as the first case gives.
    check(edit_box_set_text_changes[0].value == 3, "the two-byte character counts as two");

    // The toolkit's rule stops at an empty field: an empty text that does not
    // fit deletes nothing.
    reset_bags();
    clear_log();
    KingdomsEditBox box{};
    place(box.window, 0, 0, 50, 10);
    g_delete_widens = true;
    ops::edit_box_set_caption(&box, "", 128, 127, ops::TrimStop::at_empty, access);
    g_delete_widens = false;
    check(count_of(Ev::delete_char) == 0 && count_of(Ev::measure) == 1, "an empty field stops");
}

// Plays slot 2 and notifies the parent in the order the case gives.
template <class Case, std::size_t N, class Call, std::size_t M>
void replay_activate(
    const Case (&cases)[N],
    const Call (&calls)[M],
    int32_t play_kind,
    int32_t parent_buffer,
    ops::ActivateOrder order,
    const KgAccess& access
) {
    for (const Case& c : cases) {
        reset_bags();
        clear_log();
        KingdomsWindow parent{};
        KingdomsWindow button{};
        place(parent, 0, 0, 100, 100);
        place(button, 0, 0, 10, 10);
        give_rows(button, 4, -1, -1, -1);
        for (int32_t i = 0; i < 4; ++i) {
            access.set_sound_at(button, i, c.sounds_handles[i]);
        }
        if (c.button_parent.buffer == parent_buffer) {
            link(button, parent);
        }
        ops::button_activate(&button, 2, 1, order, access);
        check(g_log_count == static_cast<int32_t>(c.call_count), c.name);
        for (uint32_t k = 0; k < c.call_count && k < static_cast<uint32_t>(g_log_count); ++k) {
            const Call& call = calls[c.first_call + k];
            const Event& event = g_log[k];
            const bool same =
                static_cast<int32_t>(call.called) == play_kind
                    ? event.kind == Ev::play_sound && event.a == call.arguments[0].offset
                    : event.kind == Ev::notify && event.a == id_of(&parent) && event.b == 1 &&
                          event.c == 0;
            check(same, c.name);
        }
    }
}

void test_reference_activate(const KgAccess& access) {
    replay_activate(
        button_activate_notify_first_cases,
        button_activate_notify_first_calls,
        button_activate_notify_first_calls_play_sound,
        button_activate_notify_first_parent,
        ops::ActivateOrder::notify_first,
        access
    );
    replay_activate(
        button_activate_sound_first_cases,
        button_activate_sound_first_calls,
        button_activate_sound_first_calls_play_sound,
        button_activate_sound_first_parent,
        ops::ActivateOrder::sound_first,
        access
    );
}

// The reference focus fallback: a shown record with its hit byte set takes the
// focus; otherwise the parent is asked forwards whatever direction the record
// was asked in, unless there is none or it is the one asking.
void test_reference_focus_fallback(const KgAccess& access) {
    for (const WindowFocusFallbackCase& c : window_focus_fallback_cases) {
        reset_bags();
        clear_log();
        KingdomsWindow parent{};
        KingdomsWindow win{};
        KingdomsWindow other{};
        place(parent, 0, 0, 100, 100);
        place(win, 0, 0, 10, 10);
        // The first call of each case is the shown query, with its answer.
        win.enabled = window_focus_fallback_calls[c.first_call].result.offset != 0 ? 1 : 0;
        win.hittable = c.win_hittable;
        if (c.win_parent.buffer == window_focus_fallback_parent) {
            link(win, parent);
        }
        g_focus_answer = &other;
        KingdomsWindow* from = c.from.buffer == window_focus_fallback_parent ? &parent : nullptr;
        KingdomsWindow* got = ops::window_default_focus_target(
            &win, from, c.backwards != 0, ops::ParentAsk::forwards, access
        );
        KingdomsWindow* want = nullptr;
        if (c.result.buffer == window_focus_fallback_win) {
            want = &win;
        } else if (c.result.buffer == window_focus_fallback_other) {
            want = &other;
        }
        check(got == want, c.name);
        int32_t asked = 0;
        for (uint32_t k = 0; k < c.call_count; ++k) {
            const WindowFocusFallbackCall& call = window_focus_fallback_calls[c.first_call + k];
            if (call.called != window_focus_fallback_calls_parent_focus) {
                continue;
            }
            ++asked;
            const Event event = first_of(Ev::focus);
            check(
                event.a == id_of(&parent) && event.b == id_of(&win) &&
                    event.c == call.arguments[2].offset,
                c.name
            );
        }
        check(count_of(Ev::focus) == asked, c.name);
        g_focus_answer = nullptr;
    }
}

// The toolkit's rule asks the parent in the record's own direction. Dialogs
// and frames that fall back pass the caller's choice on.
void test_focus_directions(const KgAccess& access) {
    reset_bags();
    clear_log();
    KingdomsWindow parent{};
    KingdomsWindow win{};
    place(parent, 0, 0, 100, 100);
    place(win, 0, 0, 10, 10);
    win.enabled = 0;
    link(win, parent);
    (void)ops::window_default_focus_target(
        &win, static_cast<KingdomsWindow*>(nullptr), true, ops::ParentAsk::same_direction, access
    );
    check(first_of(Ev::focus).c == 1, "the toolkit asks the parent backwards");

    clear_log();
    (void)ops::dialog_focus_target(
        &win, static_cast<KingdomsWindow*>(nullptr), true, ops::ParentAsk::forwards, access
    );
    check(first_of(Ev::focus).c == 0, "a hidden dialog asked backwards asks its parent forwards");
    clear_log();
    (void)ops::dialog_focus_target(
        &win, static_cast<KingdomsWindow*>(nullptr), true, ops::ParentAsk::same_direction, access
    );
    check(first_of(Ev::focus).c == 1, "the toolkit's dialog asks its parent backwards");

    reset_bags();
    clear_log();
    KingdomsWindow frame_parent{};
    place(frame_parent, 0, 0, 200, 200);
    KingdomsIWnd frame{};
    place(frame.window.window, 0, 0, 20, 20);
    frame.window.window.enabled = 0;
    frame.window.filled = 1;
    link(frame, frame_parent);
    (void)ops::iwnd_focus_target(
        &frame, static_cast<KingdomsIWnd*>(nullptr), true, ops::ParentAsk::forwards, access
    );
    check(first_of(Ev::focus).c == 0, "a minimised frame asks its parent forwards");
    clear_log();
    (void)ops::iwnd_focus_target(
        &frame, static_cast<KingdomsIWnd*>(nullptr), true, ops::ParentAsk::same_direction, access
    );
    check(first_of(Ev::focus).c == 1, "the toolkit's frame asks its parent backwards");
}

void test_window(const KgAccess& access) {
    reset_bags();
    clear_log();
    const int* ops = nullptr;
    KingdomsWindow window{};
    ops::window_init(&window, ops, 2, 1, access);
    check(window.state_count == 2 && window.state_index == 1, "initial state");
    check(window.brush_id == 4 && window.hittable == 1, "initial colour and focus byte");
    ops::window_set_width(&window, 40, access);
    ops::window_set_height(&window, 18, access);
    check(window.width == 40 && window.height == 18, "width and height");
    ops::window_set_size(&window, 30, 12, access);
    check(window.width == 30 && window.height == 12, "size");
    ops::window_set_rect(&window, 10, 20, 14, 23, 0, access);
    check(
        window.left == 10 && window.top == 20 && window.width == 4 && window.height == 3, "span 0"
    );
    ops::window_set_name(&window, "named", access);
    check(window.name != 0 && std::strcmp(access.name(window), "named") == 0, "name is a slot");
    check(ops::window_is_named(&window, "named", access), "name matches");
    const char* const names[] = {"Disabled", "Normal"};
    check(ops::window_plain_state_index(&window, "Normal", names, 2, access) == 1, "state index");
    check(
        std::strcmp(ops::window_plain_state_name(&window, 1, names, 2, access), "Normal") == 0,
        "state name"
    );
    check(ops::window_plain_draw(&window), "plain draw");
    check(ops::window_is_pressed(&window, 1, access), "pressed state");
    ops::window_set_state_count(&window, 3, access);
    ops::window_set_state(&window, 0, access);
    check(window.state_index == 0 && window.state_count == 3, "state 0 is stored");
    ops::window_set_state_text(&window, 0, "hi", 0, access);
    ops::window_set_state_sound(&window, 0, 9, access);
    check(access.text_at(window, 0) == 8 && access.sound_at(window, 0) == 9, "state resources");
    ops::window_set_font(&window, "face", access);
    check(window.font_id == 6, "font by name");
    ops::window_set_color(&window, 1, 2, 3, 4, access);
    check(window.brush_id == 4, "colour");
    window.enabled = 1;
    check(ops::window_is_shown(&window, access), "shown with no parent");
    KingdomsWindow parent{};
    place(parent, 0, 0, 200, 200);
    window.font_id = -1;
    ops::window_set_parent(&window, &parent, 0, access);
    check(window.parent != 0 && access.parent(&window) == &parent, "parent is a slot");
    check(parent.children_begin != 0, "children are a slot");
    ops::window_move_by(&window, 2, 3, 0, access);
    check(window.left == 12 && window.top == 23, "move by");
    ops::window_move_to(&window, 4, 5, 0, access);
    check(window.left == 4 && window.top == 5, "move to");
    ops::window_set_bounds(
        &window, 1, 2, 8, 9, static_cast<KingdomsWindow*>(nullptr), true, access
    );
    check(window.left == 1 && window.width == 8 && window.enabled == 1, "bounds");
    KingdomsWindow created{};
    ops::window_create(
        &created, "made", 0, 0, 3, 4, static_cast<KingdomsWindow*>(nullptr), true, access
    );
    check(created.enabled == 1 && std::strcmp(access.name(created), "made") == 0, "create");
    check(ops::window_find_named(&parent, "named", nullptr, access) == nullptr, "renamed away");
    ops::window_set_name(&window, "child", access);
    ops::window_set_parent(&window, &parent, -1, access);
    check(ops::window_find_named(&parent, "child", "Window", access) == &window, "find named");
    check(ops::window_find_named(&parent, "child", "Button", access) == nullptr, "class filter");
    window.enabled = 1;
    parent.enabled = 1;
    check(ops::window_hit_test(&parent, 1, 2, access) == &window, "deepest hit");
    check(ops::window_default_contains(&window, window.left, window.top, access), "contains");
    check(
        ops::window_default_child_at(&parent, window.left, window.top, access) == &parent,
        "child at"
    );
    const ops::DispatchCodes codes = kingdoms_codes();
    clear_log();
    check(ops::window_send(&window, codes.draw, codes, access), "send draw");
    check(slot_logged(k_slot_draw), "draw slot ran");
    window.active = 1;
    check(
        ops::window_default_focus_target(
            &window, static_cast<KingdomsWindow*>(nullptr), false, ops::ParentAsk::forwards, access
        ) == &window,
        "focus target"
    );
    ops::window_keep_place(&window, access);
    check(window.close == 1, "keep place");
    ops::window_move_child_last(&parent, &window, access);
    const KeyCodes keys = kingdoms_keys();
    KgMessage f6;
    f6.code = codes.key_down;
    f6.key = keys.f6;
    clear_log();
    check(!ops::window_default_key_down(&window, &f6, keys, access), "f6 is not consumed");
    check(g_log_count == 0, "f6 asks no parent");
    KgMessage tab;
    tab.key = keys.tab;
    g_keys_down[0] = keys.shift;
    g_focus_answer = &created;
    clear_log();
    check(ops::window_default_key_down(&window, &tab, keys, access), "tab is handled");
    check(first_of(Ev::focus).a == id_of(&parent) && first_of(Ev::focus).c == 1, "shift tab");
    check(first_of(Ev::desktop_focus).a == id_of(&created), "tab focuses the target");
    g_keys_down[0] = -1;
    g_focus_answer = nullptr;
    ops::window_play_sound(&window, 0, access);
    ops::window_pulse_tree(&window, access);
    clear_log();
    ops::window_notify_parent(&window, 5, 6, access);
    check(
        first_of(Ev::notify).a == id_of(&parent) && first_of(Ev::notify).b == 5 &&
            first_of(Ev::notify).c == 6,
        "notify parent"
    );
    bool found = false;
    check(ops::scan_start(&parent, &window, false, true, &found, access) == 0, "scan start wraps");
    check(found, "scan finds the child slot");
    ops::window_release(&created, access);
    ops::window_destroy(&window, access);
    check(bag_of(&parent).child_count == 0, "destroy unlinks the child");
}

// Every dispatch code runs its own slot; a code with no slot is not handled.
void test_dispatch(const KgAccess& access) {
    reset_bags();
    const ops::DispatchCodes codes = kingdoms_codes();
    KingdomsWindow window{};
    place(window, 0, 0, 10, 10);
    for (int32_t slot = 0; slot < 18; ++slot) {
        clear_log();
        KgMessage msg;
        msg.code = 101 + slot;
        check(ops::window_dispatch(&window, &msg, codes, access), "a dispatch code is handled");
        check(g_log_count == 1 && g_log[0].kind == Ev::slot && g_log[0].a == slot, "its slot");
    }
    clear_log();
    KgMessage wheel;
    wheel.code = 118;
    check(ops::window_dispatch(&window, &wheel, codes, access), "the wheel is dispatched");
    check(slot_logged(k_slot_wheel), "the wheel reaches the wheel slot");
    KgMessage unknown;
    unknown.code = 100;
    clear_log();
    check(!ops::window_dispatch(&window, &unknown, codes, access), "an unknown code");
    check(g_log_count == 0, "an unknown code runs no slot");
}

// State rows: an image is retained, an old text and an old font are
// released, a negative count is stored as 0 and only a sound inside the
// count plays.
void test_state_handles(const KgAccess& access) {
    reset_bags();
    clear_log();
    KingdomsWindow window{};
    place(window, 0, 0, 10, 10);
    give_rows(window, 3, -1, -1, -1);
    ops::window_set_state_image(&window, 1, 7, access);
    check(access.image_at(window, 1) == 7, "state image stored");
    check(count_of(Ev::add_image) == 1 && first_of(Ev::add_image).a == 7, "state image retained");
    clear_log();
    ops::window_set_state_image(&window, 1, 11, access);
    check(first_of(Ev::release_image).a == 7, "the old image is released");
    ops::window_set_state_text(&window, 2, "one", 0, access);
    clear_log();
    ops::window_set_state_text(&window, 2, "two", 0, access);
    check(
        count_of(Ev::release_text) == 1 && first_of(Ev::release_text).a == 8,
        "the old text is released"
    );
    clear_log();
    ops::window_set_state_text(&window, 2, "", 0, access);
    check(access.text_at(window, 2) == -1, "an empty text stores no handle");
    clear_log();
    ops::window_play_sound(&window, 3, access);
    check(count_of(Ev::play_sound) == 0, "a sound at the count does not play");
    access.set_sound_at(window, 2, 44);
    ops::window_play_sound(&window, 2, access);
    check(count_of(Ev::play_sound) == 1 && first_of(Ev::play_sound).a == 44, "last sound plays");
    ops::window_play_sound(&window, -1, access);
    check(count_of(Ev::play_sound) == 1, "a negative index does not play");

    window.font_id = 6;
    clear_log();
    ops::window_set_font_handle(&window, 5, access);
    check(window.font_id == 5, "font handle");
    check(first_of(Ev::release_font).a == 6, "the old font is released");
    check(first_of(Ev::add_font).a == 5, "the new font is retained");
    clear_log();
    ops::window_set_font_handle(&window, -3, access);
    check(window.font_id == -1 && count_of(Ev::add_font) == 0, "no font stores the empty handle");

    ops::window_set_state_count(&window, -3, access);
    check(window.state_count == 0, "a negative state count is stored as 0");

    reset_bags();
    clear_log();
    KingdomsWindow released{};
    place(released, 0, 0, 10, 10);
    released.help_text = 12;
    released.brush_id = 4;
    released.font_id = 5;
    ops::window_release(&released, access);
    check(first_of(Ev::release_text).a == 12 && released.help_text == -1, "help text released");
    check(first_of(Ev::release_color).a == 4 && first_of(Ev::release_font).a == 5, "handles");
}

// A child with no font takes the parent's, retained; one with a font keeps it.
void test_parent_font(const KgAccess& access) {
    reset_bags();
    clear_log();
    KingdomsWindow parent{};
    KingdomsWindow child{};
    place(parent, 0, 0, 100, 100);
    place(child, 0, 0, 10, 10);
    parent.font_id = 6;
    ops::window_set_parent(&child, &parent, -1, access);
    check(child.font_id == 6 && first_of(Ev::add_font).a == 6, "the parent's font is handed down");
    KingdomsWindow own{};
    place(own, 0, 0, 10, 10);
    own.font_id = 3;
    clear_log();
    ops::window_set_parent(&own, &parent, -1, access);
    check(own.font_id == 3 && count_of(Ev::add_font) == 0, "a child's own font is kept");
}

// A key release goes to the parent; a pointer move sets the cursor when the
// point is inside or the record holds the capture; a raise moves the record
// last unless it keeps its place.
void test_default_handlers(const KgAccess& access) {
    reset_bags();
    clear_log();
    KingdomsWindow parent{};
    KingdomsWindow a{};
    KingdomsWindow b{};
    place(parent, 0, 0, 100, 100);
    place(a, 10, 10, 10, 10);
    place(b, 30, 10, 10, 10);
    link(a, parent);
    link(b, parent);
    KgMessage up;
    up.key = 5;
    check(ops::window_default_key_up(&a, &up, access), "key up answered by the parent");
    check(
        count_of(Ev::slot) == 1 && g_log[0].a == k_slot_key_up && g_log[0].b == id_of(&parent),
        "key up goes to the parent"
    );
    clear_log();
    check(!ops::window_default_key_up(&parent, &up, access), "no parent, no key up");

    a.cursor_id = 7;
    KgMessage outside;
    outside.x = 90;
    outside.y = 90;
    clear_log();
    check(!ops::window_default_mouse_move(&a, &outside, access), "a move outside is not handled");
    check(count_of(Ev::cursor) == 0, "a move outside sets no cursor");
    g_captured = &a;
    check(ops::window_default_mouse_move(&a, &outside, access), "the capture takes a move outside");
    check(first_of(Ev::cursor).a == 7, "the capture sets its cursor");
    g_captured = nullptr;

    clear_log();
    a.close = 1;
    ops::window_default_raise(&a, access);
    check(bag_of(&parent).children[0] == &a, "a record that keeps its place stays first");
    check(first_of(Ev::raise).a == id_of(&parent), "the parent is raised");
    a.close = 0;
    ops::window_default_raise(&a, access);
    check(bag_of(&parent).children[1] == &a, "a raised record moves last");
}

// A hidden record paints nothing and draws no child; a shown one paints its
// state image, or its colour when it has no image, then draws its children.
void test_background(const KgAccess& access) {
    reset_bags();
    const ops::DispatchCodes codes = kingdoms_codes();
    KingdomsWindow window{};
    KingdomsWindow child{};
    place(window, 3, 0, 50, 50);
    place(child, 4, 4, 5, 5);
    link(child, window);
    give_rows(window, 2, -1, -1, -1);
    window.state_index = 1;
    window.brush_id = 4;
    access.set_image_at(window, 1, 21);
    clear_log();
    check(ops::window_draw_background(&window, codes, access), "background handled");
    check(count_of(Ev::draw_image) == 1 && first_of(Ev::draw_image).b == 21, "the image is drawn");
    check(count_of(Ev::fill_color) == 0, "an image hides the colour");
    check(first_of(Ev::slot).a == k_slot_draw && first_of(Ev::slot).b == id_of(&child), "child");
    access.set_image_at(window, 1, -1);
    clear_log();
    check(ops::window_draw_background(&window, codes, access), "colour handled");
    check(first_of(Ev::fill_color).a == 3 && first_of(Ev::fill_color).b == 4, "colour painted");
    window.enabled = 0;
    clear_log();
    check(ops::window_draw_background(&window, codes, access), "hidden handled");
    check(g_log_count == 0, "a hidden window paints nothing and draws no child");
}

void test_buttons(const KgAccess& access) {
    reset_bags();
    clear_log();
    KingdomsWindow parent{};
    KingdomsWindow button{};
    place(parent, 0, 0, 100, 100);
    place(button, 0, 0, 10, 10);
    link(button, parent);
    button.state_count = 5;
    button.state_index = 1;
    KgMessage press;
    press.x = 1;
    press.y = 1;
    const PressRule rule{g_pressed, 2, 4};
    check(ops::button_left_up(&button, &press, rule, access), "button release");
    check(button.state_index == 4, "release state is 4");
    check(count_of(Ev::release_capture) == 1 && count_of(Ev::activate) == 1, "release activates");
    button.state_index = 3;
    check(ops::button_left_up(&button, &press, rule, access), "second pressed state");
    check(button.state_index == 4, "state 3 also releases to 4");
    button.state_index = 3;
    KgMessage away;
    away.x = 50;
    away.y = 50;
    clear_log();
    check(ops::button_left_up(&button, &away, rule, access), "release outside");
    check(button.state_index == 4 && count_of(Ev::activate) == 0, "outside does not activate");

    button.state_index = 1;
    clear_log();
    check(ops::scroll_button_left_up(&button, &press, 1, 2, 200, access), "scroll release");
    check(button.state_index == 2, "scroll returns to unpressed");
    check(first_of(Ev::notify).a == id_of(&parent) && first_of(Ev::notify).b == 200, "released");
    check(count_of(Ev::release_capture) == 1, "scroll release drops the capture");

    press.buttons = 1;
    g_captured = &button;
    button.state_index = 2;
    clear_log();
    check(ops::scroll_button_mouse_move(&button, &press, 0, 1, 2, 3, 1, access), "scroll drag");
    check(button.state_index == 1, "a drag inside shows pressed");
    check(first_of(Ev::notify).b == 3, "the parent hears the drag");
    KgMessage drag_out = away;
    drag_out.buttons = 1;
    check(ops::scroll_button_mouse_move(&button, &drag_out, 0, 1, 2, 3, 1, access), "drag out");
    check(button.state_index == 2, "a drag outside shows unpressed");
    button.state_index = 0;
    clear_log();
    check(ops::scroll_button_mouse_move(&button, &press, 0, 1, 2, 3, 1, access), "disabled drag");
    check(count_of(Ev::release_capture) == 1 && count_of(Ev::notify) == 0, "disabled drops");
    g_captured = nullptr;
}

// The slider's keys, with the Kingdoms codes. The toolkit's Page Up is the
// Kingdoms End, which the slider leaves to the default handling.
void test_slider(const KgAccess& access) {
    reset_bags();
    const int* ops = nullptr;
    KingdomsSlider slider{};
    ops::slider_init(&slider, ops, 10, 2, 1, 30, 3, 1, access);
    check(slider.repeat_delay == 30, "slider repeat delay is 30");
    check(slider.maximum == 10 && slider.value == 2 && slider.step == 1, "slider range");
    check(slider.window.state_count == 3 && slider.window.state_index == 1, "slider states");
    check(offsetof(KingdomsSlider, repeat_delay) % 4 != 0, "repeat delay is unaligned");
    KingdomsWindow parent{};
    place(parent, 0, 0, 100, 100);
    link(slider, parent);
    const KeyCodes keys = kingdoms_keys();

    struct SliderKey {
        int32_t key;
        int32_t after;
        const char* what;
    };

    const SliderKey moves[] = {
        {0x191, 9, "page up adds the step"},
        {0x192, 1, "page down takes the step"},
        {0x193, 4, "left takes one"},
        {0x196, 4, "down takes one"},
        {0x194, 6, "up adds one"},
        {0x195, 6, "right adds one"},
    };
    for (const SliderKey& move : moves) {
        slider.value = 5;
        slider.step = 4;
        KgMessage msg;
        msg.code = 106;
        msg.key = move.key;
        clear_log();
        check(ops::slider_key_down(&slider, &msg, keys, 0, 106, access), move.what);
        check(slider.value == move.after && g_log_count == 0, move.what);
    }
    slider.value = 5;
    KgMessage end;
    end.code = 106;
    end.key = 0x190;
    clear_log();
    check(ops::slider_key_down(&slider, &end, keys, 0, 106, access), "end goes to the parent");
    check(slider.value == 5 && slot_logged(k_slot_key_down), "the toolkit's page up does not act");
    KgMessage other_code;
    other_code.code = 107;
    other_code.key = 0x194;
    check(!ops::slider_key_down(&slider, &other_code, keys, 0, 106, access), "only key down");
    slider.window.state_index = 0;
    KgMessage up;
    up.code = 106;
    up.key = 0x194;
    check(!ops::slider_key_down(&slider, &up, keys, 0, 106, access), "a disabled slider");
    check(slider.value == 5, "a disabled slider does not move");
    ops::window_release(&slider, access);
}

// The list's keys, with the Kingdoms codes, in both modes.
void test_list(const KgAccess& access) {
    reset_bags();
    KingdomsListBox list{};
    KingdomsWindow parent{};
    place(parent, 0, 0, 100, 100);
    place(list.window, 0, 0, 50, 50);
    link(list, parent);
    const KeyCodes keys = kingdoms_keys();

    struct ListKey {
        int32_t key;
        int32_t selection;
        const char* what;
    };

    const ListKey picks[] = {
        {0x18f, 0, "home selects the first row"},
        {0x190, 9, "end selects the last row"},
        {0x191, 2, "page up goes back a page"},
        {0x192, 8, "page down goes on a page"},
        {0x194, 4, "up goes back a row"},
        {0x196, 6, "down goes on a row"},
    };
    for (const ListKey& pick : picks) {
        list.item_count = 10;
        list.selection = 5;
        list.item_limit = 3;
        KgMessage msg;
        msg.code = 106;
        msg.key = pick.key;
        clear_log();
        check(ops::list_key_down(&list, &msg, keys, 106, access), pick.what);
        check(list.selection == pick.selection && g_log_count == 0, pick.what);
    }

    struct LogKey {
        int32_t key;
        int32_t top;
        const char* what;
    };

    const LogKey scrolls[] = {
        {0x18f, 0, "home scrolls to the top"},
        {0x190, 100, "end scrolls to the end"},
        {0x191, 1, "page up scrolls back a page"},
        {0x192, 7, "page down scrolls on a page"},
        {0x194, 3, "up scrolls back a row"},
        {0x196, 5, "down scrolls on a row"},
    };
    list.rows_at_bottom = 1;
    for (const LogKey& scroll : scrolls) {
        list.item_count = 10;
        list.first_visible = 4;
        list.last_visible = 6;
        list.selection = 5;
        list.item_limit = 3;
        KgMessage msg;
        msg.code = 106;
        msg.key = scroll.key;
        check(ops::list_key_down(&list, &msg, keys, 106, access), scroll.what);
        check(list.first_visible == scroll.top && list.selection == 5, scroll.what);
    }
    list.rows_at_bottom = 0;
    list.selection = 0;
    KgMessage page_up;
    page_up.code = 106;
    page_up.key = 0x191;
    check(ops::list_key_down(&list, &page_up, keys, 106, access) && list.selection == 0, "top");
    KgMessage left;
    left.code = 106;
    left.key = 0x193;
    clear_log();
    check(ops::list_key_down(&list, &left, keys, 106, access), "left goes to the parent");
    check(slot_logged(k_slot_key_down), "the list leaves left to the default handling");
}

// The single edit's keys, with the Kingdoms codes and no disabled or
// composition test.
void test_single_edit(const KgAccess& access) {
    reset_bags();
    const KeyCodes keys = kingdoms_keys();
    const ops::TextKeyRules none{.skip_when_disabled = false, .hold_composition = false};
    KingdomsWindow parent{};
    KingdomsSingleEdit edit{};
    place(parent, 0, 0, 100, 100);
    place(edit.window, 0, 0, 50, 10);
    link(edit, parent);
    edit.window.state_index = 0;
    edit.text_length = 4;
    edit.caret = 4;
    edit.notifies_typing = 1;

    KgMessage typed;
    typed.key = 0xE9;
    clear_log();
    check(ops::single_edit_key_down(&edit, &typed, keys, 0, none, access), "a disabled edit types");
    check(
        first_of(Ev::insert_char).a == 1 && first_of(Ev::insert_char).b == 0xE9,
        "a typed character is the one byte"
    );
    check(count_of(Ev::notify_changed) == 1, "typing runs the change call");
    check(count_of(Ev::composing) == 0, "no composition is asked");

    struct EditKey {
        int32_t key;
        Ev kind;
        int32_t value;
        const char* what;
    };

    const EditKey moves[] = {
        {0x190, Ev::move_end, 1, "end extends with shift"},
        {0x18f, Ev::move_home, 1, "home extends with shift"},
        {0x193, Ev::move_left, 1, "left extends with shift"},
        {0x195, Ev::move_right, 1, "right extends with shift"},
        {8, Ev::erase_char, 0, "backspace erases backwards"},
        {0x18e, Ev::erase_char, 1, "delete erases forwards"},
    };
    g_keys_down[0] = keys.shift;
    for (const EditKey& move : moves) {
        KgMessage msg;
        msg.key = move.key;
        clear_log();
        check(ops::single_edit_key_down(&edit, &msg, keys, 0, none, access), move.what);
        check(
            g_log_count == 1 && g_log[0].kind == move.kind && g_log[0].a == move.value, move.what
        );
    }
    g_keys_down[1] = keys.control;
    KgMessage left;
    left.key = 0x193;
    clear_log();
    check(ops::single_edit_key_down(&edit, &left, keys, 0, none, access), "control left");
    check(first_of(Ev::move_word_left).a == 1, "control left moves by word");
    KgMessage right;
    right.key = 0x195;
    clear_log();
    check(ops::single_edit_key_down(&edit, &right, keys, 0, none, access), "control right");
    check(first_of(Ev::move_word_right).a == 1, "control right moves by word");
    g_keys_down[0] = -1;
    g_keys_down[1] = -1;
    edit.selection_start = 1;
    edit.selection_end = 3;
    KgMessage back;
    back.key = 8;
    clear_log();
    check(ops::single_edit_key_down(&edit, &back, keys, 0, none, access), "backspace selection");
    check(count_of(Ev::erase_selection) == 1 && count_of(Ev::erase_char) == 0, "selection goes");

    KgMessage home;
    home.key = 0x18f;
    g_key_queries = 0;
    clear_log();
    check(ops::single_edit_key_down(&edit, &home, keys, 0, none, access), "single edit home");
    check(first_of(Ev::move_home).a == 0 && g_key_queries == 1, "home reads shift once");

    KgMessage toolkit_del;
    toolkit_del.key = 0x18d;
    clear_log();
    check(ops::single_edit_key_down(&edit, &toolkit_del, keys, 0, none, access), "0x18d");
    check(slot_logged(k_slot_key_down) && g_log_count == 1, "the toolkit's delete does not act");

    // The toolkit's rules: a disabled edit passes the key on.
    const ops::TextKeyRules toolkit{.skip_when_disabled = true, .hold_composition = true};
    clear_log();
    check(ops::single_edit_key_down(&edit, &typed, keys, 0, toolkit, access), "disabled");
    check(count_of(Ev::insert_char) == 0 && slot_logged(k_slot_key_down), "disabled passes");
}

void test_containers(const KgAccess& access) {
    reset_bags();
    KingdomsWindow dialog{};
    place(dialog, 10, 10, 20, 20);
    check(
        ops::dialog_focus_target(
            &dialog, static_cast<KingdomsWindow*>(nullptr), false, ops::ParentAsk::forwards, access
        ) == &dialog,
        "dialog keeps focus"
    );
    KgMessage outside;
    clear_log();
    check(ops::dialog_click(&dialog, &outside, access), "dialog click");
    check(count_of(Ev::beep) == 1, "a click outside beeps");
    KgMessage inside;
    inside.x = 12;
    inside.y = 12;
    clear_log();
    check(ops::dialog_click(&dialog, &inside, access) && g_log_count == 0, "inside is silent");

    // Children 0 and 2 take the focus: a backward scan from the first child
    // wraps to the last, a forward one from the last wraps to the first.
    KingdomsWindow c0{};
    KingdomsWindow c1{};
    KingdomsWindow c2{};
    place(c0, 10, 10, 2, 2);
    place(c1, 12, 10, 2, 2);
    place(c2, 14, 10, 2, 2);
    link(c0, dialog);
    link(c1, dialog);
    link(c2, dialog);
    c0.brush_id = k_takes_focus;
    c2.brush_id = k_takes_focus;
    check(ops::scan_children_wrapping(&dialog, &c0, true, access) == &c2, "backwards wraps");
    check(ops::scan_children_wrapping(&dialog, &c2, false, access) == &c0, "forwards wraps");
    c0.brush_id = 0;
    check(ops::scan_children_wrapping(&dialog, &c1, true, access) == &c2, "wraps past the first");
    clear_log();
    check(ops::scan_children_wrapping(&dialog, &c2, true, access) == &c2, "a lap returns to it");
    check(count_of(Ev::focus) == 3, "a lap asks each child once");

    KingdomsIWnd frame{};
    place(frame.window.window, 10, 10, 20, 20);
    frame.window.window.hittable = 1;
    KgMessage down;
    down.x = 12;
    down.y = 14;
    clear_log();
    check(ops::iwnd_left_down(&frame, &down, access), "frame press");
    check(frame.dragging == 1 && frame.anchor_x == 12 && frame.anchor_y == 14, "drag point");
    check(count_of(Ev::capture) == 1, "a press captures");
    check(offsetof(KingdomsIWnd, anchor_x) % 4 != 0, "anchor is unaligned");
    KgMessage drag;
    drag.x = 16;
    drag.y = 18;
    check(ops::iwnd_mouse_move(&frame, &drag, 5, access), "frame drag");
    check(frame.window.window.left == 14 && frame.window.window.top == 14, "open frame moved");
    check(frame.anchor_x == 16 && frame.anchor_y == 18, "the drag point follows");
    KgMessage far_left;
    far_left.x = 16 - 25;
    far_left.y = 18;
    check(ops::iwnd_mouse_move(&frame, &far_left, 5, access), "open frame dragged left");
    check(frame.window.window.left == -11, "an open frame may leave the desktop to its margin");
    frame.window.filled = 1;
    frame.anchor_x = 0;
    frame.anchor_y = 0;
    frame.window.window.left = 10;
    KgMessage minimised_left;
    minimised_left.x = -15;
    minimised_left.y = 0;
    check(ops::iwnd_mouse_move(&frame, &minimised_left, 5, access), "minimised drag left");
    check(frame.window.window.left == 0, "a minimised frame stops at the left edge");
    frame.window.window.left = 600;
    frame.anchor_x = 0;
    KgMessage minimised_right;
    minimised_right.x = 50;
    minimised_right.y = 0;
    check(ops::iwnd_mouse_move(&frame, &minimised_right, 5, access), "minimised drag right");
    check(frame.window.window.left == 620, "a minimised frame keeps its width on the desktop");
    frame.window.filled = 0;
    frame.window.window.enabled = 1;
    check(
        ops::iwnd_focus_target(
            &frame, static_cast<KingdomsIWnd*>(nullptr), false, ops::ParentAsk::forwards, access
        ) == &frame,
        "frame focus"
    );
}

void test_grid(const KgAccess& access) {
    KingdomsGridBox grid{};
    grid.row_count = 3;
    grid.column_count = 2;
    grid.cell_width = 10;
    grid.cell_height = 5;
    check(offsetof(KingdomsGridBox, cell_width) % 4 != 0, "cell width is unaligned");
    int32_t seen = 0;
    int32_t second_x = 0;
    int32_t second_y = 0;
    const bool placed = place_grid_cells(grid, 100, 200, access, [&](const CellPlace& place) {
        if (seen == 1) {
            second_x = place.x;
            second_y = place.y;
        }
        ++seen;
    });
    check(placed && seen == 6, "grid places every cell");
    check(second_x == 100 && second_y == 205, "rows are the inner loop");
    grid.row_count = 0;
    check(
        !place_grid_cells(grid, 0, 0, access, [](const CellPlace&) {}), "zero rows place nothing"
    );
}

} // namespace

namespace control_replay {
using namespace control_cases;
namespace gui = oa::kingdoms::ui::gui;
using gui::ToolkitAccess;
using gui::WindowMessage;
using gui::WindowNotify;

constexpr auto& rules = gui::toolkit_rules::controls;

/// Checks both directions of each label table, including a shortened state row.
template <class Indices, class Names>
void labels(const Indices& indices, const Names& names, std::span<const char* const> table) {
    const ToolkitAccess access({}, {});
    KingdomsWindow w{};
    const auto size = static_cast<int32_t>(table.size());
    for (const auto& c : indices) {
        w.state_count = c.widget_count;
        OA_CHECK(
            ops::window_plain_state_index(
                &w, c.text.buffer < 0 ? nullptr : c.name, table.data(), size, access
            ) == c.result
        );
    }
    for (const auto& c : names) {
        w.state_count = c.widget_count;
        const char* label = ops::window_plain_state_name(&w, c.index, table.data(), size, access);
        if (c.result.buffer == -3) {
            OA_CHECK(label && std::strcmp(label, indices[c.index].name) == 0);
        } else {
            OA_CHECK(!label);
        }
    }
    w.state_count = 20;
    OA_CHECK(!ops::window_plain_state_name(&w, size, table.data(), size, access));
    OA_CHECK(ops::window_plain_state_index(&w, "missing", table.data(), size, access) == -1);
}

/// Exercises the control classes with an exact match, wrong case, suffix and null.
void names() {
    auto match = [](const auto& cases, const char* own) {
        for (const auto& c : cases)
            OA_CHECK(
                static_cast<uint8_t>(
                    ops::is_class_named(c.text.buffer < 0 ? nullptr : c.name, own)
                ) == c.result
            );
    };
    match(edit_cases::single_class_cases, "SingleEdit");
    match(edit_cases::box_class_cases, "EditBox");
    const char* edit[] = {"Disabled", "Enabled"};
    labels(edit_cases::edit_index_cases, edit_cases::edit_name_cases, edit);
    match(button_is_class_cases, "Button");
    match(gadget_is_class_cases, "Gadget");
    match(check_box_is_class_cases, "CheckBox");
    match(no_focus_button_is_class_cases, "NoFocusBtn");
    match(radio_is_class_cases, "RadioButton");
    match(stage_is_class_cases, "StageBtn");
    match(static_is_class_cases, "Static");
    match(progress_is_class_cases, "Progress");
    const char* button[] = {"Disabled", "Pressed", "Unpressed"};
    const char* box[] = {
        "Disabled", "Unchecked Down", "Checked Down", "Unchecked Up", "Checked Up"
    };
    const char* stage[] = {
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
    const char* progress[] = {"Disabled", "Left Side", "Center", "Right Side"};
    labels(button_state_index_cases, button_state_name_cases, button);
    labels(radio_state_index_cases, radio_state_name_cases, button);
    labels(check_box_state_index_cases, check_box_state_name_cases, box);
    labels(stage_state_index_cases, stage_state_name_cases, stage);
    labels(progress_state_index_cases, progress_state_name_cases, progress);
}

/// Applies recorded edits to the expected image, never to the live record.
template <class R, class Change>
void change_byte(R& record, const Change& change) {
    OA_CHECK(change.offset < sizeof(R));
    if (change.offset < sizeof(R))
        reinterpret_cast<uint8_t*>(&record)[change.offset] = change.value;
}

enum class Kind { gadget, label, button, radio, box };

/// Owns the plain window, its table references and space for three rows of five handles.
struct ControlOwner {
    KingdomsCheckBox box{};
    int32_t rows[3][5]{};
    uint32_t allocations{};
    uint32_t row_bytes{};
    int32_t released[5]{};
    int32_t releases{};
    int32_t creations{};
    int32_t style{};
    bool built{};

    static constexpr oa_ref32 window = 1;
    static constexpr oa_ref32 frames = 100;
    static constexpr oa_ref32 texts = 120;
    static constexpr oa_ref32 sounds = 140;

    gui::ToolkitStore store() {
        gui::ToolkitStore s{};
        s.context = this;
        s.reference_of = [](void* p, const void* record) {
            OA_CHECK(record == &static_cast<ControlOwner*>(p)->box.window);
            return window;
        };
        s.allocate = [](void* p, uint32_t bytes) -> oa_ref32 {
            auto& owner = *static_cast<ControlOwner*>(p);
            const auto& w = owner.box.window;
            OA_CHECK(w.calls == 13 || w.calls == 14 || w.calls == 15);
            OA_CHECK(w.state_index == 0 && w.state_count == 0);
            if (w.calls == 15)
                OA_CHECK(owner.box.caption_inset == 0);
            OA_CHECK(owner.allocations < 3 && bytes <= sizeof owner.rows[0]);
            if (owner.allocations == 0)
                owner.row_bytes = bytes;
            OA_CHECK(owner.row_bytes == bytes);
            return frames + owner.allocations++ * static_cast<oa_ref32>(sizeof owner.rows[0]);
        };
        s.bytes = [](void* p, oa_ref32 ref) {
            auto& owner = *static_cast<ControlOwner*>(p);
            if (ref < frames || ref - frames >= sizeof owner.rows)
                std::abort();
            return reinterpret_cast<uint8_t*>(owner.rows) + (ref - frames);
        };
        return s;
    }

    gui::ToolkitHooks hooks() {
        gui::ToolkitHooks h{};
        h.context = this;
        h.construct_window = [](void* p, oa_ref32 ref) {
            auto& owner = *static_cast<ControlOwner*>(p);
            OA_CHECK(ref == window && !owner.built && owner.box.window.calls == 0);
            OA_CHECK(owner.box.caption_inset == -1);
            owner.built = true;
            owner.box.window.calls = 10;
        };
        h.control_table = [](void* p, oa_ref32 ref, gui::ControlTable kind) -> gui::CallTable {
            auto& owner = *static_cast<ControlOwner*>(p);
            const auto& w = owner.box.window;
            OA_CHECK(ref == window && owner.built && owner.allocations == 0);
            OA_CHECK(w.hittable == 1);
            OA_CHECK(w.calls == (kind == gui::ControlTable::gadget ? 10u : 11u));
            OA_CHECK(owner.box.caption_inset == (kind == gui::ControlTable::check_box ? 0 : -1));
            switch (kind) {
            case gui::ControlTable::gadget:
                return {11};
            case gui::ControlTable::label:
                return {12};
            case gui::ControlTable::button:
                return {13};
            case gui::ControlTable::radio:
                return {14};
            case gui::ControlTable::check_box:
                return {15};
            case gui::ControlTable::single_edit:
            case gui::ControlTable::window:
            case gui::ControlTable::object:
                std::abort();
            }
            std::abort();
        };
        h.release_text = [](void* p, int32_t handle) {
            auto& owner = *static_cast<ControlOwner*>(p);
            if (owner.releases >= 5)
                std::abort();
            owner.released[owner.releases++] = handle;
        };
        h.create_text = [](void* p, const char* text, int32_t style) {
            auto& owner = *static_cast<ControlOwner*>(p);
            OA_CHECK(std::strcmp(text, "Go") == 0 && style == owner.style);
            OA_CHECK(owner.releases == owner.creations + 1);
            return 30 + owner.creations++;
        };
        return h;
    }
};

/// Runs the real state operations. The recording stubs them, so expand their
/// arguments into the three owned rows and selected face before comparing bytes.
template <Kind kind, class Cases, class Calls, class Changes>
void create(const Cases& cases, const Calls& calls, const Changes& changes, oa_ref32 table) {
    for (const auto& c : cases) {
        ControlOwner owner{};
        auto& box = owner.box;
        box.window.hittable = 1;
        box.caption_inset = -1;
        auto expected = box;
        for (uint32_t i = 0; i < c.change_count; ++i)
            change_byte(expected, changes[c.first_change + i]);
        // The screen issues its own references. Only the expected image is normalised.
        OA_CHECK(expected.window.calls != 0);
        expected.window.calls = table;
        const ToolkitAccess access(owner.store(), owner.hooks());
        auto* self = &box.window;
        KingdomsWindow* result{};
        if constexpr (kind == Kind::gadget)
            result = access.gadget_create(self);
        else if constexpr (kind == Kind::label)
            result = access.static_create(self);
        else if constexpr (kind == Kind::button)
            result = access.button_create(self);
        else if constexpr (kind == Kind::radio)
            result = access.radio_button_create(self);
        else
            result = &access.check_box_create(&box)->window;
        OA_CHECK(result == self && c.result.buffer == c.self.buffer);
        OA_CHECK(owner.built && self->calls == table);
        const auto* call = calls + c.first_call;
        OA_CHECK(call[0].called == 0 && call[0].argument_count == 1);
        OA_CHECK(call[0].arguments[0].buffer == c.self.buffer);
        if constexpr (kind == Kind::button || kind == Kind::radio || kind == Kind::box) {
            OA_CHECK(c.call_count == 3);
            for (int i = 1; i <= 2; ++i) {
                OA_CHECK(call[i].called == i && call[i].argument_count == 2);
                OA_CHECK(call[i].arguments[0].buffer == c.self.buffer);
            }
            auto& w = expected.window;
            w.state_count = static_cast<int32_t>(call[1].arguments[1].offset);
            w.state_index = static_cast<int32_t>(call[2].arguments[1].offset);
            const auto bytes = static_cast<uint32_t>(w.state_count) * 4u;
            OA_CHECK(owner.allocations == 3 && owner.row_bytes == bytes);
            w.frame_begin = ControlOwner::frames;
            w.frame_end = w.frame_cap = w.frame_begin + bytes;
            w.text_begin = ControlOwner::texts;
            w.text_end = w.text_cap = w.text_begin + bytes;
            w.sound_begin = ControlOwner::sounds;
            w.sound_end = w.sound_cap = w.sound_begin + bytes;
            for (auto& row : owner.rows)
                for (int i = 0; i < 5; ++i)
                    OA_CHECK(row[i] == (i < w.state_count ? -1 : 0));
        } else {
            OA_CHECK(c.call_count == 1 && owner.allocations == 0);
        }
        OA_CHECK(std::memcmp(&box, &expected, sizeof box) == 0);
    }
}

/// Checks every caption slot in call order, for both a string and a clear.
template <Kind kind, class Cases, class Calls>
void captions(const Cases& cases, const Calls& calls) {
    for (const auto& c : cases) {
        ControlOwner owner{};
        auto& w = owner.box.window;
        w.state_count = 5;
        w.text_begin = ControlOwner::texts;
        w.text_cap = w.text_end = w.text_begin + static_cast<oa_ref32>(sizeof owner.rows[1]);
        owner.style = c.style;
        const ToolkitAccess access(owner.store(), owner.hooks());
        int32_t expected[5]{};
        for (int i = 0; i < 5; ++i)
            owner.rows[1][i] = expected[i] = 20 + i;
        const char* text = c.text.buffer < 0 ? nullptr : "Go";
        if constexpr (kind == Kind::button)
            access.button_set_caption(&w, text, c.style);
        else if constexpr (kind == Kind::box)
            access.check_box_set_caption(&owner.box, text, c.style);
        else
            access.static_set_caption(&w, text, c.style);
        OA_CHECK(owner.releases == static_cast<int32_t>(c.call_count));
        OA_CHECK(owner.creations == (text ? owner.releases : 0));
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = calls[c.first_call + i];
            const auto index = call.arguments[1].offset;
            OA_CHECK(owner.released[i] == 20 + index);
            expected[index] = text ? 30 + static_cast<int32_t>(i) : -1;
        }
        OA_CHECK(std::memcmp(owner.rows[1], expected, sizeof expected) == 0);

        // A clear creates no handle. Also check its style and text at the setter boundary.
        uint32_t next = c.first_call;
        auto set = [&](KingdomsWindow* self, int32_t state, const char* caption, int32_t style) {
            OA_CHECK(next < c.first_call + c.call_count);
            if (next >= c.first_call + c.call_count)
                return;
            const auto& call = calls[next++];
            OA_CHECK(
                call.argument_count == 4 && self == &w && call.arguments[0].buffer == c.self.buffer
            );
            OA_CHECK(call.arguments[1].offset == state && call.arguments[3].offset == style);
            OA_CHECK(call.arguments[2].buffer == c.text.buffer && text == caption);
        };
        if constexpr (kind == Kind::button)
            ops::button_set_caption(&w, text, c.style, set);
        else if constexpr (kind == Kind::box)
            ops::check_box_set_caption(&w, text, c.style, set);
        else
            ops::static_set_caption(&w, text, c.style, set);
        OA_CHECK(next == c.first_call + c.call_count);
    }
}

// The case buffers use byte references spaced one page of 256 bytes apart.
constexpr oa_ref32 widget_ref = 0x38001000;
constexpr oa_ref32 block_size = 256;
constexpr oa_ref32 desk_ref = widget_ref + 2 * block_size;
constexpr oa_ref32 parent_ref = widget_ref + 3 * block_size;
constexpr oa_ref32 sibling_ref = widget_ref + 4 * block_size;
constexpr oa_ref32 children_ref = widget_ref + 5 * block_size;
constexpr oa_ref32 sounds_ref = widget_ref + 7 * block_size;
constexpr oa_ref32 texts_ref = widget_ref + 8 * block_size;

/// Supplies the core records and vectors named by the cases to the GUI's access.
struct Scene {
    KingdomsStageButton stage{};
    KingdomsUiBlock desk{};
    KingdomsWindow parent{};
    KingdomsWindow sibling{};
    oa_ref32 children[3]{0, widget_ref, sibling_ref};
    int32_t sounds[6]{70, 71, 72, 73, 74, 75};
    int32_t texts[6]{110, 111, 112, 113, 114, 115};

    gui::ToolkitStore store() {
        gui::ToolkitStore s{};
        s.context = this;
        s.reference_of = [](void* p, const void* record) -> oa_ref32 {
            auto& scene = *static_cast<Scene*>(p);
            if (record == &scene.stage.window)
                return widget_ref;
            if (record == &scene.parent)
                return parent_ref;
            if (record == &scene.sibling)
                return sibling_ref;
            std::abort();
        };
        s.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            auto& scene = *static_cast<Scene*>(p);
            if (ref == widget_ref)
                return reinterpret_cast<uint8_t*>(&scene.stage.window);
            if (ref == desk_ref)
                return reinterpret_cast<uint8_t*>(&scene.desk);
            if (ref == parent_ref)
                return reinterpret_cast<uint8_t*>(&scene.parent);
            if (ref == sibling_ref)
                return reinterpret_cast<uint8_t*>(&scene.sibling);
            if (ref >= children_ref && ref < children_ref + sizeof scene.children)
                return reinterpret_cast<uint8_t*>(scene.children) + (ref - children_ref);
            if (ref >= sounds_ref && ref < sounds_ref + sizeof scene.sounds)
                return reinterpret_cast<uint8_t*>(scene.sounds) + (ref - sounds_ref);
            if (ref >= texts_ref && ref < texts_ref + sizeof scene.texts)
                return reinterpret_cast<uint8_t*>(scene.texts) + (ref - texts_ref);
            std::abort();
        };
        return s;
    }
};

enum class Service { hit, notice, sound, cursor, forward };

/// Consumes the service calls as they arrive, including the payload of each notice.
template <class Call>
struct Script {
    Scene& scene;
    std::span<const Call> calls;
    std::span<const Notice>& notices;
    const WindowMessage* message{};
    bool change_on_hit{};

    const Call& take(Service service, uint8_t count) {
        if (calls.empty())
            std::abort();
        const Call& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(static_cast<Service>(call.called) == service && call.argument_count == count);
        return call;
    }

    gui::ToolkitHooks hooks() {
        gui::ToolkitHooks h{};
        h.context = this;
        h.contains = [](void* p, oa_ref32 w, int32_t x, int32_t y) {
            auto& script = *static_cast<Script*>(p);
            const auto& call = script.take(Service::hit, 3);
            OA_CHECK(w == widget_ref && call.arguments[0].buffer == 0);
            if constexpr (std::size(Call{}.arguments) >= 3) {
                OA_CHECK(x == call.arguments[1].offset && y == call.arguments[2].offset);
            }
            if (script.change_on_hit)
                script.scene.stage.window.state_index = 4;
            return call.result.offset != 0;
        };
        h.handle = [](void* p, oa_ref32 w, int32_t code, const WindowMessage* msg) {
            auto& script = *static_cast<Script*>(p);
            const auto& call = script.take(Service::forward, 2);
            OA_CHECK(
                w == parent_ref && code == 6 && msg == script.message &&
                call.arguments[0].buffer == 3
            );
            if constexpr (std::size(Call{}.arguments) >= 2)
                OA_CHECK(call.arguments[1].buffer == 1);
            return call.result.offset != 0;
        };
        h.notify = [](void* p, oa_ref32 w, const WindowNotify* note) {
            auto& script = *static_cast<Script*>(p);
            const auto& call = script.take(Service::notice, 2);
            OA_CHECK(
                w == widget_ref + block_size * static_cast<oa_ref32>(call.arguments[0].buffer)
            );
            OA_CHECK(!script.notices.empty());
            if (script.notices.empty())
                return;
            const auto expected = script.notices.front();
            script.notices = script.notices.subspan(1);
            OA_CHECK(
                note->source == widget_ref && note->code == expected.code &&
                note->value == expected.value
            );
        };
        h.play_sound = [](void* p, int32_t value) {
            OA_CHECK(static_cast<Script*>(p)->take(Service::sound, 1).arguments[0].offset == value);
        };
        h.apply_cursor = [](void* p, int32_t value) {
            OA_CHECK(
                static_cast<Script*>(p)->take(Service::cursor, 1).arguments[0].offset == value
            );
        };
        return h;
    }
};

/// Runs a handler through the GUI access and compares the full control and desktop.
template <class Cases, class Call, size_t N, class Changes, class Run>
void replay(
    const Cases& cases,
    const Call (&calls)[N],
    const Changes& changes,
    Run run,
    std::span<const Notice> notices = {}
) {
    for (const auto& c : cases) {
        Scene scene{};
        KingdomsStageButton& stage = scene.stage;
        auto& w = stage.window;
        w.state_index = c.widget_state;
        w.state_count = c.widget_count;
        w.cursor_id = 47;
        w.parent = c.widget_parent.buffer < 0 ? 0 : parent_ref;
        w.sound_begin = sounds_ref;
        w.text_begin = texts_ref;
        stage.latched_state = c.widget_saved;
        scene.desk.leading[5] = c.desk_capture.buffer < 0 ? 0 : widget_ref;
        scene.parent.children_begin = children_ref;
        scene.parent.children_end = children_ref + sizeof scene.children;
        auto expected = stage;
        auto desk = scene.desk;
        if constexpr (requires { c.change_count; }) {
            for (uint32_t i = 0; i < c.change_count; ++i) {
                const auto& change = changes[c.first_change + i];
                if (change.buffer == c.self.buffer)
                    change_byte(expected, change);
                else {
                    OA_CHECK(change.buffer == c.desktop.buffer);
                    change_byte(desk, change);
                }
            }
        }
        const WindowMessage message{c.message_code, c.message_key, 17, 29, c.message_buttons};
        const WindowMessage* msg = &message;
        if constexpr (requires { c.event; })
            if (c.event.buffer < 0)
                msg = nullptr;
        Script<Call> script{
            scene, std::span(calls).subspan(c.first_call, c.call_count), notices, msg
        };
        if constexpr (requires { c.name; })
            script.change_on_hit = std::strcmp(c.name, "hit changes state") == 0;
        const ToolkitAccess access(scene.store(), script.hooks(), desk_ref);
        if constexpr (
            std::is_invocable_v<
                decltype(run),
                KingdomsStageButton&,
                const WindowMessage*,
                const gui::DesktopRecords&>
        ) {
            const gui::DesktopRecords records{scene.store(), script.hooks(), desk_ref};
            OA_CHECK(static_cast<uint8_t>(run(stage, msg, records)) == c.result);
        } else if constexpr (requires { c.result; }) {
            OA_CHECK(static_cast<uint8_t>(run(stage, msg, access)) == c.result);
        } else {
            run(stage, msg, access);
        }
        OA_CHECK(script.calls.empty());
        OA_CHECK(std::memcmp(&stage, &expected, sizeof stage) == 0);
        OA_CHECK(std::memcmp(&scene.desk, &desk, sizeof desk) == 0);
    }
    OA_CHECK(notices.empty());
}

/// Checks self, sibling, other-code and null events on raised and pressed radios.
void radio_events() {
    for (const auto& c : radio_on_notify_cases) {
        Scene scene{};
        auto& w = scene.stage.window;
        w.state_index = c.widget_state;
        w.state_count = c.widget_count;
        auto expected = w;
        for (uint32_t i = 0; i < c.change_count; ++i)
            change_byte(expected, radio_on_notify_changes[c.first_change + i]);
        WindowNotify note{c.message_code, static_cast<oa_ref32>(c.message_key), 0};
        ops::radio_on_notify(
            &w, c.event.buffer < 0 ? nullptr : &note, rules, ToolkitAccess(scene.store(), {})
        );
        OA_CHECK(std::memcmp(&w, &expected, sizeof w) == 0);
    }
}

/// Exercises every standard control entry with the packed records.
void controls() {
    names();
    radio_events();
    create<Kind::gadget>(gadget_create_cases, gadget_create_calls, gadget_create_changes, 11);
    create<Kind::label>(static_create_cases, static_create_calls, static_create_changes, 12);
    captions<Kind::label>(static_set_caption_cases, static_set_caption_calls);
    create<Kind::button>(button_create_cases, button_create_calls, button_create_changes, 13);
    captions<Kind::button>(button_set_caption_cases, button_set_caption_calls);
    create<Kind::radio>(
        radio_button_create_cases, radio_button_create_calls, radio_button_create_changes, 14
    );
    create<Kind::box>(check_box_create_cases, check_box_create_calls, check_box_create_changes, 15);
    captions<Kind::box>(check_box_set_caption_cases, check_box_set_caption_calls);
    replay(
        button_key_down_cases,
        button_key_down_calls,
        nullptr,
        [](KingdomsStageButton& stage, const WindowMessage* msg, const ToolkitAccess& access) {
            return ops::button_key_down(&stage.window, msg, rules, access);
        },
        button_key_down_notices
    );
    replay(
        button_left_down_cases,
        button_left_down_calls,
        button_left_down_changes,
        [](KingdomsStageButton& stage, const WindowMessage*, const gui::DesktopRecords& records) {
            return gui::press_button(records, stage.window);
        }
    );
    replay(
        button_mouse_move_cases,
        button_mouse_move_calls,
        button_mouse_move_changes,
        [](
            KingdomsStageButton& stage, const WindowMessage* msg, const gui::DesktopRecords& records
        ) { return gui::track_button(records, stage.window, msg); }
    );
    replay(
        check_box_key_down_cases,
        check_box_key_down_calls,
        check_box_key_down_changes,
        [](KingdomsStageButton& stage, const WindowMessage* msg, const ToolkitAccess& access) {
            return ops::check_box_key_down(&stage.window, msg, rules, access);
        },
        check_box_key_down_notices
    );
    replay(
        check_box_left_down_cases,
        check_box_left_down_calls,
        check_box_left_down_changes,
        [](KingdomsStageButton& stage, const WindowMessage*, const ToolkitAccess& access) {
            return ops::check_box_left_down(&stage.window, rules, access);
        }
    );
    replay(
        check_box_left_up_cases,
        check_box_left_up_calls,
        check_box_left_up_changes,
        [](KingdomsStageButton& stage, const WindowMessage* msg, const ToolkitAccess& access) {
            return ops::check_box_left_up(&stage.window, msg, rules, access);
        },
        check_box_left_up_notices
    );
    replay(
        check_box_mouse_move_cases,
        check_box_mouse_move_calls,
        check_box_mouse_move_changes,
        [](KingdomsStageButton& stage, const WindowMessage* msg, const ToolkitAccess& access) {
            return ops::check_box_mouse_move(&stage.window, msg, rules, access);
        }
    );
    replay(
        check_box_notify_cases,
        check_box_notify_calls,
        nullptr,
        [](KingdomsStageButton& stage, const WindowMessage*, const ToolkitAccess& access) {
            return ops::check_box_notify(&stage.window, rules, access);
        },
        check_box_notify_notices
    );
    replay(
        radio_key_down_cases,
        radio_key_down_calls,
        radio_key_down_changes,
        [](KingdomsStageButton& stage, const WindowMessage* msg, const ToolkitAccess& access) {
            return ops::radio_key_down(&stage.window, msg, rules, access);
        },
        radio_key_down_notices
    );
    replay(
        radio_left_down_cases,
        radio_left_down_calls,
        radio_left_down_changes,
        [](KingdomsStageButton& stage, const WindowMessage*, const ToolkitAccess& access) {
            return ops::button_left_down(&stage.window, rules, access);
        }
    );
    replay(
        radio_left_up_cases,
        radio_left_up_calls,
        radio_left_up_changes,
        [](KingdomsStageButton& stage, const WindowMessage* msg, const ToolkitAccess& access) {
            return ops::radio_left_up(&stage.window, msg, rules, access);
        },
        radio_left_up_notices
    );
    replay(
        radio_mouse_move_cases,
        radio_mouse_move_calls,
        radio_mouse_move_changes,
        [](KingdomsStageButton& stage, const WindowMessage* msg, const ToolkitAccess& access) {
            return ops::button_mouse_move(&stage.window, msg, rules, access);
        }
    );
    replay(
        radio_select_cases,
        radio_select_calls,
        nullptr,
        [](KingdomsStageButton& stage, const WindowMessage*, const ToolkitAccess& access) {
            return ops::radio_select(&stage.window, rules, access);
        },
        radio_select_notices
    );
    replay(
        stage_key_down_cases,
        stage_key_down_calls,
        stage_key_down_changes,
        [](KingdomsStageButton& stage, const WindowMessage* msg, const ToolkitAccess& access) {
            return ops::stage_key_down(&stage.window, msg, rules, access);
        },
        stage_key_down_notices
    );
    replay(
        stage_left_down_cases,
        stage_left_down_calls,
        stage_left_down_changes,
        [](KingdomsStageButton& stage, const WindowMessage*, const ToolkitAccess& access) {
            return ops::stage_left_down(
                &stage.window, rules, access, [&](int32_t state, int32_t text) {
                    stage.latched_state = state;
                    stage.latched_text = text;
                }
            );
        }
    );
    replay(
        stage_left_up_cases,
        stage_left_up_calls,
        stage_left_up_changes,
        [](KingdomsStageButton& stage, const WindowMessage* msg, const ToolkitAccess& access) {
            return ops::stage_left_up(&stage.window, msg, stage.latched_state, rules, access);
        },
        stage_left_up_notices
    );
    replay(
        stage_mouse_move_cases,
        stage_mouse_move_calls,
        stage_mouse_move_changes,
        [](KingdomsStageButton& stage, const WindowMessage* msg, const ToolkitAccess& access) {
            return ops::stage_mouse_move(&stage.window, msg, rules, access, [&] {
                return stage.latched_state;
            });
        }
    );
}
} // namespace control_replay

namespace draw_replay {
namespace gui = oa::kingdoms::ui::gui;
using namespace draw_cases;
using gui::ToolkitAccess;

// All draw sets use the same buffers and service order. Give each buffer
// its own range of byte references, leaving zero for null.
constexpr oa_ref32 block_size = 256;

constexpr oa_ref32 block(int32_t buffer) {
    return static_cast<oa_ref32>(buffer + 1) * block_size;
}

constexpr oa_ref32 service_ref = block(8);

template <class Ref>
oa_ref32 address(Ref ref) {
    return block(ref.buffer) + static_cast<oa_ref32>(ref.offset);
}

template <class Widget, class Case, class Change>
void apply(Widget& expected, const Case& c, const Change* changes) {
    auto* bytes = reinterpret_cast<uint8_t*>(&expected);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = changes[c.first_change + i];
        OA_CHECK(change.buffer == 0 && change.offset < sizeof expected);
        if (change.offset < sizeof expected)
            bytes[change.offset] = change.value;
    }
}

struct Scene {
    void* widget{};
    KingdomsWindow row{};
    KingdomsWindow other{};
    int32_t pictures[3]{};
    int32_t captions[3]{};
    oa_ref32 children[3]{};
    char text[8]{};

    template <class Case>
    void prepare(KingdomsWindow& w, const Case& c) {
        widget = &w;
        w.left = c.widget_left;
        w.top = c.widget_top;
        w.width = c.widget_width;
        w.height = c.widget_height;
        w.enabled = c.widget_enabled;
        w.active = c.widget_active;
        w.brush_id = c.widget_brush;
        w.font_id = c.widget_font;
        w.state_index = c.widget_state;
        w.state_count = c.widget_count;
        w.frame_begin = address(c.widget_images);
        w.text_begin = address(c.widget_texts);
        w.children_begin = address(c.widget_begin);
        w.children_end = address(c.widget_finish);
        for (int i = 0; i < 3; ++i) {
            pictures[i] = c.pictures_id[i];
            captions[i] = c.captions_id[i];
            children[i] = address(c.children_items[i]);
        }
        std::memcpy(text + 1, c.chars_data, sizeof c.chars_data);
        row.left = 19;
        row.top = 37;
        row.width = 51;
        row.height = 8;
    }

    gui::ToolkitStore store() {
        gui::ToolkitStore s{};
        s.context = this;
        s.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            auto& scene = *static_cast<Scene*>(p);
            void* buffers[] = {
                scene.widget,
                scene.pictures,
                scene.captions,
                scene.children,
                &scene.row,
                &scene.other,
                scene.text
            };
            const auto index = ref / block_size - 1;
            if (index >= std::size(buffers))
                std::abort();
            return static_cast<uint8_t*>(buffers[index]) + ref % block_size;
        };
        s.reference_of = [](void* p, const void* w) {
            auto& scene = *static_cast<Scene*>(p);
            if (w == scene.widget)
                return block(slider_draw_widget);
            if (w == &scene.row)
                return block(slider_draw_row);
            if (w == &scene.other)
                return block(slider_draw_other);
            std::abort();
        };
        return s;
    }
};

/// Compares the service stream as it arrives. The edit's temporary strings
/// have value semantics here, so check their bytes against the requested
/// slice between the construction and release calls.
template <class Call>
struct Script {
    Scene& scene;
    std::span<const Call> remaining;
    static constexpr uint32_t stack = UINT32_MAX - 1;
    static constexpr auto chars = block(slider_draw_chars);

    const Call& take(SliderDrawCalled kind) {
        if (remaining.empty()) {
            OA_CHECK(!remaining.empty());
            static constexpr Call missing{};
            return missing;
        }
        const auto& call = remaining.front();
        remaining = remaining.subspan(1);
        OA_CHECK(static_cast<int>(call.called) == static_cast<int>(kind));
        return call;
    }

    int32_t expect(SliderDrawCalled kind, std::initializer_list<int32_t> args) {
        const auto& call = take(kind);
        OA_CHECK(call.argument_count == args.size());
        if (call.argument_count == args.size()) {
            size_t i = 0;
            for (auto arg : args) {
                const auto ref = call.arguments[i++];
                const uint32_t expected = ref.buffer == -2 ? stack : address(ref);
                OA_CHECK(static_cast<uint32_t>(arg) == expected);
            }
        }
        return static_cast<int32_t>(call.result.offset);
    }

    void slice(const char* text) {
        const auto& call = take(slider_draw_calls_slice);
        OA_CHECK(call.argument_count == 4);
        OA_CHECK(call.arguments[0].buffer == single_edit_draw_widget);
        OA_CHECK(call.arguments[0].offset == offsetof(KingdomsSingleEdit, text));
        OA_CHECK(call.arguments[1].buffer == -2);
        const auto first = static_cast<size_t>(call.arguments[2].offset);
        const auto count = static_cast<size_t>(call.arguments[3].offset);
        const std::string_view stored(scene.text + 1);
        OA_CHECK(first <= stored.size() && std::string_view(text) == stored.substr(first, count));
    }

    gui::ToolkitHooks hooks() {
        gui::ToolkitHooks h{};
        h.context = this;
        h.draw_service = service_ref;
        h.draw_image = [](void* p, int32_t x, int32_t y, int32_t w, int32_t height, int32_t image) {
            auto& s = *static_cast<Script*>(p);
            s.expect(slider_draw_calls_image, {x, y, w, height, image});
            // This image advances the state before its caption is painted.
            if (image == 81)
                static_cast<KingdomsWindow*>(s.scene.widget)->state_index = 2;
        };
        h.fill_color = [](void* p, int32_t x, int32_t y, int32_t w, int32_t height, int32_t color) {
            static_cast<Script*>(p)->expect(slider_draw_calls_fill, {x, y, w, height, color});
        };
        h.focus_frame =
            [](void* p, oa_ref32 service, int32_t x, int32_t y, int32_t w, int32_t height) {
                OA_CHECK(service == service_ref);
                static_cast<Script*>(p)->expect(slider_draw_calls_focus, {x, y, w, height});
            };
        h.draw_label = [](void* p,
                          int32_t font,
                          int32_t x,
                          int32_t y,
                          int32_t w,
                          int32_t height,
                          int32_t text) {
            static_cast<Script*>(p)->expect(slider_draw_calls_label, {font, x, y, w, height, text});
        };
        h.handle = [](void* p, oa_ref32 child, int32_t code, const gui::WindowMessage* msg) {
            OA_CHECK(code == 1 && msg == nullptr);
            return static_cast<Script*>(p)->expect(
                       slider_draw_calls_child, {static_cast<int32_t>(child), -2}
                   ) != 0;
        };
        h.image_size = [](void* p, int32_t image, int32_t* w, int32_t* height) {
            static_cast<Script*>(p)->expect(slider_draw_calls_size, {image, -2, -2});
            *w = 13;
            *height = 8;
        };
        h.draw_frame = [](void* p, int32_t x, int32_t y, int32_t w, int32_t height) {
            static_cast<Script*>(p)->expect(slider_draw_calls_frame, {x, y, w, height});
        };
        h.draw_string = [](void* p,
                           int32_t font,
                           int32_t x,
                           int32_t y,
                           int32_t w,
                           int32_t height,
                           const char* text,
                           int32_t style) {
            auto& s = *static_cast<Script*>(p);
            const bool entry = text != s.scene.text + 1;
            if (entry)
                s.slice(text);
            s.expect(
                slider_draw_calls_string,
                {font, x, y, w, height, static_cast<int32_t>(chars) + (entry ? 2 : 1), style}
            );
            if (entry)
                s.expect(slider_draw_calls_release, {-2});
        };
        h.prefix_width = [](void* p, int32_t font, const char* text, int32_t last) {
            auto& s = *static_cast<Script*>(p);
            OA_CHECK(text == s.scene.text + 1);
            return s.expect(slider_draw_calls_prefix, {font, chars + 1, last});
        };
        h.draw_caret = [](void* p, int32_t x, int32_t y, int32_t visible, int32_t height) {
            static_cast<Script*>(p)->expect(slider_draw_calls_caret, {x, y, visible, height});
        };
        h.line_height = [](void* p, int32_t font) {
            return static_cast<Script*>(p)->expect(slider_draw_calls_line, {font});
        };
        h.text_width = [](void* p, int32_t font, const char* text) {
            auto& s = *static_cast<Script*>(p);
            s.slice(text);
            s.expect(slider_draw_calls_measure, {font, -2, -2, chars + 2});
            s.expect(slider_draw_calls_release, {-2});
            return font == 27 ? 1 : 17;
        };
        h.draw_edit_caret = [](void* p, oa_ref32 edit) {
            static_cast<Script*>(p)->expect(slider_draw_calls_blink, {static_cast<int32_t>(edit)});
        };
        return h;
    }
};

template <class Widget, class Cases, class Calls, class Draw>
void run(const Cases& cases, const Calls& calls, Draw draw) {
    for (const auto& c : cases) {
        Widget widget{};
        Scene scene{};
        scene.prepare(ToolkitAccess::window_of(widget), c);
        if constexpr (std::is_same_v<Widget, KingdomsCheckBox>) {
            widget.caption_inset = c.widget_gap;
        } else if constexpr (std::is_same_v<Widget, KingdomsStageButton>) {
            widget.latched_text = c.widget_saved;
        } else if constexpr (std::is_same_v<Widget, KingdomsProgress>) {
            widget.value = c.widget_value;
            widget.range = c.widget_range;
            widget.reverse = c.widget_reverse;
        } else if constexpr (std::is_same_v<Widget, KingdomsDockBar>) {
            widget.draw_frame = c.widget_drag;
            widget.rect_left = c.widget_ox;
            widget.rect_top = c.widget_oy;
            widget.rect_width = c.widget_ow;
            widget.rect_height = c.widget_oh;
        } else if constexpr (std::is_same_v<Widget, KingdomsIWindow>) {
            widget.filled = c.widget_icon;
        } else if constexpr (std::is_same_v<Widget, KingdomsListBox>) {
            widget.first_visible = c.widget_first;
            widget.selection = c.widget_selection;
            widget.last_visible = c.widget_last;
            widget.selected_brush = c.widget_normal;
            widget.row_brush = c.widget_bright;
            widget.hide_selection = c.widget_hide;
        } else if constexpr (std::is_same_v<Widget, KingdomsEditBox>) {
            widget.text = address(c.widget_chars);
            widget.moving_index = c.widget_caret;
            widget.pixel_measure = c.widget_pixels;
            widget.inset = c.widget_inset;
        } else if constexpr (std::is_same_v<Widget, KingdomsSingleEdit>) {
            widget.window.calls = address(c.widget_calls);
            widget.text.characters = address(c.widget_chars);
            widget.text.length = static_cast<uint32_t>(c.widget_length);
            widget.selection_start = c.widget_start;
            widget.selection_end = c.widget_end;
            widget.text_size = c.widget_size;
            widget.colour_tail = c.widget_ink;
            widget.selection_height = c.widget_band;
            widget.repeat_counter = c.widget_counter;
            widget.inset = c.widget_inset;
            widget.repeat_period = c.widget_period;
            widget.repeat_gated = c.widget_blink;
            widget.repeat_on = c.widget_lit;
            widget.focus_frame = c.widget_ring;
            widget.visible_start = c.widget_first;
            widget.visible_end = c.widget_last;
        }
        auto expected = widget;
        using C = std::remove_cvref_t<decltype(c)>;
        if constexpr (std::is_same_v<C, SingleEditDrawCase>)
            apply(expected, c, single_edit_draw_changes);
        if constexpr (std::is_same_v<C, ButtonDrawCase>)
            apply(expected, c, button_draw_changes);
        if constexpr (std::is_same_v<C, CheckBoxDrawCase>)
            apply(expected, c, check_box_draw_changes);
        if constexpr (std::is_same_v<C, StageDrawCase>)
            apply(expected, c, stage_draw_changes);
        if constexpr (std::is_same_v<C, StaticDrawCase>)
            apply(expected, c, static_draw_changes);
        if constexpr (std::is_same_v<C, GroupBoxDrawCase>)
            apply(expected, c, group_box_draw_changes);
        Script<std::remove_extent_t<Calls>> script{
            scene, std::span(calls).subspan(c.first_call, c.call_count)
        };
        const ToolkitAccess a(scene.store(), script.hooks());
        OA_CHECK(static_cast<uint8_t>(draw(widget, a)) == c.result);
        OA_CHECK(script.remaining.empty());
        OA_CHECK(std::memcmp(&widget, &expected, sizeof widget) == 0);
    }
}

void draws() {
    for (const auto& c : set_outline_cases) {
        KingdomsDockBar bar{};
        auto expected = bar;
        apply(expected, c, set_outline_changes);
        ops::set_outline(&bar, {c.x, c.y, c.width, c.height}, ToolkitAccess({}, {}));
        OA_CHECK(std::memcmp(&bar, &expected, sizeof bar) == 0);
    }
    for (const auto& c : draw_focus_frame_cases) {
        auto calls = std::span(draw_focus_frame_calls).subspan(c.first_call, c.call_count);
        gui::ToolkitHooks hooks{};
        hooks.draw_service = address(c.draw);
        hooks.context = &calls;
        hooks.focus_frame =
            [](void* p, oa_ref32 service, int32_t x, int32_t y, int32_t w, int32_t h) {
                auto& left = *static_cast<decltype(calls)*>(p);
                OA_CHECK(!left.empty());
                if (!left.empty()) {
                    const auto& call = left.front();
                    OA_CHECK(
                        call.called == draw_focus_frame_calls_frame && call.argument_count == 5
                    );
                    const uint32_t actual[] = {
                        service,
                        static_cast<uint32_t>(x),
                        static_cast<uint32_t>(y),
                        static_cast<uint32_t>(w),
                        static_cast<uint32_t>(h)
                    };
                    for (size_t i = 0; i < 5; ++i)
                        OA_CHECK(actual[i] == address(call.arguments[i]));
                    left = left.subspan(1);
                }
            };
        ToolkitAccess({}, hooks).focus_frame({c.x, c.y, c.width, c.height});
        OA_CHECK(calls.empty());
    }
    run<KingdomsButton>(button_draw_cases, button_draw_calls, [](auto& w, const ToolkitAccess& a) {
        return ops::button_draw(&w, a);
    });
    run<KingdomsRadioButton>(
        radio_draw_cases, radio_draw_calls, [](auto& w, const ToolkitAccess& a) {
            return ops::button_draw(&w, a);
        }
    );
    run<KingdomsStageButton>(
        stage_draw_cases, stage_draw_calls, [](auto& w, const ToolkitAccess& a) {
            return ops::stage_draw(&w, a);
        }
    );
    run<KingdomsStatic>(static_draw_cases, static_draw_calls, [](auto& w, const ToolkitAccess& a) {
        return ops::static_draw(&w, a);
    });
    run<KingdomsPageControl>(
        group_box_draw_cases, group_box_draw_calls, [](auto& w, const ToolkitAccess& a) {
            return ops::group_box_draw(&w.window, a);
        }
    );
    run<KingdomsGridBox>(
        grid_box_draw_cases, grid_box_draw_calls, [](auto& w, const ToolkitAccess& a) {
            return ops::grid_box_draw(&w.window, a);
        }
    );
    run<KingdomsSlider>(slider_draw_cases, slider_draw_calls, [](auto& w, const ToolkitAccess& a) {
        return ops::slider_draw(&w.window, a);
    });
    run<KingdomsCheckBox>(
        check_box_draw_cases, check_box_draw_calls, [](auto& w, const ToolkitAccess& a) {
            return ops::check_box_draw(&w, a);
        }
    );
    run<KingdomsEditBox>(
        edit_box_draw_cases, edit_box_draw_calls, [](auto& w, const ToolkitAccess& a) {
            return ops::edit_box_draw(&w, a);
        }
    );
    run<KingdomsSingleEdit>(
        single_edit_draw_cases, single_edit_draw_calls, [](auto& w, const ToolkitAccess& a) {
            return ops::single_edit_draw(&w, a);
        }
    );
    run<KingdomsDockBar>(
        dock_bar_draw_cases, dock_bar_draw_calls, [](auto& w, const ToolkitAccess& a) {
            return ops::dock_bar_draw(&w, a);
        }
    );
    run<KingdomsIWindow>(
        iwindow_draw_cases, iwindow_draw_calls, [](auto& w, const ToolkitAccess& a) {
            return ops::iwindow_draw(&w, a);
        }
    );
    run<KingdomsProgress>(
        progress_draw_cases, progress_draw_calls, [](auto& w, const ToolkitAccess& a) {
            return ops::progress_draw(&w, a);
        }
    );
    run<KingdomsListBox>(list_draw_cases, list_draw_calls, [](auto& w, const ToolkitAccess& a) {
        return ops::list_draw(&w, a);
    });
}
} // namespace draw_replay

namespace edit_replay {
namespace gui = oa::kingdoms::ui::gui;
using namespace edit_cases;
using control_replay::change_byte;

/// Applies all recorded writes to a copy of the input record.
template <class Record, class Case, class Changes>
Record expected_record(Record before, const Case& c, const Changes& changes) {
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        if (change.buffer == c.self.buffer) {
            change_byte(before, change);
        }
    }
    return before;
}

/// Owns an edit, a string, and three two-state rows. The mark travels in the high byte.
struct Owner {
    static constexpr oa_ref32 widget = (56u << 24) + 1;
    static constexpr oa_ref32 text = 100;
    static constexpr oa_ref32 larger = 300;
    static constexpr oa_ref32 rows = 500;
    static constexpr oa_ref32 word = 700;
    uint8_t counted[7]{};
    oa_ref32 object_table{};
    KingdomsSingleEdit edit{};
    KingdomsSingleEdit before_selection{};
    KingdomsEditBox box{};
    uint8_t original[129]{};
    uint8_t grown[129]{};
    int32_t handles[6]{};
    int32_t allocations{};
    uint32_t allocation_size{};
    int32_t reads{};
    int32_t widths{};
    int32_t keys{};
    int32_t beeps{};
    int32_t steps{};
    int32_t erased{};
    int32_t key{};
    int32_t width{};
    int32_t height{};
    int32_t built{};
    int32_t installed{};
    int32_t released{};
    int32_t brushes[3]{};
    int32_t colors{};
    uint8_t rgba[3][4]{};
    oa_ref32 freed{};

    static Owner& owner(void* p) { return *static_cast<Owner*>(p); }

    gui::ToolkitStore store() {
        gui::ToolkitStore s{};
        s.context = this;
        s.reference_of = [](void* p, const void* record) {
            OA_CHECK(record == &owner(p).edit);
            return widget;
        };
        s.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            auto& o = owner(p);
            if (ref >= word && ref - word < sizeof o.counted) {
                OA_CHECK(o.edit.window.calls == 12 && o.released == 2 && !o.freed);
                return o.counted + (ref - word);
            }
            if (ref >= text && ref - text < sizeof o.original) {
                ++o.reads;
                return o.original + (ref - text);
            }
            if (ref >= larger && ref - larger < sizeof o.grown)
                return o.grown + (ref - larger);
            if (ref >= rows && ref - rows < sizeof o.handles)
                return reinterpret_cast<uint8_t*>(o.handles) + (ref - rows);
            std::abort();
        };
        s.allocate = [](void* p, uint32_t size) -> oa_ref32 {
            auto& o = owner(p);
            if (o.edit.text.characters) {
                OA_CHECK(!o.steps && !o.allocations && size <= sizeof o.grown);
                ++o.allocations;
                o.allocation_size = size;
                return larger;
            }
            if (size == 129) {
                OA_CHECK(o.keys == 1 && o.allocations++ == 0);
                return larger;
            }
            OA_CHECK(size == 8 && o.allocations < 3 && o.edit.window.calls == 12);
            return rows + static_cast<uint32_t>(o.allocations++) * 8;
        };
        s.release = [](void* p, oa_ref32 ref) {
            auto& o = owner(p);
            OA_CHECK(ref && !o.freed);
            if (o.installed)
                OA_CHECK(o.released == 2 && o.edit.window.calls == 12);
            else
                OA_CHECK(ref == text);
            o.freed = ref;
        };
        return s;
    }

    gui::ToolkitHooks hooks() {
        gui::ToolkitHooks h{};
        h.context = this;
        h.edit_adjust_view = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == widget);
            auto& o = owner(p);
            if (o.allocations)
                OA_CHECK(o.edit.text.characters == larger + 1 && o.grown[0] == 255);
            ++o.steps;
        };
        h.edit_erase_character = [](void* p, oa_ref32 ref, bool forward) {
            auto& o = owner(p);
            OA_CHECK(ref == widget && forward && o.edit.caret == o.edit.selection_start);
            ++o.erased;
        };
        h.text_width = [](void* p, int32_t font, const char* value) {
            auto& o = owner(p);
            OA_CHECK(
                font == o.box.window.font_id && value == reinterpret_cast<char*>(o.original) &&
                !o.keys && !o.beeps
            );
            ++o.widths;
            return o.width;
        };
        h.box_key_width = [](void* p, int32_t font, int32_t code) {
            auto& o = owner(p);
            OA_CHECK(font == o.box.window.font_id && o.widths == 1 && !o.beeps);
            ++o.keys;
            o.key = code;
            return 12;
        };
        h.box_text_height = [](void* p, int32_t font, const char* value) {
            auto& o = owner(p);
            OA_CHECK(font == o.box.window.font_id && std::strcmp(value, "I") == 0);
            ++o.widths;
            return o.height;
        };
        h.beep = [](void* p) { ++owner(p).beeps; };
        h.construct_window = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == widget);
            ++owner(p).built;
        };
        h.control_table = [](void* p, oa_ref32 ref, gui::ControlTable kind) -> gui::CallTable {
            auto& o = owner(p);
            OA_CHECK(ref == widget);
            if (kind == gui::ControlTable::gadget) {
                if (!o.built) {
                    OA_CHECK(o.edit.window.calls == 12 && o.released == 2);
                    OA_CHECK(
                        !o.edit.text.characters && !o.edit.text.length && !o.edit.text.capacity
                    );
                }
                return {11};
            }
            if (kind == gui::ControlTable::window || kind == gui::ControlTable::object) {
                OA_CHECK(o.edit.window.calls == 11);
                return {kind == gui::ControlTable::window ? 13u : o.object_table};
            }
            OA_CHECK(kind == gui::ControlTable::single_edit);
            if (o.built)
                OA_CHECK(o.edit.window.calls == 11);
            ++o.installed;
            return {12};
        };
        h.release_color = [](void* p, int32_t brush) {
            auto& o = owner(p);
            OA_CHECK(!o.colors);
            if (o.installed)
                OA_CHECK(o.edit.window.calls == (o.released == 2 ? 13u : 12u));
            if (o.released < 2)
                OA_CHECK(!o.freed);
            if (o.released >= 3)
                std::abort();
            o.brushes[o.released++] = brush;
        };
        h.create_color = [](void* p, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
            auto& o = owner(p);
            if (o.colors >= 3)
                std::abort();
            if (o.built)
                OA_CHECK(o.edit.window.state_index == 1 && o.allocations == 3);
            if (o.built && o.colors == 1)
                o.before_selection = o.edit;
            const uint8_t channels[] = {r, g, b, a};
            std::memcpy(o.rgba[o.colors++], channels, sizeof channels);
            return o.built ? 40 + o.colors : 1234;
        };
        return h;
    }
};

/// Sets the cursor and selection before a movement or erase.
template <class Case>
void cursor_input(KingdomsSingleEdit& e, const Case& c) {
    e.text_length = c.widget_length;
    e.selection_start = c.widget_first;
    e.selection_end = c.widget_last;
    e.caret = c.widget_caret;
    e.scrolls = c.widget_scroll;
}

/// Checks the complete cursor record and every scroll or erase request.
template <class Cases, class Changes, class Action>
void cursors(const Cases& cases, const Changes& changes, Action action) {
    for (const auto& c : cases) {
        Owner o{};
        auto& e = o.edit;
        cursor_input(e, c);
        const gui::ToolkitAccess access(o.store(), o.hooks());
        const auto expected = expected_record(e, c, changes);
        action(&e, c, access);
        OA_CHECK(std::memcmp(&e, &expected, sizeof e) == 0);
        if constexpr (requires { c.extend; }) {
            OA_CHECK(o.steps == static_cast<int32_t>(c.call_count) && !o.erased);
        } else if constexpr (requires { c.call_count; }) {
            OA_CHECK(o.erased == static_cast<int32_t>(c.call_count) && !o.steps);
            for (uint32_t i = 0; i < c.call_count; ++i) {
                const auto& call = erase_span_calls[c.first_call + i];
                OA_CHECK(
                    call.arguments[0].buffer == c.self.buffer && call.arguments[1].offset == 1
                );
            }
        } else {
            OA_CHECK(!o.steps && !o.erased);
        }
    }
}

/// Checks both string blocks and any allocation before the first scroll.
template <bool Left, class Cases, class Changes, class Calls, class Kind>
void words(
    const Cases& cases, const Changes& changes, const Calls& calls, Kind allocate, Kind adjust
) {
    for (const auto& c : cases) {
        Owner o{};
        auto& e = o.edit;
        cursor_input(e, c);
        e.text.lead = c.widget_lead;
        if (c.widget_data.buffer >= 0)
            e.text.characters = Owner::text + static_cast<oa_ref32>(c.widget_data.offset);
        e.text.length = c.widget_used;
        e.text.capacity = c.widget_capacity;
        o.original[0] = c.word_share;
        const char* value = c.widget_used == 1 ? " " : "ab  cd eab  cd eab  cd eab  cd e";
        std::memcpy(o.original + 1, value, c.widget_used);
        std::memset(o.grown, 0x77, sizeof o.grown);

        Owner expected = o;
        expected.edit = expected_record(e, c, changes);
        int fresh = -1;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = calls[c.first_call + i];
            OA_CHECK(call.argument_count == 1);
            if (call.called == allocate) {
                OA_CHECK(i == 0 && call.result.offset == 0 && call.arguments[0].buffer == -1);
                fresh = call.result.buffer;
                ++expected.allocations;
                expected.allocation_size = static_cast<uint32_t>(call.arguments[0].offset);
            } else {
                OA_CHECK(
                    call.called == adjust && call.arguments[0].buffer == c.self.buffer &&
                    call.arguments[0].offset == c.self.offset
                );
                ++expected.steps;
            }
        }
        // Translate a changed pointer to the owner's reference into the returned block.
        OA_CHECK((expected.edit.text.characters != e.text.characters) == (fresh >= 0));
        if (fresh >= 0)
            expected.edit.text.characters = Owner::larger + 1;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = changes[c.first_change + i];
            if (change.buffer == fresh)
                change_byte(expected.grown, change);
            else if (change.buffer == c.widget_data.buffer)
                change_byte(expected.original, change);
            else
                OA_CHECK(change.buffer == c.self.buffer);
        }

        const gui::ToolkitAccess access(o.store(), o.hooks());
        if constexpr (Left)
            ops::single_edit_move_word_left(&e, c.extend != 0, access);
        else
            ops::single_edit_move_word_right(&e, c.extend != 0, access);
        OA_CHECK(
            o.allocations == expected.allocations && o.allocation_size == expected.allocation_size
        );
        OA_CHECK(o.steps == expected.steps && !o.erased && !o.freed);
        OA_CHECK(std::memcmp(o.original, expected.original, sizeof o.original) == 0);
        OA_CHECK(std::memcmp(o.grown, expected.grown, sizeof o.grown) == 0);
        OA_CHECK(std::memcmp(&e, &expected.edit, sizeof e) == 0);
        if (c.widget_caret == (Left ? 0 : c.widget_length))
            OA_CHECK(!o.reads);
    }
}

template <class Call>
void channels(const uint8_t* rgba, const Call& call) {
    OA_CHECK(call.argument_count == 4);
    for (int i = 0; i < 4; ++i)
        OA_CHECK(rgba[i] == call.arguments[i].offset);
}

/// Checks replacement of live, zero and absent handles.
template <class Cases, class Changes, class Calls, class Action>
void brushes(const Cases& cases, const Changes& changes, const Calls& calls, Action action) {
    for (const auto& c : cases) {
        Owner o{};
        o.edit.colour = c.widget_caret_color;
        o.edit.colour_tail = c.widget_selection_color;
        const auto expected = expected_record(o.edit, c, changes);
        action(&o.edit, c, gui::ToolkitAccess(o.store(), o.hooks()));
        OA_CHECK(std::memcmp(&o.edit, &expected, sizeof expected) == 0);
        OA_CHECK(o.colors == 1 && o.released + 1 == static_cast<int32_t>(c.call_count));
        if (c.call_count == 2)
            OA_CHECK(o.brushes[0] == calls[c.first_call].arguments[0].offset);
        channels(o.rgba[0], calls[c.first_call + c.call_count - 1]);
    }
}

/// The real state setters expand the two calls into the window's three rows.
template <bool Initial, class Cases, class Changes, class Calls>
void construction(const Cases& cases, const Changes& changes, const Calls& recorded) {
    for (const auto& c : cases) {
        Owner o{};
        auto& e = o.edit;
        std::memset(&e, 0xa5, sizeof e);
        e.window = {};
        e.window.brush_id = c.widget_brush;
        auto expected = expected_record(e, c, changes);
        const auto* calls = recorded + c.first_call;
        auto& w = expected.window;
        OA_CHECK(w.calls != 0);
        w.calls = 12;
        w.state_count = static_cast<int32_t>(calls[1].arguments[1].offset);
        w.state_index = static_cast<int32_t>(calls[2].arguments[1].offset);
        w.frame_begin = Owner::rows;
        w.frame_end = w.frame_cap = w.frame_begin + 8;
        w.text_begin = w.frame_end;
        w.text_end = w.text_cap = w.text_begin + 8;
        w.sound_begin = w.text_end;
        w.sound_end = w.sound_cap = w.sound_begin + 8;
        auto* result = ops::single_edit_create(&e, gui::ToolkitAccess(o.store(), o.hooks()));
        OA_CHECK(result == &e && c.result.buffer == c.self.buffer);
        OA_CHECK(o.built == 1 && o.installed == 1 && o.allocations == 3);
        OA_CHECK(!o.released && o.colors == 3 && c.call_count == 6);
        channels(o.rgba[0], calls[3]);
        if constexpr (Initial) {
            // The two setters have not replaced the handles yet.
            for (int i = 1; i < 3; ++i) {
                const auto& call = calls[i + 3];
                OA_CHECK(call.argument_count == 5 && call.arguments[0].buffer == c.self.buffer);
                for (int j = 0; j < 4; ++j)
                    OA_CHECK(o.rgba[i][j] == call.arguments[j + 1].offset);
            }
            OA_CHECK(std::memcmp(&o.before_selection, &expected, sizeof e) == 0);
        } else {
            channels(o.rgba[1], calls[4]);
            channels(o.rgba[2], calls[5]);
            OA_CHECK(std::memcmp(&e, &expected, sizeof e) == 0);
        }
        for (auto handle : o.handles)
            OA_CHECK(handle == -1);
    }
}

void lifetime() {
    construction<true>(edit_initial_cases, edit_initial_changes, edit_initial_calls);
    construction<false>(edit_create_cases, edit_create_changes, edit_create_calls);
    for (const auto& c : edit_destroy_cases) {
        Owner o{};
        auto& e = o.edit;
        e.window.brush_id = c.widget_brush;
        e.window.font_id = c.widget_font;
        e.window.help_text = c.widget_help;
        e.colour = c.widget_caret_color;
        e.colour_tail = c.widget_selection_color;
        e.text.lead = c.widget_lead;
        if (c.widget_data.buffer == edit_destroy_word)
            e.text.characters = Owner::word + static_cast<oa_ref32>(c.widget_data.offset);
        e.text.length = c.widget_used;
        e.text.capacity = c.widget_capacity;
        o.counted[0] = c.word_share;
        std::memcpy(o.counted + 1, "abc", 4);
        const auto expected = expected_record(e, c, edit_destroy_changes);
        o.object_table = expected.window.calls;
        OA_CHECK(o.object_table != 0);
        uint8_t word[7];
        std::memcpy(word, o.counted, sizeof word);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = edit_destroy_changes[c.first_change + i];
            if (change.buffer == edit_destroy_word)
                change_byte(word, change);
        }

        ops::single_edit_destroy(&e, gui::ToolkitAccess(o.store(), o.hooks()));
        OA_CHECK(std::memcmp(&e, &expected, sizeof e) == 0);
        OA_CHECK(
            e.text.lead == c.widget_lead && !e.text.characters && !e.text.length && !e.text.capacity
        );
        OA_CHECK(e.window.calls == o.object_table && e.window.brush_id == -1);
        OA_CHECK(std::memcmp(o.counted, word, sizeof word) == 0);
        OA_CHECK(o.installed == 1 && o.released == 3);
        oa_ref32 freed = 0;
        int brushes = 0;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = edit_destroy_calls[c.first_call + i];
            const auto arg = call.arguments[0];
            if (call.called == edit_destroy_calls_release) {
                OA_CHECK(brushes < 3 && static_cast<uint32_t>(o.brushes[brushes]) == arg.offset);
                ++brushes;
            } else if (arg.buffer == edit_destroy_word) {
                OA_CHECK(brushes == 2);
                freed = Owner::word + static_cast<oa_ref32>(arg.offset);
            } else {
                OA_CHECK(arg.buffer == -1 && arg.offset == 0);
            }
        }
        OA_CHECK(o.released == brushes && o.freed == freed);
    }
}

/// Checks every byte of the text, including the terminator and untouched tail.
template <class Cases, class Changes>
void boxes(const Cases& cases, const Changes& changes) {
    for (const auto& c : cases) {
        Owner o{};
        auto& box = o.box;
        box.window.width = c.widget_width;
        box.window.font_id = c.widget_font;
        box.text = Owner::text;
        box.limit_index = c.widget_length;
        box.moving_index = c.widget_caret;
        box.inset = c.widget_inset;
        std::memset(o.original, 0xaa, sizeof o.original);
        for (int32_t i = 0; i < c.widget_length; ++i) {
            o.original[i] = i < 4 ? static_cast<uint8_t>("a\xc3\xa9z"[i]) : 'w';
        }
        o.original[c.widget_length] = 0;
        if (c.widget_length == 4)
            o.original[5] = 'X';
        auto expected = expected_record(box, c, changes);
        uint8_t text[129];
        std::memcpy(text, o.original, sizeof text);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = changes[c.first_change + i];
            if (change.buffer == c.widget_data.buffer)
                change_byte(text, change);
        }
        const gui::ToolkitAccess access(o.store(), o.hooks());
        if constexpr (requires { c.key; }) {
            o.width = c.key == 91 ? INT32_MAX : 42;
            const bool inserted = ops::edit_box_insert(&box, c.key, access);
            OA_CHECK(inserted == (c.change_count != 0));
            const auto* calls = box_insert_calls + c.first_call;
            OA_CHECK(o.widths == 1 && o.keys == 1 && o.key == calls[1].arguments[1].offset);
            OA_CHECK(
                calls[0].arguments[0].offset == box.window.font_id &&
                calls[1].arguments[0].offset == box.window.font_id
            );
            OA_CHECK(o.beeps + 2 == static_cast<int32_t>(c.call_count));
            if (inserted && expected.limit_index == 128) {
                expected.text = Owner::larger;
                OA_CHECK(o.freed && o.allocations == 1);
            } else
                OA_CHECK(!o.freed && !o.allocations);
        } else {
            ops::edit_box_delete(&box, c.forward != 0, access);
            OA_CHECK(o.beeps == static_cast<int32_t>(c.call_count) && !o.keys && !o.widths);
        }
        OA_CHECK(std::memcmp(&box, &expected, sizeof box) == 0);
        OA_CHECK(std::memcmp(o.freed ? o.grown : o.original, text, sizeof text) == 0);
    }
}

/// The store must provide a larger block before the final byte can be typed.
void full_store() {
#ifndef _WIN32
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        Owner o{};
        auto store = o.store();
        store.allocate = [](void*, uint32_t) -> oa_ref32 { return 0; };
        o.box.text = Owner::text;
        o.box.window.width = 62;
        o.box.limit_index = o.box.moving_index = 127;
        std::memset(o.original, 'w', 127);
        ops::edit_box_insert(&o.box, 'B', gui::ToolkitAccess(store, o.hooks()));
        _exit(0);
    }
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
#endif
}

void edits() {
    full_store();
    for (const auto& c : box_bounds_cases) {
        Owner o{};
        o.box.window.font_id = c.widget_font;
        o.height = c.widget_font == 11 ? INT32_MAX : 13;
        auto expected = expected_record(o.box, c, box_bounds_changes);
        ops::edit_box_on_bounds(&o.box, gui::ToolkitAccess(o.store(), o.hooks()));
        OA_CHECK(o.widths == static_cast<int32_t>(c.call_count));
        OA_CHECK(o.box.window.font_id == box_bounds_calls[c.first_call].arguments[0].offset);
        OA_CHECK(std::memcmp(&o.box, &expected, sizeof expected) == 0);
    }
    lifetime();
    boxes(box_insert_cases, box_insert_changes);
    boxes(box_delete_cases, box_delete_changes);
    cursors(select_span_cases, select_span_changes, [](auto* e, const auto& c, const auto& a) {
        ops::single_edit_select(e, c.start, c.finish, a);
    });
    cursors(erase_span_cases, erase_span_changes, [](auto* e, const auto&, const auto& a) {
        ops::single_edit_erase_selection(e, a);
    });
    cursors(move_left_cases, move_left_changes, [](auto* e, const auto& c, const auto& a) {
        ops::single_edit_move_left(e, c.extend != 0, a);
    });
    cursors(move_right_cases, move_right_changes, [](auto* e, const auto& c, const auto& a) {
        ops::single_edit_move_right(e, c.extend != 0, a);
    });
    cursors(move_home_cases, move_home_changes, [](auto* e, const auto& c, const auto& a) {
        ops::single_edit_move_home(e, c.extend != 0, a);
    });
    cursors(move_end_cases, move_end_changes, [](auto* e, const auto& c, const auto& a) {
        ops::single_edit_move_end(e, c.extend != 0, a);
    });
    words<true>(
        word_left_cases,
        word_left_changes,
        word_left_calls,
        word_left_calls_alloc,
        word_left_calls_adjust
    );
    words<true>(
        word_left_long_cases,
        word_left_long_changes,
        word_left_long_calls,
        word_left_long_calls_alloc,
        word_left_long_calls_adjust
    );
    words<false>(
        word_right_cases,
        word_right_changes,
        word_right_calls,
        word_right_calls_alloc,
        word_right_calls_adjust
    );
    words<false>(
        word_right_long_cases,
        word_right_long_changes,
        word_right_long_calls,
        word_right_long_calls_alloc,
        word_right_long_calls_adjust
    );
    brushes(
        selection_color_cases,
        selection_color_changes,
        selection_color_calls,
        [](auto* e, const auto& c, const auto& a) {
            ops::single_edit_set_selection_color(
                e,
                static_cast<uint8_t>(c.red),
                static_cast<uint8_t>(c.green),
                static_cast<uint8_t>(c.blue),
                static_cast<uint8_t>(c.alpha),
                a
            );
        }
    );
    brushes(
        caret_color_cases,
        caret_color_changes,
        caret_color_calls,
        [](auto* e, const auto& c, const auto& a) {
            ops::single_edit_set_caret_color(
                e,
                static_cast<uint8_t>(c.red),
                static_cast<uint8_t>(c.green),
                static_cast<uint8_t>(c.blue),
                static_cast<uint8_t>(c.alpha),
                a
            );
        }
    );
}
} // namespace edit_replay

namespace scroll_replay {
namespace gui = oa::kingdoms::ui::gui;
using namespace scroll_cases;
using gui::ToolkitAccess;
using gui::WindowMessage;
using gui::WindowNotify;

// Every test block has a distinct reference, 256 bytes apart. Keep the
// reference bytes intact when checking a vector insertion or removal.
constexpr oa_ref32 block(int index) {
    return 0x38001000u + static_cast<oa_ref32>(index) * 256u;
}

template <class Ref>
oa_ref32 ref(Ref r) {
    return (r.buffer < 0 ? 0u : block(r.buffer)) + static_cast<oa_ref32>(r.offset);
}

/// Binds the test's actual records to the store and compares their full
/// contents with the recorded changes, including bytes that must stay put.
struct Scene {
    struct Buffer {
        uint8_t* data{};
        size_t bytes{};
        uint8_t expected[256]{};
    };

    Buffer buffers[16]{};
    KingdomsUiBlock desk{};
    KingdomsWindow owner{};
    int32_t pressed_calls{};
    bool pressed{};
    bool hit{};
    int32_t hit_calls{};
    int32_t notices{};
    int32_t code{};
    int32_t selections{};
    int32_t selected{};
    int32_t sounds[3]{};
    int32_t played{};
    int32_t colours{};
    int32_t releases{};
    int32_t brushes[2]{};
    oa_ref32 table{};
    int32_t built{};
    bool destroyed{};
    int32_t removed{};
    oa_ref32 deleted[4]{};
    int32_t deletions{};
    uint32_t allocated{};
    oa_ref32 released{};
    char plus[16] = "incbutton";
    char minus[16] = "decbutton";
    char grip[16] = "sbutton";
    char title[16] = "slider\0sbutton";

    template <class T>
    void bind(int i, T& obj) {
        static_assert(sizeof(T) <= 256);
        auto& b = buffers[i];
        b.data = reinterpret_cast<uint8_t*>(&obj);
        b.bytes = sizeof(T);
        std::memcpy(b.expected, b.data, b.bytes);
    }

    void verify() const {
        for (const auto& b : buffers)
            if (b.data)
                OA_CHECK(std::memcmp(b.data, b.expected, b.bytes) == 0);
    }

    template <class Case, class Changes>
    void verify(const Case& c, const Changes& changes) {
        for (auto change : std::span(changes).subspan(c.first_change, c.change_count)) {
            auto& b = buffers[change.buffer];
            OA_CHECK(change.offset < b.bytes);
            if (change.offset < b.bytes)
                b.expected[change.offset] = change.value;
        }
        verify();
    }

    gui::ToolkitStore store() {
        gui::ToolkitStore s{};
        s.context = this;
        s.bytes = [](void* p, oa_ref32 id) -> uint8_t* {
            auto& scene = *static_cast<Scene*>(p);
            if (id == block(15))
                return reinterpret_cast<uint8_t*>(&scene.desk);
            auto i = (id - block(0)) / 256;
            if (i >= 15 || id % 256 >= scene.buffers[i].bytes)
                std::abort();
            return scene.buffers[i].data + id % 256;
        };
        s.reference_of = [](void* p, const void* obj) {
            auto& scene = *static_cast<Scene*>(p);
            for (int i = 0; i < 15; ++i)
                if (scene.buffers[i].data == obj)
                    return block(i);
            std::abort();
        };
        s.name_text = [](void* p, oa_ref32 id) {
            auto& scene = *static_cast<Scene*>(p);
            return reinterpret_cast<char*>(scene.store().bytes(p, id));
        };
        s.allocate = [](void* p, uint32_t bytes) {
            auto& scene = *static_cast<Scene*>(p);
            OA_CHECK(!scene.allocated);
            scene.allocated = bytes;
            return block(list_add_unique_larger);
        };
        s.release = [](void* p, oa_ref32 id) {
            auto& scene = *static_cast<Scene*>(p);
            OA_CHECK(!scene.released);
            scene.released = id;
        };
        return s;
    }

    gui::ToolkitHooks hooks() {
        gui::ToolkitHooks h{};
        h.context = this;
        h.track_pressed = [](void* p, oa_ref32 self) {
            auto& scene = *static_cast<Scene*>(p);
            OA_CHECK(self == block(0));
            ++scene.pressed_calls;
            return scene.pressed;
        };
        h.contains = [](void* p, oa_ref32 self, int32_t x, int32_t y) {
            auto& scene = *static_cast<Scene*>(p);
            OA_CHECK(self == block(0) && x == -18 && y == 34);
            ++scene.hit_calls;
            return scene.hit;
        };
        h.notify = [](void* p, oa_ref32 id, const WindowNotify* n) {
            auto& scene = *static_cast<Scene*>(p);
            OA_CHECK(id == scene.store().reference_of(p, &scene.owner));
            OA_CHECK(n->source == block(0) && n->value == 0);
            ++scene.notices;
            scene.code = n->code;
        };
        h.play_sound = [](void* p, int32_t id) {
            auto& scene = *static_cast<Scene*>(p);
            OA_CHECK(scene.notices == 0);
            if (scene.played >= 3)
                std::abort();
            scene.sounds[scene.played++] = id;
        };
        h.is_class = [](void*, oa_ref32 id, const char* label) {
            OA_CHECK(std::strcmp(label, "Slider") == 0);
            return id == block(list_layout_bar);
        };
        h.list_select = [](void* p, oa_ref32 self, int32_t index) {
            auto& scene = *static_cast<Scene*>(p);
            OA_CHECK(self == block(0) && scene.notices == 0);
            ++scene.selections;
            scene.selected = index;
        };
        h.desktop_remove = [](void* p, oa_ref32 id) {
            auto& scene = *static_cast<Scene*>(p);
            OA_CHECK(id == block(list_box_insert_newrow));
            ++scene.removed;
        };
        h.destroy_window = [](void* p, oa_ref32 id) {
            auto& scene = *static_cast<Scene*>(p);
            if (scene.deletions >= 4)
                std::abort();
            scene.deleted[scene.deletions++] = id;
            ToolkitAccess a(scene.store(), scene.hooks());
            auto* list = a.resolve<KingdomsWindow>(block(0));
            OA_CHECK(a.remove_child(list, a.resolve<KingdomsWindow>(id)));
        };
        return h;
    }

    ToolkitAccess access() { return ToolkitAccess(store(), hooks(), block(15)); }
};

template <class Cases>
void classes(const Cases& cases, const char* own) {
    for (const auto& c : cases)
        OA_CHECK(ops::is_class_named(ref(c.text) ? c.name : nullptr, own) == (c.result != 0));
}

template <class Cases, class Changes>
void enable(const Cases& cases, const Changes& changes, bool on) {
    for (const auto& c : cases) {
        Scene s{};
        KingdomsSlider bar{};
        KingdomsWindow a{}, b{};
        bar.window.state_index = c.bar_state;
        bar.window.state_count = c.bar_states;
        bar.window.children_begin = ref(c.bar_begin);
        bar.window.children_end = ref(c.bar_end);
        a.state_index = c.a_state;
        a.state_count = c.a_states;
        b.state_index = c.b_state;
        b.state_count = c.b_states;
        oa_ref32 children[] = {
            ref(c.children_items[0]), ref(c.children_items[1]), ref(c.children_items[2])
        };
        s.bind(0, bar);
        s.bind(1, children);
        s.bind(2, a);
        s.bind(3, b);
        if (on)
            ops::slider_enable(&bar.window, s.access());
        else
            ops::slider_disable(&bar.window, s.access());
        s.verify(c, changes);
    }
}

struct Track : Scene {
    KingdomsSlider bar{};
    KingdomsWindow inc{}, dec{}, thumb{};
    oa_ref32 children[3]{};
    WindowMessage message{};
    WindowNotify note{};
    ops::SliderTrack bounds{};

    template <class Case>
    explicit Track(const Case& c) {
        auto& w = bar.window;
        w.left = c.bar_x;
        w.top = c.bar_y;
        w.width = c.bar_width;
        w.height = c.bar_height;
        w.children_begin = ref(c.bar_begin);
        w.children_end = ref(c.bar_end);
        bar.maximum = c.bar_maximum;
        bar.value = c.bar_value;
        bar.step = c.bar_step;
        bar.track_start = c.bar_press_x;
        bar.track_end = c.bar_press_y;
        if constexpr (requires { c.bar_parent; }) {
            w.parent = ref(c.bar_parent);
            owner.calls = ref(c.owner_table);
            bind(slider_set_value_owner, owner);
        }
        if constexpr (requires { c.bar_state; }) {
            w.state_index = c.bar_state;
            bar.repeat_count = c.bar_repeat;
            bar.repeat_delay = c.bar_delay;
        }
        if constexpr (requires { c.bar_table; }) {
            w.calls = ref(c.bar_table);
            w.state_count = c.bar_states;
        }
        if constexpr (requires { c.message_x; })
            message = {0, 0, c.message_x, c.message_y, c.message_buttons};
        if constexpr (requires { c.note_code; }) {
            note = {c.note_code, ref(c.note_source), static_cast<int32_t>(ref(c.note_arg))};
            bind(slider_on_notify_message, message);
            bind(slider_on_notify_note, note);
        }
        for (int i = 0; i < 3; ++i)
            children[i] = ref(c.children_items[i]);
        auto button = [](KingdomsWindow& child,
                         int32_t x,
                         int32_t y,
                         int32_t width,
                         int32_t height,
                         oa_ref32 label) {
            child.left = x;
            child.top = y;
            child.width = width;
            child.height = height;
            child.name = label;
        };
        button(inc, c.inc_x, c.inc_y, c.inc_width, c.inc_height, ref(c.inc_label));
        button(
            dec,
            c.decrement_x,
            c.decrement_y,
            c.decrement_width,
            c.decrement_height,
            ref(c.decrement_label)
        );
        button(thumb, c.thumb_x, c.thumb_y, c.thumb_width, c.thumb_height, ref(c.thumb_label));
        bind(0, bar);
        bind(1, children);
        bind(2, inc);
        bind(3, dec);
        bind(4, thumb);
        bind(5, plus);
        bind(6, minus);
        bind(7, grip);
    }
};

void tracks() {
    for (const auto& c : slider_range_cases) {
        KingdomsSlider bar{};
        bar.maximum = c.bar_maximum;
        bar.value = c.bar_value;
        Scene s{};
        OA_CHECK(ops::slider_range(&bar, s.access()) == c.result);
    }
    for (const auto& c : slider_index_cases) {
        KingdomsSlider bar{};
        bar.maximum = c.bar_maximum;
        bar.value = c.bar_value;
        Scene s{};
        OA_CHECK(ops::slider_index(&bar, s.access()) == c.result);
    }
    enable(slider_enable_cases, slider_enable_changes, true);
    enable(slider_disable_cases, slider_disable_changes, false);
    for (const auto& c : slider_track_cases) {
        Track s(c);
        s.bind(slider_track_bounds, s.bounds);
        s.bounds = ops::slider_track(&s.bar.window, s.access());
        s.verify(c, slider_track_changes);
    }
    for (const auto& c : slider_reversed_cases) {
        Track s(c);
        OA_CHECK(ops::slider_reversed(&s.bar.window, s.access()) == (c.result != 0));
        s.verify();
    }
    for (const auto& c : slider_position_cases) {
        Track s(c);
        OA_CHECK(ops::slider_position(&s.bar, c.index, s.access()) == c.result);
        s.verify();
    }
    {
        // Check the first thumb move before list layout applies the final index.
        Track s(slider_set_index_cases[0]);
        s.access().set_list_range(&s.bar, 11);
        OA_CHECK(s.bar.maximum == 11 && s.bar.value == 0 && s.thumb.left == 40);
    }
    for (const auto& c : slider_set_index_cases) {
        Track s(c);
        ops::slider_set_index(&s.bar, c.index, s.access());
        s.verify(c, slider_set_index_changes);
        OA_CHECK(s.notices == 0);
    }
    for (const auto& c : slider_set_value_cases) {
        Track s(c);
        ops::slider_set_value(&s.bar, c.index, s.access());
        s.verify(c, slider_set_value_changes);
        OA_CHECK(s.notices == static_cast<int32_t>(c.call_count));
        if (c.call_count)
            OA_CHECK(
                s.code == 1 &&
                ref(slider_set_value_calls[c.first_call].arguments[0]) == s.bar.window.parent
            );
    }
    for (const auto& c : slider_page_towards_press_cases) {
        Track s(c);
        ops::slider_page_towards_press(&s.bar, s.access());
        s.verify(c, slider_page_towards_press_changes);
    }
    for (const auto& c : slider_on_notify_cases) {
        Track s(c);
        const WindowNotify* event = ref(c.event) ? &s.note : nullptr;
        ops::slider_on_notify(&s.bar, event, s.access());
        s.verify(c, slider_on_notify_changes);
    }
}

void presses() {
    for (const auto& c : slider_left_down_cases) {
        Track s(c);
        if (c.call_count)
            s.pressed = ref(slider_left_down_calls[c.first_call].result) != 0;
        const WindowMessage* event = ref(c.event) ? &s.message : nullptr;
        OA_CHECK(ops::slider_left_down(&s.bar, event, s.access()) == (c.result != 0));
        OA_CHECK(s.pressed_calls == (c.call_count ? 1 : 0));
        OA_CHECK(s.access().captured() == (c.call_count == 2 ? &s.bar.window : nullptr));
        s.verify(c, slider_left_down_changes);
    }
    for (const auto& c : slider_pulse_cases) {
        Track s(c);
        s.pressed = ref(slider_pulse_calls[c.first_call].result) != 0;
        ops::slider_pulse(&s.bar, s.access());
        OA_CHECK(s.pressed_calls == static_cast<int32_t>(c.call_count));
        s.verify(c, slider_pulse_changes);
    }
    for (const auto& c : slider_left_up_cases) {
        Scene s{};
        KingdomsSlider bar{};
        bar.window.state_index = c.bar_state;
        bar.window.state_count = c.bar_states;
        bar.repeat_count = c.bar_repeat;
        s.bind(0, bar);
        s.access().capture(&bar.window);
        OA_CHECK(ops::slider_left_up(&bar, s.access()) == (c.result != 0));
        OA_CHECK(s.access().captured() == (c.call_count ? nullptr : &bar.window));
        s.verify(c, slider_left_up_changes);
    }
    for (const auto& c : slider_mouse_move_cases) {
        Scene s{};
        KingdomsSlider bar{};
        bar.window.state_index = c.bar_state;
        bar.window.state_count = c.bar_states;
        bar.window.calls = ref(c.bar_table);
        bar.track_start = c.bar_press_x;
        bar.track_end = c.bar_press_y;
        s.bind(0, bar);
        if (c.call_count && ref(slider_mouse_move_calls[c.first_call].result))
            s.access().capture(&bar.window);
        if (c.call_count == 2)
            s.hit = ref(slider_mouse_move_calls[c.first_call + 1].result) != 0;
        const WindowMessage message{0, 0, c.message_x, c.message_y, c.message_buttons};
        OA_CHECK(
            ops::slider_mouse_move(&bar, ref(c.event) ? &message : nullptr, s.access()) ==
            (c.result != 0)
        );
        OA_CHECK(s.hit_calls == (c.call_count == 2 ? 1 : 0));
        s.verify(c, slider_mouse_move_changes);
    }
    for (const auto& c : scroll_button_left_down_cases) {
        Scene s{};
        KingdomsWindow button{};
        button.state_index = c.button_state;
        button.state_count = c.button_states;
        button.parent = ref(c.button_parent);
        button.sound_begin = ref(c.button_sounds);
        s.owner.calls = ref(c.owner_table);
        int32_t handles[] = {c.sounds_id[0], c.sounds_id[1], c.sounds_id[2]};
        s.bind(0, button);
        s.bind(1, handles);
        s.bind(2, s.owner);
        OA_CHECK(
            ops::scroll_button_left_down(&button, gui::toolkit_rules::controls, s.access()) ==
            (c.result != 0)
        );
        int played = 0, notices = 0;
        bool captured = false;
        for (const auto& call :
             std::span(scroll_button_left_down_calls).subspan(c.first_call, c.call_count)) {
            if (call.called == scroll_button_left_down_calls_sound)
                OA_CHECK(s.sounds[played++] == call.arguments[0].offset);
            else if (call.called == scroll_button_left_down_calls_capture)
                captured = true;
            else
                ++notices;
        }
        OA_CHECK(s.played == played && s.notices == notices && (!notices || s.code == 1));
        OA_CHECK(s.access().captured() == (captured ? &button : nullptr));
        s.verify(c, scroll_button_left_down_changes);
    }
}

struct Rows : Scene {
    KingdomsListBox list{};
    KingdomsSlider bar{};
    KingdomsWindow first{}, second{}, third{}, newrow{}, thumb{};
    oa_ref32 part{};
    oa_ref32 items[5]{};

    template <class Case>
    explicit Rows(const Case& c) {
        auto& w = list.window;
        w.calls = ref(c.list_table);
        w.left = c.list_x;
        w.top = c.list_y;
        w.width = c.list_width;
        w.height = c.list_height;
        w.enabled = c.list_visible;
        w.children_begin = ref(c.list_begin);
        w.children_end = ref(c.list_end);
        w.children_cap = ref(c.list_cap);
        w.parent = ref(c.list_parent);
        owner.calls = ref(c.owner_table);
        owner.enabled = 1;
        list.item_limit = c.list_limit;
        list.item_count = c.list_count;
        list.first_visible = c.list_top;
        list.selection = c.list_selected;
        list.last_visible = c.list_last;
        list.rows_at_bottom = c.list_bottom;
        list.hide_slider_only = c.list_hide;
        for (int i = 0; i < 5; ++i)
            items[i] = ref(c.rows_items[i]);
        bar.window.calls = ref(c.bar_table);
        bar.window.name = ref(c.bar_label);
        bar.window.enabled = c.bar_visible;
        bar.window.state_count = c.bar_states;
        bar.window.state_index = c.bar_state;
        bar.maximum = c.bar_maximum;
        bar.value = c.bar_value;
        bar.step = c.bar_step;
        if constexpr (requires { c.parts_child; }) {
            bar.window.children_begin = ref(c.bar_begin);
            bar.window.children_end = ref(c.bar_end);
            bar.window.width = c.bar_width;
            bar.window.height = c.bar_height;
            part = ref(c.parts_child);
            thumb.name = ref(c.thumb_label);
            thumb.height = c.thumb_height;
            thumb.state_count = c.thumb_states;
            thumb.state_index = c.thumb_state;
            bind(list_layout_parts, part);
            bind(list_layout_thumb, thumb);
        }
        auto row =
            [](KingdomsWindow& item, auto table, auto parent, int32_t height, uint8_t visible) {
                item.calls = ref(table);
                item.parent = ref(parent);
                item.height = height;
                item.enabled = visible;
            };
        row(first, c.first_table, c.first_parent, c.first_height, c.first_visible);
        row(second, c.second_table, c.second_parent, c.second_height, c.second_visible);
        row(third, c.third_table, c.third_parent, c.third_height, c.third_visible);
        row(newrow, c.newrow_table, c.newrow_parent, c.newrow_height, c.newrow_visible);
        bind(0, list);
        bind(1, items);
        bind(2, bar);
        bind(3, first);
        bind(4, second);
        bind(5, third);
        bind(6, newrow);
        bind(7, title);
        bind(list_layout_owner, owner);
    }

    template <class Calls>
    void check_deleted(Calls calls) {
        OA_CHECK(calls.size() == static_cast<size_t>(deletions * 2));
        for (int i = 0; i < deletions && static_cast<size_t>(i * 2 + 1) < calls.size(); ++i) {
            OA_CHECK(ref(calls[i * 2].arguments[0]) == deleted[i]);
            OA_CHECK(ref(calls[i * 2 + 1].arguments[0]) == deleted[i]);
            OA_CHECK(calls[i * 2 + 1].arguments[1].offset == 1);
        }
    }
};

void lists() {
    for (const auto& c : list_layout_cases) {
        Rows s(c);
        ops::list_layout(&s.list, s.access());
        s.verify(c, list_layout_changes);
    }
    for (const auto& c : list_box_select_cases) {
        Rows s(c);
        ops::list_box_select(&s.list, c.index, s.access());
        s.verify(c, list_box_select_changes);
        OA_CHECK(s.notices == static_cast<int32_t>(c.call_count));
        if (c.call_count)
            OA_CHECK(
                s.code == 1 &&
                ref(list_box_select_calls[c.first_call].arguments[0]) == s.list.window.parent
            );
    }
    for (const auto& c : list_reveal_selection_cases) {
        Scene s{};
        KingdomsListBox list{};
        list.first_visible = c.list_top;
        list.selection = c.list_selected;
        list.last_visible = c.list_last;
        list.rows_at_bottom = c.list_bottom;
        s.bind(0, list);
        ops::list_reveal_selection(&list, s.access());
        s.verify(c, list_reveal_selection_changes);
    }
    for (const auto& c : list_box_item_cases) {
        Rows s(c);
        auto a = s.access();
        OA_CHECK(a.reference(ops::list_box_item(&s.list, c.index, a)) == ref(c.result));
        s.verify();
    }
    for (const auto& c : list_box_remove_cases) {
        Rows s(c);
        auto a = s.access();
        ops::list_box_remove(&s.list, a.resolve<KingdomsWindow>(ref(c.item)), a);
        s.verify(c, list_box_remove_changes);
        OA_CHECK(s.deletions == 0);
    }
    for (const auto& c : list_box_clear_cases) {
        Rows s(c);
        ops::list_box_clear(&s.list, s.access());
        s.verify(c, list_box_clear_changes);
        s.check_deleted(std::span(list_box_clear_calls).subspan(c.first_call, c.call_count));
    }
    for (const auto& c : list_box_insert_cases) {
        Rows s(c);
        auto calls = std::span(list_box_insert_calls).subspan(c.first_call, c.call_count);
        if (!calls.empty()) {
            s.desk.leading[2] = static_cast<int32_t>(ref(calls[0].result));
            s.desk.leading[3] = static_cast<int32_t>(ref(calls[1].result));
            OA_CHECK(ref(calls[2].arguments[0]) == ref(c.item));
            calls = calls.subspan(3);
        }
        auto a = s.access();
        ops::list_box_insert(
            &s.list, a.resolve<KingdomsWindow>(ref(c.item)), gui::toolkit_rules::append_child, a
        );
        s.verify(c, list_box_insert_changes);
        OA_CHECK(s.removed == (c.call_count ? 1 : 0));
        s.check_deleted(calls);
    }
    for (const auto& c : list_on_notify_cases) {
        Rows s(c);
        const WindowNotify note{
            c.note_code, ref(c.note_source), static_cast<int32_t>(ref(c.note_arg))
        };
        ops::list_on_notify(&s.list, ref(c.event) ? &note : nullptr, s.access());
        s.verify(c, list_on_notify_changes);
        int selected = 0, notices = 0;
        for (const auto& call :
             std::span(list_on_notify_calls).subspan(c.first_call, c.call_count)) {
            if (call.called == list_on_notify_calls_select) {
                ++selected;
                OA_CHECK(
                    s.selected == call.arguments[1].offset && ref(call.arguments[0]) == block(0)
                );
            } else {
                ++notices;
                OA_CHECK(s.code == 2 && ref(call.arguments[0]) == s.list.window.parent);
            }
        }
        OA_CHECK(s.notices == notices && s.selections == selected);
    }
}

/// Supply the recorded table as an opaque handle, just like a brush.
template <class Case, class Changes>
oa_ref32 handler_table(const Case& c, const Changes& changes) {
    oa_ref32 table{};
    for (auto change : std::span(changes).subspan(c.first_change, c.change_count)) {
        if (change.offset < sizeof(table))
            reinterpret_cast<uint8_t*>(&table)[change.offset] = change.value;
    }
    return table;
}

void lifetime() {
    for (const auto& c : list_box_init_cases) {
        Scene s{};
        KingdomsListBox list{};
        std::memset(
            reinterpret_cast<uint8_t*>(&list) + sizeof(KingdomsWindow),
            0x55,
            sizeof(list) - sizeof(KingdomsWindow)
        );
        s.bind(0, list);
        auto h = s.hooks();
        h.construct_window = [](void* p, oa_ref32 id) {
            auto& scene = *static_cast<Scene*>(p);
            OA_CHECK(id == ref(list_box_init_calls[0].arguments[0]));
            ++scene.built;
        };
        h.control_table = [](void*, oa_ref32, gui::ControlTable kind) -> gui::CallTable {
            OA_CHECK(kind == gui::ControlTable::gadget);
            return {17};
        };
        h.create_color = [](void* p, uint8_t r, uint8_t g, uint8_t b, uint8_t a) -> int32_t {
            auto& scene = *static_cast<Scene*>(p);
            OA_CHECK(scene.built == 1);
            if (scene.colours >= 2)
                std::abort();
            if (scene.colours == 0) {
                ToolkitAccess access(scene.store(), scene.hooks());
                const auto* row = access.resolve<KingdomsListBox>(block(0));
                OA_CHECK(row->selected_brush == -1 && row->row_brush == -1);
            }
            const auto& call = list_box_init_calls[1 + scene.colours++];
            OA_CHECK(
                r == call.arguments[0].offset && g == call.arguments[1].offset &&
                b == call.arguments[2].offset && a == call.arguments[3].offset
            );
            return static_cast<int32_t>(call.result.offset);
        };
        ToolkitAccess a(s.store(), h);
        const gui::CallTable table{handler_table(c, list_box_init_changes)};
        OA_CHECK(a.reference(ops::list_box_init(&list, &table, a)) == ref(c.result));
        OA_CHECK(s.built == 1 && s.colours == 2);
        s.verify(c, list_box_init_changes);
    }
    for (const auto& c : list_destroy_cases) {
        Scene s{};
        KingdomsListBox list{};
        list.selected_brush = c.list_brush;
        list.row_brush = c.list_focus;
        s.bind(0, list);
        auto h = s.hooks();
        s.table = handler_table(c, list_destroy_changes);
        h.list_table = [](void* p, oa_ref32 id) -> gui::CallTable {
            OA_CHECK(id == block(0));
            return {static_cast<Scene*>(p)->table};
        };
        h.release_color = [](void* p, int32_t id) {
            auto& scene = *static_cast<Scene*>(p);
            OA_CHECK(!scene.destroyed);
            if (scene.releases >= 2)
                std::abort();
            scene.brushes[scene.releases++] = id;
        };
        h.release_gadget = [](void* p, oa_ref32 id) {
            auto& scene = *static_cast<Scene*>(p);
            OA_CHECK(id == block(0) && !scene.destroyed);
            scene.destroyed = true;
        };
        ops::list_destroy(&list, ToolkitAccess(s.store(), h));
        OA_CHECK(s.destroyed && s.releases + 1 == static_cast<int>(c.call_count));
        for (int i = 0; i < s.releases; ++i)
            OA_CHECK(s.brushes[i] == list_destroy_calls[c.first_call + i].arguments[0].offset);
        s.verify(c, list_destroy_changes);
    }
}

void desktop() {
    for (const auto& c : list_add_unique_cases) {
        Scene s{};
        KingdomsUiBlock desk{};
        desk.begin = ref(c.desk_start);
        desk.end = ref(c.desk_finish);
        desk.cap = ref(c.desk_capacity);
        oa_ref32 old[] = {ref(c.old_items[0]), ref(c.old_items[1]), ref(c.old_items[2])},
                 larger[6]{};
        KingdomsWindow windows[4]{};
        s.bind(0, desk);
        s.bind(1, old);
        s.bind(2, larger);
        for (int i = 0; i < 4; ++i)
            s.bind(3 + i, windows[i]);
        auto a = s.access();
        ops::list_add_unique(
            &desk, a.resolve<KingdomsWindow>(ref(c.item)), gui::toolkit_rules::append_child, a
        );
        s.verify(c, list_add_unique_changes);
        if (c.call_count) {
            OA_CHECK(s.allocated == ref(list_add_unique_calls[c.first_call].arguments[0]));
            OA_CHECK(s.released == ref(list_add_unique_calls[c.first_call + 1].arguments[0]));
        } else
            OA_CHECK(!s.allocated && !s.released);
    }
}

void run() {
    classes(slider_is_class_cases, "Slider");
    classes(list_is_class_cases, "ListBox");
    classes(scroll_button_is_class_cases, "SButton");
    tracks();
    presses();
    lists();
    lifetime();
    desktop();
}
} // namespace scroll_replay

int main() {
    edit_replay::edits();
    scroll_replay::run();
    draw_replay::draws();
    control_replay::controls();
    static_assert(offsetof(KingdomsSlider, maximum) % 4 != 0);
    static_assert(offsetof(KingdomsWindow, parent) == 0x28);
    static_assert(offsetof(KingdomsWindow, name) == 0x24);
    static_assert(offsetof(KingdomsWindow, hittable) == 0x15);
    static_assert(offsetof(KingdomsEditBox, limit_index) == k_box_length);
    static_assert(offsetof(KingdomsEditBox, moving_index) == k_box_caret);
    static_assert(offsetof(KingdomsEditBox, inset) == k_box_inset);
    const KgAccess access;
    test_reference_edit_box_keys(access);
    test_reference_edit_box_text(access);
    test_reference_activate(access);
    test_reference_focus_fallback(access);
    test_focus_directions(access);
    test_window(access);
    test_dispatch(access);
    test_state_handles(access);
    test_parent_font(access);
    test_default_handlers(access);
    test_background(access);
    test_buttons(access);
    test_slider(access);
    test_list(access);
    test_single_edit(access);
    test_containers(access);
    test_grid(access);
    reset_bags();
    return oa::test::check_exit_status();
}
