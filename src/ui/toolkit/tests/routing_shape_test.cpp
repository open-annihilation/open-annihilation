// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared desktop, routing, focus scans and frame on a made-up record
// shape: a packed window whose fields sit in another order and at other
// offsets than the online client's or the Kingdoms window, with its parent and
// children as 16-bit and 8-bit slots, and a desktop that keeps its windows
// first and its focus, capture and hover after them. The hit tests and the
// focus targets are the shared ones. Links the record header library only.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "oa/ui/toolkit/routing.hpp"

using namespace oa::ui::toolkit;

namespace {

int g_failures = 0;

void check(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++g_failures;
    }
}

enum class Kind : uint8_t { plain, panel, group_box };

#pragma pack(push, 1)

struct OddWindow {
    uint8_t lead{};
    int16_t parent{}; // slot, 0 for none
    uint8_t shown{};
    int32_t height{};
    int32_t width{};
    uint8_t focusable{};
    int32_t y{};
    int32_t x{};
    uint8_t owned{};
    int32_t state_count{};
    int32_t state{};
    uint8_t kids[6]{};
    uint8_t kid_count{};
    uint8_t minimized{};
    int32_t restore[4]{};
    int32_t icon[4]{};
    uint8_t dragging{};
    uint8_t name{}; // index into the names, 0 for none
    Kind kind{};
    uint8_t takes{}; // 1 when its slots take a message
};

struct OddDesktop {
    uint8_t windows[7]{};
    uint8_t count{};
    int16_t hover{};
    int16_t focus{};
    int16_t capture{};
};

#pragma pack(pop)

static_assert(offsetof(OddWindow, parent) == 1);
static_assert(offsetof(OddWindow, x) == 17);
static_assert(offsetof(OddDesktop, focus) == 10);

struct OddMessage {
    int16_t x{};
    int16_t y{};
    int32_t code{};
    int32_t key{};
};

const char* const k_names[] = {nullptr, "MIN", "other"};

OddWindow g_pool[12];
int32_t g_used = 0;
OddDesktop* g_desk = nullptr;

int16_t slot_of(const OddWindow* window) {
    return window == nullptr ? 0 : static_cast<int16_t>(window - g_pool + 1);
}

OddWindow* window_of(int32_t slot) {
    return slot == 0 ? nullptr : &g_pool[slot - 1];
}

OddWindow* make(int32_t x, int32_t y, int32_t w, int32_t h, OddWindow* parent) {
    OddWindow* window = &g_pool[g_used++];
    *window = OddWindow{};
    window->x = x;
    window->y = y;
    window->width = w;
    window->height = h;
    window->shown = 1;
    window->focusable = 1;
    window->takes = 1;
    window->state_count = 3;
    if (parent != nullptr) {
        window->parent = slot_of(parent);
        parent->kids[parent->kid_count++] = static_cast<uint8_t>(slot_of(window));
    }
    return window;
}

void reset() {
    g_used = 0;
    g_desk = nullptr;
}

void unlink(uint8_t* list, uint8_t& count, int32_t slot) {
    for (int32_t i = 0; i < count; ++i) {
        if (list[i] == slot) {
            for (int32_t j = i; j < count - 1; ++j) {
                list[j] = list[j + 1];
            }
            --count;
            return;
        }
    }
}

// Calls seen, as a short string of letters and slots.
char g_trail[256];
int32_t g_trail_length = 0;

void note(char what, int32_t slot) {
    if (g_trail_length + 3 < static_cast<int32_t>(sizeof g_trail)) {
        g_trail[g_trail_length++] = what;
        g_trail[g_trail_length++] = static_cast<char>('0' + slot);
        g_trail[g_trail_length] = '\0';
    }
}

void clear_trail() {
    g_trail_length = 0;
    g_trail[0] = '\0';
}

int32_t g_pointer_notes = 0;
bool g_refuse_click_focus = false;
int32_t g_focus_notes = 0;
int32_t g_click_asked = 0;      // slot the click filter was last asked about
bool g_asked_backwards = false; // direction of the last focus target asked

struct OddAccess {
    int32_t window_count(const OddDesktop* desk) const { return desk->count; }

    OddWindow* window_at(const OddDesktop* desk, int32_t i) const {
        return window_of(desk->windows[i]);
    }

    OddWindow* focus(const OddDesktop* desk) const { return window_of(desk->focus); }

    void set_focus(OddDesktop* desk, OddWindow* w) const { desk->focus = slot_of(w); }

    OddWindow* capture(const OddDesktop* desk) const { return window_of(desk->capture); }

    void set_capture(OddDesktop* desk, OddWindow* w) const { desk->capture = slot_of(w); }

    OddWindow* hover(const OddDesktop* desk) const { return window_of(desk->hover); }

    void set_hover(OddDesktop* desk, OddWindow* w) const { desk->hover = slot_of(w); }

    void focus_leaving(OddDesktop*, OddWindow*, OddWindow* old) const { note('l', slot_of(old)); }

    void focus_arrived(OddDesktop*, OddWindow* w) const { note('a', slot_of(w)); }

    void focus_changed(OddDesktop*, OddWindow* w) const {
        ++g_focus_notes;
        note('c', slot_of(w));
    }

    void note_pointer(OddDesktop*, const OddMessage*) const { ++g_pointer_notes; }

    bool click_focus_allowed(const OddWindow* w) const {
        g_click_asked = slot_of(w);
        return !g_refuse_click_focus;
    }

    bool route_key(OddDesktop* desk, const OddMessage* msg) const {
        return ops::desktop_key_to_focus(desk, msg, *this);
    }

    bool dispatch(OddWindow* w, const OddMessage* msg) const {
        note(msg->code == 4 ? 'G' : (msg->code == 5 ? 'L' : 'd'), slot_of(w));
        return w->takes != 0;
    }

    OddWindow* hit_test(OddWindow* w, int32_t x, int32_t y) const {
        return ops::window_hit_test(w, x, y, *this);
    }

    OddWindow* child_hit(OddWindow* w, int32_t x, int32_t y) const {
        return ops::window_default_child_at(w, x, y, *this);
    }

    bool contains(OddWindow* w, int32_t x, int32_t y) const {
        return contains_rect(*w, x, y, *this);
    }

    OddWindow* focus_target(OddWindow* w, OddWindow* from, bool backwards) const {
        note('f', slot_of(w));
        g_asked_backwards = backwards;
        switch (w->kind) {
        case Kind::panel:
            return ops::panel_focus_target(w, from, backwards, ops::ParentAsk::forwards, *this);
        case Kind::group_box:
            return ops::group_box_focus_target(w, from, backwards, *this);
        default:
            return ops::window_default_focus_target(
                w, from, backwards, ops::ParentAsk::same_direction, *this
            );
        }
    }

    void mouse_enter(OddWindow* w) const { note('e', slot_of(w)); }

    void mouse_leave(OddWindow* w) const { note('x', slot_of(w)); }

    void pulse_tree(OddWindow* w) const { note('p', slot_of(w)); }

    void tick(OddWindow* w) const {
        note('t', slot_of(w));
        if (w->owned == 9 && g_desk != nullptr) {
            unlink(g_desk->windows, g_desk->count, g_desk->windows[g_desk->count - 1]);
        }
    }

    void destroy_window(OddWindow* w) const {
        note('D', slot_of(w));
        if (w->parent != 0) {
            OddWindow* parent = window_of(w->parent);
            unlink(parent->kids, parent->kid_count, slot_of(w));
        } else if (g_desk != nullptr) {
            unlink(g_desk->windows, g_desk->count, slot_of(w));
        }
    }

    uint8_t owned(const OddWindow& w) const { return w.owned; }

    int32_t child_count(const OddWindow* w) const { return w->kid_count; }

    OddWindow* child_at(const OddWindow* w, int32_t i) const { return window_of(w->kids[i]); }

    OddWindow* parent(const OddWindow* w) const { return window_of(w->parent); }

    uint8_t shown(const OddWindow* w) const { return w->shown; }

    void set_shown(OddWindow& w, uint8_t value) const { w.shown = value; }

    uint8_t focusable(const OddWindow& w) const { return w.focusable; }

    char* name(const OddWindow& w) const { return const_cast<char*>(k_names[w.name]); }

    int32_t x(const OddWindow& w) const { return w.x; }

    int32_t y(const OddWindow& w) const { return w.y; }

    int32_t width(const OddWindow& w) const { return w.width; }

    int32_t height(const OddWindow& w) const { return w.height; }

    void set_x(OddWindow& w, int32_t v) const { w.x = v; }

    void set_y(OddWindow& w, int32_t v) const { w.y = v; }

    void set_width(OddWindow& w, int32_t v) const { w.width = v; }

    void set_height(OddWindow& w, int32_t v) const { w.height = v; }

    void refresh(OddWindow* w) const { note('r', slot_of(w)); }

    int32_t state(const OddWindow& w) const { return w.state; }

    int32_t state_count(const OddWindow& w) const { return w.state_count; }

    void set_state(OddWindow& w, int32_t v) const { w.state = v; }

    void set_states(OddWindow* w, int32_t count) const { w->state_count = count; }

    uint8_t minimized(OddWindow* w) const { return w->minimized; }

    void set_minimized(OddWindow* w, uint8_t v) const { w->minimized = v; }

    ops::FrameRect restore_rect(OddWindow* w) const {
        return {w->restore[0], w->restore[1], w->restore[2], w->restore[3]};
    }

    void set_restore_rect(OddWindow* w, ops::FrameRect r) const {
        w->restore[0] = r.x;
        w->restore[1] = r.y;
        w->restore[2] = r.width;
        w->restore[3] = r.height;
    }

    ops::FrameRect icon_rect(OddWindow* w) const {
        return {w->icon[0], w->icon[1], w->icon[2], w->icon[3]};
    }

    void set_icon_rect(OddWindow* w, ops::FrameRect r) const {
        w->icon[0] = r.x;
        w->icon[1] = r.y;
        w->icon[2] = r.width;
        w->icon[3] = r.height;
    }

    int32_t message_code(const OddMessage* msg) const { return msg->code; }

    int32_t message_key(const OddMessage* msg) const { return msg->key; }

    int32_t message_x(const OddMessage* msg) const { return msg->x; }

    int32_t message_y(const OddMessage* msg) const { return msg->y; }

    OddMessage blank_message(int32_t code) const { return OddMessage{0, 0, code, 0}; }
};

// Message codes of this made-up shape.
ops::DispatchCodes odd_codes() {
    ops::DispatchCodes codes;
    codes.draw = 9;
    codes.focus_gained = 4;
    codes.focus_lost = 5;
    codes.key_down = 20;
    codes.key_up = 21;
    codes.mouse_move = 30;
    codes.left_down = 31;
    codes.left_up = 32;
    codes.middle_double = 39;
    codes.wheel = 40;
    return codes;
}

OddMessage message(int32_t code, int32_t x, int32_t y) {
    return OddMessage{static_cast<int16_t>(x), static_cast<int16_t>(y), code, 0};
}

void test_route() {
    reset();
    OddDesktop desk{};
    g_desk = &desk;
    OddWindow* back = make(0, 0, 100, 100, nullptr);
    OddWindow* front = make(50, 50, 100, 100, nullptr);
    OddWindow* inner = make(60, 60, 10, 10, front);
    desk.windows[0] = static_cast<uint8_t>(slot_of(back));
    desk.windows[1] = static_cast<uint8_t>(slot_of(front));
    desk.count = 2;
    const OddAccess access;
    const ops::DispatchCodes codes = odd_codes();

    // A move over both windows reaches the deepest window of the front one.
    clear_trail();
    g_pointer_notes = 0;
    OddMessage move = message(30, 65, 65);
    check(ops::desktop_route(&desk, &move, codes, access), "the move is taken");
    check(std::strcmp(g_trail, "d3e3") == 0, "the inner window takes the move and is entered");
    check(desk.hover == 3 && g_pointer_notes == 1, "it is the hover; the pointer was noted");
    clear_trail();
    move = message(10, 10, 10);
    move.code = 30;
    check(ops::desktop_route(&desk, &move, codes, access), "a move onto the back window");
    check(std::strcmp(g_trail, "x3d1e1") == 0, "the inner window is left first");
    clear_trail();
    back->takes = 0;
    check(!ops::desktop_route(&desk, &move, codes, access), "a refused move is not taken");
    check(std::strcmp(g_trail, "d1") == 0 && desk.hover == 1, "the hover stays");
    clear_trail();
    move = message(30, 500, 500);
    check(!ops::desktop_route(&desk, &move, codes, access), "a move onto nothing");
    check(std::strcmp(g_trail, "x1") == 0 && desk.hover == 0, "the hover is left and cleared");
    back->takes = 1;

    // A press: the front window's child-at finds the inner one, which takes the focus.
    clear_trail();
    OddMessage press = message(31, 62, 62);
    check(ops::desktop_route(&desk, &press, codes, access), "the press is taken");
    check(std::strcmp(g_trail, "f3l0G3a3c3d3") == 0, "the focus moves before the press");
    check(desk.focus == 3, "the inner window has the focus");
    clear_trail();
    check(ops::desktop_route(&desk, &press, codes, access), "a press on the focus");
    check(std::strcmp(g_trail, "d3") == 0, "goes straight to it");
    // The caller can keep a click from moving the focus.
    clear_trail();
    g_refuse_click_focus = true;
    press = message(31, 5, 5);
    check(ops::desktop_route(&desk, &press, codes, access), "a refused focus");
    check(std::strcmp(g_trail, "f1d1") == 0 && desk.focus == 3, "the focus stays");
    g_refuse_click_focus = false;
    // The filter is asked about the window that would take the focus, not
    // the window pressed: the inner window does not take focus, so the front
    // window it hands the focus to is the one asked.
    inner->focusable = 0;
    desk.focus = 0;
    g_click_asked = 0;
    g_refuse_click_focus = true;
    clear_trail();
    press = message(31, 62, 62);
    check(ops::desktop_route(&desk, &press, codes, access), "a press on a window without focus");
    check(g_click_asked == 2, "the filter is asked about the focus target");
    check(std::strcmp(g_trail, "f3f2d3") == 0 && desk.focus == 0, "refused, the press still lands");
    g_refuse_click_focus = false;
    inner->focusable = 1;
    desk.focus = 3;
    clear_trail();
    press = message(31, 5, 5);
    press.code = 39;
    check(ops::desktop_route(&desk, &press, codes, access), "the last button code");
    check(std::strcmp(g_trail, "f1l3L3G1a1c1d1") == 0, "the old focus hears it leave");
    clear_trail();
    press.code = 40;
    check(!ops::desktop_route(&desk, &press, codes, access), "the wheel is not routed");
    check(g_trail_length == 0, "nothing hears the wheel");
    press.code = 30 - 1;
    check(!ops::desktop_route(&desk, &press, codes, access), "a code below the move");

    // The capture hears pointer messages first; keys go to the focus.
    desk.capture = static_cast<int16_t>(slot_of(back));
    clear_trail();
    g_pointer_notes = 0;
    press = message(31, 62, 62);
    check(ops::desktop_route(&desk, &press, codes, access), "the capture takes the press");
    check(std::strcmp(g_trail, "d1") == 0, "only the capture hears it");
    check(g_pointer_notes == 1, "the pointer is noted before the capture hears it");
    clear_trail();
    OddMessage key = message(20, 0, 0);
    g_pointer_notes = 0;
    check(ops::desktop_route(&desk, &key, codes, access), "the focus takes the key");
    check(std::strcmp(g_trail, "d1") == 0 && g_pointer_notes == 0, "the key skips the capture");
    key.code = 21;
    desk.focus = 0;
    check(!ops::desktop_route(&desk, &key, codes, access), "no focus, no key");
    check(
        !ops::desktop_route(&desk, static_cast<const OddMessage*>(nullptr), codes, access),
        "no message"
    );
    desk.capture = 0;

    // Set focus to the same window does nothing; clearing it is noted.
    desk.focus = 2;
    clear_trail();
    g_focus_notes = 0;
    ops::desktop_set_focus(&desk, front, codes, access);
    check(g_trail_length == 0 && g_focus_notes == 0, "the same focus does nothing");
    ops::desktop_set_focus(&desk, static_cast<OddWindow*>(nullptr), codes, access);
    check(std::strcmp(g_trail, "l2L2c0") == 0 && desk.focus == 0, "the focus is cleared");
    (void)inner;
}

void test_walks_and_owned() {
    reset();
    OddDesktop desk{};
    g_desk = &desk;
    OddWindow* a = make(0, 0, 10, 10, nullptr);
    OddWindow* b = make(0, 0, 10, 10, nullptr);
    OddWindow* c = make(0, 0, 10, 10, nullptr);
    OddWindow* b1 = make(0, 0, 5, 5, b);
    OddWindow* b2 = make(0, 0, 5, 5, b);
    desk.windows[0] = 1;
    desk.windows[1] = 2;
    desk.windows[2] = 3;
    desk.count = 3;
    const OddAccess access;
    clear_trail();
    ops::desktop_draw(&desk, odd_codes(), access);
    ops::desktop_pulse(&desk, access);
    ops::desktop_tick(&desk, access);
    check(std::strcmp(g_trail, "d1d2d3p1p2p3t1t2t3") == 0, "draw, pulse and tick walk in order");
    a->owned = 9;
    clear_trail();
    ops::desktop_tick(&desk, access);
    check(std::strcmp(g_trail, "t1t2") == 0, "a window gone mid-walk is not ticked");
    desk.windows[2] = 3;
    desk.count = 3;
    a->owned = 0;

    b2->owned = 1;
    c->owned = 1;
    clear_trail();
    ops::desktop_destroy_owned(&desk, access);
    check(std::strcmp(g_trail, "D3D5") == 0, "owned windows, then owned children, go");
    check(desk.count == 2 && b->kid_count == 1 && b->kids[0] == slot_of(b1), "the rest stay");
    ops::desktop_set_capture(&desk, b, access);
    check(desk.capture == 2, "the capture is stored");
}

void test_focus_scans() {
    reset();
    const OddAccess access;
    OddWindow* top = make(0, 0, 100, 100, nullptr);
    OddWindow* panel = make(0, 0, 100, 100, top);
    panel->kind = Kind::panel;
    panel->focusable = 0;
    OddWindow* p1 = make(0, 0, 5, 5, panel);
    OddWindow* p2 = make(0, 0, 5, 5, panel);
    p1->focusable = 0;
    p2->focusable = 0;
    top->focusable = 0;
    // Nothing in the panel takes focus: the panel asks its parent, forwards.
    clear_trail();
    OddWindow* got = ops::panel_focus_target(panel, p1, true, ops::ParentAsk::forwards, access);
    check(got == nullptr && std::strcmp(g_trail, "f4f3f1") == 0, "children then the parent");
    check(!g_asked_backwards, "the parent is asked forwards");
    // Asked in the same direction, the parent hears backwards.
    clear_trail();
    got = ops::panel_focus_target(panel, p1, true, ops::ParentAsk::same_direction, access);
    check(got == nullptr && std::strcmp(g_trail, "f4f3f1") == 0, "the same walk");
    check(g_asked_backwards, "the parent is asked backwards");
    p2->focusable = 1;
    clear_trail();
    got = ops::panel_focus_target(panel, p1, true, ops::ParentAsk::forwards, access);
    check(got == p2 && std::strcmp(g_trail, "f4") == 0, "backwards wraps to the last child");

    OddWindow* box = make(0, 0, 100, 100, top);
    box->kind = Kind::group_box;
    OddWindow* g1 = make(0, 0, 5, 5, box);
    OddWindow* g2 = make(0, 0, 5, 5, box);
    g1->focusable = 0;
    g2->focusable = 0;
    clear_trail();
    got = ops::group_box_focus_target(box, g1, false, access);
    check(got == nullptr && std::strcmp(g_trail, "f7f1") == 0, "no wrap, then the parent");
}

void test_frame() {
    reset();
    const OddAccess access;
    OddWindow* frame = make(100, 50, 200, 150, nullptr);
    OddWindow* kid = make(110, 60, 5, 5, frame);
    ops::iwindow_init_fields(frame, 20, 3, 1, access);
    check(frame->icon[0] == 20 && frame->icon[3] == 20 && frame->restore[2] == 0, "fields");
    check(frame->state_count == 3 && frame->state == 1 && frame->minimized == 0, "open state");
    clear_trail();
    ops::iwindow_minimize(frame, 2, access);
    check(frame->x == 20 && frame->width == 20 && frame->height == 20, "the icon rectangle");
    check(frame->restore[0] == 100 && frame->restore[3] == 150, "the open rectangle kept");
    check(kid->shown == 0 && frame->state == 2 && std::strcmp(g_trail, "r1r1") == 0, "minimised");
    frame->x = 33;
    ops::iwindow_restore(frame, 1, access);
    check(frame->x == 100 && frame->icon[0] == 33 && kid->shown == 1, "restored");
    check(frame->state == 1 && frame->minimized == 0, "the open state again");

    struct Note {
        int32_t code;
        OddWindow* source;
    };

    struct NoteAccess : OddAccess {
        OddWindow* notify_source(const Note* n) const { return n->source; }

        int32_t notify_code(const Note* n) const { return n->code; }
    };

    OddWindow* button = make(0, 0, 1, 1, frame);
    button->name = 1;
    const Note pressed{7, button};
    ops::iwnd_on_notify(frame, &pressed, 7, "MIN", 2, NoteAccess{});
    check(frame->minimized == 1, "the named button minimises");
    ops::iwindow_restore(frame, 1, access);
    const Note other{6, button};
    ops::iwnd_on_notify(frame, &other, 7, "MIN", 2, NoteAccess{});
    check(frame->minimized == 0, "another code does not");
    button->name = 2;
    ops::iwnd_on_notify(frame, &pressed, 7, "MIN", 2, NoteAccess{});
    check(frame->minimized == 0, "another name does not");
}

} // namespace

int main() {
    test_route();
    test_walks_and_owned();
    test_focus_scans();
    test_frame();
    if (g_failures != 0) {
        std::fprintf(stderr, "%d failure(s)\n", g_failures);
    } else {
        std::puts("routing shape passed");
    }
    return g_failures == 0 ? 0 : 1;
}
