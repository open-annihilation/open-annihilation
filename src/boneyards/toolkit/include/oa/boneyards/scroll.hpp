// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Scroll bars, their arrow buttons and the lists they scroll.
#pragma once

#include <algorithm>
#include <utility>

#include "oa/boneyards/controls.hpp"

namespace oa::boneyards::ops {

/// A position count uses rounded integer steps. An inclusive maximum
/// uses fractional positions truncated after scaling.
enum class SliderRange { count, maximum };

/// A list can keep its own page size or leave paging to the slider.
enum class ListPage { visible_rows, unchanged };

/// Controls the extra work done on release, removal and layout.
struct ScrollRules {
    SliderRange range{};
    ListPage page{};
    bool reset_repeat{};
    bool unlink_parent{};
    bool update_after_refill{};
    uint32_t buttons{};
    int32_t activated{};
    int32_t changed{};
    int32_t dragged{};
    int32_t released{};
};

/// Presses a scroll button, activating it immediately on the first press.
template <class Window, class Access>
bool scroll_button_left_down(Window* self, const ControlRules& rules, const Access& access) {
    const int32_t state = access.state(*self);
    button_left_down(self, rules, access);
    if (state != face::pressed && state != face::disabled)
        control_activate(self, ActivateOrder::sound_first, rules, access);
    return true;
}

/// Inserts a window once. A negative position appends. Full lists with
/// fewer than two entries add one slot, then double on each growth.
template <class List, class Window, class Access>
void list_add_unique(List* list, Window* window, int32_t position, const Access& access) {
    if (!window)
        return;
    for (int32_t i = 0; i < access.window_count(list); ++i)
        if (access.window_at(list, i) == window)
            return;
    const int32_t count = access.window_count(list);
    if (count == access.window_capacity(list))
        access.grow_windows(list, count < 2 ? count + 1 : count * 2);
    const int32_t slot = position < 0 ? count : std::min(position, count);
    access.insert_window(list, slot, window);
}

/// Adds signed coordinates with 32-bit wrap.
inline int32_t scroll_add(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

/// Subtracts signed coordinates with 32-bit wrap.
inline int32_t scroll_sub(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

/// Rounds a scaled position by adding half the denominator before division.
inline int32_t rounded_step(int32_t distance, int32_t scale, int32_t denominator) {
    const auto product = static_cast<uint32_t>(distance) * static_cast<uint32_t>(scale);
    const int32_t numerator = scroll_add(static_cast<int32_t>(product), denominator / 2);
    return static_cast<int32_t>(static_cast<int64_t>(numerator) / denominator);
}

/// Products of two signed coordinates fit in 64 bits. Truncate before
/// keeping the low 32 bits, even when the origin takes the result past an edge.
inline int32_t truncate_step(double position) {
    return static_cast<int32_t>(static_cast<int64_t>(position));
}

/// Changes the track and every button still attached to it.
template <class Window, class Access>
void slider_state(Window* self, int32_t state, const Access& access) {
    window_set_state(self, state, access);
    for (int32_t i = 0; i < access.child_count(self); ++i)
        window_set_state(access.child_at(self, i), state, access);
}

/// Enables the slider and its buttons.
template <class Window, class Access>
void slider_enable(Window* self, const Access& access) {
    slider_state(self, face::unpressed, access);
}

/// Disables the slider and its buttons.
template <class Window, class Access>
void slider_disable(Window* self, const Access& access) {
    slider_state(self, face::disabled, access);
}

/// Returns the stored range in the caller's units.
template <class Slider, class Access>
int32_t slider_range(const Slider* self, const Access& access) {
    return access.slider_range(self);
}

/// Returns the thumb's current index.
template <class Slider, class Access>
int32_t slider_index(Slider* self, const Access& access) {
    return access.slider_index(self);
}

/// Returns the highest index on the track.
template <class Slider, class Access>
int32_t slider_maximum(const Slider* self, const Access& access) {
    const int32_t range = slider_range(self, access);
    return Access::scroll_rules.range == SliderRange::count ? scroll_sub(range, 1) : range;
}

/// A square slider runs vertically.
template <class Window, class Access>
bool horizontal_track(Window* w, const Access& access) {
    return access.height(*w) < access.width(*w);
}

/// True when the increasing arrow lies before the decreasing one.
template <class Window, class Access>
bool slider_reversed(Window* self, const Access& access) {
    auto* inc = window_find_named(self, "incbutton", nullptr, access);
    auto* dec = window_find_named(self, "decbutton", nullptr, access);
    if (!inc || !dec)
        return false;
    return horizontal_track(self, access) ? access.x(*inc) < access.x(*dec)
                                          : access.y(*inc) < access.y(*dec);
}

/// Endpoints of the thumb centre, in screen pixels.
struct SliderTrack {
    int32_t low{};
    int32_t high{};
};

/// Measures half the thumb along the slider's axis.
template <class Window, class Access>
int32_t half_thumb(Window* thumb, bool across, const Access& access) {
    if (!thumb)
        return 0;
    return (across ? access.width(*thumb) : access.height(*thumb)) / 2;
}

/// Insets the space between the arrows by half the thumb at each end.
/// With either arrow missing the track spans the whole window.
template <class Window, class Access>
SliderTrack slider_track(Window* self, const Access& access) {
    auto* inc = window_find_named(self, "incbutton", nullptr, access);
    auto* dec = window_find_named(self, "decbutton", nullptr, access);
    auto* thumb = window_find_named(self, "sbutton", nullptr, access);
    const bool across = horizontal_track(self, access);
    const int32_t half = half_thumb(thumb, across, access);
    auto start = [&](Window* w) { return across ? access.x(*w) : access.y(*w); };
    auto end = [&](Window* w) {
        return scroll_add(start(w), across ? access.width(*w) : access.height(*w));
    };
    if (!inc || !dec)
        return {scroll_add(start(self), half), scroll_sub(end(self), half)};
    if (start(inc) < start(dec))
        std::swap(inc, dec);
    return {scroll_add(end(dec), half), scroll_sub(start(inc), half)};
}

/// Converts an index to the thumb centre. Fractional tracks divide first
/// and truncate only after adding the screen origin.
template <class Slider, class Access>
int32_t slider_position(Slider* slider, int32_t index, const Access& access) {
    auto* self = &access.window_of(*slider);
    const int32_t maximum = slider_maximum(slider, access);
    if (slider_reversed(self, access))
        index = scroll_sub(maximum, index);
    const auto track = slider_track(self, access);
    const int32_t span = scroll_sub(track.high, track.low);
    if constexpr (Access::scroll_rules.range == SliderRange::count) {
        if (maximum <= 0)
            return track.low;
        return scroll_add(track.low, rounded_step(span, index, maximum));
    } else {
        if (maximum == 0)
            return 0;
        const double fraction = static_cast<double>(index) / maximum;
        return truncate_step(fraction * span + track.low);
    }
}

/// Clamps an index and places the thumb without notifying the parent.
template <class Slider, class Access>
void slider_set_index(Slider* slider, int32_t index, const Access& access) {
    const int32_t maximum = slider_maximum(slider, access);
    access.set_index(*slider, index < 0 ? 0 : (index > maximum ? maximum : index));
    auto* self = &access.window_of(*slider);
    auto* thumb = window_find_named(self, "sbutton", nullptr, access);
    if (!thumb)
        return;
    const bool across = horizontal_track(self, access);
    const int32_t half = half_thumb(thumb, across, access);
    const int32_t pos =
        scroll_sub(slider_position(slider, slider_index(slider, access), access), half);
    if (across)
        access.set_x(*thumb, pos);
    else
        access.set_y(*thumb, pos);
}

/// Sets the index and reports activation even when the index stays the same.
template <class Slider, class Access>
void slider_set_value(Slider* slider, int32_t index, const Access& access) {
    slider_set_index(slider, index, access);
    window_notify_parent(&access.window_of(*slider), Access::scroll_rules.activated, 0, access);
}

/// Pages beyond the thumb only when the press also clears the neighbouring position.
template <class Slider, class Access>
void slider_page_towards_press(Slider* slider, const Access& access) {
    auto* self = &access.window_of(*slider);
    auto* thumb = window_find_named(self, "sbutton", nullptr, access);
    const bool across = horizontal_track(self, access);
    const int32_t half = half_thumb(thumb, across, access);
    const int32_t pressed = across ? access.press_x(slider) : access.press_y(slider);
    auto position = [&](int32_t delta) {
        return slider_position(slider, scroll_add(slider_index(slider, access), delta), access);
    };
    const bool before = pressed < scroll_sub(position(0), half) && pressed < position(-1);
    if (!before && (pressed <= scroll_add(position(0), half) || pressed <= position(1)))
        return;
    const bool subtract = before != slider_reversed(self, access);
    const int32_t index = slider_index(slider, access);
    const int32_t step = access.page_step(slider);
    slider_set_value(slider, subtract ? scroll_sub(index, step) : scroll_add(index, step), access);
}

/// Starts an arrow immediately and repeats it after the delay.
template <class Slider, class Access>
void slider_arrow(Slider* slider, int32_t step, const Access& access) {
    const int32_t count = access.repeat_count(slider);
    const bool repeating = access.repeat_delay(slider) < count;
    if (repeating || count == 0)
        slider_set_value(slider, scroll_add(slider_index(slider, access), step), access);
    if (!repeating)
        access.set_repeat_count(slider, scroll_add(access.repeat_count(slider), 1));
}

/// Routes arrow presses, releases and thumb drags to the track.
template <class Slider, class Note, class Access>
void slider_on_notify(Slider* slider, const Note* note, const Access& access) {
    auto* self = &access.window_of(*slider);
    if (!note || access.state(*self) == face::disabled)
        return;
    constexpr auto rules = Access::scroll_rules;
    const int32_t code = access.notify_code(note);
    if (code == rules.released)
        access.set_repeat_count(slider, 0);
    auto* source = access.notify_source(note);
    if (window_is_named(source, "decbutton", access)) {
        if (code == rules.activated)
            slider_arrow(slider, -1, access);
        return;
    }
    if (window_is_named(source, "incbutton", access)) {
        if (code == rules.activated)
            slider_arrow(slider, 1, access);
        return;
    }
    if (!window_is_named(source, "sbutton", access) || code != rules.dragged)
        return;
    const auto* msg = access.drag_message(note);
    if (!msg)
        return;
    const auto track = slider_track(self, access);
    const int32_t span = scroll_sub(track.high, track.low);
    if (span == 0)
        return;
    const int32_t pos =
        horizontal_track(self, access) ? access.message_x(msg) : access.message_y(msg);
    const int32_t distance = scroll_sub(pos, track.low);
    const int32_t maximum = slider_maximum(slider, access);
    int32_t index{};
    if constexpr (rules.range == SliderRange::count) {
        if (span == 1)
            return;
        index = rounded_step(distance, maximum, scroll_sub(span, 1));
    } else {
        index = truncate_step(static_cast<double>(distance) * maximum / span);
    }
    if (slider_reversed(self, access))
        index = scroll_sub(maximum, index);
    slider_set_value(slider, index, access);
}

/// Records the press and captures and pages a newly pressed track.
template <class Slider, class Msg, class Access>
bool slider_left_down(Slider* slider, const Msg* msg, const Access& access) {
    auto* self = &access.window_of(*slider);
    if (!msg || access.state(*self) == face::disabled)
        return false;
    access.set_repeat_count(slider, 0);
    access.set_press(slider, access.message_x(msg), access.message_y(msg));
    if (!access.track_pressed(self)) {
        access.capture(self);
        window_set_state(self, face::pressed, access);
        slider_page_towards_press(slider, access);
    }
    return true;
}

/// Releases an enabled track and restores its resting face.
template <class Slider, class Access>
bool slider_left_up(Slider* slider, const Access& access) {
    auto* self = &access.window_of(*slider);
    if (access.state(*self) == face::disabled)
        return false;
    access.release_capture();
    window_set_state(self, face::unpressed, access);
    if constexpr (Access::scroll_rules.reset_repeat)
        access.set_repeat_count(slider, 0);
    return true;
}

/// Tracks the held pointer while this slider owns the capture.
template <class Slider, class Msg, class Access>
bool slider_mouse_move(Slider* slider, const Msg* msg, const Access& access) {
    if (!msg)
        return false;
    auto* self = &access.window_of(*slider);
    if (access.state(*self) != face::disabled &&
        (access.message_buttons(msg) & Access::scroll_rules.buttons) != 0 &&
        access.captured() == self) {
        const bool inside = control_hit(self, msg, access);
        if (inside)
            access.set_press(slider, access.message_x(msg), access.message_y(msg));
        window_set_state(self, inside ? face::pressed : face::unpressed, access);
    }
    return true;
}

/// Advances the repeat delay or pages a held track.
template <class Slider, class Access>
void slider_pulse(Slider* slider, const Access& access) {
    auto* self = &access.window_of(*slider);
    if (!access.track_pressed(self) || access.state(*self) == face::disabled)
        return;
    const int32_t count = access.repeat_count(slider);
    if (access.repeat_delay(slider) < count)
        slider_page_towards_press(slider, access);
    else
        access.set_repeat_count(slider, scroll_add(count, 1));
}

/// Builds the list and its two selection brushes in caller-owned storage.
template <class List, class Table, class Access>
List* list_box_init(List* list, const Table* table, const Access& access) {
    access.init_list(list, table);
    access.set_list_limit(list, 500);
    access.set_highlight(list, access.empty_handle());
    access.set_focused_highlight(list, access.empty_handle());
    access.set_highlight(list, access.create_color(158, 110, 45, 75));
    access.set_focused_highlight(list, access.create_color(111, 0, 206, 100));
    return list;
}

/// Releases each live selection brush before the base window.
template <class List, class Access>
void list_destroy(List* list, const Access& access) {
    access.prepare_list_release(list);
    if (access.highlight(list) > access.empty_handle())
        access.release_color(access.highlight(list));
    if (access.focused_highlight(list) > access.empty_handle())
        access.release_color(access.focused_highlight(list));
    access.release_list(list);
}

/// Finds the named slider by class even when other controls share its name.
template <class Window, class Access>
auto list_slider(Window* self, const Access& access) {
    return access.as_slider(window_find_named(self, "slider", "Slider", access));
}

/// Stacks rows below the first visible one, then brings earlier rows
/// back while they fit. A row touching the bottom edge is hidden.
/// Some lists apply each pending slider update as the layout returns.
template <class List, class Access>
void list_layout(List* list, const Access& access) {
    auto* self = &access.window_of(*list);
    constexpr auto rules = Access::scroll_rules;
    for (;;) {
        int32_t previous_height = access.height(*self);
        int32_t offset = 0;
        int32_t hidden = 0;
        auto* slider = list_slider(self, access);
        for (int32_t i = 1; i < access.child_count(self); ++i) {
            auto* item = access.child_at(self, i);
            if (!slider || !item)
                continue;
            access.move_item(item, access.x(*self), scroll_add(access.y(*self), offset));
            if (i == access.list_top(list))
                previous_height = access.height(*item);
            const int32_t bottom = scroll_add(offset, access.height(*item));
            if (i < scroll_add(access.list_top(list), 1) || access.height(*self) <= bottom) {
                access.set_shown(*item, 0);
                ++hidden;
            } else {
                access.set_shown(*item, 1);
                access.set_list_last(list, i - 1);
                offset = bottom;
            }
        }
        if (access.bottom_align(list)) {
            const int32_t shift = scroll_sub(access.height(*self), offset);
            for (int32_t i = 0; i < access.child_count(self); ++i) {
                auto* item = access.child_at(self, i);
                if (!window_is_named(item, "slider", access) && window_is_shown(item, access))
                    access.move_item(item, access.x(*item), scroll_add(access.y(*item), shift));
            }
        }
        if (hidden != 0 && access.list_top(list) > 0 &&
            scroll_add(previous_height, offset) < access.height(*self)) {
            access.set_list_top(list, access.list_top(list) - 1);
            if constexpr (rules.update_after_refill)
                list_layout(list, access);
            else
                continue;
        }
        if (auto* bar = list_slider(self, access)) {
            auto& window = access.window_of(*bar);
            access.set_list_range(bar, rules.range == SliderRange::count ? hidden + 1 : hidden);
            slider_set_index(bar, scroll_sub(hidden, access.list_top(list)), access);
            if (hidden == 0) {
                if (access.hide_slider(list))
                    access.set_shown(window, 0);
                else
                    slider_disable(&window, access);
            } else {
                if (access.state(window) == face::disabled)
                    slider_enable(&window, access);
                access.set_shown(window, 1);
            }
        }
        if constexpr (rules.page == ListPage::visible_rows) {
            const int32_t span = scroll_sub(access.list_last(list), access.list_top(list));
            const int32_t page = span == 0 ? 0 : scroll_add(span, 1);
            access.set_list_page(list, page);
            if (slider)
                access.set_page_step(*slider, page);
        }
        return;
    }
}

/// Attaches a hidden row at the list origin, evicting the oldest row when full.
template <class List, class Window, class Access>
void list_box_insert(List* list, Window* item, int32_t position, const Access& access) {
    if (!item)
        return;
    auto* self = &access.window_of(*list);
    access.move_item(item, access.x(*self), access.y(*self));
    access.set_shown(*item, 0);
    access.attach_item(item, self, position);
    const int32_t count = scroll_add(access.list_count(list), 1);
    if (access.list_limit(list) < count) {
        if (access.child_count(self) > 0) {
            const int32_t first = list_slider(self, access) ? 1 : 0;
            if (first < access.child_count(self)) {
                if (auto* oldest = access.child_at(self, first))
                    access.destroy_window(oldest);
            }
        }
    } else
        access.set_list_count(list, count);
    list_layout(list, access);
}

/// Returns the child after the reserved slider slot. Index -1 names the slider.
template <class List, class Access>
auto list_box_item(List* list, int32_t index, const Access& access) {
    auto* self = &access.window_of(*list);
    const int32_t child = scroll_add(index, 1);
    return child < 0 || child >= access.child_count(self) ? nullptr : access.child_at(self, child);
}

/// Removes one non-slider child and shifts selection and view with its row.
template <class List, class Window, class Access>
void list_box_remove(List* list, Window* item, const Access& access) {
    auto* self = &access.window_of(*list);
    int32_t index = 0;
    for (int32_t i = 0; i < access.child_count(self); ++i) {
        auto* child = access.child_at(self, i);
        if (access.is_class(child, "Slider"))
            continue;
        if (child == item) {
            access.set_list_count(list, scroll_sub(access.list_count(list), 1));
            const int32_t selected = access.selection_index(list);
            if (index <= selected && selected != 0)
                access.set_list_selected(list, selected - 1);
            const int32_t top = access.list_top(list);
            if (index <= top && top != 0) {
                access.set_list_top(list, top - 1);
                access.set_list_last(list, scroll_sub(access.list_last(list), 1));
            }
            access.remove_child_at(self, i);
            if constexpr (Access::scroll_rules.unlink_parent)
                access.set_parent(*item, nullptr);
            list_layout(list, access);
            return;
        }
        ++index;
    }
}

/// Destroys rows in order, keeping a leading slider and resetting the view.
template <class List, class Access>
void list_box_clear(List* list, const Access& access) {
    auto* self = &access.window_of(*list);
    while (access.child_count(self) > 0) {
        const int32_t first = access.is_class(access.child_at(self, 0), "Slider") ? 1 : 0;
        if (first >= access.child_count(self))
            break;
        access.destroy_window(access.child_at(self, first));
    }
    access.set_list_count(list, 0);
    access.set_list_top(list, 0);
    access.set_list_selected(list, 0);
    access.set_list_last(list, 0);
    if constexpr (Access::scroll_rules.page == ListPage::visible_rows)
        access.set_list_page(list, 0);
    list_layout(list, access);
}

/// Clamps the requested row and reveals a changed selection before reporting it.
template <class List, class Access>
void list_box_select(List* list, int32_t index, const Access& access) {
    if (!access.can_select(list))
        return;
    if (index < 0)
        index = 0;
    if (access.list_count(list) <= index)
        index = scroll_sub(access.list_count(list), 1);
    if (access.selection_index(list) == index)
        return;
    access.set_list_selected(list, index);
    if (index <= access.list_top(list))
        access.set_list_top(list, index);
    if (access.list_last(list) <= index)
        access.set_list_top(
            list, scroll_add(access.list_top(list), scroll_sub(index, access.list_last(list)))
        );
    list_layout(list, access);
    window_notify_parent(&access.window_of(*list), Access::scroll_rules.activated, 0, access);
}

/// Brings the selected row into view and lays the rows out again.
template <class List, class Access>
void list_reveal_selection(List* list, const Access& access) {
    if (!access.can_select(list))
        return;
    const int32_t selected = access.selection_index(list);
    const int32_t top = access.list_top(list);
    const int32_t last = access.list_last(list);
    if (selected < top)
        access.set_list_top(list, selected);
    else if (last < selected)
        access.set_list_top(list, scroll_add(scroll_sub(top, last), selected));
    list_layout(list, access);
}

/// Scrolls from the slider or selects a visible row through the list's handler.
/// Change notices also go to the parent when the row lies outside the view.
template <class List, class Note, class Access>
void list_on_notify(List* list, const Note* note, const Access& access) {
    if (!note)
        return;
    auto* source = access.notify_source(note);
    constexpr auto rules = Access::scroll_rules;
    const int32_t code = access.notify_code(note);
    if (window_is_named(source, "slider", access)) {
        if (code == rules.activated) {
            auto* bar = access.as_slider(source);
            const int32_t top = scroll_sub(slider_maximum(bar, access), slider_index(bar, access));
            if (access.list_top(list) != top) {
                access.set_list_top(list, top);
                list_layout(list, access);
            }
        }
        return;
    }
    auto* self = &access.window_of(*list);
    if ((code != rules.activated && code != rules.changed) || access.child_count(self) == 0)
        return;
    if (access.can_select(list)) {
        for (int32_t i = 1; i < access.child_count(self); ++i) {
            const int32_t item = i - 1;
            if (source == access.child_at(self, i) && access.list_top(list) <= item &&
                item <= access.list_last(list)) {
                access.list_select(list, item);
                break;
            }
        }
    }
    if (access.notify_code(note) == rules.changed)
        window_notify_parent(self, rules.changed, 0, access);
}

} // namespace oa::boneyards::ops
