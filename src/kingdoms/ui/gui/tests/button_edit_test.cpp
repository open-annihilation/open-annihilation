// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Scroll button pointer moves and releases, checked against the recorded calls and
// changed bytes.

#include "oa/kingdoms/ui/gui/button_edit.hpp"

#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <streambuf>
#include <vector>

namespace {
inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/button_edit_test.txt"
};
} // namespace

enum ScrollReleaseBuffer : int8_t { scroll_release_button, scroll_release_note };

struct ScrollReleaseCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref event{};
    uint32_t button_parent{};
    int32_t button_state{};
    int32_t button_count{};
    int32_t result{};
    /// Index into scroll_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scroll_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScrollReleaseCalled : uint8_t { scroll_release_calls_release };

inline const auto& scroll_release_cases =
    reference_file.cases<ScrollReleaseCase, 4>("scroll_release");
inline const auto& scroll_release_changes = reference_file.changes<1>("scroll_release");
inline const auto& scroll_release_calls =
    reference_file.calls<ScrollReleaseCalled, 1, 3>("scroll_release");

enum ScrollMoveBuffer : int8_t { scroll_move_button, scroll_move_note };

struct ScrollMoveCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref event{};
    uint32_t button_parent{};
    int32_t button_state{};
    int32_t button_count{};
    int32_t note_x{};
    int32_t note_y{};
    uint32_t note_buttons{};
    int32_t result{};
    /// Index into scroll_move_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScrollMoveCalled : uint8_t {
    scroll_move_calls_captured,
    scroll_move_calls_release,
    scroll_move_calls_move
};

inline const auto& scroll_move_cases = reference_file.cases<ScrollMoveCase, 4>("scroll_move");
inline const auto& scroll_move_calls = reference_file.calls<ScrollMoveCalled, 2, 4>("scroll_move");

enum ScrollDragBuffer : int8_t {
    scroll_drag_button,
    scroll_drag_note,
    scroll_drag_table,
    scroll_drag_owner
};

struct ScrollDragCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref event{};
    oa::test::Ref button_table{};
    oa::test::Ref button_parent{};
    int32_t button_state{};
    int32_t button_count{};
    int32_t note_x{};
    int32_t note_y{};
    uint32_t note_buttons{};
    uint32_t table_contains{};
    uint32_t table_notify{};
    oa::test::Ref owner_table{};
    int32_t result{};
    /// Index into scroll_drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scroll_drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScrollDragCalled : uint8_t {
    scroll_drag_calls_captured,
    scroll_drag_calls_release,
    scroll_drag_calls_contains,
    scroll_drag_calls_notify
};

using ScrollDragCall = oa::test::Call<ScrollDragCalled, 3>;

inline const auto& scroll_drag_cases = reference_file.cases<ScrollDragCase, 5>("scroll_drag");
inline const auto& scroll_drag_changes = reference_file.changes<3>("scroll_drag");
inline const auto& scroll_drag_calls = reference_file.calls<ScrollDragCalled, 3, 12>("scroll_drag");

namespace {
namespace gui = oa::kingdoms::ui::gui;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsWindow;
using oa::kingdoms::KingdomsEditBox;
using gui::WindowMessage;

struct Driver {
    std::vector<uint8_t*> owned;
    std::vector<uint8_t*> bases;
    std::vector<size_t> sizes;
};

Driver g_driver;
const char* g_case = "";

void release_maps() {
    for (uint8_t* pointer : g_driver.owned) {
        delete[] pointer;
    }
    g_driver.owned.clear();
    g_driver.bases.clear();
    g_driver.sizes.clear();
}

void begin_case(const char* name) {
    release_maps();
    g_case = name;
}

uint8_t* case_buffer(size_t size, int fill) {
    auto* pointer = new uint8_t[size];
    std::memset(pointer, fill, size);
    g_driver.owned.push_back(pointer);
    g_driver.bases.push_back(pointer);
    g_driver.sizes.push_back(size);
    return pointer;
}

template <typename Change>
void check_memory(
    int8_t index,
    const std::vector<uint8_t>& initial,
    const Change* changes,
    uint32_t first,
    uint32_t count
) {
    const uint8_t* buf = g_driver.bases[static_cast<size_t>(index)];
    const size_t size = g_driver.sizes[static_cast<size_t>(index)];
    std::vector<char> listed(size, 0);
    for (uint32_t change_index = 0; change_index < count; ++change_index) {
        const auto& change = changes[first + change_index];
        if (change.buffer != index) {
            continue;
        }
        OA_CHECK(change.offset < size);
        if (change.offset >= size) {
            continue;
        }
        const bool ok = buf[change.offset] == change.value;
        if (!ok) {
            std::fprintf(
                stderr,
                "%s buffer %d offset %u got %02x want %02x\n",
                g_case,
                int(index),
                change.offset,
                buf[change.offset],
                change.value
            );
        }
        OA_CHECK(ok);
        listed[change.offset] = 1;
    }
    for (size_t byte = 0; byte < size; ++byte) {
        if (!listed[byte] && buf[byte] != initial[byte]) {
            std::fprintf(
                stderr,
                "%s buffer %d untouched %zu got %02x want %02x\n",
                g_case,
                int(index),
                byte,
                buf[byte],
                initial[byte]
            );
        }
        if (!listed[byte]) {
            OA_CHECK(buf[byte] == initial[byte]);
        }
    }
}

void check_same(int8_t index, const std::vector<uint8_t>& initial) {
    const uint8_t* buf = g_driver.bases[static_cast<size_t>(index)];
    for (size_t byte = 0; byte < initial.size(); ++byte) {
        if (buf[byte] != initial[byte]) {
            std::fprintf(
                stderr,
                "%s buffer %d untouched %zu got %02x want %02x\n",
                g_case,
                int(index),
                byte,
                buf[byte],
                initial[byte]
            );
        }
        OA_CHECK(buf[byte] == initial[byte]);
    }
}

std::vector<uint8_t> snapshot(int8_t index) {
    const uint8_t* buf = g_driver.bases[static_cast<size_t>(index)];
    return std::vector<uint8_t>(buf, buf + g_driver.sizes[static_cast<size_t>(index)]);
}

bool low_byte(int64_t result) {
    return (result & 0xff) != 0;
}

// Each case owns one control, its parent, the message and the desktop.
// A drag reports the message reference as the value of the notice.
struct Screen {
    static constexpr oa_ref32 parent_id = 1;
    static constexpr oa_ref32 control_id = 2;
    static constexpr oa_ref32 desktop_id = 3;
    static constexpr oa_ref32 message_id = 4;

    KingdomsEditBox parent{};
    oa::kingdoms::KingdomsUiBlock desktop{};
    WindowMessage message{};
    uint8_t* control{};
    gui::ToolkitHooks hooks{};
    int desktop_lookups{};
    int moves{};
    int notices{};
    int handles{};
    uint32_t next{};
    int32_t code{};
    bool answer{};
    const WindowMessage* expected_message{};
    const ScrollDragCall* drag{};

    explicit Screen(uint8_t* bytes = nullptr) : control(bytes) {
        hooks.context = this;
        hooks.handle = handle;
        hooks.notify = notify;
        hooks.contains = contains;
    }

    static Screen& screen(void* context) { return *static_cast<Screen*>(context); }

    gui::ToolkitAccess access() {
        gui::ToolkitStore store{};
        store.context = this;
        store.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            auto& s = screen(context);
            switch (ref) {
            case control_id:
                return s.control;
            case parent_id:
                return reinterpret_cast<uint8_t*>(&s.parent);
            case desktop_id:
                ++s.desktop_lookups;
                return reinterpret_cast<uint8_t*>(&s.desktop);
            case message_id:
                return reinterpret_cast<uint8_t*>(&s.message);
            default:
                OA_CHECK(false);
                return nullptr;
            }
        };
        store.reference_of = [](void* context, const void* ptr) -> oa_ref32 {
            auto& s = screen(context);
            if (ptr == &s.parent)
                return parent_id;
            if (ptr == &s.message)
                return message_id;
            OA_CHECK(ptr == s.control);
            return control_id;
        };
        return gui::ToolkitAccess(store, hooks, desktop_id);
    }

    static bool handle(void* context, oa_ref32 ref, int32_t slot, const WindowMessage* event) {
        auto& s = screen(context);
        ++s.handles;
        OA_CHECK(slot == s.code);
        OA_CHECK(event == s.expected_message);
        OA_CHECK(ref == control_id);
        if (slot == 512) {
            ++s.moves;
            OA_CHECK(s.desktop.leading[5] == 0);
            if (s.drag) {
                gui::WindowHooks window{};
                window.context = context;
                window.captured = [](void* c) -> const KingdomsWindow* {
                    auto& state = screen(c);
                    const auto& call = state.drag[state.next++];
                    OA_CHECK(call.called == scroll_drag_calls_captured);
                    OA_CHECK(call.result.offset == 0);
                    return state.access().captured();
                };
                window.hit = [](void* c, KingdomsWindow& w, int32_t x, int32_t y) -> uint8_t {
                    OA_CHECK(&w == reinterpret_cast<KingdomsWindow*>(screen(c).control));
                    return contains(c, control_id, x, y);
                };
                return gui::gui_is_hit_or_manager(
                    *reinterpret_cast<KingdomsWindow*>(s.control), event, window
                );
            }
        }
        return s.answer;
    }

    static bool contains(void* context, oa_ref32 ref, int32_t x, int32_t y) {
        auto& s = screen(context);
        OA_CHECK(ref == control_id);
        const auto& call = s.drag[s.next++];
        OA_CHECK(call.called == scroll_drag_calls_contains);
        OA_CHECK(call.arguments[0].buffer == scroll_drag_button);
        OA_CHECK(x == call.arguments[1].offset);
        OA_CHECK(static_cast<uint32_t>(y) == call.arguments[2].offset);
        return low_byte(call.result.offset);
    }

    static void notify(void* context, oa_ref32 ref, const gui::WindowNotify* note) {
        auto& s = screen(context);
        ++s.notices;
        OA_CHECK(ref == parent_id);
        OA_CHECK(note->source == control_id);
        if (s.drag) {
            const auto& call = s.drag[s.next++];
            OA_CHECK(call.called == scroll_drag_calls_notify);
            OA_CHECK(call.arguments[0].buffer == scroll_drag_owner);
            OA_CHECK(note->code == 3);
            OA_CHECK(note->value == 4);
        } else {
            OA_CHECK(note->code == 200);
            OA_CHECK(note->value == 0);
            OA_CHECK(s.desktop.leading[5] == 0);
        }
    }
};

void check_scroll_release() {
    for (const auto& item : scroll_release_cases) {
        begin_case(item.name);
        Screen screen(case_buffer(sizeof(KingdomsWindow), 0));
        auto* button = reinterpret_cast<KingdomsWindow*>(screen.control);
        button->parent = item.button_parent;
        button->state_index = item.button_state;
        button->state_count = item.button_count;
        screen.desktop.leading[5] = 2;
        const auto initial = snapshot(scroll_release_button);
        const auto* event = item.event.buffer < 0 ? nullptr : &screen.message;
        OA_CHECK(
            gui::sbutton_handle_release(button, event, screen.access()) == low_byte(item.result)
        );
        OA_CHECK(screen.desktop.leading[5] == (item.call_count ? 0 : 2));
        OA_CHECK(screen.desktop_lookups == static_cast<int>(item.call_count));
        OA_CHECK(screen.notices == 0);
        check_memory(
            scroll_release_button,
            initial,
            scroll_release_changes,
            item.first_change,
            item.change_count
        );
    }
    KingdomsWindow button{};
    Screen screen(reinterpret_cast<uint8_t*>(&button));
    button.parent = 1;
    button.state_count = 3;
    screen.desktop.leading[5] = 2;
    OA_CHECK(gui::sbutton_handle_release(&button, &screen.message, screen.access()));
    OA_CHECK(screen.notices == 1);
}

void check_scroll_move() {
    for (const auto& item : scroll_move_cases) {
        begin_case(item.name);
        Screen screen(case_buffer(sizeof(KingdomsWindow), 0));
        auto* button = reinterpret_cast<KingdomsWindow*>(screen.control);
        button->parent = item.button_parent;
        button->state_index = item.button_state;
        button->state_count = item.button_count;
        int desktop_calls = 0;
        int moves = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const auto& call = scroll_move_calls[item.first_call + i];
            if (call.called == scroll_move_calls_captured) {
                screen.desktop.leading[5] = call.result.buffer == scroll_move_button ? 2 : 0;
                ++desktop_calls;
            } else if (call.called == scroll_move_calls_release) {
                ++desktop_calls;
            } else {
                ++moves;
                screen.code = 512;
                screen.answer = low_byte(call.result.offset);
                OA_CHECK(call.arguments[0].buffer == scroll_move_button);
                OA_CHECK(call.arguments[1].buffer == scroll_move_note);
                screen.expected_message = &screen.message;
            }
        }
        const auto initial = snapshot(scroll_move_button);
        screen.message.x = item.note_x;
        screen.message.y = item.note_y;
        screen.message.buttons = item.note_buttons;
        const auto* event = item.event.buffer < 0 ? nullptr : &screen.message;
        OA_CHECK(
            gui::sbutton_track_pointer(button, event, screen.access()) == low_byte(item.result)
        );
        OA_CHECK(screen.desktop_lookups == desktop_calls);
        OA_CHECK(screen.moves == moves);
        OA_CHECK(screen.desktop.leading[5] == 0);
        check_same(scroll_move_button, initial);
    }
}

void check_scroll_drag() {
    for (const auto& item : scroll_drag_cases) {
        begin_case(item.name);
        Screen screen(case_buffer(sizeof(KingdomsWindow), 0));
        auto* button = reinterpret_cast<KingdomsWindow*>(screen.control);
        button->parent = item.button_parent.buffer == scroll_drag_owner ? 1 : 0;
        button->state_index = item.button_state;
        button->state_count = item.button_count;
        screen.desktop.leading[5] = 2;
        screen.message.x = item.note_x;
        screen.message.y = item.note_y;
        screen.message.buttons = item.note_buttons;
        screen.code = 512;
        screen.expected_message = &screen.message;
        screen.drag = scroll_drag_calls + item.first_call;
        if (item.call_count) {
            OA_CHECK(screen.drag[screen.next++].called == scroll_drag_calls_captured);
            if (screen.drag[screen.next].called == scroll_drag_calls_release)
                ++screen.next;
        }
        const auto before = snapshot(scroll_drag_button);
        OA_CHECK(
            gui::sbutton_track_pointer(button, &screen.message, screen.access()) ==
            low_byte(item.result)
        );
        OA_CHECK(screen.next == item.call_count);
        OA_CHECK(screen.moves == (item.button_state == 0 ? 1 : 0));
        OA_CHECK(screen.desktop.leading[5] == (screen.moves ? 0 : 2));
        check_memory(
            scroll_drag_button, before, scroll_drag_changes, item.first_change, item.change_count
        );
    }
}

} // namespace

int main() {
    check_scroll_release();
    check_scroll_move();
    check_scroll_drag();
    release_maps();
    return oa::test::check_exit_status();
}
