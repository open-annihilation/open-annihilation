// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What both pickers do with the pointer, a finger, the keys, the wheel and
// the controller: the two panes and their scroll bars, the drop-down, the
// selection's moves and the focus. What a function knows of the screen it
// reads from the display list the screen shows. What a press or a key means
// for the model stays with each picker.
#pragma once

#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/picker_screen/state.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace oa::ui::picker_screen {

/// A pane's scroll, as the display list shows it.
struct PaneScroll {
    kit::Rect port{}; ///< what the pane is seen through
    int32_t offset{}; ///< how far it is scrolled, in points
    int32_t limit{};  ///< the greatest offset, in points
    int32_t step{};   ///< how far one notch of the wheel moves it, in points
    bool ok{};        ///< the pane is on the screen
};

/// Returns a size as a point count, capped so the cast is exact.
///
/// @param value the size
/// @return the count
[[nodiscard]] int32_t as_int(std::size_t value);

/// Tells whether two rectangles are the same place.
///
/// @param one one rectangle
/// @param other the other
/// @return true when they match
[[nodiscard]] bool same_rect(const kit::Rect& one, const kit::Rect& other);

/// Tells whether a point is inside the window, the first thing a layout draws.
///
/// @param list the display list
/// @param at the point
/// @return true when it is
[[nodiscard]] bool inside_window(const kit::DisplayList& list, kit::Point at);

/// Returns a control's place in a band of numbers.
///
/// @param id the control
/// @param first the band's first number
/// @param next the number after the band
/// @return the place; negative when the control is not in the band
[[nodiscard]] int32_t band_place(kit::ControlId id, kit::ControlId first, kit::ControlId next);

/// Tells whether a control is one item of the open menu.
///
/// @param id the control
/// @return true for an item
[[nodiscard]] bool menu_item_control(kit::ControlId id);

/// Returns the place of the row with an id; the last one when several have it.
///
/// @param rows the model's rows, in order
/// @param id the id
/// @return the place; nothing when no row has it
template <typename Rows>
[[nodiscard]] std::optional<std::size_t> row_place(const Rows& rows, std::string_view id) {
    std::optional<std::size_t> place;
    for (std::size_t index = 0; index < rows.size(); ++index) {
        if (rows[index].id == id)
            place = index;
    }
    return place;
}

/// Returns the list's scroll. A notch of the wheel moves it by a row.
///
/// @param list the display list
/// @return the scroll; not ok while the list is not shown
[[nodiscard]] PaneScroll list_scroll_of(const kit::DisplayList& list);

/// Scrolls the list so a row shows whole.
///
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param place the row's place
void show_row(ScreenState& state, const kit::DisplayList& list, std::size_t place);

/// Scrolls the details so a control in them shows whole.
///
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param id the control; one outside the details scrolls nothing
void show_in_details(ScreenState& state, const kit::DisplayList& list, kit::ControlId id);

/// Scrolls the details by a page, or to an end.
///
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param pressed Home, End, Page Up or Page Down
/// @return true when they moved
[[nodiscard]] bool
scroll_details(ScreenState& state, const kit::DisplayList& list, kit::Key pressed);

/// Takes a turn of the wheel: it scrolls the open drop-down's items, or else
/// the pane under the pointer.
///
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param at the pointer, in the window's points
/// @param notches the turn; positive towards the top
/// @param menu_items how many items the open menu has
/// @param details_step how far a notch moves the details, in points
/// @return true when something moved
[[nodiscard]] bool turn_wheel(
    ScreenState& state,
    const kit::DisplayList& list,
    kit::Point at,
    float notches,
    int32_t menu_items,
    int32_t details_step
);

/// Takes the controller's right stick: it scrolls the details while they
/// have the focus, and the list otherwise.
///
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param notches the turn, as notches of the wheel; positive towards the top
/// @param details_step how far a notch moves the details, in points
/// @return true when something moved
[[nodiscard]] bool
turn_stick(ScreenState& state, const kit::DisplayList& list, float notches, int32_t details_step);

/// Returns the row a key moves the selection to.
///
/// Up and Down stop at the ends. Home, End and the page keys stay in the
/// list. With nothing selected, End takes the last row, Up nothing, and any
/// other key the first.
///
/// @param list the display list, whose rows on screen are a page
/// @param pressed the key: Up, Down, Home, End, Page Up or Page Down
/// @param count how many rows the model gives
/// @param selected the selected row's place, if any
/// @return the row's place; nothing when the selection stays
[[nodiscard]] std::optional<std::size_t> moved_row(
    const kit::DisplayList& list,
    kit::Key pressed,
    std::size_t count,
    std::optional<std::size_t> selected
);

/// Gives a control the focus, with its ring shown.
///
/// @param[in,out] state the screen's state
/// @param id the control
void take_focus(ScreenState& state, kit::ControlId id);

/// Tells whether the details page is showing.
///
/// @param state the screen's state
/// @param list the display list
/// @return true while it is
[[nodiscard]] bool page_open(const ScreenState& state, const kit::DisplayList& list);

/// Leaves the details page.
///
/// @param[in,out] state the screen's state
void leave_page(ScreenState& state);

/// Tells whether the focus is in the details, or the details page is the screen.
///
/// @param state the screen's state
/// @param list the display list
/// @return true when the page keys scroll the details
[[nodiscard]] bool details_focused(const ScreenState& state, const kit::DisplayList& list);

/// Moves the focus to the details' first control in Tab's order and scrolls
/// it into view.
///
/// @param[in,out] state the screen's state
/// @param list the display list
/// @return false when the details have none
[[nodiscard]] bool focus_details(ScreenState& state, const kit::DisplayList& list);

/// Closes the open drop-down.
///
/// @param[in,out] state the screen's state
void close_menu(ScreenState& state);

/// Marks an item of the open menu, and scrolls the menu until it shows.
///
/// @param[in,out] state the screen's state
/// @param count how many items the menu has
/// @param marked the item; clamped to the menu's
void mark_item(ScreenState& state, int32_t count, int32_t marked);

/// Moves the open menu's mark by a key: Up, Down, Home, End, Page Up or Page Down.
///
/// @param[in,out] state the screen's state
/// @param count how many items the menu has
/// @param pressed the key
/// @return false when the key is not one of those
[[nodiscard]] bool move_mark(ScreenState& state, int32_t count, kit::Key pressed);

/// Ends a finger's scroll, a slider's hold and a scroll bar's hold.
///
/// @param[in,out] state the screen's state
void end_hold(ScreenState& state);

/// Tells whether a finger, a slider, a grip or a scroll bar is held.
///
/// @param state the screen's state
/// @return true while one is
[[nodiscard]] bool holding(const ScreenState& state);

/// What a press did before it reaches a picker's own controls.
struct Press {
    kit::PointerOutcome outcome{}; ///< what the kit made of it
    bool taken{};                  ///< it closed the menu or took a scroll bar, and is done
    bool redraw{};                 ///< the screen changed
};

/// Takes a press: it ends what was held, closes the open menu when it falls
/// outside the menu's items and field, takes a scroll bar, or else presses
/// the control under it. A scroll bar is grabbed by its thumb, or jumps so
/// that the thumb's middle is at the pointer.
///
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param at the pointer
/// @param finger_reach a finger's reach, in points; 0 for a mouse
/// @param field the control the open menu belongs to
/// @return what it did
[[nodiscard]] Press press(
    ScreenState& state,
    const kit::DisplayList& list,
    kit::Point at,
    int32_t finger_reach,
    kit::ControlId field
);

/// Holds the finger that pressed in a pane, which may become a scroll.
///
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param at the pointer
void hold_finger(ScreenState& state, const kit::DisplayList& list, kit::Point at);

/// Holds a slider's knob.
///
/// @param[in,out] state the screen's state
/// @param id the slider
/// @param at the pointer
void hold_slider(ScreenState& state, kit::ControlId id, kit::Point at);

/// Returns the column a held slider follows: the pointer's, shifted as the
/// finger's press was.
///
/// @param[in,out] state the screen's state; the slider stays hovered and pressed
/// @param at the pointer
/// @return the column
[[nodiscard]] int32_t slider_column(ScreenState& state, kit::Point at);

/// Takes a pointer's move that no slider and no grip holds: it moves a held
/// scroll bar, scrolls the pane under a finger, or hovers.
///
/// @param[in,out] state the screen's state
/// @param list the display list
/// @param at the pointer
/// @param finger_reach a finger's reach, in points; 0 for a mouse
/// @return true when the screen changed
[[nodiscard]] bool
move_pointer(ScreenState& state, const kit::DisplayList& list, kit::Point at, int32_t finger_reach);

/// Ends what a release ends without a press: a scroll bar, a slider or a
/// finger's scroll.
///
/// @param[in,out] state the screen's state
/// @return false when none was held, so the release may activate a control
[[nodiscard]] bool release_hold(ScreenState& state);

/// Returns the strip a control draws.
///
/// @param list the display list
/// @param id the control
/// @return its item; null when the list draws no strip for it
[[nodiscard]] const kit::Item* levels_item(const kit::DisplayList& list, kit::ControlId id);

/// Returns the slider a control draws.
///
/// @param list the display list
/// @param id the control
/// @return its item; null when the list draws no slider for it
[[nodiscard]] const kit::Item* slider_item(const kit::DisplayList& list, kit::ControlId id);

/// Returns the level of a strip under a point.
///
/// @param list the display list
/// @param id the strip
/// @param at the point
/// @return the level; nothing when the strip is not drawn
[[nodiscard]] std::optional<std::size_t>
level_under(const kit::DisplayList& list, kit::ControlId id, kit::Point at);

} // namespace oa::ui::picker_screen
