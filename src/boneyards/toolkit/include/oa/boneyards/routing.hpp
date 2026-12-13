// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Whole bodies of the desktop and its routing, the forward handlers, the
// class tests, the panel and group box focus scans and the minimisable frame,
// over records the caller supplies. The caller passes functions that read the
// desktop and the window records, and binds the routines these call (a
// window's dispatch, its hit test, its destroy) to its own. Each toolkit
// entry point calls one of these with the toolkit's records and rules.
// Nothing here names another game's numbers.
#pragma once

#include <cstdint>
#include <cstring>
#include <type_traits>

#include "oa/boneyards/operations.hpp"
#include "oa/boneyards/records.hpp"

namespace oa::boneyards {
namespace ops {

/// True when both names are set and equal, compared byte by byte.
[[nodiscard]] inline bool names_equal(const char* a, const char* b) noexcept {
    return a != nullptr && b != nullptr && std::strcmp(a, b) == 0;
}

/// True when a class name asked about is the class's own name.
///
/// @param name class name asked about; may be null
/// @param own the class's own name
/// @return true when both are set and equal
[[nodiscard]] inline bool is_class_named(const char* name, const char* own) noexcept {
    return names_equal(own, name);
}

/// A pointer press passed on to the record's own left-press slot.
template <class Record, class Msg, class Access>
[[nodiscard]] bool forward_left_down(Record* self, const Msg* msg, const Access& access) {
    return access.left_down(self, msg);
}

/// A pointer release passed on to the record's own left-release slot.
template <class Record, class Msg, class Access>
[[nodiscard]] bool forward_left_up(Record* self, const Msg* msg, const Access& access) {
    return access.left_up(self, msg);
}

/// An event from a child passed on to the parent's notify slot. A null event,
/// or a record with no parent, does nothing.
template <class Record, class Note, class Access>
void forward_notify(Record* self, const Note* notify, const Access& access) {
    if (notify == nullptr) {
        return;
    }
    Record* parent = access.parent(self);
    if (parent != nullptr) {
        access.on_notify(parent, notify);
    }
}

/// True for a pointer move message.
template <class Msg, class Access>
[[nodiscard]] bool is_mouse_move(const Msg* msg, const DispatchCodes& codes, const Access& access) {
    return msg != nullptr && access.message_code(msg) == codes.mouse_move;
}

/// True for a press, release or double click of any button: the codes from
/// the left press through the middle double click.
template <class Msg, class Access>
[[nodiscard]] bool
is_pointer_button(const Msg* msg, const DispatchCodes& codes, const Access& access) {
    if (msg == nullptr) {
        return false;
    }
    const int32_t code = access.message_code(msg);
    return code >= codes.left_down && code <= codes.middle_double;
}

/// The deepest shown window under a point across the desktop's windows. A
/// later window wins. The window count is read on every pass.
template <class Desktop, class Access>
[[nodiscard]] auto deepest_window_at(Desktop* desktop, int32_t x, int32_t y, const Access& access) {
    decltype(access.window_at(desktop, 0)) hit = nullptr;
    for (int32_t i = 0; i < access.window_count(desktop); ++i) {
        auto* window = access.window_at(desktop, i);
        if (window == nullptr) {
            continue;
        }
        auto* found = access.hit_test(window, x, y);
        if (found != nullptr) {
            hit = found;
        }
    }
    return hit;
}

/// The window each desktop window's child-at slot reports under a point. A
/// later window wins. The window count is read on every pass.
template <class Desktop, class Access>
[[nodiscard]] auto desktop_window_at(Desktop* desktop, int32_t x, int32_t y, const Access& access) {
    decltype(access.window_at(desktop, 0)) hit = nullptr;
    for (int32_t i = 0; i < access.window_count(desktop); ++i) {
        auto* window = access.window_at(desktop, i);
        if (window == nullptr) {
            continue;
        }
        auto* found = access.child_hit(window, x, y);
        if (found != nullptr) {
            hit = found;
        }
    }
    return hit;
}

/// Destroys the owned descendants of a window, depth first.
///
/// The first owned child is destroyed and the scan starts again, until no
/// child is owned. Each remaining child's subtree is then cleaned the same
/// way. The child count is read on every pass.
template <class Record, class Access>
void destroy_owned_children(Record* window, const Access& access) {
    bool removed = true;
    while (removed) {
        removed = false;
        for (int32_t i = 0; i < access.child_count(window); ++i) {
            Record* child = access.child_at(window, i);
            if (child != nullptr && access.owned(*child) != 0) {
                access.destroy_window(child);
                removed = true;
                break;
            }
        }
    }
    for (int32_t i = 0; i < access.child_count(window); ++i) {
        Record* child = access.child_at(window, i);
        if (child != nullptr) {
            destroy_owned_children(child, access);
        }
    }
}

/// Destroys the owned desktop windows, then the owned descendants of the rest.
template <class Desktop, class Access>
void desktop_destroy_owned(Desktop* desktop, const Access& access) {
    bool removed = true;
    while (removed) {
        removed = false;
        for (int32_t i = 0; i < access.window_count(desktop); ++i) {
            auto* window = access.window_at(desktop, i);
            if (window != nullptr && access.owned(*window) != 0) {
                access.destroy_window(window);
                removed = true;
                break;
            }
        }
    }
    for (int32_t i = 0; i < access.window_count(desktop); ++i) {
        auto* window = access.window_at(desktop, i);
        if (window != nullptr) {
            destroy_owned_children(window, access);
        }
    }
}

/// Sends the draw code to each desktop window, back to front.
template <class Desktop, class Access>
void desktop_draw(Desktop* desktop, const DispatchCodes& codes, const Access& access) {
    auto msg = access.blank_message(codes.draw);
    for (int32_t i = 0; i < access.window_count(desktop); ++i) {
        auto* window = access.window_at(desktop, i);
        if (window != nullptr) {
            (void)access.dispatch(window, &msg);
        }
    }
}

/// Pulses each desktop window's tree.
template <class Desktop, class Access>
void desktop_pulse(Desktop* desktop, const Access& access) {
    for (int32_t i = 0; i < access.window_count(desktop); ++i) {
        auto* window = access.window_at(desktop, i);
        if (window != nullptr) {
            access.pulse_tree(window);
        }
    }
}

/// Runs each desktop window's tick slot. Children are not ticked.
template <class Desktop, class Access>
void desktop_tick(Desktop* desktop, const Access& access) {
    for (int32_t i = 0; i < access.window_count(desktop); ++i) {
        auto* window = access.window_at(desktop, i);
        if (window != nullptr) {
            access.tick(window);
        }
    }
}

/// Stores the window that receives pointer messages first.
template <class Desktop, class Record, class Access>
void desktop_set_capture(Desktop* desktop, Record* window, const Access& access) {
    access.set_capture(desktop, window);
}

/// Moves the keyboard focus: the old window hears focus lost, the new one focus gained.
///
/// Giving the focus to the window that has it does nothing. The caller's notes
/// run around the change: `focus_leaving` before the old window hears,
/// `focus_arrived` after the new one hears, `focus_changed` last, also when the
/// focus is cleared. A caller with nothing to note leaves them empty.
template <class Desktop, class Record, class Access>
void desktop_set_focus(
    Desktop* desktop, Record* window, const DispatchCodes& codes, const Access& access
) {
    Record* old = access.focus(desktop);
    if (window == old) {
        return;
    }
    access.focus_leaving(desktop, window, old);
    if (old != nullptr) {
        auto lost = access.blank_message(codes.focus_lost);
        (void)access.dispatch(old, &lost);
    }
    access.set_focus(desktop, window);
    if (window != nullptr) {
        auto gained = access.blank_message(codes.focus_gained);
        (void)access.dispatch(window, &gained);
        access.focus_arrived(desktop, window);
    }
    access.focus_changed(desktop, window);
}

/// Keys go to the focused window. With no focus, or when it does not take
/// the key, the key is not handled.
template <class Desktop, class Msg, class Access>
[[nodiscard]] bool desktop_key_to_focus(Desktop* desktop, const Msg* msg, const Access& access) {
    auto* focus = access.focus(desktop);
    return focus != nullptr && access.dispatch(focus, msg);
}

/// Routes one message from the input queue.
///
/// A key press or release goes to the caller's `route_key`. Any other message
/// goes first to the capture. A pointer move then goes to the deepest window
/// under the pointer, which becomes the hover when it takes the move; the old
/// hover hears the pointer leave first. A button message goes to the window
/// the desktop's windows report under the pointer: when that is not the focus,
/// its focus target, if the caller's `click_focus_allowed` accepts it, takes
/// the focus first. Any other message is not handled.
///
/// The caller's `note_pointer` sees every message that is not a key, before
/// the capture.
template <class Desktop, class Msg, class Access>
[[nodiscard]] bool
desktop_route(Desktop* desktop, const Msg* msg, const DispatchCodes& codes, const Access& access) {
    if (msg == nullptr) {
        return false;
    }
    const int32_t code = access.message_code(msg);
    if (code == codes.key_down || code == codes.key_up) {
        return access.route_key(desktop, msg);
    }
    access.note_pointer(desktop, msg);
    auto* capture = access.capture(desktop);
    if (capture != nullptr && access.dispatch(capture, msg)) {
        return true;
    }
    using Window = std::remove_pointer_t<decltype(capture)>;
    const int32_t x = access.message_x(msg);
    const int32_t y = access.message_y(msg);
    if (is_mouse_move(msg, codes, access)) {
        Window* target = deepest_window_at(desktop, x, y, access);
        Window* hover = access.hover(desktop);
        if (hover != target && hover != nullptr) {
            access.mouse_leave(hover);
            access.set_hover(desktop, static_cast<Window*>(nullptr));
        }
        if (target != nullptr && access.dispatch(target, msg)) {
            if (access.hover(desktop) != target) {
                access.mouse_enter(target);
                access.set_hover(desktop, target);
            }
            return true;
        }
        return false;
    }
    if (!is_pointer_button(msg, codes, access)) {
        return false;
    }
    Window* target = desktop_window_at(desktop, x, y, access);
    if (target == nullptr) {
        return false;
    }
    if (target == access.focus(desktop)) {
        return access.dispatch(target, msg);
    }
    Window* focus = access.focus_target(target, static_cast<Window*>(nullptr), false);
    if (focus != nullptr && !access.click_focus_allowed(focus)) {
        focus = nullptr;
    }
    if (focus != nullptr && focus != access.focus(desktop)) {
        desktop_set_focus(desktop, focus, codes, access);
        if (focus == target) {
            return access.dispatch(focus, msg);
        }
    }
    return access.dispatch(target, msg);
}

/// The first child after `from`, wrapping, that offers a focus target, else
/// the record's default target asked as `ask` says.
template <class Record, class Access>
[[nodiscard]] Record* panel_focus_target(
    Record* self, Record* from, bool backwards, ParentAsk ask, const Access& access
) {
    Record* target = scan_children_wrapping(self, from, backwards, access);
    return target != nullptr ? target
                             : window_default_focus_target(self, from, backwards, ask, access);
}

/// The children after `from` up to the last one (no wrapping) that offer a
/// focus target, then the parent in the same direction. A parent that asked
/// is not asked back.
template <class Record, class Access>
[[nodiscard]] Record*
group_box_focus_target(Record* self, Record* from, bool backwards, const Access& access) {
    const int32_t count = access.child_count(self);
    if (count > 0) {
        bool found = false;
        int32_t index = scan_start(self, from, backwards, false, &found, access);
        const int32_t stop = index;
        while (index >= 0 && index <= count - 1) {
            Record* child = access.child_at(self, index);
            if (child != nullptr) {
                Record* target = access.focus_target(child, self, backwards);
                if (target != nullptr) {
                    return target;
                }
            }
            index += backwards ? -1 : 1;
            if (index == stop) {
                break;
            }
        }
    }
    Record* parent = access.parent(self);
    if (parent != nullptr && parent != from) {
        return access.focus_target(parent, self, backwards);
    }
    return nullptr;
}

/// The page a page control shows for a tab: the page of the first entry
/// whose tab it is, or null. A null tab has no page. The entry count is read
/// on every pass.
template <class Control, class Tab, class Access>
[[nodiscard]] auto
page_control_page_for(const Control* control, const Tab* tab, const Access& access) {
    decltype(access.page_at(control, 0)) none = nullptr;
    if (tab == nullptr) {
        return none;
    }
    for (int32_t i = 0; i < access.page_count(control); ++i) {
        if (access.page_tab(control, i) == tab) {
            return access.page_at(control, i);
        }
    }
    return none;
}

/// Shows a page: the shown page is hidden, the new one shown and kept.
/// Showing the page already shown does nothing; a null page only hides.
template <class Control, class Record, class Access>
void page_control_select(Control* control, Record* page, const Access& access) {
    Record* current = access.current_page(control);
    if (page == current) {
        return;
    }
    if (current != nullptr) {
        access.set_shown(*current, 0);
        access.set_current_page(control, static_cast<Record*>(nullptr));
    }
    if (page != nullptr) {
        access.set_shown(*page, 1);
        access.set_current_page(control, page);
    }
}

/// An activated tab shows its page. Any other event goes to the parent.
template <class Control, class Note, class Access>
void page_control_on_notify(
    Control* control, const Note* notify, int32_t activated, const Access& access
) {
    if (notify == nullptr) {
        return;
    }
    if (access.notify_code(notify) == activated) {
        auto* page = page_control_page_for(control, access.notify_source(notify), access);
        if (page != nullptr) {
            page_control_select(control, page, access);
        }
        return;
    }
    forward_notify(access.as_window(control), notify, access);
}

/// A frame's rectangle: where it sits open, or as an icon.
struct FrameRect {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
};

/// The button a frame adds each time it is placed.
struct MinimizeButton {
    const char* name{};    ///< Name the frame's notify slot looks for.
    int32_t inset_right{}; ///< Pixels from the frame's right edge to the button's left.
    int32_t inset_top{};   ///< Pixels from the frame's top edge.
    int32_t size{};        ///< Width and height.
    uint8_t red{};         ///< Background colour.
    uint8_t green{};
    uint8_t blue{};
    uint8_t alpha{};
};

/// Gives a frame its icon rectangle, an empty open rectangle, not minimised,
/// and its states with the open state current.
///
/// The record is already a window. `set_states` changes the state count as the
/// window's own state count does.
template <class Record, class Access>
void iwindow_init_fields(
    Record* self, int32_t icon_size, int32_t state_count, int32_t open_state, const Access& access
) {
    access.set_icon_rect(self, FrameRect{icon_size, icon_size, icon_size, icon_size});
    access.set_restore_rect(self, FrameRect{});
    access.set_minimized(self, 0);
    access.set_states(self, state_count);
    window_set_state(self, open_state, access);
}

/// Minimises an open frame: the open rectangle is kept, the frame takes the
/// icon rectangle and the icon state, and every child is hidden.
template <class Record, class Access>
void iwindow_minimize(Record* self, int32_t icon_state, const Access& access) {
    if (access.minimized(self) != 0) {
        return;
    }
    access.set_restore_rect(
        self, FrameRect{access.x(*self), access.y(*self), access.width(*self), access.height(*self)}
    );
    const FrameRect icon = access.icon_rect(self);
    access.set_x(*self, icon.x);
    access.set_y(*self, icon.y);
    window_set_width(self, icon.width, access);
    window_set_height(self, icon.height, access);
    window_set_state(self, icon_state, access);
    for (int32_t i = 0; i < access.child_count(self); ++i) {
        Record* child = access.child_at(self, i);
        if (child != nullptr) {
            access.set_shown(*child, 0);
        }
    }
    access.set_minimized(self, 1);
}

/// Restores a minimised frame: the icon rectangle is kept, the frame takes
/// the open rectangle and the open state, and every child is shown.
template <class Record, class Access>
void iwindow_restore(Record* self, int32_t open_state, const Access& access) {
    if (access.minimized(self) == 0) {
        return;
    }
    access.set_icon_rect(
        self, FrameRect{access.x(*self), access.y(*self), access.width(*self), access.height(*self)}
    );
    const FrameRect open = access.restore_rect(self);
    access.set_x(*self, open.x);
    access.set_y(*self, open.y);
    window_set_width(self, open.width, access);
    window_set_height(self, open.height, access);
    window_set_state(self, open_state, access);
    for (int32_t i = 0; i < access.child_count(self); ++i) {
        Record* child = access.child_at(self, i);
        if (child != nullptr) {
            access.set_shown(*child, 1);
        }
    }
    access.set_minimized(self, 0);
}

/// Adds the frame's minimise button near its top right corner and shows it.
///
/// `create_button` makes the button; `create_window` names and places it under
/// the frame, hidden; `paint` gives it the colour.
template <class Record, class Access>
void iwnd_on_bounds(Record* self, const MinimizeButton& button, const Access& access) {
    Record* made = access.create_button();
    access.create_window(
        made,
        button.name,
        access.x(*self) + access.width(*self) - button.inset_right,
        access.y(*self) + button.inset_top,
        button.size,
        button.size,
        self,
        false
    );
    access.paint(made, button.red, button.green, button.blue, button.alpha);
    access.set_shown(*made, 1);
}

/// Minimises an open frame when its minimise button reports the activated code.
template <class Record, class Note, class Access>
void iwnd_on_notify(
    Record* self,
    const Note* notify,
    int32_t activated,
    const char* button_name,
    int32_t icon_state,
    const Access& access
) {
    if (notify == nullptr) {
        return;
    }
    Record* source = access.notify_source(notify);
    if (source == nullptr || !window_is_named(source, button_name, access)) {
        return;
    }
    if (access.notify_code(notify) != activated || access.minimized(self) != 0) {
        return;
    }
    iwindow_minimize(self, icon_state, access);
}

/// Enter restores a minimised frame. Enter on an open frame is not handled.
/// Other keys take the default key handling.
template <class Record, class Msg, class Access>
[[nodiscard]] bool iwnd_key_down(
    Record* self, const Msg* msg, const KeyCodes& keys, int32_t open_state, const Access& access
) {
    if (msg == nullptr) {
        return false;
    }
    if (nav_command(access.message_key(msg), keys) != NavCommand::enter) {
        return access.default_key_down(self, msg);
    }
    if (access.minimized(self) != 0) {
        iwindow_restore(self, open_state, access);
        return true;
    }
    return false;
}

/// Ends a drag: the capture is released and the frame stops dragging.
template <class Record, class Msg, class Access>
[[nodiscard]] bool iwnd_left_up(Record* self, const Msg*, const Access& access) {
    access.release_capture();
    access.set_dragging(self, 0);
    return true;
}

} // namespace ops
} // namespace oa::boneyards
