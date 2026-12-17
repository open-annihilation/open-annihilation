// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Whole bodies of the window operations and of the handlers a caller invokes
// on its own records. Each toolkit entry point calls one of these with the
// toolkit's records, key table and rules. The caller passes functions that
// read the record, so a packed record can keep a parent, a name and children
// as 32-bit slots. Nothing here names another game's numbers.
#pragma once

#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "oa/boneyards/records.hpp"

namespace oa::boneyards {
namespace ops {

/// Message codes window_dispatch understands. The caller supplies its own.
struct DispatchCodes {
    int32_t draw{};
    int32_t reserved_2{};
    int32_t reserved_3{};
    int32_t focus_gained{};
    int32_t focus_lost{};
    int32_t key_down{};
    int32_t key_up{};
    int32_t mouse_move{};
    int32_t left_down{};
    int32_t left_up{};
    int32_t left_double{};
    int32_t right_down{};
    int32_t right_up{};
    int32_t right_double{};
    int32_t middle_down{};
    int32_t middle_up{};
    int32_t middle_double{};
    int32_t wheel{};
};

/// Bytes and characters of a text, as the caller measures it.
struct TextMeasure {
    int32_t bytes{}; ///< Bytes copied into the field.
    int32_t chars{}; ///< Characters stored as the length and the caret.
};

/// Whether a caption's trim loop stops at an empty field.
enum class TrimStop : int32_t {
    at_empty, ///< An empty field ends the loop.
    never,    ///< Only the width test ends the loop.
};

/// Which comes first when a button is activated.
enum class ActivateOrder : int32_t {
    sound_first,  ///< The sound plays, then the parent hears.
    notify_first, ///< The parent hears, then the sound plays.
};

/// The direction a record that cannot take focus passes to its parent.
enum class ParentAsk : int32_t {
    same_direction, ///< The parent is asked in the direction the record was asked.
    forwards,       ///< The parent is always asked forwards.
};

/// Which tests a single-line edit makes before it looks at a key.
struct TextKeyRules {
    bool skip_when_disabled{}; ///< A disabled edit passes the key to the default handling.
    bool hold_composition{};   ///< Every key but Escape stays in a composition.
};

/// A message reduced to the fields the shared operations read.
struct BareMessage {
    int32_t code{};
    int32_t key{};
    int32_t x{};
    int32_t y{};
    uint32_t buttons{};
};

/// Grows or shrinks a row of handles. A count of zero frees the row.
///
/// @param handles current row; null when the row is empty
/// @param old_count slots already filled
/// @param count slots the row must hold
/// @param empty value written into each new slot
/// @return the grown row, or null when count is zero
inline int32_t*
resize_handle_row(int32_t* handles, int32_t old_count, int32_t count, int32_t empty) {
    if (count <= 0) {
        std::free(handles);
        return nullptr;
    }
    auto* resized = static_cast<int32_t*>(
        std::realloc(handles, sizeof(int32_t) * static_cast<std::size_t>(count))
    );
    if (resized == nullptr) {
        std::abort();
    }
    for (int32_t i = old_count; i < count; ++i) {
        resized[i] = empty;
    }
    return resized;
}

/// Releases every state's image, text and sound, and stores the empty handle.
template <class Record, class Access>
void release_state_handles(Record* self, const Access& access) {
    const int32_t count = access.state_count(*self);
    const int32_t empty = access.empty_handle();
    for (int32_t i = 0; i < count; ++i) {
        const int32_t image = access.image_at(*self, i);
        if (image >= 0) {
            access.release_image(image);
            access.set_image_at(*self, i, empty);
        }
        const int32_t text = access.text_at(*self, i);
        if (text >= 0) {
            access.release_text(text);
            access.set_text_at(*self, i, empty);
        }
        const int32_t sound = access.sound_at(*self, i);
        if (sound >= 0) {
            access.release_sound(sound);
            access.set_sound_at(*self, i, empty);
        }
    }
}

/// Rectangle a window may occupy: its parent's, or the desktop inset by margin.
template <class Record, class Access>
void movement_bounds(
    const Record* self,
    int32_t* x1,
    int32_t* y1,
    int32_t* x2,
    int32_t* y2,
    int32_t margin,
    const Access& access
) {
    if (access.parent(self) == nullptr) {
        top_level_limits(
            *self, access.desktop_width(), access.desktop_height(), margin, x1, y1, x2, y2, access
        );
        return;
    }
    const Record* parent = access.parent(self);
    parent_limits(
        access.x(*parent),
        access.y(*parent),
        access.width(*parent),
        access.height(*parent),
        x1,
        y1,
        x2,
        y2
    );
}

/// Stores a width and asks the record to refresh.
template <class Record, class Access>
void window_set_width(Record* self, int32_t width, const Access& access) {
    store_width(*self, width, access);
    access.refresh(self);
}

/// Stores a height and asks the record to refresh.
template <class Record, class Access>
void window_set_height(Record* self, int32_t height, const Access& access) {
    store_height(*self, height, access);
    access.refresh(self);
}

/// Stores a width and a height and asks the record to refresh.
template <class Record, class Access>
void window_set_size(Record* self, int32_t width, int32_t height, const Access& access) {
    store_size(*self, width, height, access);
    access.refresh(self);
}

/// Stores an inclusive rectangle using the caller's span and asks for a refresh.
template <class Record, class Access>
void window_set_rect(
    Record* self, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t span, const Access& access
) {
    store_rect(*self, x1, y1, x2, y2, span, access);
    access.refresh(self);
}

/// Replaces the record's name with a copy of the text.
template <class Record, class Access>
void window_set_name(Record* self, const char* name, const Access& access) {
    replace_name(*self, name, access);
}

/// Stores a state index when it lies inside the record's count.
template <class Record, class Access>
void window_set_state(Record* self, int32_t state, const Access& access) {
    store_state_index(*self, state, access);
}

/// Releases the old state rows, resizes them and stores the new count.
///
/// A negative count is stored as zero. The three rows are resized with the
/// count from before this call, then the count is stored.
template <class Record, class Access>
void window_set_state_count(Record* self, int32_t count, const Access& access) {
    if (count < 0) {
        count = 0;
    }
    release_state_handles(self, access);
    const int32_t old = access.state_count(*self);
    access.resize_images(*self, old, count);
    access.resize_texts(*self, old, count);
    access.resize_sounds(*self, old, count);
    access.set_state_count(*self, count);
}

/// Replaces one state's image, releasing the previous handle and retaining the new one.
template <class Record, class Access>
void window_set_state_image(Record* self, int32_t state, int32_t image, const Access& access) {
    if (state < 0 || state >= access.state_count(*self)) {
        return;
    }
    const int32_t slot = access.image_at(*self, state);
    if (slot >= 0) {
        access.release_image(slot);
    }
    access.set_image_at(*self, state, image);
    access.add_image(image);
}

/// Replaces one state's text. An empty text stores the empty handle.
template <class Record, class Access>
void window_set_state_text(
    Record* self, int32_t state, const char* text, int32_t style, const Access& access
) {
    if (state < 0 || state >= access.state_count(*self)) {
        return;
    }
    const int32_t slot = access.text_at(*self, state);
    if (slot >= 0) {
        access.release_text(slot);
    }
    const int32_t created = text != nullptr && text[0] != '\0' ? access.create_text(text, style)
                                                               : access.empty_handle();
    access.set_text_at(*self, state, created);
}

/// Replaces one state's sound. The new handle is stored without an extra retain.
template <class Record, class Access>
void window_set_state_sound(Record* self, int32_t state, int32_t sound, const Access& access) {
    if (state < 0 || state >= access.state_count(*self)) {
        return;
    }
    const int32_t slot = access.sound_at(*self, state);
    if (slot >= 0) {
        access.release_sound(slot);
    }
    access.set_sound_at(*self, state, sound);
}

/// Replaces the font handle, releasing the previous one and retaining the new one.
template <class Record, class Access>
void window_set_font_handle(Record* self, int32_t font, const Access& access) {
    if (access.font(*self) >= 0) {
        access.release_font(access.font(*self));
    }
    if (font >= 0) {
        access.add_font(font);
    }
    access.set_font(*self, font >= 0 ? font : access.empty_handle());
}

/// Loads a font by name after releasing the previous handle.
template <class Record, class Access>
void window_set_font(Record* self, const char* name, const Access& access) {
    if (access.font(*self) >= 0) {
        access.release_font(access.font(*self));
    }
    access.set_font(*self, access.load_font(name));
}

/// Replaces the background colour, releasing the previous one.
template <class Record, class Access>
void window_set_color(
    Record* self, uint8_t r, uint8_t g, uint8_t b, uint8_t a, const Access& access
) {
    if (access.color(*self) >= 0) {
        access.release_color(access.color(*self));
    }
    access.set_color(*self, access.create_color(r, g, b, a));
}

/// True when the record and every ancestor is shown.
template <class Record, class Access>
[[nodiscard]] bool window_is_shown(const Record* self, const Access& access) {
    return shown_with_ancestors(self, access);
}

/// True when the record's name matches, both non-null.
template <class Record, class Access>
[[nodiscard]] bool window_is_named(const Record* self, const char* name, const Access& access) {
    const char* stored = access.name(*self);
    return name != nullptr && stored != nullptr && std::strcmp(stored, name) == 0;
}

/// True when the record's state is the caller's pressed state.
template <class Record, class Access>
[[nodiscard]] bool window_is_pressed(const Record* self, int32_t pressed, const Access& access) {
    return access.state(*self) == pressed;
}

/// The plain draw slot: the draw was handled.
template <class Record>
[[nodiscard]] bool window_plain_draw(Record*) noexcept {
    return true;
}

/// Looks up a base state name. Only the first name_count names are searched.
template <class Record, class Access>
[[nodiscard]] int32_t window_plain_state_index(
    Record* self,
    const char* state_name,
    const char* const* names,
    int32_t name_count,
    const Access& access
) {
    if (state_name == nullptr) {
        return -1;
    }
    const int32_t count = access.state_count(*self);
    const int32_t limit = count < name_count ? count : name_count;
    for (int32_t i = 0; i < limit; ++i) {
        if (std::strcmp(names[i], state_name) == 0) {
            return i;
        }
    }
    return -1;
}

/// The base state name at an index, or null outside the record's states and the name list.
template <class Record, class Access>
[[nodiscard]] const char* window_plain_state_name(
    Record* self, int32_t state, const char* const* names, int32_t name_count, const Access& access
) {
    if (state < 0 || state >= access.state_count(*self) || state >= name_count) {
        return nullptr;
    }
    return names[state];
}

/// Moves a window by a delta, children by the same delta. Vertical change is stored first.
template <class Record, class Access>
void window_move_by(Record* self, int32_t dx, int32_t dy, int32_t margin, const Access& access) {
    int32_t x1 = 0;
    int32_t y1 = 0;
    int32_t x2 = 0;
    int32_t y2 = 0;
    movement_bounds(self, &x1, &y1, &x2, &y2, margin, access);
    clamp_move_delta(*self, dx, dy, x1, y1, x2, y2, access);
    access.set_y(*self, access.y(*self) + dy);
    access.set_x(*self, access.x(*self) + dx);
    for (int32_t i = 0; i < access.child_count(self); ++i) {
        Record* child = access.child_at(self, i);
        if (child != nullptr) {
            window_move_by(child, dx, dy, margin, access);
        }
    }
}

/// Moves a window to a point and shifts its children by the applied delta.
template <class Record, class Access>
void window_move_to(Record* self, int32_t x, int32_t y, int32_t margin, const Access& access) {
    const int32_t old_x = access.x(*self);
    const int32_t old_y = access.y(*self);
    int32_t x1 = 0;
    int32_t y1 = 0;
    int32_t x2 = 0;
    int32_t y2 = 0;
    movement_bounds(self, &x1, &y1, &x2, &y2, margin, access);
    place_clamped(*self, x, y, x1, y1, x2, y2, access);
    for (int32_t i = 0; i < access.child_count(self); ++i) {
        Record* child = access.child_at(self, i);
        if (child != nullptr) {
            window_move_by(child, access.x(*self) - old_x, access.y(*self) - old_y, margin, access);
        }
    }
}

/// Detaches the record from its old parent and attaches it at position.
template <class Record, class Access>
void window_set_parent(Record* self, Record* parent, int32_t position, const Access& access) {
    if (access.parent(self) == nullptr) {
        access.desktop_remove(self);
    } else {
        access.remove_child(access.parent(self), self);
    }
    access.set_parent(*self, parent);
    if (parent != nullptr) {
        if (access.font(*self) == access.empty_handle() && access.font(*parent) >= 0) {
            access.add_font(access.font(*parent));
            access.set_font(*self, access.font(*parent));
        }
        access.insert_child(parent, self, position);
        return;
    }
    access.desktop_add(self);
}

/// Stores a position and a size, reparents, then sets the shown flag and runs on_bounds.
template <class Record, class Access>
void window_set_bounds(
    Record* self,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    Record* parent,
    bool visible,
    const Access& access
) {
    access.set_x(*self, x);
    access.set_y(*self, y);
    access.set_width(*self, width);
    access.set_height(*self, height);
    window_set_parent(self, parent, -1, access);
    access.set_shown(*self, visible ? 1 : 0);
    access.on_bounds(self);
}

/// Names a record and places it.
template <class Record, class Access>
void window_create(
    Record* self,
    const char* name,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    Record* parent,
    bool visible,
    const Access& access
) {
    window_set_name(self, name, access);
    window_set_bounds(self, x, y, width, height, parent, visible, access);
}

/// Only records with a creation sequence take a serial from the desktop.
enum class WindowSerial { assign, absent };

/// Initializes the record with the caller's state count, state and white colour.
template <WindowSerial serial = WindowSerial::assign, class Record, class Ops, class Access>
void window_init(
    Record* self, const Ops* ops, int32_t default_count, int32_t normal_state, const Access& access
) {
    access.clear(*self);
    access.set_ops(*self, ops);
    access.set_focusable(*self, 1);
    access.set_color(*self, access.empty_handle());
    access.set_cursor_id(*self, -1);
    access.set_font(*self, access.empty_handle());
    access.set_text_handle(*self, access.empty_handle());
    access.set_reserved(*self, 1);
    if constexpr (serial == WindowSerial::assign)
        access.set_created(*self, access.next_serial());
    window_set_state_count(self, default_count, access);
    window_set_state(self, normal_state, access);
    window_set_color(self, 0xFF, 0xFF, 0xFF, 0xFF, access);
}

/// A separate delete leaves the parent reference in place until the caller frees the record.
enum class WindowDisposal { combined, separate };

/// Unlinks the window and, for combined disposal, calls its delete handler.
template <WindowDisposal disposal = WindowDisposal::combined, class Record, class Access>
void window_destroy(Record* self, const Access& access);

/// Frees a record's children, name and resources. The record itself stays allocated.
template <WindowDisposal disposal = WindowDisposal::combined, class Record, class Access>
void window_release(Record* self, const Access& access) {
    if constexpr (disposal == WindowDisposal::separate) {
        for (int32_t i = 0; i < access.child_count(self); ++i) {
            if (Record* child = access.child_at(self, i)) {
                window_destroy<disposal>(child, access);
                access.destroy_slot(child);
            }
        }
        access.clear_children(self);
    } else {
        while (access.child_count(self) > 0) {
            Record* child = access.child_at(self, 0);
            if (child == nullptr) {
                access.remove_child_at(self, 0);
                continue;
            }
            window_destroy(child, access);
        }
    }
    assign_name(*self, nullptr, access);
    if (access.color(*self) >= 0) {
        access.release_color(access.color(*self));
        access.set_color(*self, access.empty_handle());
    }
    if (access.font(*self) >= 0) {
        access.release_font(access.font(*self));
        access.set_font(*self, access.empty_handle());
    }
    release_state_handles(self, access);
    if (access.text_handle(*self) >= 0) {
        access.release_text(access.text_handle(*self));
        access.set_text_handle(*self, access.empty_handle());
    }
    if constexpr (disposal == WindowDisposal::separate) {
        // The state and count stay in the record when its rows are released.
        access.resize_sounds(*self, access.state_count(*self), 0);
        access.resize_texts(*self, access.state_count(*self), 0);
        access.resize_images(*self, access.state_count(*self), 0);
    } else {
        access.free_images(*self);
        access.free_texts(*self);
        access.free_sounds(*self);
        access.clear_states(*self);
    }
    access.free_children(self);
}

/// Drops focus, capture and hover, destroys children and unlinks the window.
template <WindowDisposal disposal, class Record, class Access>
void window_destroy(Record* self, const Access& access) {
    if (self == nullptr) {
        return;
    }
    if (access.focused(*self) != 0) {
        access.desktop_focus(static_cast<Record*>(nullptr));
    }
    if (access.captured() == self) {
        access.release_capture();
    }
    if (access.hover() == self) {
        access.set_hover(static_cast<Record*>(nullptr));
    }
    access.on_destroy(self);
    while (access.child_count(self) > 0) {
        Record* child = access.child_at(self, 0);
        if (child == nullptr) {
            access.remove_child_at(self, 0);
            continue;
        }
        window_destroy<disposal>(child, access);
        if constexpr (disposal == WindowDisposal::separate)
            access.destroy_slot(child);
    }
    if (access.parent(self) != nullptr) {
        access.remove_child(access.parent(self), self);
        if constexpr (disposal == WindowDisposal::combined)
            access.set_parent(*self, static_cast<Record*>(nullptr));
    } else {
        access.desktop_remove(self);
    }
    if constexpr (disposal == WindowDisposal::combined)
        access.destroy_slot(self);
}

/// Depth-first search for a child with this name and, when set, this class.
template <class Record, class Access>
[[nodiscard]] Record*
window_find_named(Record* self, const char* name, const char* class_filter, const Access& access) {
    if (name == nullptr) {
        return nullptr;
    }
    for (int32_t i = 0; i < access.child_count(self); ++i) {
        Record* child = access.child_at(self, i);
        if (child == nullptr) {
            continue;
        }
        if (window_is_named(child, name, access) &&
            (class_filter == nullptr || access.is_class(child, class_filter))) {
            return child;
        }
        Record* found = window_find_named(child, name, class_filter, access);
        if (found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

/// The deepest shown record under a point. Later children win.
template <class Record, class Access>
[[nodiscard]] Record* window_hit_test(Record* self, int32_t x, int32_t y, const Access& access) {
    return deepest_hit(
        self,
        x,
        y,
        [&](const Record* window) { return window_is_shown(window, access); },
        [&](Record* window, int32_t px, int32_t py) { return access.contains(window, px, py); },
        [&](const Record* window) { return access.child_count(window); },
        [&](Record* window, int32_t index) { return access.child_at(window, index); }
    );
}

/// Dispatches one message code to the record's slot. A code with no slot is not handled.
template <class Record, class Msg, class Access>
[[nodiscard]] bool
window_dispatch(Record* self, const Msg* msg, const DispatchCodes& codes, const Access& access) {
    const int32_t code = access.message_code(msg);
    if (code == codes.draw) {
        return access.draw(self);
    }
    if (code == codes.reserved_2) {
        return access.on_reserved_2(self);
    }
    if (code == codes.reserved_3) {
        return access.on_reserved_3(self);
    }
    if (code == codes.focus_gained) {
        return access.focus_gained(self);
    }
    if (code == codes.focus_lost) {
        return access.focus_lost(self);
    }
    if (code == codes.key_down) {
        return access.key_down(self, msg);
    }
    if (code == codes.key_up) {
        return access.key_up(self, msg);
    }
    if (code == codes.mouse_move) {
        return access.mouse_move(self, msg);
    }
    if (code == codes.left_down) {
        return access.left_down(self, msg);
    }
    if (code == codes.left_up) {
        return access.left_up(self, msg);
    }
    if (code == codes.left_double) {
        return access.left_double(self, msg);
    }
    if (code == codes.right_down) {
        return access.right_down(self, msg);
    }
    if (code == codes.right_up) {
        return access.right_up(self, msg);
    }
    if (code == codes.right_double) {
        return access.right_double(self, msg);
    }
    if (code == codes.middle_down) {
        return access.middle_down(self, msg);
    }
    if (code == codes.middle_up) {
        return access.middle_up(self, msg);
    }
    if (code == codes.middle_double) {
        return access.middle_double(self, msg);
    }
    if (code == codes.wheel) {
        return access.wheel(self, msg);
    }
    return false;
}

/// Sends one code in an otherwise empty message.
template <class Record, class Access>
[[nodiscard]] bool
window_send(Record* self, int32_t code, const DispatchCodes& codes, const Access& access) {
    auto msg = access.blank_message(code);
    return window_dispatch(self, &msg, codes, access);
}

/// Draws each child, in order, through the draw code.
template <class Record, class Access>
void window_draw_children(Record* self, const DispatchCodes& codes, const Access& access) {
    auto msg = access.blank_message(codes.draw);
    for (int32_t i = 0; i < access.child_count(self); ++i) {
        Record* child = access.child_at(self, i);
        if (child != nullptr) {
            (void)window_dispatch(child, &msg, codes, access);
        }
    }
}

/// Draws the state image or the background colour, then the children.
///
/// A hidden record takes the plain draw and paints nothing else.
template <class Record, class Access>
[[nodiscard]] bool
window_draw_background(Record* self, const DispatchCodes& codes, const Access& access) {
    if (!window_is_shown(self, access)) {
        return window_plain_draw(self);
    }
    const int32_t current = access.state(*self);
    const bool in_range = current >= 0 && current < access.state_count(*self);
    const int32_t image = in_range ? access.image_at(*self, current) : access.empty_handle();
    if (image >= 0) {
        access.draw_image(
            access.x(*self), access.y(*self), access.width(*self), access.height(*self), image
        );
    } else if (access.color(*self) >= 0) {
        access.fill_color(
            access.x(*self),
            access.y(*self),
            access.width(*self),
            access.height(*self),
            access.color(*self)
        );
    }
    window_draw_children(self, codes, access);
    return window_plain_draw(self);
}

/// The record itself when it is shown and focusable, otherwise the parent's target.
///
/// The parent is asked in the direction `ask` gives. A parent that asked is not asked back.
template <class Record, class Access>
[[nodiscard]] Record* window_default_focus_target(
    Record* self, Record* from, bool backwards, ParentAsk ask, const Access& access
) {
    if (window_is_shown(self, access) && access.focusable(*self) != 0) {
        return self;
    }
    Record* parent = access.parent(self);
    if (parent != nullptr && from != parent) {
        return access.focus_target(parent, self, ask == ParentAsk::same_direction && backwards);
    }
    return nullptr;
}

/// Marks a record so a raise leaves it where it sits among its siblings.
template <class Record, class Access>
void window_keep_place(Record* window, const Access& access) {
    if (window != nullptr) {
        access.set_keep_place(*window, 1);
    }
}

/// Moves a child to the end of its parent and gives it a new creation serial.
template <class Record, class Access>
void window_move_child_last(Record* parent, Record* child, const Access& access) {
    if (parent == nullptr || child == nullptr || access.parent(child) != parent) {
        return;
    }
    if (access.remove_child(parent, child)) {
        access.add_child(parent, child);
    }
    access.set_created(*child, access.next_serial());
}

/// Raises a record: on the desktop when it has no parent, otherwise to the end of the parent.
template <class Record, class Access>
void window_default_raise(Record* self, const Access& access) {
    Record* parent = access.parent(self);
    if (parent == nullptr) {
        access.desktop_raise(self);
        return;
    }
    if (access.keep_place(*self) == 0 && access.remove_child(parent, self)) {
        access.add_child(parent, self);
    }
    access.raise(parent);
}

/// True when the point lies in the record, including the far edges.
template <class Record, class Access>
[[nodiscard]] bool
window_default_contains(Record* self, int32_t x, int32_t y, const Access& access) {
    return contains_rect(*self, x, y, access);
}

/// The latest child hit, or the record itself when none hit.
template <class Record, class Access>
[[nodiscard]] Record*
window_default_child_at(Record* self, int32_t x, int32_t y, const Access& access) {
    return child_at_over(
        self,
        x,
        y,
        [&](Record* window, int32_t px, int32_t py) {
            return access.contains(window, px, py) && window_is_shown(window, access);
        },
        ChildMiss::self,
        HitOrder::last,
        [&](const Record* window) { return access.child_count(window); },
        [&](Record* window, int32_t index) { return access.child_at(window, index); },
        [&](Record* child, int32_t px, int32_t py) { return access.child_hit(child, px, py); }
    );
}

/// Default key press. Shift is read only for Tab. F6 is left for the desktop.
template <class Record, class Msg, class Access>
[[nodiscard]] bool
window_default_key_down(Record* self, const Msg* msg, const KeyCodes& keys, const Access& access) {
    if (msg == nullptr) {
        return false;
    }
    if (nav_command(access.message_key(msg), keys) == NavCommand::f6) {
        return false;
    }
    if (nav_command(access.message_key(msg), keys) == NavCommand::tab) {
        const bool backwards = access.key_is_down(keys.shift);
        Record* owner = access.parent(self) != nullptr ? access.parent(self) : self;
        Record* target = access.focus_target(owner, self, backwards);
        if (target != nullptr) {
            access.desktop_focus(target);
        }
        return true;
    }
    if (access.parent(self) != nullptr) {
        return access.key_down(access.parent(self), msg);
    }
    return false;
}

/// A key release goes to the parent.
template <class Record, class Msg, class Access>
[[nodiscard]] bool window_default_key_up(Record* self, const Msg* msg, const Access& access) {
    if (msg != nullptr && access.parent(self) != nullptr) {
        return access.key_up(access.parent(self), msg);
    }
    return false;
}

/// Whether a pointer move outside an uncaptured window is consumed.
enum class MoveMiss { pass, handle };

/// Sets the cursor when the pointer is over the record or the record holds the capture.
template <class Record, class Msg, class Access>
[[nodiscard]] bool window_default_mouse_move(
    Record* self, const Msg* msg, const Access& access, MoveMiss miss = MoveMiss::pass
) {
    if (msg == nullptr) {
        return false;
    }
    if (access.captured() != self &&
        !access.contains(self, access.message_x(msg), access.message_y(msg))) {
        return miss == MoveMiss::handle;
    }
    access.apply_cursor(access.cursor(*self));
    return true;
}

/// A control may own fixed text and sound slots independent of its visible state count.
enum class ControlSlots { by_state, fixed };

/// Plays a sound from the control's fixed slots or its current state row.
template <class Record, class Access>
void window_play_sound(
    Record* self, int32_t index, const Access& access, ControlSlots slots = ControlSlots::by_state
) {
    if (slots == ControlSlots::fixed || (index >= 0 && index < access.state_count(*self))) {
        access.play_sound(access.sound_at(*self, index));
    }
}

/// Advances the shown cursor when its countdown drops below zero.
/// The frame belongs to the selected sequence. All cursors share one countdown.
/// The owner provides the delay of the newly selected image.
template <class Delay>
void cursor_step_frame(int32_t& frame, int32_t image_count, int32_t& countdown, Delay delay) {
    if (frame < 0 || frame >= image_count) {
        return;
    }
    countdown = static_cast<int32_t>(static_cast<uint32_t>(countdown) - 1U);
    if (countdown < 0) {
        if (++frame >= image_count) {
            frame = 0;
        }
        countdown = delay(frame);
    }
}

/// Runs the pulse slot, then each child subtree.
template <class Record, class Access>
void window_pulse_tree(Record* self, const Access& access) {
    access.pulse(self);
    for (int32_t i = 0; i < access.child_count(self); ++i) {
        Record* child = access.child_at(self, i);
        if (child != nullptr) {
            window_pulse_tree(child, access);
        }
    }
}

/// Reports an event to the parent. A record with no parent does nothing.
template <class Record, class Access>
void window_notify_parent(Record* self, int32_t code, int32_t value, const Access& access) {
    Record* parent = access.parent(self);
    if (parent == nullptr) {
        return;
    }
    access.deliver_notify(parent, self, code, value, access.null_message());
}

/// Plays the activate sound and reports the activated code to the parent, in the caller's order.
template <class Record, class Access>
void button_activate(
    Record* self,
    int32_t sound_index,
    int32_t activated,
    ActivateOrder order,
    const Access& access,
    ControlSlots slots = ControlSlots::by_state
) {
    if (order == ActivateOrder::notify_first) {
        window_notify_parent(self, activated, 0, access);
        window_play_sound(self, sound_index, access, slots);
        return;
    }
    window_play_sound(self, sound_index, access, slots);
    window_notify_parent(self, activated, 0, access);
}

/// Releases capture. A pressed button returns to the rule's release state and activates when hit.
template <class Record, class Msg, class Access>
[[nodiscard]] bool
button_left_up(Record* self, const Msg* msg, const PressRule& rule, const Access& access) {
    if (msg == nullptr) {
        return false;
    }
    access.release_capture();
    int32_t next = 0;
    if (take_press_release(access.state(*self), rule, next)) {
        window_set_state(self, next, access);
        if (access.contains(self, access.message_x(msg), access.message_y(msg))) {
            access.activate(self);
        }
    }
    return true;
}

/// Releases capture, reports scroll_released, and returns a pressed button to unpressed.
template <class Record, class Msg, class Access>
[[nodiscard]] bool scroll_button_left_up(
    Record* self,
    const Msg* msg,
    int32_t pressed,
    int32_t unpressed,
    int32_t released,
    const Access& access
) {
    if (msg == nullptr) {
        return false;
    }
    access.release_capture();
    window_notify_parent(self, released, 0, access);
    if (access.state(*self) == pressed) {
        window_set_state(self, unpressed, access);
    }
    return true;
}

/// Tracks a captured pointer. A disabled button drops the capture. Otherwise the parent hears
/// each drag.
template <class Record, class Msg, class Access>
[[nodiscard]] bool scroll_button_mouse_move(
    Record* self,
    const Msg* msg,
    int32_t disabled,
    int32_t pressed,
    int32_t unpressed,
    int32_t dragged,
    uint32_t button_mask,
    const Access& access
) {
    if (msg == nullptr) {
        return false;
    }
    if ((access.message_buttons(msg) & button_mask) != 0 && access.captured() == self) {
        if (access.state(*self) == disabled) {
            access.release_capture();
            return window_default_mouse_move(self, msg, access);
        }
        const bool inside = access.contains(self, access.message_x(msg), access.message_y(msg));
        window_set_state(self, inside ? pressed : unpressed, access);
        if (access.parent(self) != nullptr) {
            access.deliver_notify(access.parent(self), self, dragged, 0, msg);
        }
    }
    return true;
}

/// Moves a slider from the keyboard. Other keys take the default key handling.
template <class Record, class Msg, class Access>
[[nodiscard]] bool slider_key_down(
    Record* self,
    const Msg* msg,
    const KeyCodes& keys,
    int32_t disabled,
    int32_t key_down_code,
    const Access& access
) {
    if (msg == nullptr || access.state(*self) == disabled ||
        access.message_code(msg) != key_down_code) {
        return false;
    }
    switch (nav_command(access.message_key(msg), keys)) {
    case NavCommand::page_up:
        access.set_slider_value(self, access.slider_index(self) + access.page_step(self));
        return true;
    case NavCommand::page_down:
        access.set_slider_value(self, access.slider_index(self) - access.page_step(self));
        return true;
    case NavCommand::left:
    case NavCommand::down:
        access.set_slider_value(self, access.slider_index(self) - 1);
        return true;
    case NavCommand::up:
    case NavCommand::right:
        access.set_slider_value(self, access.slider_index(self) + 1);
        return true;
    default:
        return window_default_key_down(self, msg, keys, access);
    }
}

/// Gives a slider its range, index, page step, repeat delay and button states.
template <class Record, class Ops, class Access>
void slider_init(
    Record* self,
    const Ops* ops,
    int32_t range,
    int32_t index,
    int32_t page_step,
    int32_t delay,
    int32_t state_count,
    int32_t initial_state,
    const Access& access
) {
    access.init_window(self, ops);
    access.set_range(*self, range);
    access.set_index(*self, index);
    access.set_page_step(*self, page_step);
    store_repeat_delay(*self, delay, access);
    window_set_state_count(self, state_count, access);
    window_set_state(self, initial_state, access);
}

/// Moves a list's selection, or scrolls it in log mode. Other keys take the default handling.
template <class Record, class Msg, class Access>
[[nodiscard]] bool list_key_down(
    Record* self, const Msg* msg, const KeyCodes& keys, int32_t key_down_code, const Access& access
) {
    if (msg == nullptr) {
        return false;
    }
    const bool log = access.log_mode(self) != 0;
    if (access.message_code(msg) == key_down_code) {
        switch (nav_command(access.message_key(msg), keys)) {
        case NavCommand::home:
            if (log) {
                if (access.list_top(self) != 0) {
                    access.list_scroll(self, -access.list_top(self));
                }
            } else if (access.list_selected(self) != 0) {
                access.list_select(self, 0);
            }
            return true;
        case NavCommand::end:
            if (log) {
                access.list_scroll_to_end(self);
            } else if (access.list_selected(self) != access.list_count(self) - 1) {
                access.list_select(self, access.list_count(self) - 1);
            }
            return true;
        case NavCommand::page_up:
            if (log) {
                if (access.list_top(self) > 0) {
                    access.list_scroll(self, -access.list_page(self));
                }
            } else if (access.list_selected(self) > 0) {
                access.list_select(self, access.list_selected(self) - access.list_page(self));
            }
            return true;
        case NavCommand::page_down:
            if (log) {
                if (access.list_last(self) < access.list_count(self) - 1) {
                    access.list_scroll(self, access.list_page(self));
                }
            } else if (access.list_selected(self) < access.list_count(self) - 1) {
                access.list_select(self, access.list_page(self) + access.list_selected(self));
            }
            return true;
        case NavCommand::up:
            if (log) {
                if (access.list_top(self) > 0) {
                    access.list_scroll(self, -1);
                }
            } else if (access.list_selected(self) > 0) {
                access.list_select(self, access.list_selected(self) - 1);
            }
            return true;
        case NavCommand::down:
            if (log) {
                if (access.list_last(self) < access.list_count(self) - 1) {
                    access.list_scroll(self, 1);
                }
            } else if (access.list_selected(self) < access.list_count(self) - 1) {
                access.list_select(self, access.list_selected(self) + 1);
            }
            return true;
        default:
            break;
        }
    }
    return window_default_key_down(self, msg, keys, access);
}

/// Removes the highlight while leaving the caret in place.
/// @param[in,out] edit single-line control
template <class Edit>
void clear_edit_selection(Edit* edit) {
    edit->selection_end = 0;
    edit->selection_start = 0;
}

/// Erases a selection from its first character and clears both ends.
/// @param[in,out] edit single-line control
/// @param erase removes one character at the caret when asked to delete forward
template <class Edit, class Erase>
void gui_erase_edit_span(Edit* edit, Erase erase) {
    int32_t count = static_cast<int32_t>(
        static_cast<uint32_t>(edit->selection_end) - static_cast<uint32_t>(edit->selection_start)
    );
    edit->caret = edit->selection_start;
    for (; count > 0; --count) {
        erase(edit, true);
    }
    clear_edit_selection(edit);
}

/// Steps the caret one character left and moves the selected edge when extending.
/// @param[in,out] edit single-line control
/// @param extend keep the selection anchor
/// @return true when the caret moved and the view may need scrolling
template <class Edit>
[[nodiscard]] bool gui_move_edit_prev(Edit* edit, bool extend) {
    const int32_t caret = edit->caret;
    if (caret == 0) {
        if (!extend) {
            clear_edit_selection(edit);
        }
        return false;
    }
    const auto previous = static_cast<int32_t>(static_cast<uint32_t>(caret) - 1u);
    if (!extend) {
        clear_edit_selection(edit);
        edit->caret = previous;
    } else if (edit->selection_start != edit->selection_end && edit->selection_start < caret) {
        edit->caret = previous;
        edit->selection_end = previous;
    } else {
        if (edit->selection_start == edit->selection_end) {
            edit->selection_end = caret;
        }
        edit->caret = previous;
        edit->selection_start = previous;
    }
    return true;
}

/// Steps the caret one character right and moves the selected edge when extending.
/// @param[in,out] edit single-line control
/// @param extend keep the selection anchor
/// @param length number of characters in the control
/// @return true when the caret moved and the view may need scrolling
template <class Edit>
[[nodiscard]] bool gui_move_edit_next(Edit* edit, bool extend, int32_t length) {
    const int32_t caret = edit->caret;
    if (length <= caret) {
        if (!extend) {
            clear_edit_selection(edit);
        }
        return false;
    }
    if (!extend) {
        clear_edit_selection(edit);
        edit->caret = caret + 1;
    } else if (edit->selection_start != edit->selection_end && caret < edit->selection_end) {
        edit->caret = caret + 1;
        edit->selection_start = caret + 1;
    } else {
        if (edit->selection_start == edit->selection_end) {
            edit->selection_start = caret;
        }
        edit->caret = caret + 1;
        edit->selection_end = caret + 1;
    }
    return true;
}

/// Typing, deletion and caret keys. Shift and Control are read only for the keys that use them.
///
/// The rules say whether a disabled edit passes keys on and whether a composition holds them.
/// The composition is asked only when the rules hold one.
template <class Record, class Msg, class Access>
[[nodiscard]] bool single_edit_key_down(
    Record* self,
    const Msg* msg,
    const KeyCodes& keys,
    int32_t disabled_state,
    TextKeyRules rules,
    const Access& access
) {
    if (msg == nullptr) {
        return false;
    }
    const int32_t k = access.message_key(msg);
    const TextKeyGate gate = text_key_gate(
        k,
        keys,
        TextKeyOptions{
            .skip_when_disabled = rules.skip_when_disabled,
            .hold_composition = rules.hold_composition,
            .disabled = access.state(*self) == disabled_state,
            .composing = rules.hold_composition && access.is_composing(self),
        }
    );
    if (gate == TextKeyGate::pass) {
        return window_default_key_down(self, msg, keys, access);
    }
    if (gate == TextKeyGate::hold) {
        return true;
    }
    const bool editable = !key_in_nav_span(k, keys) && k >= 0 && access.character_taken(k);
    if (editable) {
        if (access.selected(self)) {
            access.erase_selection(self);
        }
        access.insert_char(self, k);
        if (access.wants_change(self)) {
            access.notify_changed(self);
        }
        return true;
    }
    switch (nav_command(k, keys)) {
    case NavCommand::end:
        access.move_end(self, access.key_is_down(keys.shift));
        return true;
    case NavCommand::backspace:
        if (access.selected(self)) {
            access.erase_selection(self);
        } else {
            access.erase_char(self, false);
        }
        return true;
    case NavCommand::del:
        if (access.selected(self)) {
            access.erase_selection(self);
        } else {
            access.erase_char(self, true);
        }
        return true;
    case NavCommand::home:
        access.move_home(self, access.key_is_down(keys.shift));
        return true;
    case NavCommand::left:
        if (access.key_is_down(keys.control)) {
            access.move_word_left(self, access.key_is_down(keys.shift));
        } else {
            access.move_left(self, access.key_is_down(keys.shift));
        }
        return true;
    case NavCommand::right:
        if (access.key_is_down(keys.control)) {
            access.move_word_right(self, access.key_is_down(keys.shift));
        } else {
            access.move_right(self, access.key_is_down(keys.shift));
        }
        return true;
    default:
        break;
    }
    return window_default_key_down(self, msg, keys, access);
}

/// Replaces an edit box's text, then trims it until the shown text fits.
///
/// The caller measures the text (its bytes and characters within capacity and byte_limit),
/// copies and terminates it. `stop` says whether an empty field also ends the trim loop.
template <class Record, class Access>
void edit_box_set_caption(
    Record* self,
    const char* text,
    int32_t capacity,
    int32_t byte_limit,
    TrimStop stop,
    const Access& access
) {
    if (text == nullptr) {
        return;
    }
    access.set_composition(self, nullptr);
    const TextMeasure measure = access.measure_text(text, capacity, byte_limit);
    if (measure.bytes > 0) {
        access.copy_text(self, text, measure.bytes);
    }
    access.terminate_text(self, measure.bytes);
    access.set_text_length(self, measure.chars);
    access.set_caret(self, measure.chars);
    trim_while(
        [&] {
            return access.usable_width(self) < access.shown_width(self) &&
                   (stop == TrimStop::never || access.text_length(self) > 0);
        },
        [&] { access.delete_char(self, false); }
    );
}

/// Typing and caret keys for an edit box. A composition holds every key but Escape.
///
/// A typed key goes to the caller's insert_key, which stores it as the field's text does.
template <class Record, class Msg, class Access>
[[nodiscard]] bool
edit_box_key_down(Record* self, const Msg* msg, const KeyCodes& keys, const Access& access) {
    if (msg == nullptr) {
        return false;
    }
    const int32_t k = access.message_key(msg);
    const TextKeyGate gate = text_key_gate(
        k,
        keys,
        TextKeyOptions{
            .skip_when_disabled = false,
            .hold_composition = true,
            .disabled = false,
            .composing = access.is_composing(self),
        }
    );
    if (gate == TextKeyGate::hold) {
        return true;
    }
    const bool typed = !key_in_nav_span(k, keys) && k >= 0 && access.character_taken(k);
    if (typed) {
        access.insert_key(self, k);
        return true;
    }
    switch (nav_command(k, keys)) {
    case NavCommand::del:
        access.delete_char(self, true);
        return true;
    case NavCommand::backspace:
        access.delete_char(self, false);
        return true;
    case NavCommand::left:
        if (access.caret(self) != 0) {
            access.set_caret(self, access.caret(self) - 1);
        } else {
            access.beep();
        }
        return true;
    case NavCommand::right:
        if (access.caret(self) < access.text_length(self)) {
            access.set_caret(self, access.caret(self) + 1);
        } else {
            access.beep();
        }
        return true;
    case NavCommand::home:
        if (access.caret(self) != 0) {
            access.set_caret(self, 0);
            return window_default_key_down(self, msg, keys, access);
        }
        access.beep();
        break;
    case NavCommand::end:
        if (access.caret(self) != access.text_length(self)) {
            access.set_caret(self, access.text_length(self));
            return window_default_key_down(self, msg, keys, access);
        }
        access.beep();
        break;
    default:
        break;
    }
    return window_default_key_down(self, msg, keys, access);
}

/// Index where a focus scan starts: after `from` when it is a child, else an end.
template <class Record, class Access>
[[nodiscard]] int32_t scan_start(
    const Record* self,
    const Record* from,
    bool backwards,
    bool wrap,
    bool* found,
    const Access& access
) {
    const int32_t count = access.child_count(self);
    *found = false;
    for (int32_t i = 0; i < count; ++i) {
        if (access.child_at(self, i) == from) {
            *found = true;
            int32_t next = backwards ? i - 1 : i + 1;
            if (wrap) {
                next = next < 0 ? count - 1 : (next > count - 1 ? 0 : next);
            }
            return next;
        }
    }
    return backwards ? count - 1 : 0;
}

/// The first child, wrapping, whose focus target is set.
template <class Record, class Access>
[[nodiscard]] Record*
scan_children_wrapping(Record* self, Record* from, bool backwards, const Access& access) {
    const int32_t count = access.child_count(self);
    if (count == 0) {
        return nullptr;
    }
    bool found = false;
    int32_t index = scan_start(self, from, backwards, true, &found, access);
    const int32_t stop = index;
    do {
        Record* child = access.child_at(self, index);
        if (child != nullptr) {
            Record* target = access.focus_target(child, self, backwards);
            if (target != nullptr) {
                return target;
            }
        }
        index = backwards ? (index - 1 < 0 ? count - 1 : index - 1)
                          : (index + 1 > count - 1 ? 0 : index + 1);
    } while (index != stop);
    return nullptr;
}

/// A shown dialog keeps focus among its children, else on itself. A hidden one uses the default.
template <class Record, class Access>
[[nodiscard]] Record* dialog_focus_target(
    Record* self, Record* from, bool backwards, ParentAsk ask, const Access& access
) {
    if (!window_is_shown(self, access)) {
        return window_default_focus_target(self, from, backwards, ask, access);
    }
    Record* target = scan_children_wrapping(self, from, backwards, access);
    return target != nullptr ? target : self;
}

/// A press on a dialog is handled. A press outside it beeps. The message is not null.
template <class Record, class Msg, class Access>
[[nodiscard]] bool dialog_click(Record* self, const Msg* msg, const Access& access) {
    if (!access.contains(self, access.message_x(msg), access.message_y(msg))) {
        access.beep();
    }
    return true;
}

/// An open frame scans its children. A minimised frame, or a miss, uses the default target.
template <class Record, class Access>
[[nodiscard]] Record*
iwnd_focus_target(Record* self, Record* from, bool backwards, ParentAsk ask, const Access& access) {
    if (access.minimized(self) == 0) {
        Record* target = scan_children_wrapping(self, from, backwards, access);
        if (target != nullptr) {
            return target;
        }
    }
    return window_default_focus_target(self, from, backwards, ask, access);
}

/// Starts a drag when the press is inside the frame.
template <class Record, class Msg, class Access>
[[nodiscard]] bool iwnd_left_down(Record* self, const Msg* msg, const Access& access) {
    if (msg == nullptr) {
        return false;
    }
    if (access.contains(self, access.message_x(msg), access.message_y(msg))) {
        access.capture(self);
        access.set_dragging(self, 1);
        access.set_drag_point(self, access.message_x(msg), access.message_y(msg));
    }
    return true;
}

/// Drags a frame. An open frame moves with its children. A minimised icon stays on the desktop.
template <class Record, class Msg, class Access>
[[nodiscard]] bool
iwnd_mouse_move(Record* self, const Msg* msg, int32_t margin, const Access& access) {
    if (msg == nullptr) {
        return false;
    }
    if (access.dragging(self) != 0) {
        int32_t dx = access.message_x(msg) - access.drag_x(self);
        int32_t dy = access.message_y(msg) - access.drag_y(self);
        if (access.minimized(self) == 0) {
            window_move_by(self, dx, dy, margin, access);
        } else {
            const int32_t area_w = access.desktop_width();
            const int32_t area_h = access.desktop_height();
            if (dx + access.x(*self) < 0) {
                dx = -access.x(*self);
            } else if (area_w < access.width(*self) + access.x(*self) + dx) {
                dx = (area_w - access.width(*self)) - access.x(*self);
            }
            if (dy + access.y(*self) < 0) {
                dy = -access.y(*self);
            } else if (area_h < access.height(*self) + access.y(*self) + dy) {
                dy = (area_h - access.height(*self)) - access.y(*self);
            }
            access.set_x(*self, access.x(*self) + dx);
            access.set_y(*self, access.y(*self) + dy);
        }
        access.set_drag_point(self, access.message_x(msg), access.message_y(msg));
    }
    return true;
}

} // namespace ops
} // namespace oa::boneyards
