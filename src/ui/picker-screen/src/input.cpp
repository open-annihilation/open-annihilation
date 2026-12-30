// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/picker_screen/input.hpp"

#include "oa/base/game_math/wrap.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/kit/theme.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <variant>

namespace oa::ui::picker_screen {
namespace {

using Bar = ScreenState::Bar;
using Hold = ScreenState::PointerHold;
using oa::base::game_math::wrap_abs;

/// A row's height when the list shows none, in points.
constexpr int32_t fallback_row_height = 34;
/// The largest turn of the wheel that is taken, in notches.
constexpr float most_notches = 1000000.f;

/// Returns how far a pane is scrolled, from the parts clipped to its port.
///
/// @param list the display list
/// @param port the pane
/// @param step how far one notch moves it, in points
/// @return the scroll; not ok when nothing is clipped to the port
PaneScroll scroll_geometry(const kit::DisplayList& list, const kit::Rect& port, int32_t step) {
    PaneScroll scroll;
    scroll.port = port;
    scroll.step = step;
    int32_t top = std::numeric_limits<int32_t>::max();
    int32_t bottom = std::numeric_limits<int32_t>::min();
    const auto grow = [&](const kit::Rect& clip, const kit::Rect& rect) {
        if (!same_rect(clip, port))
            return;
        scroll.ok = true;
        top = std::min(top, rect.y);
        bottom = std::max(bottom, rect.y + rect.height);
    };
    for (const kit::Item& item : list.items)
        grow(item.clip, item.rect);
    for (const kit::Control& control : list.controls)
        grow(control.clip, control.rect);
    if (!scroll.ok)
        return scroll;
    scroll.limit = kit::ScrollArea::limit_for(bottom - top, port.height);
    scroll.offset = std::min(std::max(port.y - top, int32_t{0}), scroll.limit);
    return scroll;
}

/// Returns the details' scroll: the clip their controls share.
///
/// @param list the display list
/// @param step how far a notch of the wheel moves them, in points
/// @return the scroll; not ok while no details show
PaneScroll details_scroll_of(const kit::DisplayList& list, int32_t step = 0) {
    for (const kit::Control& control : list.controls) {
        if (control.group == controls::details_group &&
            control.kind != kit::ControlKind::scroll_bar && control.clip.width > 0 &&
            control.clip.height > 0)
            return scroll_geometry(list, control.clip, step);
    }
    return {};
}

/// Returns a pane's scroll.
///
/// @param list the display list
/// @param in_details true for the details, false for the list
/// @param details_step how far a notch moves the details, in points
/// @return the scroll
PaneScroll scroll_of(const kit::DisplayList& list, bool in_details, int32_t details_step = 0) {
    return in_details ? details_scroll_of(list, details_step) : list_scroll_of(list);
}

/// Scrolls a pane to an offset.
///
/// @param[in,out] state the screen's state
/// @param in_details true for the details
/// @param scroll the pane's scroll now
/// @param offset the offset
/// @return true when it moved
bool scroll_to(ScreenState& state, bool in_details, const PaneScroll& scroll, int32_t offset) {
    if (offset == scroll.offset)
        return false;
    (in_details ? state.details_scroll : state.list_scroll) = offset;
    return true;
}

/// Returns the offset nearest a pane's own that shows a part of it whole.
///
/// @param scroll the pane
/// @param part the part, in window points
/// @return the offset
int32_t offset_showing(const PaneScroll& scroll, const kit::Rect& part) {
    const int32_t top = part.y + scroll.offset - scroll.port.y;
    const int32_t lowest = top + part.height - scroll.port.height;
    return std::clamp(
        std::min(std::max(scroll.offset, lowest), top),
        int32_t{0},
        std::max(scroll.limit, int32_t{0})
    );
}

/// Tells whether a turn of the wheel is one the picker takes.
///
/// @param notches the turn
/// @return false when it is not finite or past the largest
bool usable_turn(float notches) {
    return std::isfinite(notches) && notches <= most_notches && notches >= -most_notches;
}

/// Turns a pane by the wheel.
///
/// @param[in,out] state the screen's state
/// @param scroll the pane
/// @param in_details true for the details
/// @param notches the turn; positive towards the top
/// @return true when it moved
bool turn_pane(ScreenState& state, const PaneScroll& scroll, bool in_details, float notches) {
    if (!scroll.ok || !usable_turn(notches))
        return false;
    kit::WheelCarry& carry = in_details ? state.details_wheel : state.list_wheel;
    return scroll_to(
        state,
        in_details,
        scroll,
        kit::wheel_offset(carry, notches, scroll.step, scroll.offset, scroll.limit)
    );
}

/// Returns the scroll bar under a point.
///
/// @param list the display list
/// @param at the pointer
/// @return the bar; none when the point misses both
Bar bar_at(const kit::DisplayList& list, kit::Point at) {
    const auto over = [&](kit::ControlId id) {
        const kit::Control* bar = kit::control_of(list, id);
        return bar != nullptr && kit::contains(bar->rect, at);
    };
    if (over(controls::list_bar))
        return Bar::list;
    return over(controls::details_bar) ? Bar::details : Bar::none;
}

/// Returns the pane under a point, its scroll bar included.
///
/// @param list the display list
/// @param at the point
/// @return the list, the details, or none
Bar pane_at(const kit::DisplayList& list, kit::Point at) {
    for (const Bar pane : {Bar::list, Bar::details}) {
        const PaneScroll scroll = scroll_of(list, pane == Bar::details);
        if (scroll.ok && kit::contains(scroll.port, at))
            return pane;
    }
    return bar_at(list, at);
}

/// Returns the scroll area of a bar.
///
/// @param list the display list
/// @param which the bar
/// @return the area; nothing while that pane does not scroll
std::optional<kit::ScrollArea> bar_area(const kit::DisplayList& list, Bar which) {
    const bool in_details = which == Bar::details;
    const PaneScroll scroll = scroll_of(list, in_details);
    const kit::Control* bar =
        kit::control_of(list, in_details ? controls::details_bar : controls::list_bar);
    if (!scroll.ok || scroll.limit <= 0 || bar == nullptr)
        return std::nullopt;
    kit::ScrollArea area;
    area.view = scroll.port;
    area.well = bar->rect;
    area.content_height = scroll.limit + scroll.port.height;
    area.limit = scroll.limit;
    area.offset = scroll.offset;
    return area;
}

/// Holds a scroll bar, grabbing the thumb or jumping its middle to the pointer.
///
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param which the bar
/// @param at the pointer
/// @return false when that pane does not scroll
bool take_bar(ScreenState& state, const kit::DisplayList& list, Bar which, kit::Point at) {
    const std::optional<kit::ScrollArea> area = bar_area(list, which);
    if (!area)
        return false;
    const kit::Rect thumb = area->thumb(kit::compact_metrics.least_thumb_height);
    state.bar = which;
    state.interaction.pressed = kit::no_control;
    if (kit::contains(thumb, at)) {
        state.bar_grab = at.y - thumb.y;
        return true;
    }
    state.bar_grab = thumb.height / 2;
    (which == Bar::details ? state.details_scroll : state.list_scroll) =
        area->offset_at(at.y - state.bar_grab, kit::compact_metrics.least_thumb_height);
    return true;
}

/// Moves a held scroll bar.
///
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param at the pointer
/// @return true when its pane moved
bool move_bar(ScreenState& state, const kit::DisplayList& list, kit::Point at) {
    const std::optional<kit::ScrollArea> area = bar_area(list, state.bar);
    if (!area)
        return false;
    const bool in_details = state.bar == Bar::details;
    return scroll_to(
        state,
        in_details,
        scroll_of(list, in_details),
        area->offset_at(at.y - state.bar_grab, kit::compact_metrics.least_thumb_height)
    );
}

} // namespace

int32_t as_int(std::size_t value) {
    constexpr int32_t most = std::numeric_limits<int32_t>::max();
    return value > static_cast<std::size_t>(most) ? most : static_cast<int32_t>(value);
}

bool same_rect(const kit::Rect& one, const kit::Rect& other) {
    return one.x == other.x && one.y == other.y && one.width == other.width &&
           one.height == other.height;
}

bool inside_window(const kit::DisplayList& list, kit::Point at) {
    return !list.items.empty() && kit::contains(list.items.front().rect, at);
}

int32_t band_place(kit::ControlId id, kit::ControlId first, kit::ControlId next) {
    return id < first || id >= next ? -1 : id - first;
}

bool menu_item_control(kit::ControlId id) {
    return id >= controls::first_menu_item;
}

PaneScroll list_scroll_of(const kit::DisplayList& list) {
    const kit::Control* pane = kit::control_of(list, controls::list);
    if (pane == nullptr)
        return {};
    int32_t row_height = fallback_row_height;
    for (const kit::Control& control : list.controls) {
        if (band_place(control.id, controls::first_row, controls::after_rows) >= 0 &&
            control.rect.height > 0) {
            row_height = control.rect.height;
            break;
        }
    }
    return scroll_geometry(list, pane->rect, row_height);
}

void show_row(ScreenState& state, const kit::DisplayList& list, std::size_t place) {
    const PaneScroll scroll = list_scroll_of(list);
    const kit::Control* row = kit::control_of(list, controls::first_row + as_int(place));
    if (scroll.ok && row != nullptr)
        state.list_scroll = offset_showing(scroll, row->rect);
}

void show_in_details(ScreenState& state, const kit::DisplayList& list, kit::ControlId id) {
    const kit::Control* control = kit::control_of(list, id);
    if (control == nullptr || control->group != controls::details_group)
        return;
    if (const PaneScroll scroll = details_scroll_of(list); scroll.ok)
        state.details_scroll = offset_showing(scroll, control->rect);
}

bool scroll_details(ScreenState& state, const kit::DisplayList& list, kit::Key pressed) {
    const PaneScroll scroll = details_scroll_of(list);
    if (!scroll.ok)
        return false;
    int32_t next = pressed == kit::Key::home ? 0 : scroll.limit;
    if (pressed == kit::Key::page_up || pressed == kit::Key::page_down) {
        const int32_t page =
            std::max(scroll.port.height - kit::compact_metrics.small_line, int32_t{1});
        const int32_t delta = pressed == kit::Key::page_up ? -page : page;
        next = std::clamp(scroll.offset + delta, int32_t{0}, scroll.limit);
    }
    return scroll_to(state, true, scroll, next);
}

bool turn_wheel(
    ScreenState& state,
    const kit::DisplayList& list,
    kit::Point at,
    float notches,
    int32_t menu_items,
    int32_t details_step
) {
    if (state.menu != Menu::none) {
        for (const kit::Item& item : list.items) {
            if (item.role != kit::Role::choice_menu || !kit::contains(item.rect, at))
                continue;
            if (!usable_turn(notches))
                return false;
            const int32_t items = std::max(menu_items, int32_t{0});
            const int32_t shown = kit::shown_choices(static_cast<std::size_t>(items));
            const int32_t before = state.menu_first;
            state.menu_first = std::clamp(
                before - static_cast<int32_t>(std::lround(notches)),
                int32_t{0},
                std::max(items - shown, int32_t{0})
            );
            return state.menu_first != before;
        }
    }
    const Bar pane = pane_at(list, at);
    if (pane == Bar::none)
        return false;
    const bool in_details = pane == Bar::details;
    return turn_pane(state, scroll_of(list, in_details, details_step), in_details, notches);
}

bool turn_stick(
    ScreenState& state, const kit::DisplayList& list, float notches, int32_t details_step
) {
    const bool in_details = details_focused(state, list);
    return turn_pane(state, scroll_of(list, in_details, details_step), in_details, notches);
}

std::optional<std::size_t> moved_row(
    const kit::DisplayList& list,
    kit::Key pressed,
    std::size_t count,
    std::optional<std::size_t> selected
) {
    if (count == 0)
        return std::nullopt;
    const std::size_t last = count - 1;
    if (!selected) {
        if (pressed == kit::Key::up)
            return std::nullopt;
        return pressed == kit::Key::end ? last : 0;
    }
    const PaneScroll scroll = list_scroll_of(list);
    const auto page = static_cast<std::size_t>(
        scroll.ok ? std::max(scroll.port.height / scroll.step, int32_t{1}) : int32_t{1}
    );
    std::size_t next = *selected;
    if (pressed == kit::Key::home)
        next = 0;
    else if (pressed == kit::Key::end)
        next = last;
    else if (pressed == kit::Key::up || pressed == kit::Key::page_up)
        next -= std::min(next, pressed == kit::Key::up ? std::size_t{1} : page);
    else
        next = std::min(next + (pressed == kit::Key::down ? std::size_t{1} : page), last);
    return next == *selected ? std::nullopt : std::optional<std::size_t>(next);
}

void take_focus(ScreenState& state, kit::ControlId id) {
    state.interaction.focused = id;
    state.interaction.focus_shown = true;
    state.interaction.pointer_hid_ring = false;
}

bool page_open(const ScreenState& state, const kit::DisplayList& list) {
    return state.details_page || kit::control_of(list, controls::back) != nullptr;
}

void leave_page(ScreenState& state) {
    state.details_page = false;
    close_menu(state);
    if (state.interaction.focus_shown)
        state.interaction.focused = controls::list;
}

bool details_focused(const ScreenState& state, const kit::DisplayList& list) {
    if (page_open(state, list) && kit::control_of(list, controls::list) == nullptr)
        return true;
    if (!state.interaction.focus_shown)
        return false;
    const kit::Control* control = kit::control_of(list, state.interaction.focused);
    return control != nullptr && control->group == controls::details_group;
}

bool focus_details(ScreenState& state, const kit::DisplayList& list) {
    for (const kit::ControlId id : list.tab_order) {
        const kit::Control* control = kit::control_of(list, id);
        if (control == nullptr || control->group != controls::details_group)
            continue;
        take_focus(state, id);
        show_in_details(state, list, id);
        return true;
    }
    return false;
}

void close_menu(ScreenState& state) {
    state.menu = Menu::none;
    state.menu_option.clear();
    state.menu_marked = -1;
}

void mark_item(ScreenState& state, int32_t count, int32_t marked) {
    if (count <= 0) {
        state.menu_marked = -1;
        state.menu_first = 0;
        return;
    }
    const int32_t shown = kit::shown_choices(static_cast<std::size_t>(count));
    state.menu_marked = std::clamp(marked, int32_t{0}, count - 1);
    state.menu_first =
        std::clamp(state.menu_first, state.menu_marked - shown + 1, state.menu_marked);
    state.menu_first =
        std::clamp(state.menu_first, int32_t{0}, std::max(count - shown, int32_t{0}));
}

bool move_mark(ScreenState& state, int32_t count, kit::Key pressed) {
    const int32_t page = kit::shown_choices(static_cast<std::size_t>(std::max(count, int32_t{0})));
    int32_t marked = state.menu_marked;
    switch (pressed) {
    case kit::Key::up:
        marked -= 1;
        break;
    case kit::Key::down:
        marked += 1;
        break;
    case kit::Key::page_up:
        marked -= page;
        break;
    case kit::Key::page_down:
        marked += page;
        break;
    case kit::Key::home:
        marked = 0;
        break;
    case kit::Key::end:
        marked = count - 1;
        break;
    default:
        return false;
    }
    mark_item(state, count, marked);
    return true;
}

void end_hold(ScreenState& state) {
    state.hold = {};
    state.bar = Bar::none;
    state.interaction.pressed = kit::no_control;
    state.interaction.finger_shift = {};
}

Press press(
    ScreenState& state,
    const kit::DisplayList& list,
    kit::Point at,
    int32_t finger_reach,
    kit::ControlId field
) {
    const bool finger = finger_reach > 0;
    Press answered;
    answered.taken = true;
    answered.redraw = holding(state);
    end_hold(state);
    if (state.menu != Menu::none) {
        const kit::ControlId under =
            finger ? kit::reach(list, at, finger_reach).control : kit::hit(list, at);
        if (!menu_item_control(under) && under != field) {
            close_menu(state);
            answered.redraw = true;
            return answered;
        }
    }
    if (const Bar which = bar_at(list, at); which != Bar::none) {
        answered.redraw = take_bar(state, list, which, at);
        return answered;
    }
    answered.taken = false;
    answered.outcome = finger ? kit::finger_down(state.interaction, list, at, finger_reach)
                              : kit::pointer_down(state.interaction, list, at);
    answered.redraw = answered.redraw || answered.outcome.result != kit::PointerResult::none;
    return answered;
}

bool holding(const ScreenState& state) {
    return state.hold.kind != Hold::Kind::none || state.bar != Bar::none;
}

void hold_finger(ScreenState& state, const kit::DisplayList& list, kit::Point at) {
    const Bar pane = pane_at(list, at);
    if (pane == Bar::none)
        return;
    const PaneScroll scroll = scroll_of(list, pane == Bar::details);
    if (!scroll.ok)
        return;
    state.hold.kind = Hold::Kind::finger;
    state.hold.from = at;
    state.hold.offset = scroll.offset;
    state.hold.in_details = pane == Bar::details;
}

void hold_slider(ScreenState& state, kit::ControlId id, kit::Point at) {
    state.hold.kind = Hold::Kind::slider;
    state.hold.control = id;
    state.hold.from = at;
    state.interaction.hovered = id;
    state.interaction.pressed = id;
}

int32_t slider_column(ScreenState& state, kit::Point at) {
    state.interaction.hovered = state.hold.control;
    state.interaction.pressed = state.hold.control;
    return at.x + state.interaction.finger_shift.x;
}

bool move_pointer(
    ScreenState& state, const kit::DisplayList& list, kit::Point at, int32_t finger_reach
) {
    if (state.bar != Bar::none)
        return move_bar(state, list, at);
    kit::Interaction& interaction = state.interaction;
    if (state.hold.kind == Hold::Kind::finger) {
        const int32_t across = wrap_abs(at.x - state.hold.from.x);
        const int32_t along = wrap_abs(at.y - state.hold.from.y);
        if (!state.hold.scrolling && std::max(across, along) > finger_reach) {
            state.hold.scrolling = true;
            interaction.pressed = kit::no_control;
            interaction.finger_shift = {};
        }
        if (state.hold.scrolling) {
            const PaneScroll scroll = scroll_of(list, state.hold.in_details);
            const int32_t wanted = state.hold.offset - (at.y - state.hold.from.y);
            return scroll.ok && scroll_to(
                                    state,
                                    state.hold.in_details,
                                    scroll,
                                    std::clamp(wanted, int32_t{0}, scroll.limit)
                                );
        }
    }
    const kit::PointerOutcome moved = kit::pointer_move(interaction, list, at);
    const int32_t item = moved.control - controls::first_menu_item;
    if (state.menu != Menu::none && menu_item_control(moved.control) && item != state.menu_marked) {
        state.menu_marked = item;
        return true;
    }
    return moved.result != kit::PointerResult::none;
}

bool release_hold(ScreenState& state) {
    if (state.bar == Bar::none && state.hold.kind != Hold::Kind::slider && !state.hold.scrolling)
        return false;
    end_hold(state);
    return true;
}

const kit::Item* levels_item(const kit::DisplayList& list, kit::ControlId id) {
    for (const kit::Item& item : list.items) {
        if (item.control == id && std::holds_alternative<kit::LevelsLook>(item.look))
            return &item;
    }
    return nullptr;
}

const kit::Item* slider_item(const kit::DisplayList& list, kit::ControlId id) {
    for (const kit::Item& item : list.items) {
        if (item.control == id && std::holds_alternative<kit::SliderLook>(item.look))
            return &item;
    }
    return nullptr;
}

std::optional<std::size_t>
level_under(const kit::DisplayList& list, kit::ControlId id, kit::Point at) {
    const kit::Item* item = levels_item(list, id);
    if (item == nullptr)
        return std::nullopt;
    const auto& look = std::get<kit::LevelsLook>(item->look);
    if (look.captions.empty())
        return std::nullopt;
    return kit::level_at(item->rect, look.captions.size(), look.level_width, at.x);
}

} // namespace oa::ui::picker_screen
