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

#include "oa/boneyards/toolkit.hpp"

using namespace oa::boneyards;

namespace {

int g_failures = 0;

void check(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++g_failures;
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

void probe_notify(Window*, const Notify* notify) {
    record(Call::notify, static_cast<int32_t>(notify->code));
}

Window* probe_focus(Window* self, Window*, bool backwards) {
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
    window_create(&slider->base, "slider", 0, 0, 100, 10, nullptr, true);
    slider->page_step = 4;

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
    slider->index = 50;
    window_set_state(&slider->base, button_state::disabled);
    const Message up = message(MessageCode::key_down, key::up, 0, 0, 0);
    check(!window_dispatch(&slider->base, &up) && slider->index == 50, "a disabled slider");
    window_destroy(&slider->base);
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

} // namespace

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

    test_state_rows();
    test_parent_font();
    test_default_handlers();
    test_draw_and_dispatch();
    test_slider_keys();
    test_scroll_button();
    test_button_activation();
    test_edit_box();
    test_frame_drag();
    test_focus();

    desktop_release(&desktop);
    services_install(Services{});
    if (g_failures != 0) {
        std::fprintf(stderr, "%d failure(s)\n", g_failures);
        return 1;
    }
    std::puts("boneyards shared bodies passed");
    return 0;
}
