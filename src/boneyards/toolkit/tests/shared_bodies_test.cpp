// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared window and control bodies run on the toolkit's own windows:
// state rows, fonts, the default key, pointer and raise handling, the
// background draw, dispatch, sliders, scroll buttons, button activation, the
// edit box's typing and Home key, the frame drag and the focus fallbacks.
// The Kingdoms records test checks the same bodies on packed records.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <initializer_list>
#include <string>
#include <vector>
#include "oa/ui/toolkit/drawing.hpp"
#include "oa/ui/toolkit/edits.hpp"

#include "oa/test/check.hpp"
#include "oa/ui/toolkit/controls.hpp"
#include "oa/ui/toolkit/scroll.hpp"
#include "oa/boneyards/toolkit.hpp"

#ifdef OA_CHECK_EDIT_STORAGE
namespace {
void* edit_storage[4]{};
int state_row_resizes{};
} // namespace

extern "C" void* __real_realloc(void* data, std::size_t bytes);

extern "C" void* __wrap_realloc(void* data, std::size_t bytes) {
    if (data && bytes == 2 * sizeof(oa::boneyards::Handle))
        ++state_row_resizes;
    return __real_realloc(data, bytes);
}

extern "C" void __real_free(void* data);

extern "C" void __wrap_free(void* data) {
    for (auto& block : edit_storage) {
        if (block == data)
            block = nullptr;
    }
    __real_free(data);
}
#endif

using namespace oa::boneyards;

namespace {

void check(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++oa::test::failed_checks();
    }
}

// Every service call, in order.
enum class Call : int32_t {
    image_release,
    image_add_ref,
    image_draw,
    text_release,
    text_create,
    font_release,
    font_add_ref,
    color_fill,
    sound_play,
    sound_beep,
    cursor_set,
    notify,
    focus,
    draw,
    pulse,
    key_up,
    wheel,
};

struct Entry {
    Call call{};
    int32_t value{};
};

Entry g_calls[64];
int32_t g_count = 0;

void record(Call call, int32_t value) {
    if (g_count < 64) {
        g_calls[g_count++] = Entry{call, value};
    }
}

void clear() {
    g_count = 0;
}

int32_t count_of(Call call) {
    int32_t count = 0;
    for (int32_t i = 0; i < g_count; ++i) {
        if (g_calls[i].call == call) {
            ++count;
        }
    }
    return count;
}

// The value of the first call of a kind, or -99.
int32_t first_value(Call call) {
    for (int32_t i = 0; i < g_count; ++i) {
        if (g_calls[i].call == call) {
            return g_calls[i].value;
        }
    }
    return -99;
}

// The position of the first call of a kind, or -1.
int32_t position_of(Call call) {
    for (int32_t i = 0; i < g_count; ++i) {
        if (g_calls[i].call == call) {
            return i;
        }
    }
    return -1;
}

void image_release(void*, Handle image) {
    record(Call::image_release, image);
}

void image_add_ref(void*, Handle image) {
    record(Call::image_add_ref, image);
}

void image_draw(void*, int32_t, int32_t, int32_t, int32_t, Handle image) {
    record(Call::image_draw, image);
}

void text_release(void*, Handle text) {
    record(Call::text_release, text);
}

Handle text_create(void*, const char*, int32_t) {
    record(Call::text_create, 0);
    return 30 + count_of(Call::text_create);
}

// Every text measures 100 pixels wide and 10 high.
void text_measure(void*, Handle, int32_t* width, int32_t* height, Handle) {
    *width = 100;
    *height = 10;
}

// Every string measures 100 pixels wide and 10 high.
void text_measure_string(void*, Handle, int32_t* width, int32_t* height, const char*) {
    *width = 100;
    *height = 10;
}

int32_t text_char_width(void*, Handle, int32_t) {
    return 10;
}

int32_t text_prefix_width(void*, Handle, const char*, int32_t last) {
    return 10 * (last + 1);
}

void font_release(void*, Handle font) {
    record(Call::font_release, font);
}

void font_add_ref(void*, Handle font) {
    record(Call::font_add_ref, font);
}

void color_release(void*, Handle) {
}

Handle color_create(void*, uint8_t, uint8_t, uint8_t, uint8_t) {
    return 4;
}

void color_fill(void*, int32_t, int32_t, int32_t, int32_t, Handle color) {
    record(Call::color_fill, color);
}

void sound_play(void*, Handle sound) {
    record(Call::sound_play, sound);
}

void sound_beep(void*) {
    record(Call::sound_beep, 0);
}

void cursor_set(void*, int32_t cursor) {
    record(Call::cursor_set, cursor);
}

ImageService g_images{};
TextService g_texts{};
FontService g_fonts{nullptr, nullptr, font_release, font_add_ref, nullptr};
ColorService g_colors{nullptr, color_release, color_create, color_fill};
SoundService g_sounds{nullptr, nullptr, nullptr, sound_play, sound_beep};
CursorService g_cursors{nullptr, nullptr, nullptr, nullptr, cursor_set, nullptr};

// A window that records what reaches its own slots.
WindowOps g_probe_ops;

// A probe whose colour is this answers a focus request with itself.
constexpr Handle k_takes_focus = 99;

void probe_destroy(Window* self) {
    window_release(self);
    std::free(self);
}

int32_t g_notice_value{};

void probe_notify(Window*, const Notify* notify) {
    g_notice_value = notify->value;
    record(Call::notify, static_cast<int32_t>(notify->code));
}

Window* g_focus_from{};

Window* probe_focus(Window* self, Window* from, bool backwards) {
    g_focus_from = from;
    record(Call::focus, backwards ? 1 : 0);
    return self->color == k_takes_focus ? self : nullptr;
}

bool probe_draw(Window*) {
    record(Call::draw, 0);
    return true;
}

bool probe_key_up(Window*, const Message*) {
    record(Call::key_up, 0);
    return true;
}

bool probe_wheel(Window*, const Message*) {
    record(Call::wheel, 0);
    return true;
}

Window* make_probe(int32_t x, int32_t y, int32_t w, int32_t h, Window* parent) {
    auto* window = static_cast<Window*>(std::calloc(1, sizeof(Window)));
    window_init(window, &g_probe_ops);
    window_create(window, "probe", x, y, w, h, parent, true);
    return window;
}

Message message(MessageCode code, int32_t key, int32_t x, int32_t y, uint32_t buttons) {
    Message msg{};
    msg.code = code;
    msg.key = key;
    msg.x = x;
    msg.y = y;
    msg.buttons = buttons;
    return msg;
}

// An image is retained and the old one released; an old text and an old
// font are released; a negative count is stored as 0; only a sound inside
// the count plays.
void test_state_rows() {
    Window* w = window_create_plain();
    window_set_state_count(w, 3);
    clear();
    window_set_state_image(w, 1, 7);
    check(count_of(Call::image_add_ref) == 1 && first_value(Call::image_add_ref) == 7, "retain");
    clear();
    window_set_state_image(w, 1, 11);
    check(first_value(Call::image_release) == 7, "the old image is released");
    window_set_state_text(w, 2, "one", 0);
    const Handle first_text = w->states.texts[2];
    clear();
    window_set_state_text(w, 2, "two", 0);
    check(first_value(Call::text_release) == first_text, "the old text is released");
    window_set_state_sound(w, 2, 44);
    clear();
    window_play_sound(w, 3);
    check(count_of(Call::sound_play) == 0, "a sound at the count does not play");
    window_play_sound(w, 2);
    check(first_value(Call::sound_play) == 44, "the last sound plays");
    w->font = 6;
    clear();
    window_set_font_handle(w, 5);
    check(first_value(Call::font_release) == 6, "the old font is released");
    check(first_value(Call::font_add_ref) == 5 && w->font == 5, "the new font is retained");
    window_set_state_count(w, -3);
    check(w->states.count == 0, "a negative state count is stored as 0");
    w->text_handle = 12;
    clear();
    window_destroy(w);
    check(first_value(Call::text_release) == 12, "destroy releases the text handle");
}

// A child with no font takes its parent's, retained.
void test_parent_font() {
    Window* parent = make_probe(0, 0, 100, 100, nullptr);
    parent->font = 6;
    Window* child = window_create_plain();
    clear();
    window_set_parent(child, parent);
    check(child->font == 6 && first_value(Call::font_add_ref) == 6, "the font is handed down");
    window_destroy(parent);
}

// Key releases go to the parent; a pointer move outside sets the cursor only
// for the capture; a raise keeps a record that keeps its place.
void test_default_handlers() {
    Window* parent = make_probe(0, 0, 100, 100, nullptr);
    Window* a = make_probe(10, 10, 10, 10, parent);
    Window* b = make_probe(30, 10, 10, 10, parent);
    const Message up = message(MessageCode::key_up, 5, 0, 0, 0);
    clear();
    check(window_default_key_up(a, &up) && count_of(Call::key_up) == 1, "key up reaches parent");
    a->cursor = 7;
    const Message outside = message(MessageCode::mouse_move, 0, 90, 90, 0);
    clear();
    check(!window_default_mouse_move(a, &outside), "a move outside is not handled");
    services_desktop_capture(a);
    check(window_default_mouse_move(a, &outside), "the capture takes a move outside");
    check(first_value(Call::cursor_set) == 7, "the capture sets its cursor");
    services_desktop_capture(nullptr);
    window_keep_place(a);
    window_default_raise(a);
    check(parent->children.items[0] == a, "a record that keeps its place stays");
    a->keep_place = 0;
    window_default_raise(a);
    check(parent->children.items[1] == a, "a raised record moves last");
    (void)b;
    window_destroy(parent);
}

// A shown window paints its state image, or its colour without one, then
// its children; a hidden one paints nothing. The wheel has its own slot.
void test_draw_and_dispatch() {
    Window* w = make_probe(0, 0, 50, 50, nullptr);
    Window* child = make_probe(5, 5, 5, 5, w);
    window_set_state_image(w, w->states.current, 21);
    clear();
    check(window_draw_background(w), "background handled");
    check(first_value(Call::image_draw) == 21 && count_of(Call::color_fill) == 0, "image only");
    check(count_of(Call::draw) == 1, "the child is drawn");
    w->visible = 0;
    clear();
    check(window_draw_background(w) && g_count == 0, "a hidden window paints nothing");
    const Message wheel = message(MessageCode::wheel, 0, 0, 0, 0);
    clear();
    check(window_dispatch(child, &wheel) && count_of(Call::wheel) == 1, "the wheel slot");
    window_destroy(w);
}

// The slider's keys move it by one or by its page step.
void test_slider_keys() {
    Slider* slider = slider_create();
    auto* parent = make_probe(0, 0, 100, 10, nullptr);
    window_create(&slider->base, "slider", 0, 0, 100, 10, parent, true);
    slider->page_step = 4;
    const Message tab = message(MessageCode::key_down, 9, 0, 0, 0);
    clear();
    check(window_dispatch(&slider->base, &tab), "slider handles Tab");
    check(
        first_value(Call::focus) == 0 && g_focus_from == &slider->base,
        "Tab asks the parent to advance from the slider"
    );

    struct Move {
        int32_t key;
        int32_t after;
        const char* what;
    };

    const Move moves[] = {
        {key::page_up, 54, "page up adds the step"},
        {key::page_down, 46, "page down takes the step"},
        {key::left, 49, "left takes one"},
        {key::down, 49, "down takes one"},
        {key::up, 51, "up adds one"},
        {key::right, 51, "right adds one"},
    };
    for (const Move& move : moves) {
        slider->index = 50;
        const Message msg = message(MessageCode::key_down, move.key, 0, 0, 0);
        check(window_dispatch(&slider->base, &msg) && slider->index == move.after, move.what);
    }
    // A Page key and the next arrow press share one track and index.
    auto& bar = slider->base;
    auto* dec = scroll_button_create();
    auto* inc = scroll_button_create();
    auto* thumb = scroll_button_create();
    window_create(dec, "decbutton", 0, 0, 10, 10, &bar, true);
    window_create(inc, "incbutton", 90, 0, 10, 10, &bar, true);
    window_create(thumb, "sbutton", 10, 0, 10, 10, &bar, true);
    slider_set_range(slider, 11, false);
    slider_set_index(slider, 4);
    const Message page = message(MessageCode::key_down, key::page_down, 0, 0, 0);
    OA_CHECK(window_dispatch(&bar, &page));
    OA_CHECK(slider_index(slider) == 0 && thumb->x == 10);
    const Notify step{NotifyCode::activated, inc, 0, nullptr};
    bar.ops->on_notify(&bar, &step);
    OA_CHECK(slider_index(slider) == 1 && thumb->x > 10 && slider->repeat_count == 1);
    const Notify release{NotifyCode::scroll_released, inc, 0, nullptr};
    bar.ops->on_notify(&bar, &release);
    OA_CHECK(slider->repeat_count == 0);
    slider_set_index(slider, 10);
    OA_CHECK(thumb->x == 80);
    window_set_state(&slider->base, button_state::disabled);
    const Message up = message(MessageCode::key_down, key::up, 0, 0, 0);
    check(!window_dispatch(&slider->base, &up) && slider->index == 10, "a disabled slider");
    window_destroy(parent);
}

// A scroll button reports its release and its drags; a drag shows pressed
// inside and unpressed outside.
void test_scroll_button() {
    Window* parent = make_probe(0, 0, 100, 100, nullptr);
    Window* button = scroll_button_create();
    window_create(button, "sbutton", 0, 0, 10, 10, parent, true);
    window_set_state(button, button_state::pressed);
    const Message release = message(MessageCode::left_up, 0, 1, 1, 0);
    clear();
    check(button->ops->left_up(button, &release), "scroll release");
    check(button->states.current == button_state::unpressed, "release shows unpressed");
    check(first_value(Call::notify) == static_cast<int32_t>(NotifyCode::scroll_released), "heard");
    services_desktop_capture(button);
    const Message inside = message(MessageCode::mouse_move, 0, 1, 1, button_left);
    clear();
    check(button->ops->mouse_move(button, &inside), "drag inside");
    check(button->states.current == button_state::pressed, "a drag inside shows pressed");
    check(first_value(Call::notify) == static_cast<int32_t>(NotifyCode::dragged), "drag heard");
    const Message outside = message(MessageCode::mouse_move, 0, 50, 50, button_left);
    check(button->ops->mouse_move(button, &outside), "drag outside");
    check(button->states.current == button_state::unpressed, "a drag outside shows unpressed");
    services_desktop_capture(nullptr);
    window_destroy(parent);
}

/// A different stride and field order, including a row added during the walk.
void test_scroll_shape() {
    struct Node {
        int32_t value{};
        Node* links[3]{};
        int32_t used{};
        int32_t states{};
    };

    struct Access {
        Node* root{};
        Node* extra{};

        int32_t child_count(Node* n) const { return n->used; }

        Node* child_at(Node* n, int32_t index) const { return n->links[index]; }

        int32_t state_count(const Node& n) const { return n.states; }

        void set_state(Node& n, int32_t value) const {
            n.value = value;
            if (&n == root->links[0] && root->used == 1)
                root->links[root->used++] = extra;
        }
    };

    Node nodes[3]{};
    for (auto& node : nodes)
        node.states = 3;
    nodes[0].links[0] = &nodes[1];
    nodes[0].used = 1;
    Access a{nodes, &nodes[2]};
    ops::slider_enable(nodes, a);
    OA_CHECK(nodes[0].value == 2 && nodes[1].value == 2 && nodes[2].value == 2);
    ops::slider_disable(nodes, a);
    OA_CHECK(nodes[0].value == 0 && nodes[1].value == 0 && nodes[2].value == 0);
}

void test_scroll_track() {
    auto* parent = make_probe(0, 0, 150, 120, nullptr);
    auto* bar = slider_create();
    auto* w = &bar->base;
    OA_CHECK(slider_range(bar) == 100 && slider_index(bar) == 50);
    window_create(w, "slider", 0, 0, 100, 10, parent, true);
    auto button = [&](const char* name, int32_t x) {
        auto* child = scroll_button_create();
        window_create(child, name, x, 0, 10, 10, w, true);
        return child;
    };
    auto* thumb = button("sbutton", 0);
    auto* dec = button("decbutton", 0);
    slider_set_range(bar, 1, false);
    slider_set_range(bar, 11, true);
    OA_CHECK(slider_index(bar) == 0 && thumb->x == 0);
    slider_set_index(bar, 11);
    OA_CHECK(slider_range(bar) == 11 && slider_index(bar) == 10 && thumb->x == 90);
    auto* inc = button("incbutton", 90);
    OA_CHECK(w->ops->is_class("Slider") && !w->ops->is_class("slider"));
    OA_CHECK(thumb->ops->is_class("SButton") && !thumb->ops->is_class("Button"));
    slider_disable(w);
    OA_CHECK(
        w->states.current == 0 && dec->states.current == 0 && inc->states.current == 0 &&
        thumb->states.current == 0
    );
    clear();
    OA_CHECK(dec->ops->left_down(dec, nullptr));
    OA_CHECK(count_of(Call::notify) == 0 && count_of(Call::sound_play) == 1);
    OA_CHECK(!w->ops->left_up(w, nullptr));
    slider_enable(w);
    OA_CHECK(
        w->states.current == 2 && dec->states.current == 2 && inc->states.current == 2 &&
        thumb->states.current == 2
    );
    clear();
    slider_set_value(bar, 10);
    OA_CHECK(thumb->x == 80 && count_of(Call::notify) == 1 && first_value(Call::notify) == 1);
    slider_set_index(bar, -3);
    OA_CHECK(thumb->x == 10 && slider_index(bar) == 0);
    slider_set_index(bar, 4);
    OA_CHECK(thumb->x == 38);
    bar->repeat_delay = 2;
    clear();
    OA_CHECK(inc->ops->left_down(inc, nullptr));
    OA_CHECK(bar->index == 5 && bar->repeat_count == 1 && services_desktop_captured() == inc);
    OA_CHECK(inc->ops->left_down(inc, nullptr));
    OA_CHECK(bar->index == 5 && count_of(Call::sound_play) == 2);
    inc->ops->pulse(inc);
    inc->ops->pulse(inc);
    OA_CHECK(bar->repeat_count == 3 && bar->index == 5);
    inc->ops->pulse(inc);
    OA_CHECK(bar->repeat_count == 3 && bar->index == 6);
    const auto up = message(MessageCode::left_up, 0, 95, 5, 0);
    OA_CHECK(inc->ops->left_up(inc, &up));
    OA_CHECK(bar->repeat_count == 0);
    const Notify decrease{NotifyCode::activated, dec, 0, nullptr};
    w->ops->on_notify(w, &decrease);
    OA_CHECK(bar->index == 5 && bar->repeat_count == 1);
    const auto edge = message(MessageCode::mouse_move, 0, 53, 5, 1);
    const Notify edge_drag{NotifyCode::dragged, thumb, 0, &edge};
    w->ops->on_notify(w, &edge_drag);
    OA_CHECK(bar->index == 6 && thumb->x == 52);
    const auto move = message(MessageCode::mouse_move, 0, 19, 5, 1);
    Notify drag{NotifyCode::dragged, thumb, 0, &move};
    w->ops->on_notify(w, &drag);
    OA_CHECK(bar->index == 1 && thumb->x == 17);
    inc->x = 21;
    clear();
    w->ops->on_notify(w, &drag);
    OA_CHECK(bar->index == 1 && count_of(Call::notify) == 0);
    inc->x = 22;
    w->ops->on_notify(w, &drag);
    OA_CHECK(bar->index == 10 && count_of(Call::notify) == 1);
    inc->x = 0;
    dec->x = 90;
    w->ops->on_notify(w, &drag);
    OA_CHECK(bar->index == 9 && thumb->x == 17);
    slider_set_range(bar, 1, false);
    slider_set_index(bar, 0);
    OA_CHECK(thumb->x == 10);
    slider_set_range(bar, 2, true);
    OA_CHECK(slider_index(bar) == 1 && thumb->x == 10);
    slider_set_index(bar, 0);
    OA_CHECK(thumb->x == 80);
    slider_set_range(bar, 11, false);
    slider_set_index(bar, 7);
    bar->page_step = 2;
    const auto down = message(MessageCode::left_down, 0, 80, 5, 1);
    OA_CHECK(w->ops->left_down(w, &down));
    OA_CHECK(bar->index == 5 && bar->press_x == 80 && bar->press_y == 5 && bar->repeat_count == 0);
    OA_CHECK(services_desktop_captured() == w && w->states.current == 1);
    w->ops->pulse(w);
    w->ops->pulse(w);
    w->ops->pulse(w);
    OA_CHECK(bar->index == 5 && bar->repeat_count == 3);
    w->ops->pulse(w);
    OA_CHECK(bar->index == 3 && bar->repeat_count == 3);
    const auto outside = message(MessageCode::mouse_move, 0, 120, 5, 1);
    OA_CHECK(w->ops->mouse_move(w, &outside) && w->states.current == 2 && bar->press_x == 80);
    OA_CHECK(w->ops->mouse_move(w, &move) && w->states.current == 1 && bar->press_x == 19);
    w->ops->pulse(w);
    OA_CHECK(bar->index == 5);
    OA_CHECK(w->ops->left_up(w, &up) && w->states.current == 2 && bar->repeat_count == 0);
    OA_CHECK(services_desktop_captured() == nullptr);
    window_destroy(parent);
}

void test_scroll_rows() {
    auto* parent = make_probe(0, 0, 200, 100, nullptr);
    int brushes = 0;
    const auto saved = g_colors;
    g_colors.self = &brushes;
    g_colors.create = [](void* context, uint8_t r, uint8_t g, uint8_t b, uint8_t a) -> Handle {
        auto& count = *static_cast<int*>(context);
        ++count;
        if (count == 1)
            OA_CHECK(r == 255 && g == 255 && b == 255 && a == 255);
        else if (count == 2)
            OA_CHECK(r == 158 && g == 110 && b == 45 && a == 75);
        else
            OA_CHECK(r == 111 && g == 0 && b == 206 && a == 100);
        return 4;
    };
    auto* list = list_box_create();
    g_colors = saved;
    OA_CHECK(brushes == 3);
    auto* w = &list->base;
    window_create(w, "list", 0, 0, 100, 35, parent, true);
    OA_CHECK(w->ops->is_class("ListBox") && !w->ops->is_class("List"));
    OA_CHECK(list->capacity == 500 && list->highlight == 4 && list->focused_highlight == 4);
    list_box_clear(list);
    OA_CHECK(w->children.count == 0 && list->count == 0 && list->page == 0);
    auto* bar = slider_create();
    window_create(&bar->base, "slider", 90, 0, 10, 35, w, true);
    Window* items[6]{};
    for (auto& item : items) {
        item = make_probe(0, 0, 80, 10, nullptr);
        list_box_add(list, item);
    }
    OA_CHECK(list->count == 6 && list->page == 3 && list->last == 2 && bar->page_step == 3);
    OA_CHECK(bar->range == 4 && bar->index == 3 && bar->base.visible == 1);
    OA_CHECK(list_box_item(list, -1) == &bar->base && list_box_item(list, 6) == nullptr);
    OA_CHECK(list_box_item(list, 0) == items[0] && list_box_item(list, -2) == nullptr);
    clear();
    list_box_select(list, 4);
    OA_CHECK(list->selected == 4 && list->top == 2 && list->last == 4 && bar->index == 1);
    OA_CHECK(items[2]->visible == 1 && items[4]->y == 20 && items[5]->visible == 0);
    OA_CHECK(count_of(Call::notify) == 1 && first_value(Call::notify) == 1);
    list_box_select(list, 4);
    OA_CHECK(count_of(Call::notify) == 1);
    list->log_mode = 1;
    list_box_select(list, 1);
    OA_CHECK(list->selected == 4);
    const Notify row{NotifyCode::changed, items[3], 0, nullptr};
    clear();
    w->ops->on_notify(w, &row);
    OA_CHECK(list->selected == 4 && count_of(Call::notify) == 1 && first_value(Call::notify) == 2);
    list->log_mode = 0;
    clear();
    w->ops->on_notify(w, &row);
    OA_CHECK(list->selected == 3 && count_of(Call::notify) == 2 && first_value(Call::notify) == 1);
    list_box_remove(list, items[1]);
    OA_CHECK(
        items[1]->parent == nullptr && list->count == 5 && list->top == 1 && list->selected == 2
    );
    list_box_insert(list, items[1], 1);
    OA_CHECK(list_box_item(list, 0) == items[1] && list_box_item(list, 1) == items[0]);
    slider_set_value(bar, 0);
    OA_CHECK(list->top == 3 && list->last == 5 && bar->index == 0);
    list->bottom_align = 1;
    slider_set_value(bar, 3);
    OA_CHECK(list->top == 0 && items[1]->y == 5 && items[2]->y == 25);
    // The slider's class check can see the page before the empty layout finishes.
    static ListBox* clearing{};
    static bool saw_empty{};
    clearing = list;
    saw_empty = false;
    const auto* original = bar->base.ops;
    WindowOps watch = *original;
    watch.is_class = [](const char* name) {
        if (clearing->count == 0) {
            OA_CHECK(clearing->page == 0);
            saw_empty = true;
        }
        return std::strcmp(name, "Slider") == 0;
    };
    bar->base.ops = &watch;
    list_box_clear(list);
    bar->base.ops = original;
    clearing = nullptr;
    OA_CHECK(saw_empty);
    OA_CHECK(w->children.count == 1 && list->count == 0 && list->page == 0 && bar->page_step == 0);
    OA_CHECK(bar->range == 1 && bar->base.states.current == 0);
    list->capacity = 1;
    list->keep_slider = 1;
    list_box_add(list, make_probe(0, 0, 40, 10, nullptr));
    auto* newest = make_probe(0, 0, 40, 10, nullptr);
    list_box_add(list, newest);
    OA_CHECK(list->count == 1 && list_box_item(list, 0) == newest && bar->base.visible == 0);
    window_destroy(parent);
}

void test_unique_windows() {
    Desktop desk{};
    Window entries[3]{};
    desktop_add(&desk, nullptr);
    OA_CHECK(desk.windows.count == 0);
    desktop_add(&desk, &entries[0]);
    OA_CHECK(desk.windows.capacity == 1);
    desktop_add(&desk, &entries[1]);
    OA_CHECK(desk.windows.capacity == 2);
    desktop_add(&desk, &entries[1]);
    OA_CHECK(desk.windows.count == 2 && desk.windows.capacity == 2);
    desktop_add(&desk, &entries[2]);
    OA_CHECK(desk.windows.capacity == 4 && desk.windows.items[2] == &entries[2]);
    desktop_add(&desk, &entries[0]);
    OA_CHECK(desk.windows.count == 3);
    for (auto& w : entries)
        desktop_remove(&desk, &w);
    desktop_release(&desk);

    auto* parent = make_probe(0, 0, 100, 100, nullptr);
    auto* first = make_probe(0, 0, 10, 10, parent);
    auto* front = make_probe(0, 0, 10, 10, nullptr);
    window_set_parent(front, parent, 0);
    OA_CHECK(parent->children.items[0] == front && parent->children.items[1] == first);
    window_destroy(parent);
}

// A released button plays its activate sound before the parent hears it.
void test_button_activation() {
    Window* parent = make_probe(0, 0, 100, 100, nullptr);
    Window* button = button_create();
    window_create(button, "button", 0, 0, 10, 10, parent, true);
    window_set_state_sound(button, 2, 61);
    window_set_state(button, button_state::pressed);
    const Message release = message(MessageCode::left_up, 0, 1, 1, 0);
    clear();
    check(button->ops->left_up(button, &release), "button release");
    check(first_value(Call::sound_play) == 61, "the activate sound plays");
    check(position_of(Call::sound_play) < position_of(Call::notify), "sound before the notify");
    check(position_of(Call::notify) >= 0, "the parent hears the activation");
    window_destroy(parent);
}

/// Checks the native colours and the order in which the control releases them.
void test_entry(Services s) {
    struct Palette {
        std::vector<uint32_t> made{};
        std::vector<Handle> dropped{};
    } palette;

    ColorService colors = g_colors;
    colors.self = &palette;
    colors.create = [](void* p, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        auto& list = static_cast<Palette*>(p)->made;
        list.push_back((uint32_t(r) << 24) | (uint32_t(g) << 16) | (uint32_t(b) << 8) | a);
        return static_cast<Handle>(list.size());
    };
    colors.release = [](void* p, Handle handle) {
        static_cast<Palette*>(p)->dropped.push_back(handle);
    };
    auto* saved = s.colors;
    s.colors = &colors;
    services_install(s);
#ifdef OA_CHECK_EDIT_STORAGE
    state_row_resizes = 0;
#endif
    auto* e = single_edit_create();
#ifdef OA_CHECK_EDIT_STORAGE
    // The edit resizes the existing image, text and sound rows of its base.
    OA_CHECK(state_row_resizes == 3);
#endif
    OA_CHECK(e->base.states.count == 2 && e->base.states.current == 1);
    OA_CHECK(e->blink_period == 16 && e->blink == 1 && e->caret_visible == 1);
    OA_CHECK(e->caret_height == -1 && e->selection_height == -1 && e->padding == 6);
    OA_CHECK(e->text && !*e->text && !e->caret && !e->length);
    OA_CHECK(e->base.color == 2 && e->selection_color == 3 && e->caret_color == 4);
    OA_CHECK(
        (palette.made == std::vector<uint32_t>{0xffffffff, 0xffffffff, 0x0000ffff, 0xffffffff})
    );
    single_edit_set_selection_color(e, 1, 2, 3, 4);
    single_edit_set_caret_color(e, 5, 6, 7, 8);
    OA_CHECK(
        palette.made.size() == 6 && palette.made[4] == 0x01020304 && palette.made[5] == 0x05060708
    );
    OA_CHECK(e->selection_color == 5 && e->caret_color == 6);

    e->base.width = 500;
    single_edit_set_text(e, "a\xc3\xa9  cd e");
    single_edit_move_word_left(e, true);
    OA_CHECK(e->caret == 7 && e->selection_start == 7 && e->selection_end == 8);
    single_edit_move_word_left(e, false);
    OA_CHECK(e->caret == 4 && e->selection_start == 0 && e->selection_end == 0);
    single_edit_move_word_left(e, false);
    OA_CHECK(e->caret == 3);
    single_edit_move_home(e, true);
    OA_CHECK(e->caret == 0 && e->selection_start == 0 && e->selection_end == 3);
    single_edit_move_right(e, true);
    OA_CHECK(e->caret == 1 && e->selection_start == 1 && e->selection_end == 3);
    single_edit_move_end(e, true);
    OA_CHECK(e->caret == 8 && e->selection_start == 3 && e->selection_end == 8);
    single_edit_move_left(e, true);
    OA_CHECK(e->caret == 7 && e->selection_start == 3 && e->selection_end == 7);
    single_edit_move_home(e, false);
    single_edit_move_word_right(e, true);
    OA_CHECK(e->caret == 4 && e->selection_start == 0 && e->selection_end == 4);
    single_edit_select(e, 10, -2);
    OA_CHECK(e->selection_start == 0 && e->selection_end == 8);
    single_edit_select(e, 1, 4);
    single_edit_erase_selection(e);
    OA_CHECK(e->length == 5 && e->caret == 1 && std::strcmp(e->text, "acd e") == 0);
    OA_CHECK(!e->selection_start && !e->selection_end);
    single_edit_select(e, 1, 3);
    single_edit_set_text(e, "reset");
    OA_CHECK(!e->selection_start && !e->selection_end);
    window_set_state_count(&e->base, 3);
    OA_CHECK(!e->base.ops->state_name(&e->base, 2));
    OA_CHECK(e->base.ops->state_index(&e->base, "other") == -1);
    single_edit_set_composition(e, "!");
    OA_CHECK(std::strcmp(single_edit_shown(e), "reset!") == 0);
#ifdef OA_CHECK_EDIT_STORAGE
    edit_storage[0] = e->text;
    edit_storage[1] = e->composition;
    edit_storage[2] = e->shown;
    edit_storage[3] = e;
#endif
    window_destroy(&e->base);
#ifdef OA_CHECK_EDIT_STORAGE
    for (auto* block : edit_storage)
        OA_CHECK(block == nullptr);
#endif
    OA_CHECK((palette.dropped == std::vector<Handle>{1, 3, 4, 5, 6, 2}));
    s.colors = saved;
    services_install(s);
}

/// Checks character and byte limits separately with a four-byte character.
void test_box_changes() {
    auto* box = edit_box_create();
    box->base.width = 200;
    const auto measure = g_texts.measure_string;
    g_texts.measure_string = [](void*, Handle, int32_t* w, int32_t* h, const char* text) {
        OA_CHECK(*w == 0 && *h == 0 && std::strcmp(text, "I") == 0);
        *w = 100;
        *h = 10;
    };
    box->base.ops->on_bounds(&box->base);
    OA_CHECK(box->caret_height == 12);
    g_texts.measure_string = nullptr;
    box->base.ops->on_bounds(&box->base);
    OA_CHECK(box->caret_height == 2);
    g_texts.measure_string = measure;
    edit_box_insert_text(box, "a\xc3\xa9z");
    box->caret = 1;
    edit_box_insert(box, 'Q');
    OA_CHECK(box->length == 4 && box->caret == 2 && std::strcmp(box->text, "aQ\xc3\xa9z") == 0);
    edit_box_delete(box, true);
    OA_CHECK(box->length == 3 && box->caret == 2 && std::strcmp(box->text, "aQz") == 0);
    edit_box_delete(box, false);
    OA_CHECK(box->length == 2 && box->caret == 1 && std::strcmp(box->text, "az") == 0);
    box->base.width = 109;
    clear();
    edit_box_insert(box, 'x');
    OA_CHECK(count_of(Call::sound_beep) == 1 && box->length == 2);
    box->base.width = 110;
    edit_box_insert(box, 'x');
    OA_CHECK(box->length == 3 && std::strcmp(box->text, "axz") == 0);
    box->base.width = 100;
    box->mask = '*';
    const auto previous = g_texts.measure_string;
    g_texts.measure_string = [](void*, Handle, int32_t* w, int32_t* h, const char* value) {
        OA_CHECK(std::strcmp(value, "****") == 0);
        *w = 100;
        *h = 10;
    };
    edit_box_insert(box, 'y');
    g_texts.measure_string = previous;
    OA_CHECK(box->length == 4 && std::strcmp(box->text, "axyz") == 0);
    box->mask = 0;
    box->base.width = 200;
    box->base.ops->set_caption(&box->base, "", 0);
    clear();
    for (int i = 0; i < 128; ++i)
        edit_box_insert(box, 0x1f642);
    OA_CHECK(box->caret == 128 && box->length == 128 && std::strlen(box->text) == 512);
    OA_CHECK(count_of(Call::sound_beep) == 0);
    edit_box_insert(box, 'a');
    OA_CHECK(count_of(Call::sound_beep) == 1 && box->length == 128);
    edit_box_delete(box, false);
    OA_CHECK(box->length == 127 && box->caret == 127 && std::strlen(box->text) == 508);

    // The last character fills the mask, with a byte left for its terminator.
    const auto context = g_texts.self;
    bool measured = false;
    g_texts.self = &measured;
    box->mask = '*';
    g_texts.measure_string = [](void* p, Handle, int32_t* w, int32_t* h, const char* value) {
        *static_cast<bool*>(p) = true;
        OA_CHECK(std::string(128, '*') == value);
        *w = 128;
        *h = 10;
    };
    edit_box_insert(box, 0x1f642);
    g_texts.measure_string = previous;
    g_texts.self = context;
    OA_CHECK(measured);
    OA_CHECK(box->length == 128 && box->caret == 128 && std::strlen(box->text) == 512);
    box->mask = 0;

    // The character limit also applies when most of the byte buffer is free.
    const std::string ascii(128, 'a');
    box->base.ops->set_caption(&box->base, ascii.c_str(), 0);
    clear();
    edit_box_insert(box, 'x');
    OA_CHECK(count_of(Call::sound_beep) == 1 && box->length == 128 && box->caret == 128);
    OA_CHECK(ascii == box->text);
    window_destroy(&box->base);
}

/// Exercises cursor movement on two adjacent records with a different stride and field order.
void test_edit_shape() {
    struct Line {
        int32_t selection_end{};
        char text[32]{};
        int32_t caret{};
        int32_t selection_start{};
        int32_t scrolls{};
    } lines[2]{};

    struct Fields {
        int32_t text_length(Line* line) const {
            return static_cast<int32_t>(std::strlen(line->text));
        }

        int32_t char_at(Line* line, int32_t index) const {
            OA_CHECK(index >= 0 && index < text_length(line));
            return line->text[index];
        }

        void adjust_view(Line* line) const { ++line->scrolls; }
    } fields;

    auto* line = &lines[1];
    std::memcpy(line->text, "ab  cd e", sizeof "ab  cd e");
    ops::single_edit_move_word_right(line, true, fields);
    OA_CHECK(
        line->caret == 4 && line->selection_start == 0 && line->selection_end == 4 &&
        line->scrolls == 4
    );
    ops::single_edit_move_word_left(line, true, fields);
    OA_CHECK(line->caret == 3 && line->selection_end == 3 && line->scrolls == 5);
    ops::single_edit_move_end(line, false, fields);
    OA_CHECK(line->caret == 8 && line->selection_end == 0);
    ops::single_edit_move_home(line, true, fields);
    OA_CHECK(line->caret == 0 && line->selection_end == 8 && line->scrolls == 7);
    std::memcpy(line->text, "ab  ", sizeof "ab  ");
    ops::single_edit_move_word_right(line, false, fields);
    OA_CHECK(line->caret == 4 && line->scrolls == 11);
    std::memcpy(line->text, "ab  cd e", sizeof "ab  cd e");
    ops::single_edit_select(line, 6, 2, fields);
    OA_CHECK(line->selection_start == 2 && line->selection_end == 6 && lines[0].scrolls == 0);
}

// A typed character is stored as UTF-8; Home at the start beeps.
void test_edit_box() {
    EditBox* box = edit_box_create();
    window_create(&box->base, "edit", 0, 0, 500, 20, nullptr, true);
    const Message typed = message(MessageCode::key_down, 0xE9, 0, 0, 0);
    check(window_dispatch(&box->base, &typed), "typing handled");
    check(
        static_cast<uint8_t>(box->text[0]) == 0xC3 && static_cast<uint8_t>(box->text[1]) == 0xA9,
        "a typed character is stored as UTF-8"
    );
    check(box->length == 1 && box->caret == 1, "one character");
    box->caret = 0;
    const Message home = message(MessageCode::key_down, key::home, 0, 0, 0);
    clear();
    (void)window_dispatch(&box->base, &home);
    check(count_of(Call::sound_beep) == 1, "home at the start beeps");
    // Every text measures 100 pixels, so a caption in a narrow box is cut to
    // nothing, and the trim stops at the empty field.
    window_set_width(&box->base, 20);
    box->base.ops->set_caption(&box->base, "abc", 0);
    check(box->length == 0 && box->caret == 0, "the trim stops at an empty field");
    window_destroy(&box->base);
}

// A minimised frame stays on the desktop, its width included; an open one
// may leave it up to the margin. The drag point follows the pointer.
void test_frame_drag() {
    IWnd* frame = iwnd_create();
    Window* self = &frame->window.base;
    window_create(self, "frame", 10, 10, 20, 20, nullptr, true);
    const Message down = message(MessageCode::left_down, 0, 12, 14, button_left);
    check(self->ops->left_down(self, &down) && frame->dragging == 1, "a press starts a drag");
    const Message left = message(MessageCode::mouse_move, 0, -13, 14, button_left);
    check(self->ops->mouse_move(self, &left), "open drag");
    check(self->x == -15, "an open frame stops at the margin");
    check(frame->drag_x == -13 && frame->drag_y == 14, "the drag point follows");
    frame->window.minimized = 1;
    self->x = 10;
    frame->drag_x = 0;
    frame->drag_y = 0;
    const Message min_left = message(MessageCode::mouse_move, 0, -15, 0, button_left);
    check(self->ops->mouse_move(self, &min_left) && self->x == 0, "a minimised frame stops at 0");
    self->x = 600;
    frame->drag_x = 0;
    const Message min_right = message(MessageCode::mouse_move, 0, 50, 0, button_left);
    check(self->ops->mouse_move(self, &min_right) && self->x == 620, "its width stays on");
    frame->window.minimized = 0;
    services_desktop_capture(nullptr);
    window_destroy(self);
}

// A hidden window asks its parent in its own direction; a dialog scans its
// children, wrapping backwards from the first to the last.
void test_focus() {
    Window* parent = make_probe(0, 0, 100, 100, nullptr);
    Window* hidden = window_create_plain();
    window_create(hidden, "hidden", 0, 0, 10, 10, parent, false);
    clear();
    (void)hidden->ops->focus_target(hidden, nullptr, true);
    check(first_value(Call::focus) == 1, "the parent is asked backwards");
    window_destroy(parent);

    Window* dialog = dialog_create();
    window_create(dialog, "dialog", 0, 0, 100, 100, nullptr, true);
    Window* c0 = make_probe(0, 0, 5, 5, dialog);
    Window* c1 = make_probe(10, 0, 5, 5, dialog);
    Window* c2 = make_probe(20, 0, 5, 5, dialog);
    c0->color = k_takes_focus;
    c2->color = k_takes_focus;
    check(dialog->ops->focus_target(dialog, c0, true) == c2, "backwards wraps to the last");
    check(dialog->ops->focus_target(dialog, c2, false) == c0, "forwards wraps to the first");
    c0->color = k_no_handle;
    check(dialog->ops->focus_target(dialog, c1, true) == c2, "backwards passes the first");
    window_destroy(dialog);
}

/// Resolves the state rows even when a control exposes only part of its label table.
void test_control_labels() {
    auto labels = [](Window* w, const char* own, std::initializer_list<const char*> names) {
        OA_CHECK(std::strcmp(w->ops->class_name, own) == 0);
        OA_CHECK(w->ops->is_class(own) && !w->ops->is_class("other") && !w->ops->is_class(nullptr));
        const int32_t n = static_cast<int32_t>(names.size());
        window_set_state_count(w, n);
        int32_t i = 0;
        for (const char* name : names) {
            OA_CHECK(w->ops->state_index(w, name) == i);
            const char* result = w->ops->state_name(w, i);
            OA_CHECK(result && std::strcmp(result, name) == 0);
            ++i;
        }
        OA_CHECK(w->ops->state_index(w, "disabled") == -1 && w->ops->state_index(w, nullptr) == -1);
        OA_CHECK(!w->ops->state_name(w, -1) && !w->ops->state_name(w, n));
        window_set_state_count(w, n - 1);
        OA_CHECK(w->ops->state_index(w, *(names.end() - 1)) == -1 && !w->ops->state_name(w, n - 1));
        window_destroy(w);
    };
    labels(&single_edit_create()->base, "SingleEdit", {"Disabled", "Enabled"});
    labels(&edit_box_create()->base, "EditBox", {"Disabled", "Enabled"});
    labels(button_create(), "Button", {"Disabled", "Pressed", "Unpressed"});
    labels(radio_button_create(), "RadioButton", {"Disabled", "Pressed", "Unpressed"});
    labels(
        &check_box_create()->base,
        "CheckBox",
        {"Disabled", "Unchecked Down", "Checked Down", "Unchecked Up", "Checked Up"}
    );
    labels(
        &stage_button_create()->base,
        "StageBtn",
        {"Disabled",
         "Pressed",
         "First",
         "Stage2",
         "Stage3",
         "Stage4",
         "Stage5",
         "Stage6",
         "Stage7",
         "Stage8",
         "Stage9"}
    );
    labels(&progress_create()->base, "Progress", {"Disabled", "Left Side", "Center", "Right Side"});
    auto* gadget = gadget_create();
    OA_CHECK(
        gadget->ops == &k_gadget_ops && gadget->ops->is_class("Gadget") &&
        !gadget->ops->is_class(nullptr)
    );
    window_destroy(gadget);
    auto* no_focus = no_focus_button_create();
    OA_CHECK(no_focus->ops->is_class("NoFocusBtn") && !no_focus->ops->is_class("Button"));
    window_destroy(no_focus);
}

/// Exercises the actual control tables, including the order captions are installed.
void test_control_faces() {
    Window* parent = make_probe(0, 0, 100, 100, nullptr);
    auto owner_ops = *parent->ops;
    owner_ops.key_down = [](Window*, const Message* msg) {
        return msg->key == 0x196 || msg->key == 0x197;
    };
    parent->ops = &owner_ops;
    auto attach = [parent](Window* w) {
        window_create(w, "control", 0, 0, 10, 10, parent, true);
        for (int32_t i = 0; i < w->states.count; ++i)
            window_set_state_sound(w, i, 70 + i);
        clear();
    };
    const auto shift = message(MessageCode::key_down, 0x197, 0, 0, 0);
    const auto f6 = message(MessageCode::key_down, 0x196, 0, 0, 0);
    const auto tab = message(MessageCode::key_down, 9, 0, 0, 0);
    const auto enter = message(MessageCode::key_down, 13, 0, 0, 0);
    const auto space = message(MessageCode::key_down, 32, 0, 0, 0);
    const auto other = message(MessageCode::key_down, 33, 0, 0, 0);
    const auto inside = message(MessageCode::mouse_move, 0, 1, 2, 16);
    const auto outside = message(MessageCode::mouse_move, 0, 33, 22, 2);
    const auto free = message(MessageCode::mouse_move, 0, 1, 2, 4);
    Window* label = static_create();
    OA_CHECK(
        label->ops->is_class("Static") && !label->ops->is_class("Button") && label->focusable == 0
    );
    attach(label);
    label->ops->set_caption(label, "Go", 37);
    OA_CHECK(label->states.texts[0] == 31 && label->states.texts[1] == 32);
    Window* button = button_create();
    OA_CHECK(button->states.count == 3 && button->states.current == 2);
    attach(button);
    button->ops->set_caption(button, "Go", 37);
    OA_CHECK(
        button->states.texts[0] == -1 && button->states.texts[2] == 31 &&
        button->states.texts[1] == 32
    );
    for (auto* w : {button, radio_button_create()}) {
        if (w != button)
            attach(w);
        clear();
        const auto* ops = w->ops;
        OA_CHECK(!ops->key_down(w, &f6) && ops->key_down(w, &shift));
        OA_CHECK(ops->key_down(w, &tab) && first_value(Call::focus) == 0 && g_focus_from == w);
        OA_CHECK(!ops->key_down(w, nullptr) && !ops->mouse_move(w, nullptr));
        OA_CHECK(!ops->mouse_move(w, &outside));
        OA_CHECK(
            ops->left_down(w, &inside) && w->states.current == 1 && services_desktop_captured() == w
        );
        OA_CHECK(
            ops->left_down(w, nullptr) && count_of(Call::sound_play) == 1 &&
            first_value(Call::sound_play) == 71
        );
        OA_CHECK(ops->mouse_move(w, &outside) && w->states.current == 2);
        OA_CHECK(ops->mouse_move(w, &free) && w->states.current == 2);
        OA_CHECK(ops->mouse_move(w, &inside) && w->states.current == 1);
        window_set_state(w, 0);
        OA_CHECK(!ops->mouse_move(w, &outside) && !services_desktop_captured());
        clear();
        OA_CHECK(
            ops->left_down(w, nullptr) && !services_desktop_captured() &&
            first_value(Call::sound_play) == 70
        );
        OA_CHECK(!ops->key_down(w, &enter) && !ops->key_down(w, &other));
        window_set_state(w, 2);
        clear();
        OA_CHECK(ops->key_down(w, &space));
        OA_CHECK(first_value(Call::sound_play) == 72 && first_value(Call::notify) == 1);
        if (w == button) {
            OA_CHECK(position_of(Call::sound_play) < position_of(Call::notify));
            OA_CHECK(ops->key_down(w, &enter) && w->states.current == 2);
        } else {
            OA_CHECK(position_of(Call::sound_play) > position_of(Call::notify));
            OA_CHECK(g_notice_value == 0);
            OA_CHECK(w->states.current == 1 && !ops->key_down(w, &enter));
            const Notify own{static_cast<NotifyCode>(7), w, 0, nullptr};
            const Notify other_radio{static_cast<NotifyCode>(7), button, 0, nullptr};
            ops->on_notify(w, nullptr);
            ops->on_notify(w, &own);
            OA_CHECK(w->states.current == 1);
            ops->on_notify(w, &other_radio);
            OA_CHECK(w->states.current == 2);
            clear();
            OA_CHECK(ops->left_up(w, &inside) && !count_of(Call::notify));
            OA_CHECK(ops->left_down(w, &inside) && ops->left_up(w, &inside));
            OA_CHECK(count_of(Call::notify) == 1 && !services_desktop_captured());
        }
    }
    auto* box = check_box_create();
    auto* w = &box->base;
    OA_CHECK(box->label_gap == 6 && w->states.count == 5 && w->states.current == 3);
    attach(w);
    w->ops->set_caption(w, "Go", 37);
    for (int32_t i = 0; i < 5; ++i)
        OA_CHECK(w->states.texts[i] == 31 + i);
    clear();
    OA_CHECK(
        w->ops->left_down(w, nullptr) && services_desktop_captured() == w && w->states.current == 1
    );
    OA_CHECK(w->ops->mouse_move(w, &outside) && w->states.current == 3);
    OA_CHECK(w->ops->mouse_move(w, &inside) && w->states.current == 1);
    OA_CHECK(w->ops->left_up(w, &inside) && w->states.current == 4 && !services_desktop_captured());
    OA_CHECK(first_value(Call::notify) == 1 && g_notice_value == 1);
    OA_CHECK(w->ops->left_down(w, nullptr) && w->states.current == 2);
    OA_CHECK(w->ops->mouse_move(w, &outside) && w->states.current == 4);
    OA_CHECK(w->ops->mouse_move(w, &inside) && w->states.current == 2);
    OA_CHECK(w->ops->left_up(w, &outside) && w->states.current == 4 && count_of(Call::notify) == 1);
    OA_CHECK(w->ops->key_down(w, &space) && w->states.current == 3 && g_notice_value == 0);
    OA_CHECK(w->ops->key_down(w, &enter) && w->states.current == 4 && g_notice_value == 1);
    OA_CHECK(!w->ops->key_down(w, &other));
    window_set_state(w, 0);
    clear();
    OA_CHECK(
        w->ops->left_down(w, nullptr) && first_value(Call::sound_play) == 70 &&
        !services_desktop_captured()
    );
    OA_CHECK(w->ops->key_down(w, &enter) && g_notice_value == 0 && first_value(Call::notify) == 1);
    // A hit callback that changes the face shows whether tracking writes back the old state.
    auto box_ops = *w->ops;
    box_ops.contains = [](Window* box_window, int32_t, int32_t) {
        window_set_state(box_window, 4);
        return true;
    };
    w->ops = &box_ops;
    window_set_state(w, 1);
    services_desktop_capture(w);
    OA_CHECK(w->ops->mouse_move(w, &inside) && w->states.current == 1);
    services_desktop_release_capture();

    auto* stage = stage_button_create();
    w = &stage->base;
    window_set_state_count(w, 5);
    window_set_state(w, 3);
    attach(w);
    w->states.texts[3] = 113;
    OA_CHECK(
        w->ops->left_down(w, nullptr) && w->states.current == 1 && services_desktop_captured() == w
    );
    OA_CHECK(
        stage->saved_state == 3 && stage->saved_text == 113 && first_value(Call::sound_play) == 71
    );
    OA_CHECK(w->ops->mouse_move(w, &outside) && w->states.current == 3);
    OA_CHECK(w->ops->mouse_move(w, &inside) && w->states.current == 1);
    clear();
    OA_CHECK(w->ops->left_up(w, &inside) && w->states.current == 4 && !services_desktop_captured());
    OA_CHECK(
        first_value(Call::sound_play) == 72 && first_value(Call::notify) == 1 &&
        position_of(Call::notify) < position_of(Call::sound_play)
    );
    OA_CHECK(w->ops->key_down(w, &enter) && w->states.current == 2);
    OA_CHECK(w->ops->key_down(w, &space) && w->states.current == 3);
    const auto up = message(MessageCode::key_up, 13, 0, 0, 0);
    OA_CHECK(!w->ops->key_down(w, &up) && !w->ops->key_down(w, &other) && w->states.current == 3);
    // The visible rows can shrink while the previous face is still selected.
    w->states.count = 3;
    OA_CHECK(w->ops->left_down(w, &inside));
    OA_CHECK(stage->saved_state == 3 && stage->saved_text == -1);
    services_desktop_release_capture();
    w->states.count = 2;
    clear();
    OA_CHECK(w->ops->key_down(w, &enter) && count_of(Call::sound_play) == 0);
    w->states.count = 5;
    window_destroy(parent);
}

/// A child added during a selection also hears the sibling event.
void test_radio_walk() {
    auto* parent = make_probe(0, 0, 100, 100, nullptr);
    auto* radio = radio_button_create();
    auto* first = make_probe(0, 0, 10, 10, parent);
    auto add = *first->ops;
    add.on_notify = [](Window* w, const Notify* note) {
        OA_CHECK(static_cast<int32_t>(note->code) == 7 && note->source != w);
        OA_CHECK(note->value == 0);
        make_probe(0, 0, 10, 10, w->parent);
    };
    first->ops = &add;
    window_create(radio, "radio", 0, 0, 10, 10, parent, true);
    clear();
    const auto key = message(MessageCode::key_down, 13, 0, 0, 0);
    OA_CHECK(radio->ops->key_down(radio, &key));
    OA_CHECK(parent->children.count == 3 && count_of(Call::notify) == 2);
    OA_CHECK(first_value(Call::notify) == 1);
    OA_CHECK(
        g_count >= 2 && g_calls[g_count - 2].call == Call::notify && g_calls[g_count - 2].value == 7
    );
    window_destroy(parent);
}

/// A third shape has neither the toolkit's stride nor its field order.
void test_control_shape() {
    struct Item {
        int32_t count{};
        int32_t pad[9]{};
        int32_t state{};
    };

    struct Fields {
        int32_t state(const Item& item) const { return item.state; }

        int32_t state_count(const Item& item) const { return item.count; }

        void set_state(Item& item, int32_t value) const { item.state = value; }

        int32_t notify_code(const Notify* event) const { return static_cast<int32_t>(event->code); }

        Item* notify_source(const Notify*) const { return nullptr; }
    };

    Item items[2]{{1, {}, 0}, {3, {}, 1}};
    const char* names[] = {"idle", "pressed", "up"};
    OA_CHECK(ops::window_plain_state_index(&items[1], "up", names, 3, Fields{}) == 2);
    OA_CHECK(ops::window_plain_state_name(&items[0], 1, names, 3, Fields{}) == nullptr);
    OA_CHECK(ops::window_plain_state_index(&items[1], "up", names, 2, Fields{}) == -1);
    OA_CHECK(ops::window_plain_state_name(&items[1], 2, names, 2, Fields{}) == nullptr);
    ops::ControlRules rules{};
    rules.radio_selected = 45;
    const Notify note{static_cast<NotifyCode>(45), nullptr, 0, nullptr};
    ops::radio_on_notify(&items[1], &note, rules, Fields{});
    OA_CHECK(items[1].state == 2 && items[0].state == 0);
}

} // namespace

namespace drawing {

enum class Kind {
    image,
    fill,
    label,
    size,
    focus,
    child,
    frame,
    text,
    caret,
    measure,
    prefix,
    line,
    lookup
};

struct Paint {
    Kind kind{};
    int32_t x{}, y{}, width{}, height{}, handle{}, font{};
    std::string text{};
    bool operator==(const Paint&) const = default;
};

std::vector<Paint> paints;
Window* change_state{};

void install(Services& services) {
    static ImageService images{};
    static TextService texts{};
    static ColorService colors{};
    static DrawService draw{};
    static FontService fonts{};
    images.size = [](void*, Handle image, int32_t* w, int32_t* h) {
        paints.push_back({Kind::size, 0, 0, 0, 0, image});
        *w = 13;
        *h = 8;
    };
    images.draw = [](void*, int32_t x, int32_t y, int32_t w, int32_t h, Handle id) {
        paints.push_back({Kind::image, x, y, w, h, id});
        if (change_state)
            change_state->states.current = 2;
    };
    colors.fill = [](void*, int32_t x, int32_t y, int32_t w, int32_t h, Handle id) {
        paints.push_back({Kind::fill, x, y, w, h, id});
    };
    texts.draw = [](void*, Handle font, int32_t x, int32_t y, int32_t w, int32_t h, Handle id) {
        paints.push_back({Kind::label, x, y, w, h, id, font});
    };
    texts.get = [](void*, Handle id) {
        paints.push_back({Kind::lookup, 0, 0, 0, 0, id});
        return "abc";
    };
    texts.draw_string = [](void*,
                           Handle font,
                           int32_t x,
                           int32_t y,
                           int32_t w,
                           int32_t h,
                           const char* text,
                           int32_t style) {
        paints.push_back({Kind::text, x, y, w, h, style, font, text});
    };
    texts.measure_string = [](void*, Handle font, int32_t* w, int32_t* h, const char* text) {
        paints.push_back({Kind::measure, 0, 0, 0, 0, 0, font, text});
        *w = static_cast<int32_t>(std::strlen(text)) * 5;
        *h = 11;
    };
    texts.prefix_width = [](void*, Handle font, const char* text, int32_t last) {
        paints.push_back({Kind::prefix, 0, 0, 0, 0, last, font, text});
        return 23;
    };
    fonts.line_height = [](void*, Handle font) {
        paints.push_back({Kind::line, 0, 0, 0, 0, 0, font});
        return 14;
    };
    draw.focus_frame = [](void*, int32_t x, int32_t y, int32_t w, int32_t h) {
        paints.push_back({Kind::focus, x, y, w, h});
    };
    draw.frame = [](void*, int32_t x, int32_t y, int32_t w, int32_t h) {
        paints.push_back({Kind::frame, x, y, w, h});
    };
    draw.caret = [](void*, int32_t x, int32_t y, int32_t visible, int32_t h) {
        paints.push_back({Kind::caret, x, y, visible, h});
    };
    services.images = &images;
    services.texts = &texts;
    services.colors = &colors;
    services.draw = &draw;
    services.fonts = &fonts;
}

void face(Window* w) {
    window_set_state_count(w, 3);
    w->visible = 1;
    w->focused = 1;
    w->font = 12;
    w->x = 11;
    w->y = -3;
    w->width = 73;
    w->height = 23;
    w->color = 33;
    w->states.current = 1;
    w->states.images[1] = 9;
    w->states.texts[1] = 63;
    w->states.texts[2] = 72;
}

void expect(Window* w, std::initializer_list<Paint> events) {
    // A null slot separates two children so a row after the gap can be selected.
    WindowOps ops = k_window_ops;
    ops.draw = [](Window* child) {
        paints.push_back({Kind::child, child->x});
        return true;
    };
    Window first{};
    Window last{};
    first.ops = last.ops = &ops;
    last.x = 19;
    last.y = 37;
    last.width = 51;
    last.height = 8;
    Window* children[] = {&first, nullptr, &last};
    const auto saved = w->children;
    w->children = {children, 3, 3};
    paints.clear();
    OA_CHECK(w->ops->draw(w));
    w->children = saved;
    OA_CHECK(paints == std::vector<Paint>(events));
}

void draws(Services services) {
    install(services);
    const auto previous = services_install(services);
    using enum Kind;
    const Paint picture{image, 11, -3, 73, 23, 9};
    const Paint band{fill, 11, -3, 73, 23, 33};
    const Paint ring{focus, 11, -3, 73, 23};
    const Paint caption{label, 11, -3, 73, 23, 63, 12};
    const Paint first{child};
    const Paint last{child, 19};
    for (auto* button : {button_create(), radio_button_create()}) {
        face(button);
        expect(button, {picture, {label, 12, -2, 73, 23, 63, 12}, ring});
        change_state = button;
        expect(button, {picture, {label, 11, -3, 73, 23, 72, 12}, ring});
        change_state = nullptr;
        button->states.current = 0;
        button->states.images[0] = 0;
        button->states.texts[0] = 0;
        expect(button, {{image, 11, -3, 73, 23, 0}, {label, 11, -3, 73, 23, 0, 12}, ring});
        button->states.current = 3;
        button->focused = 0;
        expect(button, {band});
        button->visible = 0;
        expect(button, {});
        window_destroy(button);
    }
    auto* stage = stage_button_create();
    face(&stage->base);
    stage->base.states.images[1] = -1;
    stage->base.states.texts[1] = -1;
    stage->saved_text = 55;
    expect(&stage->base, {band, {label, 17, -2, 73, 23, 55, 12}, ring});
    stage->base.states.texts[1] = -2;
    expect(&stage->base, {band, ring});
    window_destroy(&stage->base);

    auto* mark = check_box_create();
    face(&mark->base);
    mark->label_gap = 7;
    expect(
        &mark->base,
        {{size, 0, 0, 0, 0, 9}, {image, 11, 4, 13, 8, 9}, {label, 31, -3, 53, 23, 63, 12}, ring}
    );
    mark->base.states.images[1] = -1;
    expect(&mark->base, {{label, 18, -3, 66, 23, 63, 12}, ring});
    window_destroy(&mark->base);

    auto* title = static_create();
    face(title);
    expect(title, {picture, {lookup, 0, 0, 0, 0, 63}, caption});
    window_destroy(title);
    auto* page = group_box_create();
    face(page);
    expect(page, {picture, caption, first, last});
    window_destroy(page);
    auto* track = slider_create();
    face(&track->base);
    expect(&track->base, {picture, ring, first, last});
    track->base.states.images[1] = -1;
    track->base.color = -1;
    expect(&track->base, {ring, first, last});
    window_destroy(&track->base);
    auto* grid = grid_box_create();
    face(&grid->base);
    grid->base.states.images[1] = -1;
    grid->base.color = -1;
    expect(&grid->base, {{fill, 11, -3, 73, 23, -1}, first, last});
    window_destroy(&grid->base);
    auto* frame_window = iwindow_create();
    face(&frame_window->base);
    expect(&frame_window->base, {picture, first, last});
    frame_window->minimized = 1;
    expect(&frame_window->base, {picture, ring});
    window_destroy(&frame_window->base);
    auto* dock = dock_bar_create();
    face(&dock->base);
    const Message press = message(MessageCode::left_down, 0, 15, 4, 1);
    OA_CHECK(dock->base.ops->left_down(&dock->base, &press));
    expect(&dock->base, {picture, first, last, {frame, 11, -3, 73, 23}});
    dock->dragging = 0;
    expect(&dock->base, {picture, first, last});
    window_destroy(&dock->base);

    auto* list = list_box_create();
    face(&list->base);
    list->top = list->last = list->selected = 1;
    list->highlight = 35;
    list->focused_highlight = 65;
    expect(&list->base, {picture, {fill, 19, 37, 51, 8, 65}, first, last});
    list->base.focused = 0;
    expect(&list->base, {picture, {fill, 19, 37, 51, 8, 35}, first, last});
    list->log_mode = 1;
    expect(&list->base, {picture, first, last});
    list->log_mode = 0;
    list->no_highlight = 1;
    expect(&list->base, {picture, first, last});
    window_destroy(&list->base);

    auto* meter = progress_create();
    face(&meter->base);
    meter->reverse = 1;
    progress_set(meter, 3, 7);
    expect(&meter->base, {{fill, 53, -3, 31, 23, 33}});
    meter->base.width = 17;
    meter->base.height = 17;
    expect(&meter->base, {{fill, 11, 0, 17, 7, 33}});
    progress_set(meter, 3, 0);
    expect(&meter->base, {});
    window_destroy(&meter->base);

    auto* box = edit_box_create();
    face(&box->base);
    std::memcpy(box->text, "abcde", 6);
    box->length = 5;
    box->caret = 3;
    box->padding = 5;
    box->caret_height = 14;
    expect(
        &box->base,
        {picture,
         {text, 16, -3, 63, 23, 1, 12, "abcde"},
         ring,
         {measure, 0, 0, 0, 0, 0, 12, "abc"},
         {caret, 32, 1, 1, 14}}
    );
    box->caret = 1;
    box->caret_height = 10;
    expect(
        &box->base,
        {picture,
         {text, 16, -3, 63, 23, 1, 12, "abcde"},
         ring,
         {measure, 0, 0, 0, 0, 0, 12, "a"},
         {caret, 22, 3, 1, 10}}
    );
    box->caret_height = 14;
    box->caret = 0;
    expect(
        &box->base, {picture, {text, 16, -3, 63, 23, 1, 12, "abcde"}, ring, {caret, 17, 1, 1, 14}}
    );
    box->caret = 3;
    box->mask = '*';
    edit_box_set_composition(box, "xy");
    expect(
        &box->base,
        {picture,
         {text, 16, -3, 63, 23, 1, 12, "*******"},
         ring,
         {prefix, 0, 0, 0, 0, 4, 12, "*******"},
         {caret, 40, 1, 1, 14}}
    );
    paints.clear();
    OA_CHECK(edit_box_caret_distance(box) == 29);
    OA_CHECK(paints == std::vector<Paint>({{prefix, 0, 0, 0, 0, 4, 12, "*******"}}));
    window_destroy(&box->base);

    auto* edit = single_edit_create();
    face(&edit->base);
    single_edit_set_text(edit, "abcde");
    edit->first_visible = 1;
    edit->last_visible = 4;
    edit->selection_start = 2;
    edit->selection_end = 5;
    edit->selection_height = -1;
    edit->caret_height = -1;
    edit->selection_color = 77;
    edit->padding = 4;
    edit->blink_period = 8;
    edit->blink_counter = 3;
    edit->blink = 1;
    edit->focus_frame = 1;
    edit->caret_visible = 1;
    expect(
        &edit->base,
        {picture,
         {line, 0, 0, 0, 0, 0, 12},
         {measure, 0, 0, 0, 0, 0, 12, "b"},
         {measure, 0, 0, 0, 0, 0, 12, "bcd"},
         {fill, 20, 2, 10, 12, 77},
         {text, 15, -3, 65, 23, 1, 12, "bcd"},
         ring,
         first,
         last}
    );
    OA_CHECK(edit->blink_counter == 4);
    edit->selection_start = edit->selection_end;
    edit->caret = 1;
    edit->caret_height = 9;
    edit->caret_color = 76;
    edit->blink_counter = 7;
    edit->mask = '*';
    expect(
        &edit->base,
        {picture, {text, 15, -3, 65, 23, 1, 12, "***"}, ring, {fill, 13, 4, 2, 9, 76}, first, last}
    );
    OA_CHECK(edit->blink_counter == 0);
    // A scrolled password with no visible characters paints no text.
    edit->base.focused = 0;
    edit->last_visible = edit->first_visible;
    expect(&edit->base, {picture, first, last});
    edit->mask = '\0';
    single_edit_set_text(edit, "q");
    edit->first_visible = 0;
    edit->last_visible = 1;
    expect(&edit->base, {picture, {text, 15, -3, 65, 23, 1, 12, "q"}, first, last});
    single_edit_set_text(edit, "");
    edit->blink_counter = 0;
    expect(&edit->base, {picture, first, last});
    OA_CHECK(edit->blink_counter == 1);
    edit->blink_counter = 0;
    edit->base.visible = 0;
    expect(&edit->base, {first, last});
    OA_CHECK(edit->blink_counter == 0);
    window_destroy(&edit->base);
    services_install(previous);
}

// A third shape puts a wide serial before a window with reordered coordinates.
void other_shape() {
    struct Pane {
        int32_t height{}, left{}, brush{}, width{}, top{};
    };

    struct Gauge {
        uint64_t serial{};
        int32_t range{};
        Pane pane{};
        uint8_t reverse{};
        int32_t value{};
    };

    struct Fields {
        Paint* result{};
        ops::DrawRules draw_rules{};

        Pane& window_of(Gauge& g) const { return g.pane; }

        Pane* parent(const Pane*) const { return nullptr; }

        int32_t shown(const Pane*) const { return 1; }

        int32_t x(const Pane& p) const { return p.left; }

        int32_t y(const Pane& p) const { return p.top; }

        int32_t width(const Pane& p) const { return p.width; }

        int32_t height(const Pane& p) const { return p.height; }

        int32_t color(const Pane& p) const { return p.brush; }

        void fill_color(int32_t x, int32_t y, int32_t w, int32_t h, int32_t id) const {
            *result = {Kind::fill, x, y, w, h, id};
        }
    };

    Gauge bars[2]{};
    bars[1] = {42, 7, {23, 11, 33, 73, -3}, 1, 3};
    Paint result{};
    OA_CHECK(ops::progress_draw(&bars[1], Fields{&result}));
    const Paint expected{Kind::fill, 53, -3, 31, 23, 33};
    OA_CHECK(result == expected);
}
} // namespace drawing

int main() {
    g_images.release = image_release;
    g_images.add_ref = image_add_ref;
    g_images.draw = image_draw;
    g_texts.release = text_release;
    g_texts.create = text_create;
    g_texts.measure = text_measure;
    g_texts.measure_string = text_measure_string;
    g_texts.char_width = text_char_width;
    g_texts.prefix_width = text_prefix_width;
    g_probe_ops = k_window_ops;
    g_probe_ops.class_name = "Probe";
    g_probe_ops.destroy = probe_destroy;
    g_probe_ops.on_notify = probe_notify;
    g_probe_ops.focus_target = probe_focus;
    g_probe_ops.draw = probe_draw;
    g_probe_ops.key_up = probe_key_up;
    g_probe_ops.wheel = probe_wheel;

    Desktop desktop{};
    desktop_init(&desktop, 0, 0, 640, 480);
    Services s{};
    s.desktop = &desktop;
    s.images = &g_images;
    s.texts = &g_texts;
    s.fonts = &g_fonts;
    s.colors = &g_colors;
    s.sounds = &g_sounds;
    s.cursors = &g_cursors;
    services_install(s);

    drawing::draws(s);
    drawing::other_shape();
    test_state_rows();
    test_parent_font();
    test_default_handlers();
    test_draw_and_dispatch();
    test_slider_keys();
    test_scroll_button();
    test_scroll_shape();
    test_scroll_track();
    test_scroll_rows();
    test_unique_windows();
    test_button_activation();
    test_control_labels();
    test_control_faces();
    test_radio_walk();
    test_control_shape();
    test_entry(s);
    test_box_changes();
    test_edit_shape();
    test_edit_box();
    test_frame_drag();
    test_focus();

    desktop_release(&desktop);
    services_install(Services{});
    return oa::test::check_exit_status();
}
