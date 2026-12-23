// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Instantiates the shared desktop, routing, forward, class-test, panel,
// group box and frame bodies over packed Kingdoms records. A window refers to
// its parent, its name and its children by 32-bit slots. The desktop is a
// packed record of the same layout the game keeps: a rectangle, the focus,
// the capture and the hover as slots, then its window list. The routing, the
// focus change, the owned-window cleanup and the panel's focus scan are
// checked against reference cases.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <type_traits>

#include "oa/boneyards/routing.hpp"
#include "oa/kingdoms/core/ui.hpp"

using namespace oa::boneyards;
using namespace oa::kingdoms;

namespace {

int g_failures = 0;

void check(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++g_failures;
    }
}

#pragma pack(push, 1)

/// The game's desktop: a screen rectangle, the focus, the capture and the
/// hover, then its top-level windows as the first and one-past-last slots of
/// a list of window slots.
struct KgDesktop {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    oa_ref32 focus{};
    oa_ref32 capture{};
    oa_ref32 hover{};
    uint8_t windows_vector{};
    uint8_t block_after_windows_vector[3]{};
    oa_ref32 windows_begin{};
    oa_ref32 windows_end{};
    oa_ref32 windows_cap{};
};

#pragma pack(pop)

static_assert(sizeof(KgDesktop) == 0x2c);
static_assert(offsetof(KgDesktop, focus) == 0x10);
static_assert(offsetof(KgDesktop, capture) == 0x14);
static_assert(offsetof(KgDesktop, hover) == 0x18);
static_assert(offsetof(KgDesktop, windows_begin) == 0x20);
static_assert(offsetof(KingdomsWindow, close) == 0x17);
static_assert(offsetof(KingdomsIWindow, filled) == 0x99);
static_assert(offsetof(KingdomsIWnd, dragging) == 0x9a);

// The game's message record: code, key, point, buttons.
struct KgMessage {
    int32_t code = 0;
    int32_t key = 0;
    int32_t x = 0;
    int32_t y = 0;
    uint32_t buttons = 0;
};

// A notify record: the code, then the window that sent it.
struct KgNotify {
    int32_t code = 0;
    KingdomsWindow* source = nullptr;
};

// The game's message codes.
ops::DispatchCodes game_codes() {
    ops::DispatchCodes codes;
    codes.draw = 1;
    codes.reserved_2 = 2;
    codes.reserved_3 = 3;
    codes.focus_gained = 4;
    codes.focus_lost = 5;
    codes.key_down = 6;
    codes.key_up = 7;
    codes.mouse_move = 0x200;
    codes.left_down = 0x201;
    codes.left_up = 0x202;
    codes.left_double = 0x203;
    codes.right_down = 0x204;
    codes.right_up = 0x205;
    codes.right_double = 0x206;
    codes.middle_down = 0x207;
    codes.middle_up = 0x208;
    codes.middle_double = 0x209;
    codes.wheel = 0x20a;
    return codes;
}

// Navigation codes one above the toolkit's; Backspace, Tab, Enter and Escape
// are the character codes.
KeyCodes game_keys() {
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

// ---------------------------------------------------------------------------
// Records by slot

// A window known by its slot, with its children and its name.
struct Node {
    KingdomsWindow* window = nullptr;
    uint32_t id = 0;
    uint32_t kids[8] = {};
    int32_t kid_count = 0;
    const char* name = nullptr;
};

Node g_nodes[24];
int32_t g_node_count = 0;

void forget_nodes() {
    for (Node& node : g_nodes) {
        node = Node{};
    }
    g_node_count = 0;
}

Node* node_by_id(uint32_t id) {
    for (int32_t i = 0; i < g_node_count; ++i) {
        if (g_nodes[i].id == id) {
            return &g_nodes[i];
        }
    }
    return nullptr;
}

Node& node_of(const KingdomsWindow* window) {
    for (int32_t i = 0; i < g_node_count; ++i) {
        if (g_nodes[i].window == window) {
            return g_nodes[i];
        }
    }
    std::fprintf(stderr, "a window with no slot\n");
    std::abort();
}

// Gives a window a slot. The id is the slot's value.
uint32_t enrol(KingdomsWindow& window, uint32_t id) {
    if (g_node_count >= 24) {
        std::abort();
    }
    Node& node = g_nodes[g_node_count++];
    node.window = &window;
    node.id = id;
    window.children_begin = id;
    return id;
}

KingdomsWindow* window_by_id(uint32_t id) {
    if (id == 0) {
        return nullptr;
    }
    Node* node = node_by_id(id);
    return node == nullptr ? nullptr : node->window;
}

template <class R>
KingdomsWindow& win(R& self) {
    return reinterpret_cast<KingdomsWindow&>(self);
}

template <class R>
const KingdomsWindow& win(const R& self) {
    return reinterpret_cast<const KingdomsWindow&>(self);
}

template <class R>
uint32_t id_of(const R* self) {
    return self == nullptr ? 0 : node_of(&win(*self)).id;
}

void adopt(KingdomsWindow& child, KingdomsWindow& parent) {
    Node& node = node_of(&parent);
    node.kids[node.kid_count++] = node_of(&child).id;
    child.parent = node.id;
}

// The desktop's windows: the list the desktop's slots bound.
uint32_t g_tops[8];
constexpr uint32_t k_tops_slot = 0x1000;

void set_tops(KgDesktop& desk, const uint32_t* ids, int32_t count) {
    for (int32_t i = 0; i < count; ++i) {
        g_tops[i] = ids[i];
    }
    desk.windows_begin = k_tops_slot;
    desk.windows_end = k_tops_slot + static_cast<uint32_t>(4 * count);
}

void drop_top(KgDesktop& desk, uint32_t id) {
    const int32_t count = static_cast<int32_t>((desk.windows_end - desk.windows_begin) / 4);
    for (int32_t i = 0; i < count; ++i) {
        if (g_tops[i] == id) {
            for (int32_t j = i; j < count - 1; ++j) {
                g_tops[j] = g_tops[j + 1];
            }
            desk.windows_end -= 4;
            return;
        }
    }
}

// A page control's entries: each a page and its tab, by slot. A missing
// entry is 0 in both. The control's slots bound this list.
struct PagePair {
    uint32_t page{};
    uint32_t tab{};
};

PagePair g_pages[4];
constexpr uint32_t k_pages_slot = 0x2000;

// ---------------------------------------------------------------------------
// What the fake access saw

enum class Ev : uint8_t {
    dispatch,
    hit,
    child_hit,
    focus_target,
    enter,
    leave,
    focus_store,
    teardown,
    destroy_slot,
    children_asked,
    pulse,
    tick,
    on_notify,
    left_down,
    left_up,
    release_capture,
    refresh,
    create_window,
    paint,
    default_key,
    states,
};

struct Event {
    Ev kind{};
    uint32_t a{};
    int32_t b{};
    int32_t c{};
};

Event g_log[128];
int32_t g_log_count = 0;

void log_event(Ev kind, uint32_t a = 0, int32_t b = 0, int32_t c = 0) {
    if (g_log_count < 128) {
        g_log[g_log_count++] = Event{kind, a, b, c};
    }
}

void clear_log() {
    g_log_count = 0;
}

// The n-th logged event of a kind, or an empty event.
Event nth(Ev kind, int32_t n) {
    for (int32_t i = 0; i < g_log_count; ++i) {
        if (g_log[i].kind == kind && n-- == 0) {
            return g_log[i];
        }
    }
    return Event{Ev::states, 0, -99, -99};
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

// Answers the fake gives, call by call, for each kind that returns a window
// or a flag.
uint32_t g_answers[4][16];
int32_t g_answer_count[4];
int32_t g_answer_next[4];

enum Answer { answer_dispatch, answer_hit, answer_focus, answer_child_hit };

void clear_answers() {
    for (int32_t k = 0; k < 4; ++k) {
        g_answer_count[k] = 0;
        g_answer_next[k] = 0;
    }
}

void push_answer(Answer kind, uint32_t value) {
    g_answers[kind][g_answer_count[kind]++] = value;
}

uint32_t next_answer(Answer kind) {
    if (g_answer_next[kind] >= g_answer_count[kind]) {
        return 0;
    }
    return g_answers[kind][g_answer_next[kind]++];
}

const KgMessage* g_routed = nullptr;
// When the window with the first slot is visited, the window with the second
// slot leaves the desktop: a walk must read the window count again.
uint32_t g_drop_when[2] = {0, 0};
KgDesktop* g_desk = nullptr;
bool g_allow_click_focus = true;

// Reads the game's records. Calls a routine of the game would make (a
// window's dispatch, its hit test, a focus target) are logged and answered
// from the answers above.
struct KgAccess {
    // Desktop.
    int32_t window_count(const KgDesktop* desk) const {
        return static_cast<int32_t>((desk->windows_end - desk->windows_begin) / 4);
    }

    KingdomsWindow* window_at(const KgDesktop* desk, int32_t index) const {
        check(index >= 0 && index < window_count(desk), "a window inside the list");
        return window_by_id(g_tops[index]);
    }

    KingdomsWindow* focus(const KgDesktop* desk) const { return window_by_id(desk->focus); }

    void set_focus(KgDesktop* desk, KingdomsWindow* window) const {
        desk->focus = id_of(window);
        log_event(Ev::focus_store, id_of(window));
    }

    KingdomsWindow* capture(const KgDesktop* desk) const { return window_by_id(desk->capture); }

    void set_capture(KgDesktop* desk, KingdomsWindow* window) const {
        desk->capture = id_of(window);
    }

    KingdomsWindow* hover(const KgDesktop* desk) const { return window_by_id(desk->hover); }

    void set_hover(KgDesktop* desk, KingdomsWindow* window) const { desk->hover = id_of(window); }

    // The game's desktop keeps nothing more on a focus change or a pointer message.
    void focus_leaving(KgDesktop*, KingdomsWindow*, KingdomsWindow*) const {}

    void focus_arrived(KgDesktop*, KingdomsWindow*) const {}

    void focus_changed(KgDesktop*, KingdomsWindow*) const {}

    void note_pointer(KgDesktop*, const KgMessage*) const {}

    bool click_focus_allowed(const KingdomsWindow*) const { return g_allow_click_focus; }

    bool route_key(KgDesktop* desk, const KgMessage* msg) const {
        return ops::desktop_key_to_focus(desk, msg, *this);
    }

    // Windows.
    template <class R>
    bool dispatch(R* self, const KgMessage* msg) const {
        if (msg == g_routed) {
            log_event(Ev::dispatch, id_of(self), msg->code);
            return next_answer(answer_dispatch) != 0;
        }
        log_event(Ev::dispatch, id_of(self), -msg->code);
        visited(&win(*self));
        return false;
    }

    KingdomsWindow* hit_test(KingdomsWindow* self, int32_t x, int32_t y) const {
        log_event(Ev::hit, id_of(self), x, y);
        visited(self);
        return window_by_id(next_answer(answer_hit));
    }

    KingdomsWindow* child_hit(KingdomsWindow* self, int32_t x, int32_t y) const {
        log_event(Ev::child_hit, id_of(self), x, y);
        visited(self);
        return window_by_id(next_answer(answer_child_hit));
    }

    template <class R>
    R* focus_target(R* self, R* from, bool backwards) const {
        log_event(Ev::focus_target, id_of(self), static_cast<int32_t>(id_of(from)), backwards);
        return reinterpret_cast<R*>(window_by_id(next_answer(answer_focus)));
    }

    void mouse_enter(KingdomsWindow* self) const { log_event(Ev::enter, id_of(self)); }

    void mouse_leave(KingdomsWindow* self) const { log_event(Ev::leave, id_of(self)); }

    void pulse_tree(KingdomsWindow* self) const {
        log_event(Ev::pulse, id_of(self));
        visited(self);
    }

    void tick(KingdomsWindow* self) const {
        log_event(Ev::tick, id_of(self));
        visited(self);
    }

    void visited(const KingdomsWindow* self) const {
        if (g_desk != nullptr && g_drop_when[0] != 0 && id_of(self) == g_drop_when[0]) {
            drop_top(*g_desk, g_drop_when[1]);
        }
    }

    // The game's teardown takes the window off the desktop, then its destroy
    // slot frees it.
    void destroy_window(KingdomsWindow* self) const {
        log_event(Ev::teardown, id_of(self));
        if (g_desk != nullptr) {
            drop_top(*g_desk, id_of(self));
        }
        if (self->parent != 0) {
            Node& parent = node_of(window_by_id(self->parent));
            for (int32_t i = 0; i < parent.kid_count; ++i) {
                if (parent.kids[i] == id_of(self)) {
                    for (int32_t j = i; j < parent.kid_count - 1; ++j) {
                        parent.kids[j] = parent.kids[j + 1];
                    }
                    --parent.kid_count;
                    break;
                }
            }
        }
        log_event(Ev::destroy_slot, id_of(self), 1);
    }

    template <class R>
    uint8_t owned(const R& self) const {
        return win(self).close;
    }

    template <class R>
    int32_t child_count(const R* self) const {
        const Node& node = node_of(&win(*self));
        log_event(Ev::children_asked, node.id);
        return node.kid_count;
    }

    // A child outside the list is never asked for.
    template <class R>
    R* child_at(const R* self, int32_t index) const {
        const Node& node = node_of(&win(*self));
        check(index >= 0 && index < node.kid_count, "a child inside the list");
        return reinterpret_cast<R*>(window_by_id(node.kids[index]));
    }

    template <class R>
    R* parent(const R* self) const {
        return reinterpret_cast<R*>(window_by_id(win(*self).parent));
    }

    template <class R>
    uint8_t shown(const R* self) const {
        return win(*self).enabled;
    }

    template <class R>
    void set_shown(R& self, uint8_t value) const {
        win(self).enabled = value;
    }

    template <class R>
    uint8_t focusable(const R& self) const {
        return win(self).hittable;
    }

    template <class R>
    char* name(const R& self) const {
        return const_cast<char*>(node_of(&win(self)).name);
    }

    template <class R, class Note>
    void on_notify(R* self, const Note*) const {
        log_event(Ev::on_notify, id_of(self));
    }

    template <class R>
    bool left_down(R* self, const KgMessage* msg) const {
        log_event(Ev::left_down, id_of(self), msg->code);
        return msg->x != 0;
    }

    template <class R>
    bool left_up(R* self, const KgMessage* msg) const {
        log_event(Ev::left_up, id_of(self), msg->code);
        return msg->y != 0;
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

    KgMessage blank_message(int32_t code) const {
        KgMessage msg;
        msg.code = code;
        return msg;
    }

    // Geometry and state.
    template <class R>
    int32_t x(const R& self) const {
        return win(self).left;
    }

    template <class R>
    int32_t y(const R& self) const {
        return win(self).top;
    }

    template <class R>
    int32_t width(const R& self) const {
        return win(self).width;
    }

    template <class R>
    int32_t height(const R& self) const {
        return win(self).height;
    }

    template <class R>
    void set_x(R& self, int32_t value) const {
        win(self).left = value;
    }

    template <class R>
    void set_y(R& self, int32_t value) const {
        win(self).top = value;
    }

    template <class R>
    void set_width(R& self, int32_t value) const {
        win(self).width = value;
    }

    template <class R>
    void set_height(R& self, int32_t value) const {
        win(self).height = value;
    }

    template <class R>
    void refresh(R* self) const {
        log_event(Ev::refresh, id_of(self), win(*self).width, win(*self).height);
    }

    template <class R>
    int32_t state(const R& self) const {
        return win(self).state_index;
    }

    template <class R>
    int32_t state_count(const R& self) const {
        return win(self).state_count;
    }

    template <class R>
    void set_state(R& self, int32_t value) const {
        win(self).state_index = value;
    }

    // The window's own state count change: the count is stored.
    void set_states(KingdomsIWnd* self, int32_t count) const {
        log_event(Ev::states, id_of(self), count);
        self->window.window.state_count = count;
    }

    // Frame.
    uint8_t minimized(KingdomsIWnd* self) const { return self->window.filled; }

    void set_minimized(KingdomsIWnd* self, uint8_t value) const { self->window.filled = value; }

    // The open rectangle is the first four stored words, the icon the last four.
    // The record is packed, so the words are copied rather than pointed at.
    static ops::FrameRect stored_rect(const KingdomsIWnd* self, std::size_t first) {
        const auto* bytes = reinterpret_cast<const unsigned char*>(self->window.stored);
        int32_t s[4]{};
        std::memcpy(s, bytes + first * sizeof(int32_t), sizeof s);
        return {s[0], s[1], s[2], s[3]};
    }

    static void set_stored_rect(KingdomsIWnd* self, std::size_t first, ops::FrameRect rect) {
        auto* bytes = reinterpret_cast<unsigned char*>(self->window.stored);
        const int32_t s[4]{rect.x, rect.y, rect.width, rect.height};
        std::memcpy(bytes + first * sizeof(int32_t), s, sizeof s);
    }

    ops::FrameRect restore_rect(KingdomsIWnd* self) const { return stored_rect(self, 0); }

    void set_restore_rect(KingdomsIWnd* self, ops::FrameRect rect) const {
        set_stored_rect(self, 0, rect);
    }

    ops::FrameRect icon_rect(KingdomsIWnd* self) const { return stored_rect(self, 4); }

    void set_icon_rect(KingdomsIWnd* self, ops::FrameRect rect) const {
        set_stored_rect(self, 4, rect);
    }

    void release_capture() const { log_event(Ev::release_capture); }

    void set_dragging(KingdomsIWnd* self, uint8_t value) const { self->dragging = value; }

    bool default_key_down(KingdomsIWnd* self, const KgMessage* msg) const {
        log_event(Ev::default_key, id_of(self), msg->key);
        return msg->key == 'x';
    }

    KingdomsIWnd* create_button() const;

    // The window's create: the name, the rectangle, the parent and the shown flag.
    void create_window(
        KingdomsIWnd* self,
        const char* name,
        int32_t x,
        int32_t y,
        int32_t width,
        int32_t height,
        KingdomsIWnd* parent,
        bool visible
    ) const {
        KingdomsWindow& w = win(*self);
        node_of(&w).name = name;
        w.left = x;
        w.top = y;
        w.width = width;
        w.height = height;
        w.enabled = visible ? 1 : 0;
        adopt(w, win(*parent));
        log_event(Ev::create_window, id_of(self), x, y);
    }

    void paint(KingdomsIWnd* self, uint8_t r, uint8_t g, uint8_t b, uint8_t a) const {
        log_event(Ev::paint, id_of(self), (r << 16) | (g << 8) | b, a);
        win(*self).brush_id = (r << 16) | (g << 8) | b;
    }

    int32_t notify_code(const KgNotify* notify) const { return notify->code; }

    KingdomsWindow* notify_source(const KgNotify* notify) const { return notify->source; }

    // Page control.
    int32_t page_count(const KingdomsPageControl* control) const {
        return static_cast<int32_t>((control->pages_end - control->pages_begin) / 4);
    }

    KingdomsWindow* page_tab(const KingdomsPageControl* control, int32_t index) const {
        check(index >= 0 && index < page_count(control), "an entry inside the list");
        return window_by_id(g_pages[index].tab);
    }

    KingdomsWindow* page_at(const KingdomsPageControl*, int32_t index) const {
        return window_by_id(g_pages[index].page);
    }

    KingdomsWindow* current_page(const KingdomsPageControl* control) const {
        return window_by_id(control->current_page);
    }

    void set_current_page(KingdomsPageControl* control, KingdomsWindow* page) const {
        control->current_page = id_of(page);
    }

    KingdomsWindow* as_window(KingdomsPageControl* control) const { return &control->window; }
};

// The button is a whole frame record, as the operations that receive it read
// one; the checks look at its window part.
KingdomsIWnd g_button_frame;
KingdomsWindow& g_button = win(g_button_frame);

KingdomsIWnd* KgAccess::create_button() const {
    g_button_frame = KingdomsIWnd{};
    enrol(g_button, 0x777);
    return &g_button_frame;
}

// Frame notify sources are frames of the record type the operation takes.
struct KgFrameAccess : KgAccess {
    KingdomsIWnd* notify_source(const KgNotify* notify) const {
        return reinterpret_cast<KingdomsIWnd*>(notify->source);
    }
};

// Slot bytes of a window slot: little-endian.
void slot_bytes(uint32_t value, uint8_t* out) {
    std::memcpy(out, &value, 4);
}

// Reference cases, generated: set zsktwrxxrp, 18 cases. Do not edit by hand.
enum DesktopRouteMessageBuffer : int8_t {
    desktop_route_message_desk,
    desktop_route_message_msg,
    desktop_route_message_wa,
    desktop_route_message_wb,
    desktop_route_message_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopRouteMessageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DesktopRouteMessageCase {
    const char* name{};
    DesktopRouteMessageRef self{};
    DesktopRouteMessageRef message{};
    DesktopRouteMessageRef desk_focus{};
    DesktopRouteMessageRef desk_capture{};
    DesktopRouteMessageRef desk_hover{};
    uint32_t msg_code{};
    uint32_t msg_key{};
    int32_t msg_x{};
    int32_t msg_y{};
    DesktopRouteMessageRef wa_table{};
    DesktopRouteMessageRef wb_table{};
    uint32_t table_focus_slot{};
    uint32_t table_enter_slot{};
    uint32_t table_leave_slot{};
    uint8_t result{};
    /// Index into desktop_route_message_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into desktop_route_message_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DesktopRouteMessageCase desktop_route_message_cases[] = {
    {"key down, focus does not take it",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {desktop_route_message_wa, 0},
     {-1, 0},
     {-1, 0},
     6u,
     406u,
     0,
     0,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     0u,
     0,
     0,
     0,
     1},
    {"key down, no focus",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     6u,
     406u,
     0,
     0,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     0u,
     0,
     0,
     1,
     0},
    {"key up, focus takes it",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {desktop_route_message_wa, 0},
     {-1, 0},
     {-1, 0},
     7u,
     406u,
     0,
     0,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     1u,
     0,
     0,
     1,
     1},
    {"key down skips the capture",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {-1, 0},
     {desktop_route_message_wb, 0},
     {-1, 0},
     6u,
     13u,
     0,
     0,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     0u,
     0,
     0,
     2,
     0},
    {"press taken by the capture",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {-1, 0},
     {desktop_route_message_wb, 0},
     {-1, 0},
     513u,
     0u,
     5,
     6,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     1u,
     0,
     0,
     2,
     1},
    {"move onto a new window",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {-1, 0},
     {-1, 0},
     {desktop_route_message_wb, 0},
     512u,
     0u,
     5,
     6,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     1u,
     0,
     1,
     3,
     4},
    {"move onto nothing",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {-1, 0},
     {-1, 0},
     {desktop_route_message_wb, 0},
     512u,
     0u,
     5,
     6,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     0u,
     1,
     2,
     7,
     2},
    {"move not taken keeps no hover",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {-1, 0},
     {-1, 0},
     {desktop_route_message_wa, 0},
     512u,
     0u,
     5,
     6,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     0u,
     3,
     0,
     9,
     2},
    {"move over the hover",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {-1, 0},
     {-1, 0},
     {desktop_route_message_wa, 0},
     512u,
     0u,
     5,
     6,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     1u,
     3,
     0,
     11,
     2},
    {"capture refuses, move goes on",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {-1, 0},
     {desktop_route_message_wb, 0},
     {-1, 0},
     512u,
     0u,
     5,
     6,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     1u,
     3,
     2,
     13,
     4},
    {"press gives the focus to the target",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     513u,
     0u,
     7,
     8,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     1u,
     5,
     0,
     17,
     4},
    {"press, target names another window",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     516u,
     0u,
     7,
     8,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     0u,
     5,
     0,
     21,
     4},
    {"press, target already focused",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {desktop_route_message_wb, 0},
     {-1, 0},
     {-1, 0},
     521u,
     0u,
     7,
     8,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     1u,
     5,
     0,
     25,
     3},
    {"press on the focus",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {desktop_route_message_wa, 0},
     {-1, 0},
     {-1, 0},
     514u,
     0u,
     7,
     8,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     1u,
     5,
     0,
     28,
     2},
    {"press, no focus target",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     513u,
     0u,
     7,
     8,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     1u,
     5,
     0,
     30,
     3},
    {"press on nothing",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     513u,
     0u,
     7,
     8,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     0u,
     5,
     0,
     33,
     1},
    {"wheel is not routed",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     522u,
     0u,
     7,
     8,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     0u,
     5,
     0,
     34,
     0},
    {"draw is not routed",
     {desktop_route_message_desk, 0},
     {desktop_route_message_msg, 0},
     {desktop_route_message_wa, 0},
     {-1, 0},
     {-1, 0},
     1u,
     0u,
     0,
     0,
     {desktop_route_message_table, 0},
     {desktop_route_message_table, 0},
     9805072u,
     8523280u,
     9531152u,
     0u,
     5,
     0,
     34,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DesktopRouteMessageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DesktopRouteMessageChange desktop_route_message_changes[] = {
    {desktop_route_message_desk, 25, 0x12},
    {desktop_route_message_desk, 25, 0x00},
    {desktop_route_message_desk, 27, 0x00},
    {desktop_route_message_desk, 25, 0x12},
    {desktop_route_message_desk, 27, 0x38},
};

enum DesktopRouteMessageCalled : uint8_t {
    desktop_route_message_calls_dispatch,
    desktop_route_message_calls_deepest,
    desktop_route_message_calls_window_at,
    desktop_route_message_calls_set_focus,
    desktop_route_message_calls_focus_target,
    desktop_route_message_calls_enter,
    desktop_route_message_calls_leave
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopRouteMessageCall {
    DesktopRouteMessageCalled called{};
    uint8_t argument_count{};
    DesktopRouteMessageRef arguments[3]{};
    DesktopRouteMessageRef result{};
};

inline constexpr DesktopRouteMessageCall desktop_route_message_calls[] = {
    {desktop_route_message_calls_dispatch,
     2,
     {{desktop_route_message_wa, 0}, {desktop_route_message_msg, 0}},
     {-1, 0}},
    {desktop_route_message_calls_dispatch,
     2,
     {{desktop_route_message_wa, 0}, {desktop_route_message_msg, 0}},
     {-1, 1}},
    {desktop_route_message_calls_dispatch,
     2,
     {{desktop_route_message_wb, 0}, {desktop_route_message_msg, 0}},
     {-1, 1}},
    {desktop_route_message_calls_deepest,
     3,
     {{desktop_route_message_desk, 0}, {-1, 5}, {-1, 6}},
     {desktop_route_message_wa, 0}},
    {desktop_route_message_calls_leave, 1, {{desktop_route_message_wb, 0}}, {-1, 0}},
    {desktop_route_message_calls_dispatch,
     2,
     {{desktop_route_message_wa, 0}, {desktop_route_message_msg, 0}},
     {-1, 1}},
    {desktop_route_message_calls_enter, 1, {{desktop_route_message_wa, 0}}, {-1, 0}},
    {desktop_route_message_calls_deepest,
     3,
     {{desktop_route_message_desk, 0}, {-1, 5}, {-1, 6}},
     {-1, 0}},
    {desktop_route_message_calls_leave, 1, {{desktop_route_message_wb, 0}}, {-1, 0}},
    {desktop_route_message_calls_deepest,
     3,
     {{desktop_route_message_desk, 0}, {-1, 5}, {-1, 6}},
     {desktop_route_message_wa, 0}},
    {desktop_route_message_calls_dispatch,
     2,
     {{desktop_route_message_wa, 0}, {desktop_route_message_msg, 0}},
     {-1, 0}},
    {desktop_route_message_calls_deepest,
     3,
     {{desktop_route_message_desk, 0}, {-1, 5}, {-1, 6}},
     {desktop_route_message_wa, 0}},
    {desktop_route_message_calls_dispatch,
     2,
     {{desktop_route_message_wa, 0}, {desktop_route_message_msg, 0}},
     {-1, 1}},
    {desktop_route_message_calls_dispatch,
     2,
     {{desktop_route_message_wb, 0}, {desktop_route_message_msg, 0}},
     {-1, 0}},
    {desktop_route_message_calls_deepest,
     3,
     {{desktop_route_message_desk, 0}, {-1, 5}, {-1, 6}},
     {desktop_route_message_wa, 0}},
    {desktop_route_message_calls_dispatch,
     2,
     {{desktop_route_message_wa, 0}, {desktop_route_message_msg, 0}},
     {-1, 1}},
    {desktop_route_message_calls_enter, 1, {{desktop_route_message_wa, 0}}, {-1, 0}},
    {desktop_route_message_calls_window_at,
     3,
     {{desktop_route_message_desk, 0}, {-1, 7}, {-1, 8}},
     {desktop_route_message_wa, 0}},
    {desktop_route_message_calls_focus_target,
     3,
     {{desktop_route_message_wa, 0}, {-1, 0}, {-1, 0}},
     {desktop_route_message_wa, 0}},
    {desktop_route_message_calls_set_focus,
     2,
     {{desktop_route_message_desk, 0}, {desktop_route_message_wa, 0}},
     {-1, 0}},
    {desktop_route_message_calls_dispatch,
     2,
     {{desktop_route_message_wa, 0}, {desktop_route_message_msg, 0}},
     {-1, 1}},
    {desktop_route_message_calls_window_at,
     3,
     {{desktop_route_message_desk, 0}, {-1, 7}, {-1, 8}},
     {desktop_route_message_wa, 0}},
    {desktop_route_message_calls_focus_target,
     3,
     {{desktop_route_message_wa, 0}, {-1, 0}, {-1, 0}},
     {desktop_route_message_wb, 0}},
    {desktop_route_message_calls_set_focus,
     2,
     {{desktop_route_message_desk, 0}, {desktop_route_message_wb, 0}},
     {-1, 0}},
    {desktop_route_message_calls_dispatch,
     2,
     {{desktop_route_message_wa, 0}, {desktop_route_message_msg, 0}},
     {-1, 0}},
    {desktop_route_message_calls_window_at,
     3,
     {{desktop_route_message_desk, 0}, {-1, 7}, {-1, 8}},
     {desktop_route_message_wa, 0}},
    {desktop_route_message_calls_focus_target,
     3,
     {{desktop_route_message_wa, 0}, {-1, 0}, {-1, 0}},
     {desktop_route_message_wb, 0}},
    {desktop_route_message_calls_dispatch,
     2,
     {{desktop_route_message_wa, 0}, {desktop_route_message_msg, 0}},
     {-1, 1}},
    {desktop_route_message_calls_window_at,
     3,
     {{desktop_route_message_desk, 0}, {-1, 7}, {-1, 8}},
     {desktop_route_message_wa, 0}},
    {desktop_route_message_calls_dispatch,
     2,
     {{desktop_route_message_wa, 0}, {desktop_route_message_msg, 0}},
     {-1, 1}},
    {desktop_route_message_calls_window_at,
     3,
     {{desktop_route_message_desk, 0}, {-1, 7}, {-1, 8}},
     {desktop_route_message_wa, 0}},
    {desktop_route_message_calls_focus_target,
     3,
     {{desktop_route_message_wa, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {desktop_route_message_calls_dispatch,
     2,
     {{desktop_route_message_wa, 0}, {desktop_route_message_msg, 0}},
     {-1, 1}},
    {desktop_route_message_calls_window_at,
     3,
     {{desktop_route_message_desk, 0}, {-1, 7}, {-1, 8}},
     {-1, 0}},
};

// End of reference cases zsktwrxxrp.
// Reference cases, generated: set jwqynktzjj, 5 cases. Do not edit by hand.
enum DesktopSetFocusBuffer : int8_t {
    desktop_set_focus_desk,
    desktop_set_focus_wa,
    desktop_set_focus_wb
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopSetFocusRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DesktopSetFocusCase {
    const char* name{};
    DesktopSetFocusRef self{};
    DesktopSetFocusRef window{};
    DesktopSetFocusRef desk_focus{};
    DesktopSetFocusRef desk_capture{};
    DesktopSetFocusRef desk_hover{};
    /// Index into desktop_set_focus_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into desktop_set_focus_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DesktopSetFocusCase desktop_set_focus_cases[] = {
    {"focus to a window",
     {desktop_set_focus_desk, 0},
     {desktop_set_focus_wa, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     2,
     0,
     1},
    {"focus moves",
     {desktop_set_focus_desk, 0},
     {desktop_set_focus_wa, 0},
     {desktop_set_focus_wb, 0},
     {-1, 0},
     {-1, 0},
     2,
     1,
     1,
     2},
    {"focus cleared",
     {desktop_set_focus_desk, 0},
     {-1, 0},
     {desktop_set_focus_wb, 0},
     {-1, 0},
     {-1, 0},
     3,
     2,
     3,
     1},
    {"focus already there",
     {desktop_set_focus_desk, 0},
     {desktop_set_focus_wa, 0},
     {desktop_set_focus_wa, 0},
     {-1, 0},
     {-1, 0},
     5,
     0,
     4,
     0},
    {"nothing to nothing",
     {desktop_set_focus_desk, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     5,
     0,
     4,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DesktopSetFocusChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DesktopSetFocusChange desktop_set_focus_changes[] = {
    {desktop_set_focus_desk, 17, 0x11},
    {desktop_set_focus_desk, 19, 0x38},
    {desktop_set_focus_desk, 17, 0x11},
    {desktop_set_focus_desk, 17, 0x00},
    {desktop_set_focus_desk, 19, 0x00},
};

enum DesktopSetFocusCalled : uint8_t { desktop_set_focus_calls_dispatch };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopSetFocusCall {
    DesktopSetFocusCalled called{};
    uint8_t argument_count{};
    DesktopSetFocusRef arguments[2]{};
    DesktopSetFocusRef result{};
};

inline constexpr DesktopSetFocusCall desktop_set_focus_calls[] = {
    {desktop_set_focus_calls_dispatch, 2, {{desktop_set_focus_wa, 0}, {-2, 0}}, {-1, 1}},
    {desktop_set_focus_calls_dispatch, 2, {{desktop_set_focus_wb, 0}, {-2, 0}}, {-1, 1}},
    {desktop_set_focus_calls_dispatch, 2, {{desktop_set_focus_wa, 0}, {-2, 0}}, {-1, 1}},
    {desktop_set_focus_calls_dispatch, 2, {{desktop_set_focus_wb, 0}, {-2, 0}}, {-1, 1}},
};

// End of reference cases jwqynktzjj.
// Reference cases, generated: set wrkymmgkzq, 9 cases. Do not edit by hand.
enum PanelFocusTargetBuffer : int8_t {
    panel_focus_target_panel,
    panel_focus_target_kids,
    panel_focus_target_first,
    panel_focus_target_second,
    panel_focus_target_third,
    panel_focus_target_table,
    panel_focus_target_other
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PanelFocusTargetRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PanelFocusTargetCase {
    const char* name{};
    PanelFocusTargetRef self{};
    PanelFocusTargetRef from{};
    uint32_t backwards{};
    PanelFocusTargetRef panel_begin{};
    PanelFocusTargetRef panel_end{};
    PanelFocusTargetRef kids_items[3]{};
    PanelFocusTargetRef first_table{};
    PanelFocusTargetRef second_table{};
    PanelFocusTargetRef third_table{};
    uint32_t table_focus_slot{};
    PanelFocusTargetRef result{};
    /// Index into panel_focus_target_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PanelFocusTargetCase panel_focus_target_cases[] = {
    {"forwards after the first child",
     {panel_focus_target_panel, 0},
     {panel_focus_target_first, 0},
     0u,
     {panel_focus_target_kids, 0},
     {panel_focus_target_kids, 12},
     {{panel_focus_target_first, 0}, {panel_focus_target_second, 0}, {panel_focus_target_third, 0}},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     9805072u,
     {panel_focus_target_third, 0},
     0,
     2},
    {"forwards wraps to the first",
     {panel_focus_target_panel, 0},
     {panel_focus_target_third, 0},
     0u,
     {panel_focus_target_kids, 0},
     {panel_focus_target_kids, 12},
     {{panel_focus_target_first, 0}, {panel_focus_target_second, 0}, {panel_focus_target_third, 0}},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     9805072u,
     {panel_focus_target_first, 0},
     2,
     1},
    {"backwards before the second",
     {panel_focus_target_panel, 0},
     {panel_focus_target_second, 0},
     1u,
     {panel_focus_target_kids, 0},
     {panel_focus_target_kids, 12},
     {{panel_focus_target_first, 0}, {panel_focus_target_second, 0}, {panel_focus_target_third, 0}},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     9805072u,
     {panel_focus_target_first, 0},
     3,
     1},
    {"backwards wraps to the last",
     {panel_focus_target_panel, 0},
     {panel_focus_target_first, 0},
     1u,
     {panel_focus_target_kids, 0},
     {panel_focus_target_kids, 12},
     {{panel_focus_target_first, 0}, {panel_focus_target_second, 0}, {panel_focus_target_third, 0}},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     9805072u,
     {panel_focus_target_second, 0},
     4,
     2},
    {"not a child, forwards from the first",
     {panel_focus_target_panel, 0},
     {panel_focus_target_other, 0},
     0u,
     {panel_focus_target_kids, 0},
     {panel_focus_target_kids, 12},
     {{panel_focus_target_first, 0}, {panel_focus_target_second, 0}, {panel_focus_target_third, 0}},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     9805072u,
     {panel_focus_target_first, 0},
     6,
     1},
    {"not a child, backwards from the last",
     {panel_focus_target_panel, 0},
     {-1, 0},
     1u,
     {panel_focus_target_kids, 0},
     {panel_focus_target_kids, 12},
     {{panel_focus_target_first, 0}, {panel_focus_target_second, 0}, {panel_focus_target_third, 0}},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     9805072u,
     {panel_focus_target_first, 0},
     7,
     3},
    {"nobody takes it, forwards",
     {panel_focus_target_panel, 0},
     {panel_focus_target_second, 0},
     0u,
     {panel_focus_target_kids, 0},
     {panel_focus_target_kids, 12},
     {{panel_focus_target_first, 0}, {panel_focus_target_second, 0}, {panel_focus_target_third, 0}},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     9805072u,
     {panel_focus_target_other, 0},
     10,
     4},
    {"nobody takes it, backwards",
     {panel_focus_target_panel, 0},
     {panel_focus_target_second, 0},
     1u,
     {panel_focus_target_kids, 0},
     {panel_focus_target_kids, 12},
     {{panel_focus_target_first, 0}, {panel_focus_target_second, 0}, {panel_focus_target_third, 0}},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     9805072u,
     {panel_focus_target_other, 0},
     14,
     4},
    {"no children",
     {panel_focus_target_panel, 0},
     {panel_focus_target_first, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {{panel_focus_target_first, 0}, {panel_focus_target_second, 0}, {panel_focus_target_third, 0}},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     {panel_focus_target_table, 0},
     9805072u,
     {panel_focus_target_other, 0},
     18,
     1},
};

enum PanelFocusTargetCalled : uint8_t {
    panel_focus_target_calls_child_focus,
    panel_focus_target_calls_fallback
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PanelFocusTargetCall {
    PanelFocusTargetCalled called{};
    uint8_t argument_count{};
    PanelFocusTargetRef arguments[3]{};
    PanelFocusTargetRef result{};
};

inline constexpr PanelFocusTargetCall panel_focus_target_calls[] = {
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_second, 0}, {panel_focus_target_panel, 0}, {-1, 0}},
     {-1, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_third, 0}, {panel_focus_target_panel, 0}, {-1, 0}},
     {panel_focus_target_third, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_first, 0}, {panel_focus_target_panel, 0}, {-1, 0}},
     {panel_focus_target_first, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_first, 0}, {panel_focus_target_panel, 0}, {-1, 1}},
     {panel_focus_target_first, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_third, 0}, {panel_focus_target_panel, 0}, {-1, 1}},
     {-1, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_second, 0}, {panel_focus_target_panel, 0}, {-1, 1}},
     {panel_focus_target_second, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_first, 0}, {panel_focus_target_panel, 0}, {-1, 0}},
     {panel_focus_target_first, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_third, 0}, {panel_focus_target_panel, 0}, {-1, 1}},
     {-1, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_second, 0}, {panel_focus_target_panel, 0}, {-1, 1}},
     {-1, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_first, 0}, {panel_focus_target_panel, 0}, {-1, 1}},
     {panel_focus_target_first, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_third, 0}, {panel_focus_target_panel, 0}, {-1, 0}},
     {-1, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_first, 0}, {panel_focus_target_panel, 0}, {-1, 0}},
     {-1, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_second, 0}, {panel_focus_target_panel, 0}, {-1, 0}},
     {-1, 0}},
    {panel_focus_target_calls_fallback,
     3,
     {{panel_focus_target_panel, 0}, {panel_focus_target_second, 0}, {-1, 0}},
     {panel_focus_target_other, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_first, 0}, {panel_focus_target_panel, 0}, {-1, 1}},
     {-1, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_third, 0}, {panel_focus_target_panel, 0}, {-1, 1}},
     {-1, 0}},
    {panel_focus_target_calls_child_focus,
     3,
     {{panel_focus_target_second, 0}, {panel_focus_target_panel, 0}, {-1, 1}},
     {-1, 0}},
    {panel_focus_target_calls_fallback,
     3,
     {{panel_focus_target_panel, 0}, {panel_focus_target_second, 0}, {-1, 1}},
     {panel_focus_target_other, 0}},
    {panel_focus_target_calls_fallback,
     3,
     {{panel_focus_target_panel, 0}, {panel_focus_target_first, 0}, {-1, 0}},
     {panel_focus_target_other, 0}},
};

// End of reference cases wrkymmgkzq.
// Reference cases, generated: set pwvqmjtysm, 4 cases. Do not edit by hand.
enum DesktopDestroyOwnedBuffer : int8_t {
    desktop_destroy_owned_desk,
    desktop_destroy_owned_tops,
    desktop_destroy_owned_wa,
    desktop_destroy_owned_wb,
    desktop_destroy_owned_wc,
    desktop_destroy_owned_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopDestroyOwnedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DesktopDestroyOwnedCase {
    const char* name{};
    DesktopDestroyOwnedRef self{};
    DesktopDestroyOwnedRef desk_begin{};
    DesktopDestroyOwnedRef desk_end{};
    DesktopDestroyOwnedRef tops_items[3]{};
    DesktopDestroyOwnedRef wa_table{};
    uint8_t wa_owned{};
    DesktopDestroyOwnedRef wb_table{};
    uint8_t wb_owned{};
    DesktopDestroyOwnedRef wc_table{};
    uint8_t wc_owned{};
    uint32_t table_destroy_slot{};
    /// Index into desktop_destroy_owned_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into desktop_destroy_owned_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DesktopDestroyOwnedCase desktop_destroy_owned_cases[] = {
    {"the last window is owned",
     {desktop_destroy_owned_desk, 0},
     {desktop_destroy_owned_tops, 0},
     {desktop_destroy_owned_tops, 12},
     {{desktop_destroy_owned_wa, 0}, {desktop_destroy_owned_wb, 0}, {desktop_destroy_owned_wc, 0}},
     {desktop_destroy_owned_table, 0},
     0u,
     {desktop_destroy_owned_table, 0},
     0u,
     {desktop_destroy_owned_table, 0},
     1u,
     8523280u,
     0,
     1,
     0,
     4},
    {"no window is owned",
     {desktop_destroy_owned_desk, 0},
     {desktop_destroy_owned_tops, 0},
     {desktop_destroy_owned_tops, 12},
     {{desktop_destroy_owned_wa, 0}, {desktop_destroy_owned_wb, 0}, {desktop_destroy_owned_wc, 0}},
     {desktop_destroy_owned_table, 0},
     0u,
     {desktop_destroy_owned_table, 0},
     0u,
     {desktop_destroy_owned_table, 0},
     0u,
     8523280u,
     1,
     0,
     4,
     3},
    {"one window, owned",
     {desktop_destroy_owned_desk, 0},
     {desktop_destroy_owned_tops, 0},
     {desktop_destroy_owned_tops, 4},
     {{desktop_destroy_owned_wa, 0}, {desktop_destroy_owned_wb, 0}, {desktop_destroy_owned_wc, 0}},
     {desktop_destroy_owned_table, 0},
     1u,
     {desktop_destroy_owned_table, 0},
     0u,
     {desktop_destroy_owned_table, 0},
     0u,
     8523280u,
     1,
     1,
     7,
     2},
    {"two windows, the second owned",
     {desktop_destroy_owned_desk, 0},
     {desktop_destroy_owned_tops, 0},
     {desktop_destroy_owned_tops, 8},
     {{desktop_destroy_owned_wa, 0}, {desktop_destroy_owned_wb, 0}, {desktop_destroy_owned_wc, 0}},
     {desktop_destroy_owned_table, 0},
     0u,
     {desktop_destroy_owned_table, 0},
     1u,
     {desktop_destroy_owned_table, 0},
     0u,
     8523280u,
     2,
     1,
     9,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DesktopDestroyOwnedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DesktopDestroyOwnedChange desktop_destroy_owned_changes[] = {
    {desktop_destroy_owned_desk, 36, 0x08},
    {desktop_destroy_owned_desk, 36, 0x00},
    {desktop_destroy_owned_desk, 36, 0x04},
};

enum DesktopDestroyOwnedCalled : uint8_t {
    desktop_destroy_owned_calls_teardown,
    desktop_destroy_owned_calls_delete_window,
    desktop_destroy_owned_calls_clean_children
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopDestroyOwnedCall {
    DesktopDestroyOwnedCalled called{};
    uint8_t argument_count{};
    DesktopDestroyOwnedRef arguments[2]{};
    DesktopDestroyOwnedRef result{};
};

inline constexpr DesktopDestroyOwnedCall desktop_destroy_owned_calls[] = {
    {desktop_destroy_owned_calls_teardown, 1, {{desktop_destroy_owned_wc, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_delete_window,
     2,
     {{desktop_destroy_owned_wc, 0}, {-1, 1}},
     {-1, 0}},
    {desktop_destroy_owned_calls_clean_children, 1, {{desktop_destroy_owned_wa, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_clean_children, 1, {{desktop_destroy_owned_wb, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_clean_children, 1, {{desktop_destroy_owned_wa, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_clean_children, 1, {{desktop_destroy_owned_wb, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_clean_children, 1, {{desktop_destroy_owned_wc, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_teardown, 1, {{desktop_destroy_owned_wa, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_delete_window,
     2,
     {{desktop_destroy_owned_wa, 0}, {-1, 1}},
     {-1, 0}},
    {desktop_destroy_owned_calls_teardown, 1, {{desktop_destroy_owned_wb, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_delete_window,
     2,
     {{desktop_destroy_owned_wb, 0}, {-1, 1}},
     {-1, 0}},
    {desktop_destroy_owned_calls_clean_children, 1, {{desktop_destroy_owned_wa, 0}}, {-1, 0}},
};
// End of reference cases pwvqmjtysm.

// ---------------------------------------------------------------------------
// Routing, against the reference cases

// The address each window had where the routing cases were recorded, so the
// desktop's slot bytes compare with the recorded changes.
constexpr uint32_t k_route_wa = 0x38001200;
constexpr uint32_t k_route_wb = 0x38001300;
// The one desktop window the hit tests ask. The recorded cases answer the
// desktop's whole hit test; here that window answers it.
constexpr uint32_t k_route_top = 0x9000;

uint32_t route_slot(const DesktopRouteMessageRef& ref) {
    if (ref.buffer == desktop_route_message_wa) {
        return k_route_wa;
    }
    if (ref.buffer == desktop_route_message_wb) {
        return k_route_wb;
    }
    return 0;
}

// True for the events the recorded calls show: the routed message's
// dispatches, hit tests, focus targets, the hover calls and focus changes.
bool route_event(const Event& event) {
    switch (event.kind) {
    case Ev::dispatch:
        return event.b > 0;
    case Ev::hit:
    case Ev::child_hit:
    case Ev::focus_target:
    case Ev::enter:
    case Ev::leave:
    case Ev::focus_store:
        return true;
    default:
        return false;
    }
}

void test_reference_route(const KgAccess& access) {
    for (const DesktopRouteMessageCase& c : desktop_route_message_cases) {
        forget_nodes();
        clear_log();
        clear_answers();
        // Neither window has a name or an area: the game still gives a click
        // focus to such a window.
        KingdomsWindow wa{};
        KingdomsWindow wb{};
        KingdomsWindow top{};
        enrol(wa, k_route_wa);
        enrol(wb, k_route_wb);
        enrol(top, k_route_top);
        KgDesktop desk{};
        desk.focus = route_slot(c.desk_focus);
        desk.capture = route_slot(c.desk_capture);
        desk.hover = route_slot(c.desk_hover);
        const uint32_t tops[] = {k_route_top};
        set_tops(desk, tops, 1);
        for (uint32_t k = 0; k < c.call_count; ++k) {
            const DesktopRouteMessageCall& call = desktop_route_message_calls[c.first_call + k];
            switch (call.called) {
            case desktop_route_message_calls_dispatch:
                push_answer(answer_dispatch, static_cast<uint32_t>(call.result.offset));
                break;
            case desktop_route_message_calls_deepest:
                push_answer(answer_hit, route_slot(call.result));
                break;
            case desktop_route_message_calls_window_at:
                push_answer(answer_child_hit, route_slot(call.result));
                break;
            case desktop_route_message_calls_focus_target:
                push_answer(answer_focus, route_slot(call.result));
                break;
            default:
                break;
            }
        }
        KgMessage msg;
        msg.code = static_cast<int32_t>(c.msg_code);
        msg.key = static_cast<int32_t>(c.msg_key);
        msg.x = c.msg_x;
        msg.y = c.msg_y;
        g_routed = &msg;
        g_desk = &desk;
        uint8_t before[sizeof desk];
        std::memcpy(before, &desk, sizeof desk);
        const bool got = ops::desktop_route(&desk, &msg, game_codes(), access);
        check(got == (c.result != 0), c.name);
        int32_t at = 0;
        uint32_t focus_given = 0;
        for (uint32_t k = 0; k < c.call_count; ++k) {
            const DesktopRouteMessageCall& call = desktop_route_message_calls[c.first_call + k];
            while (at < g_log_count && !route_event(g_log[at])) {
                ++at;
            }
            if (at >= g_log_count) {
                check(false, c.name);
                break;
            }
            const Event event = g_log[at++];
            switch (call.called) {
            case desktop_route_message_calls_dispatch:
                check(
                    event.kind == Ev::dispatch && event.a == route_slot(call.arguments[0]) &&
                        event.b == msg.code,
                    c.name
                );
                break;
            case desktop_route_message_calls_deepest:
                check(
                    event.kind == Ev::hit && event.a == k_route_top &&
                        event.b == call.arguments[1].offset && event.c == call.arguments[2].offset,
                    c.name
                );
                break;
            case desktop_route_message_calls_window_at:
                check(
                    event.kind == Ev::child_hit && event.a == k_route_top &&
                        event.b == call.arguments[1].offset && event.c == call.arguments[2].offset,
                    c.name
                );
                break;
            case desktop_route_message_calls_set_focus:
                focus_given = route_slot(call.arguments[1]);
                check(event.kind == Ev::focus_store && event.a == focus_given, c.name);
                break;
            case desktop_route_message_calls_focus_target:
                check(
                    event.kind == Ev::focus_target && event.a == route_slot(call.arguments[0]) &&
                        event.b == 0 && event.c == call.arguments[2].offset,
                    c.name
                );
                break;
            case desktop_route_message_calls_enter:
                check(event.kind == Ev::enter && event.a == route_slot(call.arguments[0]), c.name);
                break;
            case desktop_route_message_calls_leave:
                check(event.kind == Ev::leave && event.a == route_slot(call.arguments[0]), c.name);
                break;
            }
        }
        while (at < g_log_count && !route_event(g_log[at])) {
            ++at;
        }
        check(at == g_log_count, c.name);
        // The capture and the hover hold the recorded bytes. The focus slot
        // changes only through the focus change, which the cases answer.
        uint8_t want[sizeof desk];
        std::memcpy(want, before, sizeof desk);
        for (uint32_t k = 0; k < c.change_count; ++k) {
            const DesktopRouteMessageChange& change =
                desktop_route_message_changes[c.first_change + k];
            if (change.buffer == desktop_route_message_desk) {
                want[change.offset] = change.value;
            }
        }
        if (focus_given != 0) {
            slot_bytes(focus_given, want + offsetof(KgDesktop, focus));
        }
        check(std::memcmp(want, &desk, sizeof desk) == 0, c.name);
        g_routed = nullptr;
        g_desk = nullptr;
    }
}

// The address each window had where the focus cases were recorded.
constexpr uint32_t k_focus_wa = 0x38001100;
constexpr uint32_t k_focus_wb = 0x38001200;

uint32_t focus_slot(const DesktopSetFocusRef& ref) {
    if (ref.buffer == desktop_set_focus_wa) {
        return k_focus_wa;
    }
    if (ref.buffer == desktop_set_focus_wb) {
        return k_focus_wb;
    }
    return 0;
}

void test_reference_set_focus(const KgAccess& access) {
    for (const DesktopSetFocusCase& c : desktop_set_focus_cases) {
        forget_nodes();
        clear_log();
        KingdomsWindow wa{};
        KingdomsWindow wb{};
        enrol(wa, k_focus_wa);
        enrol(wb, k_focus_wb);
        KgDesktop desk{};
        desk.focus = focus_slot(c.desk_focus);
        uint8_t want[sizeof desk];
        std::memcpy(want, &desk, sizeof desk);
        for (uint32_t k = 0; k < c.change_count; ++k) {
            const DesktopSetFocusChange& change = desktop_set_focus_changes[c.first_change + k];
            want[change.offset] = change.value;
        }
        const uint32_t old = desk.focus;
        ops::desktop_set_focus(&desk, window_by_id(focus_slot(c.window)), game_codes(), access);
        check(count_of(Ev::dispatch) == static_cast<int32_t>(c.call_count), c.name);
        int32_t at = 0;
        for (uint32_t k = 0; k < c.call_count; ++k) {
            const DesktopSetFocusCall& call = desktop_set_focus_calls[c.first_call + k];
            while (at < g_log_count && g_log[at].kind != Ev::dispatch) {
                ++at;
            }
            if (at >= g_log_count) {
                check(false, c.name);
                break;
            }
            const Event event = g_log[at++];
            // The recorded log of each call's message: 5 to the old window, 4 to the new.
            const int32_t code = event.a == old ? 5 : 4;
            check(event.a == focus_slot(call.arguments[0]) && event.b == -code, c.name);
        }
        check(std::memcmp(want, &desk, sizeof desk) == 0, c.name);
    }
}

// Slots of the panel's records.
constexpr uint32_t k_panel = 0x100;
constexpr uint32_t k_panel_kids[] = {0x101, 0x102, 0x103};
constexpr uint32_t k_panel_other = 0x104;
constexpr uint32_t k_panel_parent = 0x105;

uint32_t panel_slot(const PanelFocusTargetRef& ref) {
    switch (ref.buffer) {
    case panel_focus_target_panel:
        return k_panel;
    case panel_focus_target_first:
        return k_panel_kids[0];
    case panel_focus_target_second:
        return k_panel_kids[1];
    case panel_focus_target_third:
        return k_panel_kids[2];
    case panel_focus_target_other:
        return k_panel_other;
    default:
        return 0;
    }
}

void test_reference_panel_focus(const KgAccess& access) {
    for (const PanelFocusTargetCase& c : panel_focus_target_cases) {
        forget_nodes();
        clear_log();
        clear_answers();
        KingdomsWindow panel{};
        KingdomsWindow kids[3]{};
        KingdomsWindow other{};
        KingdomsWindow parent{};
        enrol(panel, k_panel);
        enrol(other, k_panel_other);
        enrol(parent, k_panel_parent);
        parent.enabled = 1;
        // Shown but not focusable: the default target asks the parent.
        panel.enabled = 1;
        panel.hittable = 0;
        adopt(panel, parent);
        for (int32_t i = 0; i < 3; ++i) {
            enrol(kids[i], k_panel_kids[i]);
            if (c.panel_begin.buffer == panel_focus_target_kids) {
                adopt(kids[i], panel);
            }
        }
        for (uint32_t k = 0; k < c.call_count; ++k) {
            const PanelFocusTargetCall& call = panel_focus_target_calls[c.first_call + k];
            push_answer(answer_focus, panel_slot(call.result));
        }
        KingdomsWindow* from = window_by_id(panel_slot(c.from));
        KingdomsWindow* got = ops::panel_focus_target(
            &panel, from, c.backwards != 0, ops::ParentAsk::forwards, access
        );
        check(id_of(got) == panel_slot(c.result), c.name);
        check(count_of(Ev::focus_target) == static_cast<int32_t>(c.call_count), c.name);
        int32_t at = 0;
        for (uint32_t k = 0; k < c.call_count; ++k) {
            const PanelFocusTargetCall& call = panel_focus_target_calls[c.first_call + k];
            while (at < g_log_count && g_log[at].kind != Ev::focus_target) {
                ++at;
            }
            if (at >= g_log_count) {
                check(false, c.name);
                break;
            }
            const Event event = g_log[at++];
            if (call.called == panel_focus_target_calls_child_focus) {
                check(
                    event.a == panel_slot(call.arguments[0]) &&
                        static_cast<uint32_t>(event.b) == k_panel &&
                        event.c == call.arguments[2].offset,
                    c.name
                );
            } else {
                // The default target the panel falls back on asks the parent
                // forwards, whatever the direction it was asked in.
                check(
                    call.arguments[1].buffer == c.from.buffer && event.a == k_panel_parent &&
                        static_cast<uint32_t>(event.b) == k_panel && event.c == 0,
                    c.name
                );
            }
        }
    }
}

// Slots of the owned-window cases.
constexpr uint32_t k_owned_tops[] = {0x201, 0x202, 0x203};

uint32_t owned_slot(const DesktopDestroyOwnedRef& ref) {
    switch (ref.buffer) {
    case desktop_destroy_owned_wa:
        return k_owned_tops[0];
    case desktop_destroy_owned_wb:
        return k_owned_tops[1];
    case desktop_destroy_owned_wc:
        return k_owned_tops[2];
    default:
        return 0;
    }
}

void test_reference_destroy_owned(const KgAccess& access) {
    for (const DesktopDestroyOwnedCase& c : desktop_destroy_owned_cases) {
        forget_nodes();
        clear_log();
        KingdomsWindow tops[3]{};
        const uint8_t owned[] = {c.wa_owned, c.wb_owned, c.wc_owned};
        for (int32_t i = 0; i < 3; ++i) {
            enrol(tops[i], k_owned_tops[i]);
            tops[i].close = owned[i];
        }
        KgDesktop desk{};
        set_tops(desk, k_owned_tops, static_cast<int32_t>(c.desk_end.offset / 4));
        g_desk = &desk;
        ops::desktop_destroy_owned(&desk, access);
        g_desk = nullptr;
        // The recorded changes are the end slot the answered teardown wrote;
        // here the teardown takes the window off the list the same way.
        for (uint32_t k = 0; k < c.change_count; ++k) {
            const DesktopDestroyOwnedChange& change =
                desktop_destroy_owned_changes[c.first_change + k];
            check(
                change.buffer == desktop_destroy_owned_desk &&
                    change.offset >= offsetof(KgDesktop, windows_end) &&
                    change.offset < offsetof(KgDesktop, windows_end) + 4,
                c.name
            );
        }
        // Each recorded clean of a window's children is the first time its
        // children are asked for.
        Event seen[32];
        int32_t seen_count = 0;
        uint32_t last_asked = 0;
        for (int32_t i = 0; i < g_log_count && seen_count < 32; ++i) {
            const Event& event = g_log[i];
            if (event.kind == Ev::children_asked) {
                if (event.a != last_asked) {
                    seen[seen_count++] = event;
                }
                last_asked = event.a;
                continue;
            }
            last_asked = 0;
            if (event.kind == Ev::teardown || event.kind == Ev::destroy_slot) {
                seen[seen_count++] = event;
            }
        }
        check(seen_count == static_cast<int32_t>(c.call_count), c.name);
        for (uint32_t k = 0; k < c.call_count && static_cast<int32_t>(k) < seen_count; ++k) {
            const DesktopDestroyOwnedCall& call = desktop_destroy_owned_calls[c.first_call + k];
            const Event& event = seen[k];
            const uint32_t slot = owned_slot(call.arguments[0]);
            switch (call.called) {
            case desktop_destroy_owned_calls_teardown:
                check(event.kind == Ev::teardown && event.a == slot, c.name);
                break;
            case desktop_destroy_owned_calls_delete_window:
                check(
                    event.kind == Ev::destroy_slot && event.a == slot &&
                        event.b == call.arguments[1].offset,
                    c.name
                );
                break;
            case desktop_destroy_owned_calls_clean_children:
                check(event.kind == Ev::children_asked && event.a == slot, c.name);
                break;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// The rest, with the values the shared bodies give

void test_desktop_walks(const KgAccess& access) {
    forget_nodes();
    KingdomsWindow a{};
    KingdomsWindow b{};
    KingdomsWindow c{};
    KingdomsWindow found{};
    enrol(a, 0x11);
    enrol(b, 0x12);
    enrol(c, 0x13);
    enrol(found, 0x14);
    KgDesktop desk{};
    const uint32_t ids[] = {0x11, 0x12, 0x13};
    g_desk = &desk;

    set_tops(desk, ids, 3);
    clear_log();
    ops::desktop_draw(&desk, game_codes(), access);
    check(count_of(Ev::dispatch) == 3, "draw reaches every window");
    check(g_log[0].a == 0x11 && g_log[0].b == -1, "draw sends code 1 to the first window");
    check(g_log[2].a == 0x13 && g_log[2].b == -1, "draw ends with the last window");

    set_tops(desk, ids, 3);
    clear_log();
    ops::desktop_pulse(&desk, access);
    check(count_of(Ev::pulse) == 3 && g_log[1].a == 0x12, "pulse walks every window in order");

    set_tops(desk, ids, 3);
    clear_log();
    ops::desktop_tick(&desk, access);
    check(count_of(Ev::tick) == 3 && g_log[2].a == 0x13, "tick walks every window in order");

    // A window that leaves while the desktop is walked is not visited.
    g_drop_when[0] = 0x11;
    g_drop_when[1] = 0x13;
    set_tops(desk, ids, 3);
    clear_log();
    ops::desktop_tick(&desk, access);
    check(count_of(Ev::tick) == 2, "tick reads the window count on every pass");
    set_tops(desk, ids, 3);
    clear_log();
    ops::desktop_pulse(&desk, access);
    check(count_of(Ev::pulse) == 2, "pulse reads the window count on every pass");
    set_tops(desk, ids, 3);
    clear_log();
    ops::desktop_draw(&desk, game_codes(), access);
    check(count_of(Ev::dispatch) == 2, "draw reads the window count on every pass");
    set_tops(desk, ids, 3);
    clear_log();
    clear_answers();
    (void)ops::deepest_window_at(&desk, 1, 2, access);
    check(count_of(Ev::hit) == 2, "the deepest hit reads the window count on every pass");
    set_tops(desk, ids, 3);
    clear_log();
    clear_answers();
    (void)ops::desktop_window_at(&desk, 1, 2, access);
    check(count_of(Ev::child_hit) == 2, "the window at a point reads the count on every pass");
    g_drop_when[0] = 0;
    g_drop_when[1] = 0;

    // A later window that hits wins; a later miss keeps the earlier hit.
    set_tops(desk, ids, 3);
    clear_log();
    clear_answers();
    push_answer(answer_hit, 0x14);
    push_answer(answer_hit, 0);
    push_answer(answer_hit, 0);
    check(id_of(ops::deepest_window_at(&desk, 3, 4, access)) == 0x14, "a later miss keeps the hit");
    check(g_log[0].b == 3 && g_log[0].c == 4, "the hit test is asked at the point");
    clear_answers();
    push_answer(answer_hit, 0x14);
    push_answer(answer_hit, 0x12);
    push_answer(answer_hit, 0);
    check(id_of(ops::deepest_window_at(&desk, 3, 4, access)) == 0x12, "a later hit wins");
    clear_answers();
    push_answer(answer_child_hit, 0);
    push_answer(answer_child_hit, 0x14);
    push_answer(answer_child_hit, 0);
    check(id_of(ops::desktop_window_at(&desk, 3, 4, access)) == 0x14, "the child-at hit is kept");
    clear_answers();
    push_answer(answer_child_hit, 0x13);
    push_answer(answer_child_hit, 0);
    push_answer(answer_child_hit, 0x11);
    check(id_of(ops::desktop_window_at(&desk, 3, 4, access)) == 0x11, "a later child-at hit wins");
    clear_answers();
    check(ops::desktop_window_at(&desk, 3, 4, access) == nullptr, "no hit is null");

    ops::desktop_set_capture(&desk, &b, access);
    check(desk.capture == 0x12, "the capture is stored");
    ops::desktop_set_capture(&desk, static_cast<KingdomsWindow*>(nullptr), access);
    check(desk.capture == 0, "the capture is cleared");

    // Keys reach only the focus.
    desk.focus = 0x12;
    KgMessage key;
    key.code = 6;
    g_routed = &key;
    clear_log();
    clear_answers();
    push_answer(answer_dispatch, 1);
    check(ops::desktop_key_to_focus(&desk, &key, access), "the focus takes the key");
    check(g_log_count == 1 && g_log[0].a == 0x12, "the key goes to the focus");
    desk.focus = 0;
    check(!ops::desktop_key_to_focus(&desk, &key, access), "no focus takes no key");
    g_routed = nullptr;
    g_desk = nullptr;
}

void test_owned_children(const KgAccess& access) {
    forget_nodes();
    KingdomsWindow root{};
    KingdomsWindow kids[3]{};
    KingdomsWindow grand{};
    enrol(root, 0x31);
    for (int32_t i = 0; i < 3; ++i) {
        enrol(kids[i], 0x32 + static_cast<uint32_t>(i));
        adopt(kids[i], root);
    }
    enrol(grand, 0x40);
    adopt(grand, kids[2]);
    kids[0].close = 1;
    kids[1].close = 0;
    kids[2].close = 1;
    grand.close = 1;
    clear_log();
    ops::destroy_owned_children(&root, access);
    check(count_of(Ev::teardown) == 2, "two owned children go");
    check(
        node_of(&root).kid_count == 1 && node_of(&root).kids[0] == 0x33, "the unowned child stays"
    );
    // A child owned by its owner goes with it, so the grandchild is not visited.
    bool grand_torn = false;
    for (int32_t i = 0; i < g_log_count; ++i) {
        if (g_log[i].kind == Ev::teardown && g_log[i].a == 0x40) {
            grand_torn = true;
        }
    }
    check(!grand_torn, "an owned window's children go with it");

    forget_nodes();
    enrol(root, 0x31);
    for (int32_t i = 0; i < 3; ++i) {
        enrol(kids[i], 0x32 + static_cast<uint32_t>(i));
        kids[i].close = 0;
        adopt(kids[i], root);
    }
    enrol(grand, 0x40);
    grand.close = 1;
    adopt(grand, kids[1]);
    clear_log();
    ops::destroy_owned_children(&root, access);
    check(count_of(Ev::teardown) == 1 && g_log[0].kind == Ev::children_asked, "a grandchild goes");
    check(node_of(&kids[1]).kid_count == 0, "the owned grandchild is gone");

    // Two owned children side by side: the scan starts again after each.
    forget_nodes();
    enrol(root, 0x31);
    for (int32_t i = 0; i < 3; ++i) {
        enrol(kids[i], 0x32 + static_cast<uint32_t>(i));
        kids[i].close = i < 2 ? 1 : 0;
        adopt(kids[i], root);
    }
    clear_log();
    ops::destroy_owned_children(&root, access);
    check(count_of(Ev::teardown) == 2, "adjacent owned children both go");
    check(node_of(&root).kid_count == 1 && node_of(&root).kids[0] == 0x34, "the third stays");

    // The same on the desktop.
    forget_nodes();
    KgDesktop desk{};
    for (int32_t i = 0; i < 3; ++i) {
        enrol(kids[i], 0x32 + static_cast<uint32_t>(i));
        kids[i].parent = 0;
        kids[i].close = i < 2 ? 1 : 0;
    }
    const uint32_t ids[] = {0x32, 0x33, 0x34};
    set_tops(desk, ids, 3);
    g_desk = &desk;
    clear_log();
    ops::desktop_destroy_owned(&desk, access);
    g_desk = nullptr;
    check(count_of(Ev::teardown) == 2, "adjacent owned desktop windows both go");
    check(
        desk.windows_end - desk.windows_begin == 4 && g_tops[0] == 0x34, "the third window stays"
    );
}

void test_forward_and_class(const KgAccess& access) {
    forget_nodes();
    KingdomsWindow child{};
    KingdomsWindow parent{};
    enrol(child, 0x51);
    enrol(parent, 0x52);
    KgMessage msg;
    msg.code = 0x204;
    msg.x = 1;
    msg.y = 0;
    clear_log();
    check(
        ops::forward_left_down(&child, &msg, access), "a forwarded press returns the slot's answer"
    );
    check(g_log_count == 1 && g_log[0].kind == Ev::left_down && g_log[0].a == 0x51, "press slot");
    clear_log();
    check(!ops::forward_left_up(&child, &msg, access), "a forwarded release returns its answer");
    check(g_log_count == 1 && g_log[0].kind == Ev::left_up && g_log[0].b == 0x204, "release slot");

    KgNotify note;
    note.code = 1;
    note.source = &child;
    clear_log();
    ops::forward_notify(&child, &note, access);
    check(g_log_count == 0, "a window with no parent drops an event");
    adopt(child, parent);
    ops::forward_notify(&child, &note, access);
    check(
        g_log_count == 1 && g_log[0].kind == Ev::on_notify && g_log[0].a == 0x52, "to the parent"
    );
    clear_log();
    ops::forward_notify(&child, static_cast<const KgNotify*>(nullptr), access);
    check(g_log_count == 0, "a null event goes nowhere");

    const ops::DispatchCodes codes = game_codes();
    KgMessage m;
    m.code = 0x200;
    check(ops::is_mouse_move(&m, codes, access), "0x200 is a move");
    check(!ops::is_pointer_button(&m, codes, access), "a move is not a button");
    m.code = 0x201;
    check(!ops::is_mouse_move(&m, codes, access), "a press is not a move");
    check(ops::is_pointer_button(&m, codes, access), "0x201 is a button");
    m.code = 0x209;
    check(ops::is_pointer_button(&m, codes, access), "0x209 is a button");
    m.code = 0x20a;
    check(!ops::is_pointer_button(&m, codes, access), "the wheel is not a button");
    m.code = 6;
    check(!ops::is_pointer_button(&m, codes, access), "a key is not a button");
    check(!ops::is_mouse_move(static_cast<const KgMessage*>(nullptr), codes, access), "null move");
    check(!ops::is_pointer_button(static_cast<const KgMessage*>(nullptr), codes, access), "null");

    check(ops::is_class_named("Dialog", "Dialog"), "Dialog");
    check(ops::is_class_named("IWnd", "IWnd") && !ops::is_class_named("IWindow", "IWnd"), "IWnd");
    check(
        !ops::is_class_named("Pane", "Panel") && !ops::is_class_named("Panels", "Panel"), "Panel"
    );
    check(!ops::is_class_named("groupbox", "GroupBox"), "case matters");
    check(!ops::is_class_named(nullptr, "Window"), "a null name is no class");
    check(ops::names_equal("", "") && !ops::names_equal(nullptr, nullptr), "empty and null names");
    check(!ops::names_equal("a", nullptr), "one null name");
}

void test_group_box_focus(const KgAccess& access) {
    forget_nodes();
    KingdomsWindow box{};
    KingdomsWindow kids[3]{};
    KingdomsWindow parent{};
    enrol(box, 0x60);
    enrol(parent, 0x64);
    for (int32_t i = 0; i < 3; ++i) {
        enrol(kids[i], 0x61 + static_cast<uint32_t>(i));
        adopt(kids[i], box);
    }
    adopt(box, parent);
    // From the first child forwards: the second and third are asked, then the parent.
    clear_log();
    clear_answers();
    push_answer(answer_focus, 0);
    push_answer(answer_focus, 0);
    push_answer(answer_focus, 0x64);
    KingdomsWindow* got = ops::group_box_focus_target(&box, &kids[0], false, access);
    check(id_of(got) == 0x64, "the parent answers after the children");
    check(count_of(Ev::focus_target) == 3, "two children and the parent are asked");
    check(nth(Ev::focus_target, 0).a == 0x62 && nth(Ev::focus_target, 0).b == 0x60, "second child");
    check(nth(Ev::focus_target, 1).a == 0x63 && nth(Ev::focus_target, 1).c == 0, "then the third");
    check(
        nth(Ev::focus_target, 2).a == 0x64 && nth(Ev::focus_target, 2).b == 0x60, "then the parent"
    );
    check(nth(Ev::focus_target, 2).c == 0, "the parent forwards");
    // From the second child backwards: the first, then the parent, asked backwards.
    clear_log();
    clear_answers();
    push_answer(answer_focus, 0);
    push_answer(answer_focus, 0);
    (void)ops::group_box_focus_target(&box, &kids[1], true, access);
    check(count_of(Ev::focus_target) == 2, "no wrapping backwards");
    check(
        nth(Ev::focus_target, 0).a == 0x61 && nth(Ev::focus_target, 0).c == 1, "first, backwards"
    );
    check(
        nth(Ev::focus_target, 1).a == 0x64 && nth(Ev::focus_target, 1).c == 1, "parent backwards"
    );
    // From the last child forwards, only the parent; a child that answers wins.
    clear_log();
    clear_answers();
    push_answer(answer_focus, 0x55);
    (void)ops::group_box_focus_target(&box, &kids[2], false, access);
    check(count_of(Ev::focus_target) == 1 && nth(Ev::focus_target, 0).a == 0x64, "past the last");
    check(nth(Ev::focus_target, 0).b == 0x60, "the parent hears the box");
    clear_log();
    clear_answers();
    push_answer(answer_focus, 0x63);
    got = ops::group_box_focus_target(&box, &parent, false, access);
    check(id_of(got) == 0x63 && nth(Ev::focus_target, 0).a == 0x61, "outside starts at the first");
    // The parent that asked is not asked back.
    clear_log();
    clear_answers();
    got = ops::group_box_focus_target(&box, &parent, true, access);
    check(got == nullptr && count_of(Ev::focus_target) == 3, "the asking parent is not asked");
    check(
        nth(Ev::focus_target, 0).a == 0x63 && nth(Ev::focus_target, 2).a == 0x61, "from the last"
    );
}

void test_frame(const KgFrameAccess& access) {
    forget_nodes();
    KingdomsIWnd frame{};
    KingdomsWindow kids[2]{};
    enrol(win(frame), 0x70);
    for (int32_t i = 0; i < 2; ++i) {
        enrol(kids[i], 0x71 + static_cast<uint32_t>(i));
        kids[i].enabled = 1;
        adopt(kids[i], win(frame));
    }
    KingdomsWindow& w = win(frame);
    w.state_count = 3;
    std::memset(frame.window.stored, 0x5a, sizeof frame.window.stored);
    frame.window.filled = 7;
    clear_log();
    ops::iwindow_init_fields(&frame, 20, 3, 1, access);
    check(frame.window.stored[0] == 0 && frame.window.stored[3] == 0, "an empty open rectangle");
    check(frame.window.stored[4] == 20 && frame.window.stored[7] == 20, "a 20 pixel icon");
    check(frame.window.stored[5] == 20 && frame.window.stored[6] == 20, "the whole icon is 20");
    check(frame.window.filled == 0 && w.state_index == 1, "open, in the open state");
    check(count_of(Ev::states) == 1 && g_log[0].b == 3, "three states");

    w.left = 100;
    w.top = 50;
    w.width = 200;
    w.height = 150;
    frame.window.stored[4] = 21;
    frame.window.stored[5] = 22;
    frame.window.stored[6] = 23;
    frame.window.stored[7] = 24;
    clear_log();
    ops::iwindow_minimize(&frame, 2, access);
    check(frame.window.stored[0] == 100 && frame.window.stored[1] == 50, "the open place is kept");
    check(frame.window.stored[2] == 200 && frame.window.stored[3] == 150, "the open size is kept");
    check(w.left == 21 && w.top == 22 && w.width == 23 && w.height == 24, "the icon rectangle");
    check(count_of(Ev::refresh) == 2 && g_log[0].b == 23 && g_log[0].c == 150, "width first");
    check(g_log[1].b == 23 && g_log[1].c == 24, "then height");
    check(w.state_index == 2 && frame.window.filled == 1, "the icon state");
    check(kids[0].enabled == 0 && kids[1].enabled == 0, "children hidden");
    w.left = 30;
    clear_log();
    ops::iwindow_minimize(&frame, 2, access);
    check(g_log_count == 0 && w.left == 30, "a minimised frame stays");

    w.top = 40;
    clear_log();
    ops::iwindow_restore(&frame, 1, access);
    check(frame.window.stored[4] == 30 && frame.window.stored[5] == 40, "the icon place is kept");
    check(frame.window.stored[6] == 23 && frame.window.stored[7] == 24, "the icon size is kept");
    check(w.left == 100 && w.top == 50 && w.width == 200 && w.height == 150, "the open rectangle");
    check(count_of(Ev::refresh) == 2 && g_log[0].b == 200 && g_log[0].c == 24, "width first");
    check(w.state_index == 1 && frame.window.filled == 0, "the open state");
    check(kids[0].enabled == 1 && kids[1].enabled == 1, "children shown");
    clear_log();
    ops::iwindow_restore(&frame, 1, access);
    check(g_log_count == 0, "an open frame stays");

    // The minimise button, 30 from the right and 10 from the top, 20 square.
    const ops::MinimizeButton button{"MINIMIZE_BUTTON", 30, 10, 20, 0, 0, 0, 0xFF};
    clear_log();
    ops::iwnd_on_bounds(&frame, button, access);
    check(count_of(Ev::create_window) == 1 && g_log[0].a == 0x777, "a button is made");
    check(g_log[0].b == 270 && g_log[0].c == 60, "near the top right corner");
    check(g_button.width == 20 && g_button.height == 20, "20 square");
    check(g_button.parent == 0x70 && g_button.enabled == 1, "under the frame, shown");
    check(count_of(Ev::paint) == 1 && g_log[1].b == 0 && g_log[1].c == 0xFF, "black");
    check(std::strcmp(node_of(&g_button).name, "MINIMIZE_BUTTON") == 0, "named");
    const ops::MinimizeButton tinted{"MINIMIZE_BUTTON", 30, 10, 20, 1, 2, 3, 4};
    clear_log();
    ops::iwnd_on_bounds(&frame, tinted, access);
    check(g_log[1].b == 0x010203 && g_log[1].c == 4, "the colour is the button's");

    KgNotify note;
    note.code = 1;
    note.source = &g_button;
    ops::iwnd_on_notify(&frame, &note, 1, "MINIMIZE_BUTTON", 2, access);
    check(frame.window.filled == 1 && w.state_index == 2, "the button minimises the frame");
    ops::iwindow_restore(&frame, 1, access);
    note.code = 2;
    ops::iwnd_on_notify(&frame, &note, 1, "MINIMIZE_BUTTON", 2, access);
    check(frame.window.filled == 0, "another code does not");
    note.code = 1;
    note.source = &kids[0];
    ops::iwnd_on_notify(&frame, &note, 1, "MINIMIZE_BUTTON", 2, access);
    check(frame.window.filled == 0, "another window does not");
    ops::iwnd_on_notify(
        &frame, static_cast<const KgNotify*>(nullptr), 1, "MINIMIZE_BUTTON", 2, access
    );
    check(frame.window.filled == 0, "no event does not");

    KgMessage key;
    key.key = 13;
    clear_log();
    check(!ops::iwnd_key_down(&frame, &key, game_keys(), 1, access), "Enter on an open frame");
    check(g_log_count == 0, "Enter on an open frame does nothing");
    ops::iwindow_minimize(&frame, 2, access);
    clear_log();
    check(ops::iwnd_key_down(&frame, &key, game_keys(), 1, access), "Enter restores");
    check(frame.window.filled == 0 && w.state_index == 1, "restored by Enter");
    key.key = 'x';
    clear_log();
    check(ops::iwnd_key_down(&frame, &key, game_keys(), 1, access), "another key's answer");
    check(count_of(Ev::default_key) == 1 && g_log[0].b == 'x', "other keys go to the default");
    key.key = 'y';
    check(!ops::iwnd_key_down(&frame, &key, game_keys(), 1, access), "the default's answer");
    check(
        !ops::iwnd_key_down(&frame, static_cast<const KgMessage*>(nullptr), game_keys(), 1, access),
        "no message"
    );

    frame.dragging = 1;
    clear_log();
    check(ops::iwnd_left_up(&frame, &key, access), "the release is handled");
    check(frame.dragging == 0 && count_of(Ev::release_capture) == 1, "the drag ends");
}

void test_page_control(const KgAccess& access) {
    forget_nodes();
    KingdomsPageControl control{};
    KingdomsWindow parent{};
    KingdomsWindow pages[2]{};
    KingdomsWindow tabs[3]{};
    enrol(control.window, 0x80);
    enrol(parent, 0x81);
    adopt(control.window, parent);
    for (int32_t i = 0; i < 2; ++i) {
        enrol(pages[i], 0x82 + static_cast<uint32_t>(i));
    }
    for (int32_t i = 0; i < 3; ++i) {
        enrol(tabs[i], 0x84 + static_cast<uint32_t>(i));
    }
    g_pages[0] = PagePair{0x82, 0x84};
    g_pages[1] = PagePair{0, 0};
    g_pages[2] = PagePair{0x83, 0x85};
    control.pages_begin = k_pages_slot;
    control.pages_end = k_pages_slot + 12;
    check(ops::page_control_page_for(&control, &tabs[1], access) == &pages[1], "the third entry");
    check(ops::page_control_page_for(&control, &tabs[0], access) == &pages[0], "the first entry");
    check(ops::page_control_page_for(&control, &tabs[2], access) == nullptr, "an unknown tab");
    // An entry whose tab is not set does not answer a null tab.
    g_pages[1] = PagePair{0x83, 0};
    check(
        ops::page_control_page_for(&control, static_cast<KingdomsWindow*>(nullptr), access) ==
            nullptr,
        "a null tab"
    );
    g_pages[1] = PagePair{0, 0};
    g_pages[1] = PagePair{0x83, 0x84};
    check(ops::page_control_page_for(&control, &tabs[0], access) == &pages[0], "the first wins");
    g_pages[1] = PagePair{0, 0};

    pages[0].enabled = 0;
    pages[1].enabled = 0;
    ops::page_control_select(&control, &pages[0], access);
    check(pages[0].enabled == 1 && control.current_page == 0x82, "the first page shows");
    ops::page_control_select(&control, &pages[1], access);
    check(pages[0].enabled == 0 && pages[1].enabled == 1, "the old page hides");
    check(control.current_page == 0x83, "the new page is kept");
    pages[0].enabled = 7;
    pages[1].enabled = 7;
    ops::page_control_select(&control, &pages[1], access);
    check(pages[1].enabled == 7 && pages[0].enabled == 7, "the shown page again does nothing");
    ops::page_control_select(&control, static_cast<KingdomsWindow*>(nullptr), access);
    check(pages[1].enabled == 0 && control.current_page == 0, "a null page only hides");

    KgNotify note;
    note.code = 1;
    note.source = &tabs[0];
    clear_log();
    ops::page_control_on_notify(&control, &note, 1, access);
    check(control.current_page == 0x82 && pages[0].enabled == 1, "a tab shows its page");
    check(g_log_count == 0, "an activation is not passed on");
    note.source = &tabs[2];
    ops::page_control_on_notify(&control, &note, 1, access);
    check(control.current_page == 0x82 && g_log_count == 0, "an unknown tab is dropped");
    note.code = 2;
    note.source = &tabs[1];
    ops::page_control_on_notify(&control, &note, 1, access);
    check(control.current_page == 0x82, "another event shows no page");
    check(
        g_log_count == 1 && g_log[0].kind == Ev::on_notify && g_log[0].a == 0x81, "to the parent"
    );
    clear_log();
    ops::page_control_on_notify(&control, static_cast<const KgNotify*>(nullptr), 1, access);
    check(g_log_count == 0, "no event");
}

} // namespace

int main() {
    const KgAccess access;
    test_reference_route(access);
    test_reference_set_focus(access);
    test_reference_panel_focus(access);
    test_reference_destroy_owned(access);
    test_desktop_walks(access);
    test_owned_children(access);
    test_forward_and_class(access);
    test_group_box_focus(access);
    test_frame(KgFrameAccess{});
    test_page_control(access);
    if (g_failures != 0) {
        std::fprintf(stderr, "%d failure(s)\n", g_failures);
    } else {
        std::puts("kingdoms routing passed");
    }
    return g_failures == 0 ? 0 : 1;
}
